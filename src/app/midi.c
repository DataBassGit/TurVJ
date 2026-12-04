/* midi.c - see midi.h. */
#include "midi.h"

#include <alsa/asoundlib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_DEVICES 8
#define SCAN_PERIOD_S 0.5
#define LED_NOTES 128

typedef struct {
    int client, port;
    int is_apc_mk1;
    char name[64];
} device;

struct tv_midi {
    snd_seq_t *seq;
    int port;
    tv_midi_map map;
    char map_path[600];
    device devices[MAX_DEVICES];
    int n_devices;
    double last_scan;
    signed char led[LED_NOTES]; /* last velocity sent to the APC, -1 = unknown */
};

static void save_map(tv_midi *m)
{
    static char text[16384];
    size_t n = tv_midimap_write(&m->map, text, sizeof text);
    if (n == 0 || !m->map_path[0]) {
        return;
    }
    /* Through a temporary file: rename() replaces the old map in one step, so a power cut
     * cannot leave half a map behind. */
    char tmp[sizeof m->map_path + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", m->map_path);
    FILE *f = fopen(tmp, "wb");
    if (f) {
        int ok = fwrite(text, 1, n, f) == n;
        ok = fclose(f) == 0 && ok;
        if (!ok || rename(tmp, m->map_path) != 0) {
            remove(tmp);
        }
    }
}

tv_midi *tv_midi_open(const char *map_path)
{
    tv_midi *m = calloc(1, sizeof *m);
    if (!m) {
        return NULL;
    }
    if (snd_seq_open(&m->seq, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) {
        fprintf(stderr, "turvj: MIDI: cannot open the ALSA sequencer, running without MIDI\n");
        free(m);
        return NULL;
    }
    snd_seq_set_client_name(m->seq, "TurVJ");
    m->port = snd_seq_create_simple_port(m->seq, "TurVJ",
                                         SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE | SND_SEQ_PORT_CAP_READ |
                                             SND_SEQ_PORT_CAP_SUBS_READ,
                                         SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    if (m->port < 0) {
        fprintf(stderr, "turvj: MIDI: cannot create a sequencer port\n");
        snd_seq_close(m->seq);
        free(m);
        return NULL;
    }
    snprintf(m->map_path, sizeof m->map_path, "%s", map_path ? map_path : "");
    tv_midimap_apc_mini_mk1(&m->map);
    FILE *f = m->map_path[0] ? fopen(m->map_path, "rb") : NULL;
    if (f) {
        static char text[16384];
        size_t n = fread(text, 1, sizeof text - 1, f);
        fclose(f);
        text[n] = 0;
        tv_midi_map loaded;
        if (strncmp(text, "turvj-midi ", 11) == 0 && tv_midimap_parse(&loaded, text) > 0) {
            m->map = loaded;
        }
    }
    memset(m->led, -1, sizeof m->led);
    m->last_scan = -1e9;
    return m;
}

/* Sends one note-on straight to a device (no queue). The LED of an APC mini
 * button shows the velocity as a colour. Returns < 0 if the output is full. */
static int send_led(tv_midi *m, const device *d, int note, int velocity)
{
    snd_seq_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SND_SEQ_EVENT_NOTEON;
    ev.queue = SND_SEQ_QUEUE_DIRECT;
    ev.source.port = (unsigned char)m->port;
    ev.dest.client = (unsigned char)d->client;
    ev.dest.port = (unsigned char)d->port;
    ev.data.note.channel = 0;
    ev.data.note.note = (unsigned char)note;
    ev.data.note.velocity = (unsigned char)velocity;
    return snd_seq_event_output(m->seq, &ev);
}

void tv_midi_close(tv_midi *m)
{
    if (!m) {
        return;
    }
    /* Leave the controller dark rather than showing a state that is gone. */
    for (int d = 0; d < m->n_devices; d++) {
        if (!m->devices[d].is_apc_mk1) {
            continue;
        }
        for (int note = 0; note < LED_NOTES; note++) {
            if (m->led[note] > 0) {
                send_led(m, &m->devices[d], note, 0);
            }
        }
    }
    snd_seq_drain_output(m->seq);
    snd_seq_close(m->seq);
    free(m);
}

static int known(const tv_midi *m, int client, int port)
{
    for (int i = 0; i < m->n_devices; i++) {
        if (m->devices[i].client == client && m->devices[i].port == port) {
            return i;
        }
    }
    return -1;
}

/* Finds hardware inputs, connects new ones, forgets ones that are gone. */
static void scan(tv_midi *m, tv_app *app, double now)
{
    unsigned char seen[MAX_DEVICES] = {0};
    snd_seq_client_info_t *ci;
    snd_seq_port_info_t *pi;
    snd_seq_client_info_alloca(&ci);
    snd_seq_port_info_alloca(&pi);
    int self = snd_seq_client_id(m->seq);
    snd_seq_client_info_set_client(ci, -1);
    while (snd_seq_query_next_client(m->seq, ci) >= 0) {
        int client = snd_seq_client_info_get_client(ci);
        const char *cname = snd_seq_client_info_get_name(ci);
        /* Not ourselves, not the kernel's System (0) or Midi Through (14), and
         * not PipeWire's bridge, which mirrors every port and would double
         * every message. */
        if (client == self || client == 0 || client == 14 || !cname || strncmp(cname, "PipeWire", 8) == 0) {
            continue;
        }
        snd_seq_port_info_set_client(pi, client);
        snd_seq_port_info_set_port(pi, -1);
        while (snd_seq_query_next_port(m->seq, pi) >= 0) {
            unsigned cap = snd_seq_port_info_get_capability(pi);
            unsigned need = SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ;
            if ((cap & need) != need || (cap & SND_SEQ_PORT_CAP_NO_EXPORT)) {
                continue;
            }
            int port = snd_seq_port_info_get_port(pi);
            int i = known(m, client, port);
            if (i >= 0) {
                seen[i] = 1;
                continue;
            }
            if (m->n_devices >= MAX_DEVICES || snd_seq_connect_from(m->seq, m->port, client, port) < 0) {
                continue;
            }
            device *d = &m->devices[m->n_devices];
            d->client = client;
            d->port = port;
            snprintf(d->name, sizeof d->name, "%s", cname);
            /* The mk1 calls itself "APC MINI"; the mk2 "APC mini mk2". */
            d->is_apc_mk1 = strcasecmp(cname, "APC MINI") == 0;
            if (d->is_apc_mk1 && (cap & SND_SEQ_PORT_CAP_WRITE)) {
                snd_seq_connect_to(m->seq, m->port, client, port);
                memset(m->led, -1, sizeof m->led); /* send every LED afresh */
            } else {
                d->is_apc_mk1 = 0;
            }
            seen[m->n_devices++] = 1;
            char msg[120];
            snprintf(msg, sizeof msg, "MIDI: %s connected", cname);
            tv_app_notify(app, now, msg);
        }
    }
    for (int i = m->n_devices - 1; i >= 0; i--) {
        if (!seen[i]) {
            char msg[120];
            snprintf(msg, sizeof msg, "MIDI: %s disconnected", m->devices[i].name);
            tv_app_notify(app, now, msg);
            app->deck.slice = 0; /* a pad holding the beat slicer can no longer let go of it */
            m->devices[i] = m->devices[--m->n_devices];
        }
    }
}

static void update_leds(tv_midi *m, tv_app *app, double now)
{
    const device *apc = NULL;
    for (int i = 0; i < m->n_devices; i++) {
        if (m->devices[i].is_apc_mk1) {
            apc = &m->devices[i];
        }
    }
    if (!apc) {
        return;
    }
    double beat = tv_tempo_beat(&app->tempo, now);
    int sent = 0;
    /* At most 24 changes per frame keeps a full refresh from flooding the
     * controller's USB endpoint; a whole grid is done within 4 frames. */
    for (int note = 0; note < LED_NOTES && sent < 24; note++) {
        int v = tv_apc_mk1_led(&app->deck, &app->ctl, note, beat);
        if (v < 0 || v == m->led[note]) {
            continue;
        }
        if (send_led(m, apc, note, v) < 0) {
            break;
        }
        m->led[note] = (signed char)v;
        sent++;
    }
    if (sent) {
        snd_seq_drain_output(m->seq);
    }
}

void tv_midi_poll(tv_midi *m, tv_app *app, double now)
{
    if (!m) {
        return;
    }
    if (now - m->last_scan >= SCAN_PERIOD_S) {
        m->last_scan = now;
        scan(m, app, now);
    }
    snd_seq_event_t *ev;
    while (snd_seq_event_input(m->seq, &ev) > 0) {
        int type, channel, number, value;
        switch (ev->type) {
        case SND_SEQ_EVENT_NOTEON:
            type = TV_MIDI_NOTE;
            channel = ev->data.note.channel;
            number = ev->data.note.note;
            value = ev->data.note.velocity;
            break;
        case SND_SEQ_EVENT_NOTEOFF:
            type = TV_MIDI_NOTE;
            channel = ev->data.note.channel;
            number = ev->data.note.note;
            value = 0;
            break;
        case SND_SEQ_EVENT_CONTROLLER:
            type = TV_MIDI_CC;
            channel = ev->data.control.channel;
            number = (int)ev->data.control.param;
            value = ev->data.control.value;
            break;
        default:
            continue;
        }
        tv_ctl ctl;
        float v = 0.0f;
        int r = tv_midimap_feed(&m->map, (tv_midi_type)type, channel, number, value, &ctl, &v);
        if (r == TV_MIDI_ACTION) {
            /* Pads address the 8 columns the panel shows, not always the first 8. */
            if (ctl.kind == TV_CTL_TRIGGER) {
                ctl.b += app->ctl.column_offset;
            } else if (ctl.kind == TV_CTL_TRIGGER_COLUMN) {
                ctl.a += app->ctl.column_offset;
            }
            tv_control_apply(&app->ctl, &ctl, v, now);
            tv_app_after_control(app, now);
        } else if (r == TV_MIDI_LEARNED) {
            char msg[120];
            snprintf(msg, sizeof msg, "MIDI learn: %s %d (channel %d) mapped", type == TV_MIDI_CC ? "CC" : "note",
                     number, channel + 1);
            tv_app_notify(app, now, msg);
            save_map(m);
        }
    }
    update_leds(m, app, now);
}

void tv_midi_learn(tv_midi *m, tv_ctl ctl)
{
    if (m) {
        tv_midimap_learn_start(&m->map, ctl);
    }
}

int tv_midi_device_count(const tv_midi *m)
{
    return m ? m->n_devices : 0;
}

const char *tv_midi_device_name(const tv_midi *m)
{
    return m && m->n_devices > 0 ? m->devices[m->n_devices - 1].name : "";
}
