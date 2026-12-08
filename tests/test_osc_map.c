/* Tests for core/osc_map.c: the automatic addresses, the registry, the OSC
 * packet decoder and applying messages to a composition. */
#include "core/osc_map.h"
#include "t.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

/* --- building OSC packets by hand --------------------------------------- */

static void put32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static void put_f(unsigned char *p, float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    p[0] = (unsigned char)(u >> 24);
    p[1] = (unsigned char)(u >> 16);
    p[2] = (unsigned char)(u >> 8);
    p[3] = (unsigned char)u;
}

/* Appends one OSC string (int32 length + bytes + null, padded to 4). */
static unsigned char *put_str(unsigned char *p, const char *s)
{
    size_t n = strlen(s);
    put32(p, (uint32_t)n);
    memcpy(p + 4, s, n);
    size_t adv = 4 + ((n + 4) & ~3u);
    memset(p + 4 + n, 0, adv - 4 - n);
    return p + adv;
}

/* A plain message: address, type tags, then the raw argument bytes. Writes
 * [int32 payload_len][payload] into buf and returns the total size (4 +
 * payload_len). If payload_out is not NULL it receives payload_len. */
static int msg_packet(unsigned char *buf, const char *addr, const char *tags, const unsigned char *args,
                      size_t args_len, size_t *payload_out)
{
    unsigned char tmp[256];
    unsigned char *q = put_str(tmp, addr);
    if (tags && *tags) {
        q = put_str(q, tags);
    }
    memcpy(q, args, args_len); /* the argument bytes follow the type tag */
    size_t body = (size_t)(q - tmp) + args_len;
    put32(buf, (uint32_t)body);
    memcpy(buf + 4, tmp, body);
    if (payload_out) {
        *payload_out = body;
    }
    return (int)(4 + body);
}

/* A bundle around already-built packets. This decoder's bundle layout is:
 * int32(body size) + "#bundle\0" + int64 time tag + for each packet
 * int32(size) + size bytes. buf[0..3] holds the size of everything after it. */
static int bundle_packet(unsigned char *buf, const unsigned char *inner[], const size_t lens[], int n)
{
    size_t body = 8 + 8; /* the "#bundle\0" marker and the time tag */
    for (int i = 0; i < n; i++) {
        body += 4 + lens[i];
    }
    put32(buf, (uint32_t)body);
    memcpy(buf + 4, "#bundle", 7);
    buf[11] = 0;
    memset(buf + 12, 0, 8); /* time tag: zero (8 bytes) */
    unsigned char *q = buf + 20;
    for (int i = 0; i < n; i++) {
        /* each entry is [int32 payload_len][payload]; the payload is the
         * message content without any inner size prefix, so copy it from
         * inner[i]+4 (skipping the standalone packet's own prefix). */
        put32(q, (uint32_t)lens[i]);
        memcpy(q + 4, inner[i] + 4, lens[i]);
        q += 4 + lens[i];
    }
    return (int)(4 + body);
}

