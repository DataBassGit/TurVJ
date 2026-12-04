/* midi_map.c - see midi_map.h. */
#include "midi_map.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* APC mini mk1 numbers. */
#define APC_SHIFT 98
#define APC_SCENE_FIRST 82
#define APC_BOTTOM_FIRST 64
#define APC_FADER_FIRST 48

/* LED velocities. */
#define LED_OFF 0
#define LED_GREEN 1
#define LED_GREEN_BLINK 2
#define LED_RED 3
#define LED_YELLOW 5

void tv_midimap_init(tv_midi_map *m)
{
    memset(m, 0, sizeof *m);
    m->shift_note = -1;
}

static int find(const tv_midi_map *m, int type, int channel, int number, int shift)
{
    for (int i = 0; i < m->count; i++) {
        const tv_midi_binding *b = &m->items[i];
        if (b->type == type && b->channel == channel && b->number == number && b->shift == shift) {
            return i;
        }
    }
    return -1;
}

int tv_midimap_bind(tv_midi_map *m, tv_midi_type type, int channel, int number, int shift, tv_ctl ctl)
{
    if ((type != TV_MIDI_NOTE && type != TV_MIDI_CC) || channel < 0 || channel > 15 || number < 0 || number > 127) {
        return -1;
    }
    shift = shift != 0;
    int i = find(m, type, channel, number, shift);
    if (i < 0) {
        if (m->count >= TV_MIDI_MAX_BINDINGS) {
            return -1;
        }
        i = m->count++;
    }
    tv_midi_binding *b = &m->items[i];
    b->type = (unsigned char)type;
    b->channel = (unsigned char)channel;
    b->number = (unsigned char)number;
    b->shift = (unsigned char)shift;
    b->ctl = ctl;
    return 0;
}

static void bind(tv_midi_map *m, tv_midi_type type, int number, int shift, tv_ctl_kind kind, int a, int b)
{
    tv_ctl ctl = {kind, a, b};
    tv_midimap_bind(m, type, 0, number, shift, ctl);
}

void tv_midimap_apc_mini_mk1(tv_midi_map *m)
{
    tv_midimap_init(m);
    m->shift_note = APC_SHIFT;
    for (int layer = 0; layer < TV_LAYERS && layer < 4; layer++) {
        /* clip slots: the top four rows, top layer on the top row */
        for (int col = 0; col < TV_COLUMNS && col < 8; col++) {
            bind(m, TV_MIDI_NOTE, (4 + layer) * 8 + col, 0, TV_CTL_TRIGGER, layer, col);
        }
        /* layer functions: the bottom four rows */
        int row = layer * 8;
        bind(m, TV_MIDI_NOTE, row + 0, 0, TV_CTL_BYPASS, layer, 0);
        bind(m, TV_MIDI_NOTE, row + 1, 0, TV_CTL_FX_TOGGLE, layer, 0);
        bind(m, TV_MIDI_NOTE, row + 2, 0, TV_CTL_FX_TOGGLE, layer, 1);
        bind(m, TV_MIDI_NOTE, row + 3, 0, TV_CTL_BLEND_STEP, layer, -1);
        bind(m, TV_MIDI_NOTE, row + 4, 0, TV_CTL_BLEND_STEP, layer, 1);
        bind(m, TV_MIDI_NOTE, row + 5, 0, TV_CTL_SIDE, layer, TV_XFADE_A);
        bind(m, TV_MIDI_NOTE, row + 6, 0, TV_CTL_SIDE, layer, TV_XFADE_B);
        bind(m, TV_MIDI_NOTE, row + 7, 0, TV_CTL_SELECT_LAYER, layer, 0);
        /* round buttons beside the clip rows stop the layer (82 = top row) */
        bind(m, TV_MIDI_NOTE, APC_SCENE_FIRST + (3 - layer), 0, TV_CTL_CLEAR_LAYER, layer, 0);
        bind(m, TV_MIDI_CC, APC_FADER_FIRST + layer, 0, TV_CTL_OPACITY, layer, 0);
        bind(m, TV_MIDI_CC, APC_FADER_FIRST + layer, 1, TV_CTL_TRANSITION, layer, 0);
    }
    bind(m, TV_MIDI_NOTE, APC_SCENE_FIRST + 4, 0, TV_CTL_TAP, 0, 0);
    bind(m, TV_MIDI_NOTE, APC_SCENE_FIRST + 5, 0, TV_CTL_FREEZE, 0, 0);
    bind(m, TV_MIDI_NOTE, APC_SCENE_FIRST + 6, 0, TV_CTL_BLACKOUT, 0, 0);
    bind(m, TV_MIDI_NOTE, APC_SCENE_FIRST + 7, 0, TV_CTL_FX_TOGGLE, -1, 0);
    for (int col = 0; col < 8 && col < TV_COLUMNS; col++) {
        bind(m, TV_MIDI_NOTE, APC_BOTTOM_FIRST + col, 0, TV_CTL_TRIGGER_COLUMN, col, 0);
    }
    for (int i = 0; i < 4; i++) {
        bind(m, TV_MIDI_CC, APC_FADER_FIRST + 4 + i, 0, TV_CTL_PARAM, i, 0);
        bind(m, TV_MIDI_CC, APC_FADER_FIRST + 4 + i, 1, TV_CTL_PARAM, 4 + i, 0);
    }
    bind(m, TV_MIDI_CC, APC_FADER_FIRST + 8, 0, TV_CTL_MASTER, 0, 0);
    bind(m, TV_MIDI_CC, APC_FADER_FIRST + 8, 1, TV_CTL_CROSSFADE, 0, 0);
}

