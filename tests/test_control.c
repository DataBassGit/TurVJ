/* Tests for core/control.c (performer actions) and core/nav.c (cursor). */
#include "core/control.h"
#include "core/nav.h"
#include "t.h"

#include <math.h>
#include <string.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

static int act(tv_control *c, tv_ctl_kind k, int a, int b, float v, double now)
{
    tv_ctl ctl = {k, a, b};
    return tv_control_apply(c, &ctl, v, now);
}

int main(void)
{
    static tv_deck d;
    tv_tempo t;
    tv_control c;
    tv_deck_init(&d);
    tv_tempo_init(&t, 0.0);
    tv_control_init(&c, &d, &t);

    /* names round-trip */
    for (int k = 0; k < TV_CTL_KIND_COUNT; k++) {
        CHECK(tv_ctl_kind_from_name(tv_ctl_kind_name((tv_ctl_kind)k)) == (tv_ctl_kind)k);
    }
    CHECK(tv_ctl_kind_from_name("nonsense") == TV_CTL_NONE);
    CHECK(tv_ctl_is_continuous(TV_CTL_OPACITY) && !tv_ctl_is_continuous(TV_CTL_TRIGGER));

    tv_deck_set_slot(&d, 0, 0, TV_SLOT_CLIP, "a.mov");
    tv_deck_set_slot(&d, 0, 1, TV_SLOT_SOURCE, "plazma.frag");
    tv_deck_set_slot(&d, 1, 1, TV_SLOT_CLIP, "b.mov");

    /* buttons act on press, not on release */
    CHECK(act(&c, TV_CTL_TRIGGER, 0, 0, 0.0f, 1.0) == 0 && d.layers[0].active == -1);
    CHECK(act(&c, TV_CTL_TRIGGER, 0, 0, 1.0f, 1.0) == 1 && d.layers[0].active == 0);
    CHECK(act(&c, TV_CTL_TRIGGER, 0, 5, 1.0f, 1.0) == 0); /* empty slot */
    CHECK(act(&c, TV_CTL_TRIGGER, 9, 0, 1.0f, 1.0) == 0); /* no such layer */
    CHECK(act(&c, TV_CTL_TRIGGER_COLUMN, 1, 0, 1.0f, 2.0) == 1);
    CHECK(d.layers[0].active == 1 && d.layers[1].active == 1);
    CHECK(act(&c, TV_CTL_CLEAR_LAYER, 1, 0, 1.0f, 3.0) == 1 && d.layers[1].active == -1);
    CHECK(act(&c, TV_CTL_CLEAR_LAYER, 1, 0, 1.0f, 3.0) == 0); /* already stopped */

    CHECK(act(&c, TV_CTL_BYPASS, 2, 0, 1.0f, 0) == 1 && d.layers[2].bypass == 1);
    CHECK(act(&c, TV_CTL_BYPASS, 2, 0, 1.0f, 0) == 1 && d.layers[2].bypass == 0);
    CHECK(act(&c, TV_CTL_BLEND_STEP, 0, 1, 1.0f, 0) == 1 && d.layers[0].blend == TV_BLEND_ADD);
    CHECK(act(&c, TV_CTL_BLEND_STEP, 0, -1, 1.0f, 0) == 1 && d.layers[0].blend == TV_BLEND_ALPHA);
    /* transition kind: steps through all of them and wraps both ways */
    CHECK(d.layers[0].xition == TV_XITION_FADE && tv_ctl_kind_from_name("xition") == TV_CTL_XITION_STEP);
    CHECK(act(&c, TV_CTL_XITION_STEP, 0, 1, 1.0f, 0) == 1 && d.layers[0].xition == TV_XITION_WIPE);
    CHECK(act(&c, TV_CTL_XITION_STEP, 0, -1, 1.0f, 0) == 1 && d.layers[0].xition == TV_XITION_FADE);
    CHECK(act(&c, TV_CTL_XITION_STEP, 0, -1, 1.0f, 0) == 1 && d.layers[0].xition == TV_XITION_COUNT - 1);
    CHECK(act(&c, TV_CTL_XITION_STEP, 0, 1, 1.0f, 0) == 1 && d.layers[0].xition == TV_XITION_FADE);
    CHECK(act(&c, TV_CTL_XITION_STEP, 0, 1, 0.0f, 0) == 0 && d.layers[0].xition == TV_XITION_FADE); /* release */
    CHECK(act(&c, TV_CTL_XITION_STEP, 9, 1, 1.0f, 0) == 0);                                         /* no such layer */
    CHECK(act(&c, TV_CTL_SIDE, 0, TV_XFADE_A, 1.0f, 0) == 1 && d.layers[0].side == TV_XFADE_A);
    CHECK(act(&c, TV_CTL_SIDE, 0, TV_XFADE_B, 1.0f, 0) == 1 && d.layers[0].side == TV_XFADE_B);
    CHECK(act(&c, TV_CTL_SIDE, 0, TV_XFADE_B, 1.0f, 0) == 1 && d.layers[0].side == TV_XFADE_NONE);
    CHECK(act(&c, TV_CTL_SIDE, 0, 7, 1.0f, 0) == 0);

    /* effects: toggling needs an assigned effect */
    CHECK(act(&c, TV_CTL_FX_TOGGLE, 0, 0, 1.0f, 0) == 0);
    snprintf(d.layers[0].fx[1].name, TV_NAME_LEN, "blur.frag");
    CHECK(act(&c, TV_CTL_FX_TOGGLE, 0, 1, 1.0f, 0) == 1 && d.layers[0].fx[1].enabled == 1);
    snprintf(d.master_fx[0].name, TV_NAME_LEN, "vignette.frag");
    CHECK(act(&c, TV_CTL_FX_TOGGLE, -1, 0, 1.0f, 0) == 1 && d.master_fx[0].enabled == 1);
    CHECK(act(&c, TV_CTL_FX_TOGGLE, -1, 5, 1.0f, 0) == 0);

    /* panic and tempo */
    CHECK(act(&c, TV_CTL_BLACKOUT, 0, 0, 1.0f, 0) == 1 && d.blackout == 1);
    CHECK(act(&c, TV_CTL_FREEZE, 0, 0, 1.0f, 0) == 1 && d.freeze == 1 && c.freeze_changed == 1);

    /* beat slicer: held like a piano key; the layer toggles are ordinary buttons */
    CHECK(d.slice == 0 && d.slice_layers == (1 << TV_LAYERS) - 1);
    CHECK(act(&c, TV_CTL_SLICE, 3, 0, 1.0f, 0) == 1 && d.slice == 8);
    CHECK(act(&c, TV_CTL_SLICE, 3, 0, 1.0f, 0) == 0 && d.slice == 8);  /* already on */
    CHECK(act(&c, TV_CTL_SLICE, 4, 0, 1.0f, 0) == 1 && d.slice == 16); /* a second key takes over */
    CHECK(act(&c, TV_CTL_SLICE, 3, 0, 0.0f, 0) == 0 && d.slice == 16); /* the first one's release changes nothing */
    CHECK(act(&c, TV_CTL_SLICE, 4, 0, 0.0f, 0) == 1 && d.slice == 0);
    CHECK(act(&c, TV_CTL_SLICE, 0, 0, 0.0f, 0) == 0 && d.slice == 0);
    CHECK(act(&c, TV_CTL_SLICE, 6, 0, 1.0f, 0) == 0 && act(&c, TV_CTL_SLICE, -1, 0, 1.0f, 0) == 0 && d.slice == 0);
    CHECK(act(&c, TV_CTL_SLICE, 5, 0, 1.0f, 0) == 1 && d.slice == 32 && act(&c, TV_CTL_SLICE, 5, 0, 0.0f, 0) == 1);
    CHECK(act(&c, TV_CTL_SLICE_LAYER, 1, 0, 1.0f, 0) == 1 && d.slice_layers == 13);
    CHECK(act(&c, TV_CTL_SLICE_LAYER, 1, 0, 0.0f, 0) == 0 && d.slice_layers == 13); /* release */
    CHECK(act(&c, TV_CTL_SLICE_LAYER, 1, 0, 1.0f, 0) == 1 && d.slice_layers == 15);
    CHECK(act(&c, TV_CTL_SLICE_LAYER, TV_LAYERS, 0, 1.0f, 0) == 0);
    CHECK(tv_ctl_kind_from_name("slice") == TV_CTL_SLICE && tv_ctl_kind_from_name("slicelayer") == TV_CTL_SLICE_LAYER);
    CHECK(!tv_ctl_is_continuous(TV_CTL_SLICE));
    CHECK(act(&c, TV_CTL_TAP, 0, 0, 1.0f, 10.0) == 0);
    CHECK(act(&c, TV_CTL_TAP, 0, 0, 1.0f, 10.4) == 1 && near(d.bpm, 150.0f));

    /* accents: off = the shaders get a constant beat, on = the real one */
    CHECK(c.accents_off == 0 && near((float)tv_control_shader_beat(&c, 10.8), (float)tv_tempo_beat(c.tempo, 10.8)));
    CHECK(act(&c, TV_CTL_ACCENT, 0, 0, 1.0f, 11.0) == 1 && c.accents_off == 1);
    CHECK(near((float)tv_control_shader_beat(&c, 11.0), (float)tv_control_shader_beat(&c, 12.3)));
    CHECK(act(&c, TV_CTL_ACCENT, 0, 0, 0.0f, 11.0) == 0 && c.accents_off == 1); /* release does nothing */
    CHECK(act(&c, TV_CTL_ACCENT, 0, 0, 1.0f, 11.0) == 1 && c.accents_off == 0);
    /* tempo reset: 120 BPM, the beat position carries on without a jump */
    CHECK(act(&c, TV_CTL_BPM_RESET, 0, 0, 1.0f, 20.0) == 1 && near(d.bpm, 120.0f));
    CHECK(near((float)(tv_tempo_beat(c.tempo, 20.5) - tv_tempo_beat(c.tempo, 20.0)), 1.0f));

    /* continuous controls clamp */
    CHECK(act(&c, TV_CTL_OPACITY, 1, 0, 0.3f, 0) == 1 && near(d.layers[1].opacity, 0.3f));
    CHECK(act(&c, TV_CTL_OPACITY, 1, 0, 7.0f, 0) == 1 && near(d.layers[1].opacity, 1.0f));
    CHECK(act(&c, TV_CTL_OPACITY, 1, 0, 0.0f, 0) == 1 && near(d.layers[1].opacity, 0.0f)); /* 0 is a value */
    CHECK(act(&c, TV_CTL_MASTER, 0, 0, 0.5f, 0) == 1 && near(d.master, 0.5f));
    CHECK(act(&c, TV_CTL_CROSSFADE, 0, 0, 1.0f, 0) == 1 && near(d.crossfade, 1.0f));
    CHECK(act(&c, TV_CTL_TRANSITION, 0, 0, 0.5f, 0) == 1 && near(d.layers[0].transition, 2.5f));

    /* parameter focus: the generator on air, else the first assigned effect */
    int is_fx = -1;
    const char *name = NULL;
    float *p = tv_control_focus(&d, 0, &is_fx, &name);
    CHECK(p == d.layers[0].slots[1].params && is_fx == 0 && !strcmp(name, "plazma.frag"));
    CHECK(act(&c, TV_CTL_SELECT_LAYER, 0, 0, 1.0f, 0) == 1 && c.selected_layer == 0);
    CHECK(act(&c, TV_CTL_PARAM, 6, 0, 0.25f, 0) == 1 && near(d.layers[0].slots[1].params[6], 0.25f));
    CHECK(act(&c, TV_CTL_PARAM, TV_FX_PARAMS, 0, 0.25f, 0) == 0);
    tv_deck_trigger(&d, 0, 0, 20.0); /* a clip: focus moves to the effect */
    p = tv_control_focus(&d, 0, &is_fx, &name);
    CHECK(p == d.layers[0].fx[1].params && is_fx == 1 && !strcmp(name, "blur.frag"));
    CHECK(tv_control_focus(&d, 3, NULL, NULL) == NULL);
    CHECK(tv_control_focus(&d, -1, NULL, NULL) == NULL);
    CHECK(act(&c, TV_CTL_SELECT_LAYER, 3, 0, 1.0f, 0) == 1);
    CHECK(act(&c, TV_CTL_PARAM, 0, 0, 0.5f, 0) == 0); /* nothing to address */
    CHECK(act(&c, TV_CTL_NONE, 0, 0, 1.0f, 0) == 0);

    /* --- cursor --- */
    tv_nav n;
    tv_nav_init(&n);
    CHECK(tv_nav_layer(&n) == 0 && tv_nav_column(&n) == 0 && tv_nav_strip(&n) == -1);
    tv_nav_move(&n, -1, 0);
    CHECK(tv_nav_strip(&n) == TV_STRIP_TRANSITION && tv_nav_column(&n) == -1);
    for (int i = 0; i < 10; i++) {
        tv_nav_move(&n, -1, 0);
    }
    CHECK(tv_nav_strip(&n) == TV_STRIP_OPACITY); /* stops at the left end */
    for (int i = 0; i < 60; i++) {
        tv_nav_move(&n, 1, 0);
    }
    int last = TV_COLUMNS_MIN - 1;
    CHECK(tv_nav_column(&n) == last); /* and at the right end */
    tv_nav_move(&n, 0, 1);            /* down from the bottom layer: the column row */
    CHECK(tv_nav_is_columns(&n) && tv_nav_column(&n) == last && tv_nav_layer(&n) == -1 && !tv_nav_is_add(&n));
    tv_nav_move(&n, 0, 1);
    CHECK(tv_nav_is_columns(&n)); /* nothing below */
    tv_nav_move(&n, 1, 0);        /* right of the last column: the "+" cell */
    CHECK(tv_nav_is_columns(&n) && tv_nav_is_add(&n) && tv_nav_column(&n) == -1);
    tv_nav_move(&n, 1, 0);
    CHECK(tv_nav_is_add(&n)); /* nothing right of it */
    tv_nav_move(&n, 0, -1);   /* up from "+": the last column of the bottom layer */
    CHECK(tv_nav_layer(&n) == 0 && tv_nav_column(&n) == last);
    for (int i = 0; i < TV_LAYERS - 1; i++) {
        tv_nav_move(&n, 0, -1);
    }
    CHECK(tv_nav_layer(&n) == TV_LAYERS - 1 && tv_nav_column(&n) == last); /* top layer, same column */
    /* a wider grid: the cursor can go further; narrowing pulls it back in */
    tv_nav_set_columns(&n, 10);
    tv_nav_move(&n, 1, 0);
    tv_nav_move(&n, 1, 0);
    tv_nav_move(&n, 1, 0);
    CHECK(tv_nav_column(&n) == 9);
    tv_nav_set_columns(&n, TV_COLUMNS_MIN);
    CHECK(tv_nav_column(&n) == last);
    tv_nav_set_columns(&n, TV_COLUMNS); /* full width: no "+" cell */
    tv_nav_move(&n, 0, 1);
    for (int i = 0; i < TV_LAYERS + 60; i++) {
        tv_nav_move(&n, i < TV_LAYERS ? 0 : 1, i < TV_LAYERS ? 1 : 0);
    }
    CHECK(tv_nav_is_columns(&n) && tv_nav_column(&n) == TV_COLUMNS - 1 && !tv_nav_is_add(&n));
    tv_nav_set_columns(&n, TV_COLUMNS_MIN);
    tv_nav_init(&n);
    for (int i = 0; i < 60; i++) {
        tv_nav_move(&n, 1, 0);
    }
    for (int i = 0; i < TV_LAYERS - 1; i++) {
        tv_nav_move(&n, 0, -1);
    }
    tv_nav_move(&n, 0, -1); /* from the last slot up: the last note key of the beat slicer */
    CHECK(tv_nav_slice_step(&n) == TV_SLICE_STEPS - 1 && tv_nav_layer(&n) == -1 && !tv_nav_is_master(&n));
    tv_nav_move(&n, 1, 0);
    CHECK(tv_nav_slice_step(&n) == TV_SLICE_STEPS - 1); /* the row ends there */
    tv_nav_move(&n, 0, -1);
    CHECK(tv_nav_slice_layer(&n) == TV_LAYERS - 1 && tv_nav_slice_step(&n) == -1);
    tv_nav_move(&n, 0, -1);
    CHECK(tv_nav_is_master(&n) && n.cell == TV_MASTER_FX2 && tv_nav_slice_layer(&n) == -1);
    tv_nav_move(&n, 0, -1);
    CHECK(tv_nav_is_master(&n)); /* nothing above */
    tv_nav_move(&n, -1, 0);
    tv_nav_move(&n, 0, 1);
    CHECK(tv_nav_slice_layer(&n) == 2);
    tv_nav_move(&n, 0, 1);
    CHECK(tv_nav_slice_step(&n) == 2);
    tv_nav_move(&n, 0, 1); /* a note key leads down to the slot under it */
    CHECK(tv_nav_layer(&n) == TV_LAYERS - 1 && tv_nav_column(&n) == 2);
    tv_nav_move(&n, 0, -1);
    CHECK(tv_nav_slice_step(&n) == 2);
    tv_nav_move(&n, 0, 1);
    for (int i = 0; i < 5; i++) {
        tv_nav_move(&n, -1, 0);
    }
    CHECK(tv_nav_layer(&n) == TV_LAYERS - 1 && tv_nav_strip(&n) == TV_STRIP_FX1);
    tv_nav_move(&n, 0, 1);
    CHECK(tv_nav_layer(&n) == TV_LAYERS - 2 && tv_nav_strip(&n) == TV_STRIP_FX1);
    tv_nav_init(&n);
    tv_nav_move(&n, -1, 0);
    tv_nav_move(&n, 0, 1); /* from a strip cell down to the column row */
    CHECK(tv_nav_is_columns(&n) && tv_nav_column(&n) == 0);

    T_DONE();
}