int main(void)
{
    static tv_osc_map m;
    char addr[TV_OSC_ADDR_LEN];

    /* --- address generation --------------------------------------------- */
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_OPACITY, 2, 0) && !strcmp(addr, "/layer/2/opacity"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_TRIGGER, 3, 31) && !strcmp(addr, "/layer/3/slot/31"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_TRIGGER_COLUMN, 7, 0) && !strcmp(addr, "/column/7"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_FX_TOGGLE, -1, 1) && !strcmp(addr, "/master/fx/1"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_FX_TOGGLE, 0, 0) && !strcmp(addr, "/layer/0/fx/0"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_BLEND_STEP, 1, -1) && !strcmp(addr, "/layer/1/blend/prev"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_XITION_STEP, 1, 1) && !strcmp(addr, "/layer/1/xition/next"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_SIDE, 0, TV_XFADE_B) && !strcmp(addr, "/layer/0/side/b"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_SELECT_LAYER, 2, 0) && !strcmp(addr, "/layer/2/select"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_SLICE_LAYER, 3, 0) && !strcmp(addr, "/layer/3/slicelayer"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_CLEAR_LAYER, 0, 0) && !strcmp(addr, "/layer/0/clear"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_BYPASS, 1, 0) && !strcmp(addr, "/layer/1/bypass"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_BLACKOUT, 0, 0) && !strcmp(addr, "/blackout"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_FREEZE, 0, 0) && !strcmp(addr, "/freeze"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_TAP, 0, 0) && !strcmp(addr, "/tap"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_ACCENT, 0, 0) && !strcmp(addr, "/accent"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_BPM_RESET, 0, 0) && !strcmp(addr, "/bpmreset"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_SLICE, 5, 0) && !strcmp(addr, "/slice/32"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_SLICE, 0, 0) && !strcmp(addr, "/slice/1"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_MASTER, 0, 0) && !strcmp(addr, "/master/opacity"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_CROSSFADE, 0, 0) && !strcmp(addr, "/master/crossfade"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_TRANSITION, 2, 0) && !strcmp(addr, "/layer/2/transition"));
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_PARAM, 6, 0) && !strcmp(addr, "/param/6"));
    /* out of range and unknown kinds get no address */
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_OPACITY, 4, 0) == 0);
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_TRIGGER, 0, TV_COLUMNS) == 0);
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_SLICE, 6, 0) == 0);
    CHECK(tv_osc_address_gen(addr, sizeof addr, TV_CTL_NONE, 0, 0) == 0);
    CHECK(tv_osc_address_gen(addr, 5, TV_CTL_TRIGGER, 0, 0) == 0); /* does not fit */

    /* --- the registry: every control declared automatically -------------- */
    tv_osc_map_init(&m);
    CHECK(m.count == 0);
    tv_osc_declare_all(&m);
    int expect = TV_LAYERS * (TV_COLUMNS + 14) /* slots, clear, bypass, select, slicelayer, 2 fx,
                                                 blend/xition/side steps, opacity, transition */
                 + TV_COLUMNS                  /* column triggers */
                 + TV_MASTER_FX                /* master effects */
                 + 2                           /* master opacity and crossfader */
                 + 5                           /* blackout, freeze, tap, accent, bpmreset */
                 + TV_SLICE_STEPS              /* the slicer's notes */
                 + TV_FX_PARAMS;               /* the parameters */
    CHECK(m.count == expect);
    CHECK(m.count <= TV_OSC_MAX_ADDRESSES);
    /* declaring twice does not duplicate */
    tv_osc_declare_all(&m);
    CHECK(m.count == expect);

    CHECK(tv_osc_lookup(&m, "/layer/0/opacity") >= 0);
    CHECK(tv_osc_lookup(&m, "/master/fx/1") >= 0);
    CHECK(tv_osc_lookup(&m, "/slice/32") >= 0);
    CHECK(tv_osc_lookup(&m, "/layer/3/slot/31") >= 0);
    CHECK(tv_osc_lookup(&m, "/param/7") >= 0);
    CHECK(tv_osc_lookup(&m, "/nope") == -1);
    CHECK(tv_osc_lookup(&m, "/LAYER/0/OPACITY") == -1); /* exact, case sensitive */
    CHECK(tv_osc_lookup(&m, "") == -1);

    tv_ctl ctl = {TV_CTL_FX_TOGGLE, -1, 1};
    const char *a = tv_osc_address_of(&m, &ctl);
    CHECK(a && !strcmp(a, "/master/fx/1"));
    ctl.kind = TV_CTL_OPACITY;
    ctl.a = 3;
    a = tv_osc_address_of(&m, &ctl);
    CHECK(a && !strcmp(a, "/layer/3/opacity"));
    ctl.a = 9; /* never declared */
    CHECK(tv_osc_address_of(&m, &ctl) == NULL);

    /* --- applying text commands to a composition ------------------------- */
    static tv_deck d;
    tv_tempo t;
    tv_control c;
    tv_deck_init(&d);
    tv_tempo_init(&t, 0.0);
    tv_control_init(&c, &d, &t);
    tv_deck_set_slot(&d, 0, 0, TV_SLOT_CLIP, "a.mov");
    tv_deck_set_slot(&d, 1, 2, TV_SLOT_CLIP, "b.mov");
    snprintf(d.layers[0].fx[0].name, sizeof d.layers[0].fx[0].name, "grain.frag");

    CHECK(tv_osc_map_apply_text(&m, "/layer/0/opacity 0.25\n", &c, 0.0) == 1);
    CHECK(near(d.layers[0].opacity, 0.25f));
    /* comma separated, and a comment and blank lines around it */
    CHECK(tv_osc_map_apply_text(&m, "# set the crossfader\n\n/master/crossfade,0.75\r\n", &c, 0.0) == 1);
    CHECK(near(d.crossfade, 0.75f));
    /* a trigger with no number presses; the slot plays */
    CHECK(tv_osc_map_apply_text(&m, "/layer/0/slot/0\n", &c, 1.0) == 1);
    CHECK(d.layers[0].active == 0);
    /* toggles flip once per message */
    CHECK(tv_osc_map_apply_text(&m, "/blackout 1\n", &c, 1.0) == 1 && d.blackout == 1);
    CHECK(tv_osc_map_apply_text(&m, "/blackout 1\n", &c, 1.0) == 1 && d.blackout == 0);
    /* a continuous control with no number changes nothing */
    float op = d.layers[1].opacity;
    CHECK(tv_osc_map_apply_text(&m, "/layer/1/opacity\n", &c, 1.0) == 0);
    CHECK(near(d.layers[1].opacity, op));
    /* unknown and out-of-vocabulary addresses are skipped */
    CHECK(tv_osc_map_apply_text(&m, "/nope 1\n/layer/9/opacity 0.5\n", &c, 1.0) == 0);
    /* the slicer's notes by their divisor */
    CHECK(tv_osc_map_apply_text(&m, "/slice/16 1\n", &c, 1.0) == 1 && d.slice == 16);
    CHECK(tv_osc_map_apply_text(&m, "/slice/16 0\n", &c, 1.0) == 1 && d.slice == 0);
    /* select the layer, then its parameters reach its effect */
    CHECK(tv_osc_map_apply_text(&m, "/layer/0/select 1\n/param/3 0.5\n", &c, 1.0) == 2);
    CHECK(c.selected_layer == 0 && near(d.layers[0].fx[0].params[3], 0.5f));
    /* transition time: 0..1 maps to 0..5 s */
    CHECK(tv_osc_map_apply_text(&m, "/layer/1/transition 0.5\n", &c, 1.0) == 1);
    CHECK(near(d.layers[1].transition, 2.5f));
    /* side, blend and xition steps */
    CHECK(tv_osc_map_apply_text(&m, "/layer/0/side/a 1\n", &c, 1.0) == 1 && d.layers[0].side == TV_XFADE_A);
    tv_blend b0 = d.layers[0].blend;
    tv_xition x0 = d.layers[0].xition;
    CHECK(tv_osc_map_apply_text(&m, "/layer/0/blend/next 1\n", &c, 1.0) == 1 && d.layers[0].blend != b0);
    CHECK(tv_osc_map_apply_text(&m, "/layer/0/xition/prev 1\n", &c, 1.0) == 1 && d.layers[0].xition != x0);
    /* a whole column triggers what it has */
    CHECK(tv_osc_map_apply_text(&m, "/column/2 1\n", &c, 2.0) == 1);
    CHECK(d.layers[1].active == 2);
    /* clear stops the layer that plays */
    CHECK(tv_osc_map_apply_text(&m, "/layer/1/clear 1\n", &c, 3.0) == 1);
    /* bpmreset puts the tempo back to 120 */
    tv_deck_set_bpm(&d, 90.0f);
    CHECK(tv_osc_map_apply_text(&m, "/bpmreset\n", &c, 4.0) == 1 && near(d.bpm, 120.0f));

    /* --- decoding OSC packets -------------------------------------------- */
    unsigned char buf[512];
    tv_osc_msg msgs[TV_OSC_MAX_MSGS];

    /* a float message */
    unsigned char args[4];
    put_f(args, 0.5f);
    int n = msg_packet(buf, "/layer/1/opacity", ",f", args, sizeof args, NULL);
    CHECK(tv_osc_decode(buf, n, msgs, TV_OSC_MAX_MSGS) == 1);
    CHECK(!strcmp(msgs[0].addr, "/layer/1/opacity") && msgs[0].nvals == 1 && near(msgs[0].vals[0], 0.5f));
    CHECK(tv_osc_map_apply(&m, &msgs[0], &c, 5.0) == 1 && near(d.layers[1].opacity, 0.5f));

    /* an int message presses a button */
    put32(args, 2);
    n = msg_packet(buf, "/freeze", ",i", args, 4, NULL);
    CHECK(tv_osc_decode(buf, n, msgs, TV_OSC_MAX_MSGS) == 1 && near(msgs[0].vals[0], 2.0f));
    CHECK(tv_osc_map_apply(&m, &msgs[0], &c, 5.0) == 1 && d.freeze == 1);

    /* a message with no type tag at all: a button press */
    n = msg_packet(buf, "/accent", NULL, NULL, 0, NULL);
    CHECK(tv_osc_decode(buf, n, msgs, TV_OSC_MAX_MSGS) == 1 && msgs[0].nvals == 0);
    CHECK(!strcmp(msgs[0].addr, "/accent"));
    CHECK(tv_osc_map_apply(&m, &msgs[0], &c, 5.0) == 1 && c.accents_off == 1);

    /* strings and blobs are skipped, numbers kept */
    unsigned char mixed[64];
    put_f(mixed, 0.25f);
    unsigned char *q = put_str(mixed + 4, "hello");
    put32(q, 2); /* a blob of two bytes */
    memcpy(q + 4, "\x01\x02", 2);
    n = msg_packet(buf, "/layer/2/opacity", ",fsb", mixed, (size_t)(q + 6 - mixed), NULL);
    CHECK(tv_osc_decode(buf, n, msgs, TV_OSC_MAX_MSGS) == 1);
    CHECK(msgs[0].nvals == 1 && near(msgs[0].vals[0], 0.25f));

    /* a bundle with two messages comes out in order */
    unsigned char inner1[64], inner2[64];
    put_f(args, 0.75f);
    size_t p1, p2;
    msg_packet(inner1, "/master/opacity", ",f", args, 4, &p1);
    msg_packet(inner2, "/layer/3/bypass", NULL, NULL, 0, &p2);

    const unsigned char *inners[2] = {inner1, inner2};
    size_t lens[2] = {p1, p2}; /* payload lengths, what the bundle stores */
    n = bundle_packet(buf, inners, lens, 2);
    CHECK(tv_osc_decode(buf, n, msgs, TV_OSC_MAX_MSGS) == 2);
    CHECK(!strcmp(msgs[0].addr, "/master/opacity") && near(msgs[0].vals[0], 0.75f));
    CHECK(!strcmp(msgs[1].addr, "/layer/3/bypass"));
    CHECK(tv_osc_map_apply(&m, &msgs[0], &c, 6.0) == 1 && near(d.master, 0.75f));
    CHECK(tv_osc_map_apply(&m, &msgs[1], &c, 6.0) == 1 && d.layers[3].bypass == 1);

    /* damaged packets decode to nothing */
    CHECK(tv_osc_decode(buf, 2, msgs, TV_OSC_MAX_MSGS) == 0);
    CHECK(tv_osc_decode(buf, -1, msgs, TV_OSC_MAX_MSGS) == 0);
    unsigned char trunc[8] = {0, 0, 0, 20}; /* says 20 bytes follow, none do */
    CHECK(tv_osc_decode(trunc, sizeof trunc, msgs, TV_OSC_MAX_MSGS) == 0);

    T_DONE();
}