void tv_midimap_learn_start(tv_midi_map *m, tv_ctl ctl)
{
    m->learning = 1;
    m->learn = ctl;
}

void tv_midimap_learn_cancel(tv_midi_map *m)
{
    m->learning = 0;
}

int tv_midimap_feed(tv_midi_map *m, tv_midi_type type, int channel, int number, int value, tv_ctl *ctl,
                    float *out_value)
{
    if (channel < 0 || channel > 15 || number < 0 || number > 127) {
        return TV_MIDI_IGNORED;
    }
    if (value < 0) {
        value = 0;
    } else if (value > 127) {
        value = 127;
    }
    if (type == TV_MIDI_NOTE && number == m->shift_note) {
        m->shift_held = value > 0;
        return TV_MIDI_IGNORED;
    }
    if (m->learning) {
        if (type == TV_MIDI_NOTE && value == 0) {
            return TV_MIDI_IGNORED; /* a release is not something to learn */
        }
        m->learning = 0;
        return tv_midimap_bind(m, type, channel, number, m->shift_held, m->learn) == 0 ? TV_MIDI_LEARNED
                                                                                       : TV_MIDI_IGNORED;
    }
    int i = find(m, type, channel, number, m->shift_held);
    if (type == TV_MIDI_NOTE && value == 0 && (i < 0 || m->items[i].ctl.kind != TV_CTL_SLICE)) {
        /* The release of a held key must reach it even if shift changed
         * between its press and its release. */
        int other = find(m, type, channel, number, !m->shift_held);
        if (other >= 0 && m->items[other].ctl.kind == TV_CTL_SLICE) {
            i = other;
        }
    }
    if (i < 0) {
        return TV_MIDI_IGNORED;
    }
    *ctl = m->items[i].ctl;
    if (tv_ctl_is_continuous(ctl->kind)) {
        *out_value = (float)value / 127.0f;
    } else {
        /* A controller used as a button: the upper half of its range presses. */
        *out_value = type == TV_MIDI_CC ? (value >= 64 ? 1.0f : 0.0f) : (value > 0 ? 1.0f : 0.0f);
    }
    return TV_MIDI_ACTION;
}

static int emit(char *out, size_t cap, size_t *n, const char *fmt, ...) __attribute__((format(printf, 4, 5)));

static int emit(char *out, size_t cap, size_t *n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(out + *n, cap - *n, fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= cap - *n) {
        return 0;
    }
    *n += (size_t)w;
    return 1;
}

