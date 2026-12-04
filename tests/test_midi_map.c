/* Tests for core/midi_map.c: the APC mini mk1 preset, shift, MIDI learn,
 * the text form and the LED states. */
#include "core/midi_map.h"
#include "t.h"

#include <math.h>
#include <string.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-3f;
}

int main(void)
{
    static tv_midi_map m, m2;
    tv_ctl c;
    float v;

    tv_midimap_init(&m);
    CHECK(m.count == 0 && m.shift_note == -1);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 10, 127, &c, &v) == TV_MIDI_IGNORED);

    tv_midimap_apc_mini_mk1(&m);
    CHECK(m.count > 60 && m.count <= TV_MIDI_MAX_BINDINGS && m.shift_note == 98);

    /* top-left pad = top layer, first column */
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 56, 127, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_TRIGGER && c.a == 3 && c.b == 0 && near(v, 1.0f));
    /* its release arrives as a released button */
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 56, 0, &c, &v) == TV_MIDI_ACTION && near(v, 0.0f));
    /* fifth row from the top, last column = layer 1, column 8 */
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 39, 1, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_TRIGGER && c.a == 0 && c.b == 7);
    /* function rows */
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 0, 127, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_BYPASS &&
          c.a == 0);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 26, 127, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_FX_TOGGLE && c.a == 3 && c.b == 1);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 11, 127, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_BLEND_STEP && c.a == 1 && c.b == -1);
    /* round buttons */
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 82, 127, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_CLEAR_LAYER && c.a == 3);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 85, 127, &c, &v) == TV_MIDI_ACTION && c.a == 0);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 88, 127, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_BLACKOUT);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 64, 127, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_TRIGGER_COLUMN && c.a == 0);

    /* faders, and their second function under shift */
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 0, 48, 127, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_OPACITY && c.a == 0 && near(v, 1.0f));
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 0, 56, 64, &c, &v) == TV_MIDI_ACTION);
    CHECK(c.kind == TV_CTL_MASTER && near(v, 64.0f / 127.0f));
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 0, 53, 0, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_PARAM && c.a == 1);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 98, 127, &c, &v) == TV_MIDI_IGNORED && m.shift_held == 1);
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 0, 56, 0, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_CROSSFADE);
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 0, 53, 0, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_PARAM && c.a == 5);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 56, 127, &c, &v) == TV_MIDI_IGNORED); /* no shift function */
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 98, 0, &c, &v) == TV_MIDI_IGNORED && m.shift_held == 0);

    /* other channels and out-of-range input do nothing */
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 1, 56, 127, &c, &v) == TV_MIDI_IGNORED);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 300, 127, &c, &v) == TV_MIDI_IGNORED);
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 99, 48, 127, &c, &v) == TV_MIDI_IGNORED);

    /* MIDI learn: a release is skipped, the next press or CC is bound */
    tv_ctl want = {TV_CTL_PARAM, 2, 0};
    tv_midimap_learn_start(&m, want);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 56, 0, &c, &v) == TV_MIDI_IGNORED && m.learning == 1);
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 3, 21, 90, &c, &v) == TV_MIDI_LEARNED && m.learning == 0);
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 3, 21, 127, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_PARAM && c.a == 2);
    /* learning onto an existing message replaces it */
    int before = m.count;
    tv_ctl tap = {TV_CTL_TAP, 0, 0};
    tv_midimap_learn_start(&m, tap);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 56, 100, &c, &v) == TV_MIDI_LEARNED && m.count == before);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 56, 100, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_TAP);
    tv_midimap_learn_start(&m, tap);
    tv_midimap_learn_cancel(&m);
    CHECK(tv_midimap_feed(&m, TV_MIDI_NOTE, 0, 57, 100, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_TRIGGER);
    /* a controller bound to a button presses in the upper half */
    tv_midimap_bind(&m, TV_MIDI_CC, 0, 7, 0, tap);
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 0, 7, 10, &c, &v) == TV_MIDI_ACTION && near(v, 0.0f));
    CHECK(tv_midimap_feed(&m, TV_MIDI_CC, 0, 7, 100, &c, &v) == TV_MIDI_ACTION && near(v, 1.0f));
    CHECK(tv_midimap_bind(&m, TV_MIDI_CC, 16, 7, 0, tap) == -1);
    CHECK(tv_midimap_bind(&m, TV_MIDI_CC, 0, 128, 0, tap) == -1);

    /* text round trip */
    static char text[16384];
    size_t n = tv_midimap_write(&m, text, sizeof text);
    CHECK(n > 0 && tv_midimap_write(&m, text, 20) == 0);
    n = tv_midimap_write(&m, text, sizeof text);
    CHECK(tv_midimap_parse(&m2, text) == m.count && m2.shift_note == 98);
    CHECK(tv_midimap_feed(&m2, TV_MIDI_CC, 3, 21, 127, &c, &v) == TV_MIDI_ACTION && c.kind == TV_CTL_PARAM && c.a == 2);
    CHECK(tv_midimap_feed(&m2, TV_MIDI_NOTE, 0, 11, 127, &c, &v) == TV_MIDI_ACTION && c.b == -1);
    CHECK(tv_midimap_parse(
              &m2, "bind note 0 1 0 nonsense 0 0\nbind harp 0 1 0 tap 0 0\nbind cc 0 500 0 tap 0 0\nrubbish\n") == 0);

    /* LEDs */
    static tv_deck d;
    tv_tempo t;
    tv_control ctl;
    tv_deck_init(&d);
    tv_tempo_init(&t, 0.0);
    tv_control_init(&ctl, &d, &t);
    tv_deck_set_slot(&d, 3, 0, TV_SLOT_CLIP, "a.mov");
    tv_deck_set_slot(&d, 3, 1, TV_SLOT_CLIP, "b.mov");
    CHECK(tv_apc_mk1_led(&d, &ctl, 56, 0.5) == 5); /* loaded: yellow */
    CHECK(tv_apc_mk1_led(&d, &ctl, 58, 0.5) == 0); /* empty: off */
    tv_deck_trigger(&d, 3, 0, 1.0);
    tv_deck_trigger(&d, 3, 1, 2.0);
    CHECK(tv_apc_mk1_led(&d, &ctl, 57, 0.5) == 1); /* playing: green */
    CHECK(tv_apc_mk1_led(&d, &ctl, 56, 0.5) == 2); /* fading out: green blinking */
    CHECK(tv_apc_mk1_led(&d, &ctl, 82, 0.5) == 1); /* its stop button is lit */
    CHECK(tv_apc_mk1_led(&d, &ctl, 85, 0.5) == 0);
    d.layers[0].bypass = 1;
    CHECK(tv_apc_mk1_led(&d, &ctl, 0, 0.5) == 3);
    snprintf(d.layers[1].fx[0].name, TV_NAME_LEN, "blur.frag");
    CHECK(tv_apc_mk1_led(&d, &ctl, 9, 0.5) == 5);
    d.layers[1].fx[0].enabled = 1;
    CHECK(tv_apc_mk1_led(&d, &ctl, 9, 0.5) == 1);
    CHECK(tv_apc_mk1_led(&d, &ctl, 7, 0.5) == 1 && tv_apc_mk1_led(&d, &ctl, 15, 0.5) == 0);   /* selected layer */
    CHECK(tv_apc_mk1_led(&d, &ctl, 86, 3.05) == 1 && tv_apc_mk1_led(&d, &ctl, 86, 3.6) == 0); /* tempo */
    d.blackout = 1;
    CHECK(tv_apc_mk1_led(&d, &ctl, 88, 0.5) == 2);
    CHECK(tv_apc_mk1_led(&d, &ctl, 64, 0.5) == 0);
    CHECK(tv_apc_mk1_led(&d, &ctl, 98, 0.5) == -1 && tv_apc_mk1_led(&d, &ctl, 72, 0.5) == -1);
    CHECK(tv_apc_mk1_led(&d, &ctl, -1, 0.5) == -1 && tv_apc_mk1_led(&d, &ctl, 200, 0.5) == -1);
    /* a wider grid, the panel scrolled by 4: the pads show columns 5..12 */
    tv_deck_want_columns(&d, 12);
    tv_deck_set_slot(&d, 3, 11, TV_SLOT_CLIP, "far.mov");
    ctl.column_offset = 4;
    CHECK(tv_apc_mk1_led(&d, &ctl, 63, 0.5) == 5); /* pad 8 = column 12: loaded */
    CHECK(tv_apc_mk1_led(&d, &ctl, 56, 0.5) == 0); /* pad 1 = column 5: empty */
    ctl.column_offset = 8;
    CHECK(tv_apc_mk1_led(&d, &ctl, 59, 0.5) == 5 && tv_apc_mk1_led(&d, &ctl, 60, 0.5) == 0); /* beyond the grid: off */

    T_DONE();
}