size_t tv_midimap_write(const tv_midi_map *m, char *out, size_t cap)
{
    size_t n = 0;
    if (cap == 0) {
        return 0;
    }
    int ok = emit(out, cap, &n, "turvj-midi 1\nshift %d\n", m->shift_note);
    for (int i = 0; ok && i < m->count; i++) {
        const tv_midi_binding *b = &m->items[i];
        ok = emit(out, cap, &n, "bind %s %d %d %d %s %d %d\n", b->type == TV_MIDI_CC ? "cc" : "note", b->channel,
                  b->number, b->shift, tv_ctl_kind_name(b->ctl.kind), b->ctl.a, b->ctl.b);
    }
    return ok ? n : 0;
}

int tv_midimap_parse(tv_midi_map *m, const char *text)
{
    tv_midimap_init(m);
    const char *line = text;
    while (line && *line) {
        const char *eol = strchr(line, '\n');
        char type[8], kind[24];
        int ch, num, shift, a, b, note;
        if (sscanf(line, "shift %d", &note) == 1) {
            m->shift_note = note >= 0 && note <= 127 ? note : -1;
        } else if (sscanf(line, "bind %7s %d %d %d %23s %d %d", type, &ch, &num, &shift, kind, &a, &b) == 7) {
            tv_ctl ctl = {tv_ctl_kind_from_name(kind), a, b};
            int t = !strcmp(type, "cc") ? TV_MIDI_CC : !strcmp(type, "note") ? TV_MIDI_NOTE : -1;
            if (t >= 0 && ctl.kind != TV_CTL_NONE) {
                tv_midimap_bind(m, (tv_midi_type)t, ch, num, shift, ctl);
            }
        }
        line = eol ? eol + 1 : NULL;
    }
    return m->count;
}

int tv_apc_mk1_led(const tv_deck *d, const tv_control *c, int note, double beat)
{
    if (note >= 0 && note < 64) {
        int row = note / 8, col = note % 8;
        if (row >= 4) {
            int layer = row - 4;
            col += c->column_offset; /* the pads show the columns the panel shows */
            if (layer >= TV_LAYERS || col >= d->columns) {
                return LED_OFF;
            }
            const tv_layer *l = &d->layers[layer];
            if (l->active == col) {
                return LED_GREEN;
            }
            if (l->previous == col) {
                return LED_GREEN_BLINK; /* fading out */
            }
            return l->slots[col].kind != TV_SLOT_EMPTY ? LED_YELLOW : LED_OFF;
        }
        int layer = row;
        if (layer >= TV_LAYERS) {
            return LED_OFF;
        }
        const tv_layer *l = &d->layers[layer];
        switch (col) {
        case 0:
            return l->bypass ? LED_RED : LED_OFF;
        case 1:
        case 2: {
            const tv_fx *f = &l->fx[col - 1];
            return !f->name[0] ? LED_OFF : f->enabled ? LED_GREEN : LED_YELLOW;
        }
        case 5:
            return l->side == TV_XFADE_A ? LED_YELLOW : LED_OFF;
        case 6:
            return l->side == TV_XFADE_B ? LED_YELLOW : LED_OFF;
        case 7:
            return c->selected_layer == layer ? LED_GREEN : LED_OFF;
        default:
            return LED_OFF; /* blend buttons have no state to show */
        }
    }
    if (note >= APC_SCENE_FIRST && note < APC_SCENE_FIRST + 8) {
        int i = note - APC_SCENE_FIRST;
        if (i < 4) {
            int layer = 3 - i;
            return layer < TV_LAYERS && d->layers[layer].active >= 0 ? 1 : 0;
        }
        if (i == 4) {
            return beat - (double)(long)beat < 0.2 ? 1 : 0; /* flashes with the tempo */
        }
        if (i == 5) {
            return d->freeze ? 1 : 0;
        }
        if (i == 6) {
            return d->blackout ? 2 : 0;
        }
        return d->master_fx[0].name[0] && d->master_fx[0].enabled ? 1 : 0;
    }
    if (note >= APC_BOTTOM_FIRST && note < APC_BOTTOM_FIRST + 8) {
        return LED_OFF;
    }
    return -1;
}
