/* Tests for core/deck.c (composition rules) and core/comp_io.c (save/load). */
#include "core/comp_io.h"
#include "core/deck.h"
#include "t.h"

#include <math.h>
#include <string.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

int main(void)
{
    static tv_deck d, e;
    tv_deck_init(&d);
    CHECK(d.layers[0].active == -1 && d.layers[0].previous == -1);
    CHECK(near(d.master, 1.0f) && near(d.crossfade, 0.5f) && near(d.layers[3].opacity, 1.0f));
    CHECK(d.layers[1].fx[0].params[2] == TV_PARAM_DEFAULT);

    /* triggering: empty slots and bad indices do nothing */
    CHECK(tv_deck_trigger(&d, 0, 0, 1.0) == 0);
    CHECK(tv_deck_trigger(&d, -1, 0, 1.0) == 0);
    CHECK(tv_deck_trigger(&d, TV_LAYERS, 0, 1.0) == 0);
    CHECK(tv_deck_trigger(&d, 0, TV_COLUMNS, 1.0) == 0);
    CHECK(d.layers[0].serial == 0);

    tv_deck_set_slot(&d, 0, 0, TV_SLOT_CLIP, "a.mov");
    tv_deck_set_slot(&d, 0, 1, TV_SLOT_SOURCE, "plazma.frag");
    tv_deck_set_slot(&d, 2, 1, TV_SLOT_CLIP, "c.mov");
    CHECK(d.layers[0].slots[0].kind == TV_SLOT_CLIP && !strcmp(d.layers[0].slots[0].name, "a.mov"));
    CHECK(d.layers[0].slots[0].params[0] == TV_PARAM_DEFAULT);

    CHECK(tv_deck_trigger(&d, 0, 0, 10.0) == 1);
    CHECK(d.layers[0].active == 0 && d.layers[0].previous == -1 && d.layers[0].serial == 1);
    CHECK(near(tv_deck_transition_progress(&d, 0, 10.0), 1.0f)); /* nothing to fade from */

    CHECK(tv_deck_trigger(&d, 0, 1, 20.0) == 1);
    CHECK(d.layers[0].active == 1 && d.layers[0].previous == 0);
    CHECK(near(tv_deck_transition_progress(&d, 0, 20.0), 0.0f));
    CHECK(near(tv_deck_transition_progress(&d, 0, 20.25), 0.5f)); /* default 0.5 s */
    CHECK(near(tv_deck_transition_progress(&d, 0, 21.0), 1.0f));
    CHECK(near(tv_deck_transition_progress(&d, 0, 19.0), 0.0f)); /* clock before trigger */
    tv_deck_end_transition(&d, 0);
    CHECK(d.layers[0].previous == -1);

    tv_deck_set_transition(&d, 0, 0.0f);
    tv_deck_trigger(&d, 0, 0, 30.0);
    CHECK(near(tv_deck_transition_progress(&d, 0, 30.0), 1.0f)); /* cut */
    tv_deck_set_transition(&d, 0, 99.0f);
    CHECK(near(d.layers[0].transition, 5.0f));

    /* column trigger: layers with content there start it */
    int serial2 = d.layers[2].serial;
    CHECK(tv_deck_trigger_column(&d, 1, 40.0) == 2);
    CHECK(d.layers[0].active == 1 && d.layers[2].active == 1 && d.layers[2].serial == serial2 + 1);
    CHECK(d.layers[1].active == -1);
    /* ...and a layer with nothing in the column stops what it plays from another one */
    tv_deck_set_slot(&d, 3, 5, TV_SLOT_SOURCE, "solid.frag");
    CHECK(tv_deck_trigger(&d, 3, 5, 41.0) == 1 && d.layers[3].active == 5);
    CHECK(tv_deck_trigger_column(&d, 1, 42.0) == 3);
    CHECK(d.layers[0].active == 1 && d.layers[2].active == 1);
    CHECK(d.layers[3].active == -1 && d.layers[3].previous == 5);
    tv_deck_end_transition(&d, 3);
    tv_deck_set_slot(&d, 3, 5, TV_SLOT_EMPTY, "");

    /* clear */
    tv_deck_clear_layer(&d, 2, 50.0);
    CHECK(d.layers[2].active == -1 && d.layers[2].previous == 1);
    int s = d.layers[2].serial;
    tv_deck_clear_layer(&d, 2, 51.0); /* already empty: no change */
    CHECK(d.layers[2].serial == s);

    /* an empty column plays black: what is on air fades out */
    CHECK(tv_deck_trigger_column(&d, 7, 52.0) == 1);
    CHECK(d.layers[0].active == -1 && d.layers[0].previous == 1);
    CHECK(tv_deck_trigger_column(&d, 7, 52.5) == 0);              /* already black */
    CHECK(tv_deck_trigger_column(&d, TV_COLUMNS_MIN, 52.5) == 0); /* beyond the grid */
    CHECK(tv_deck_trigger(&d, 0, 1, 53.0) == 1);

    /* gain: opacity, bypass, crossfader */
    tv_deck_set_opacity(&d, 0, 0.5f);
    CHECK(near(tv_deck_layer_gain(&d, 0), 0.5f));
    tv_deck_set_opacity(&d, 0, 7.0f);
    CHECK(near(d.layers[0].opacity, 1.0f));
    tv_deck_set_opacity(&d, 0, -1.0f);
    CHECK(near(d.layers[0].opacity, 0.0f));
    tv_deck_set_opacity(&d, 0, 1.0f);
    d.layers[0].side = TV_XFADE_A;
    d.layers[1].side = TV_XFADE_B;
    tv_deck_set_crossfade(&d, 0.0f);
    CHECK(near(tv_deck_layer_gain(&d, 0), 1.0f) && near(tv_deck_layer_gain(&d, 1), 0.0f));
    tv_deck_set_crossfade(&d, 0.5f);
    CHECK(near(tv_deck_layer_gain(&d, 0), 1.0f) && near(tv_deck_layer_gain(&d, 1), 1.0f));
    tv_deck_set_crossfade(&d, 0.75f);
    CHECK(near(tv_deck_layer_gain(&d, 0), 0.5f) && near(tv_deck_layer_gain(&d, 1), 1.0f));
    tv_deck_set_crossfade(&d, 2.0f);
    CHECK(near(tv_deck_layer_gain(&d, 0), 0.0f) && near(tv_deck_layer_gain(&d, 2), 1.0f));
    d.layers[2].bypass = 1;
    CHECK(near(tv_deck_layer_gain(&d, 2), 0.0f));
    CHECK(near(tv_deck_layer_gain(&d, 99), 0.0f));

    /* blend cycling wraps both ways */
    tv_deck_cycle_blend(&d, 3, -1);
    CHECK(d.layers[3].blend == TV_BLEND_COUNT - 1);
    tv_deck_cycle_blend(&d, 3, 1);
    CHECK(d.layers[3].blend == TV_BLEND_ALPHA);
    CHECK(strcmp(tv_blend_name(TV_BLEND_ADD), "?") != 0 && strcmp(tv_blend_name(TV_BLEND_COUNT), "?") == 0);

    tv_deck_set_bpm(&d, 5.0f);
    CHECK(near(d.bpm, 30.0f));
    tv_deck_set_master(&d, 0.25f);

    /* long names are truncated, never overflow */
    char longname[200];
    memset(longname, 'x', sizeof longname - 1);
    longname[sizeof longname - 1] = 0;
    tv_deck_set_slot(&d, 3, 7, TV_SLOT_CLIP, longname);
    CHECK(strlen(d.layers[3].slots[7].name) == TV_NAME_LEN - 1);
    tv_deck_set_slot(&d, 3, 7, TV_SLOT_EMPTY, NULL);
    CHECK(d.layers[3].slots[7].kind == TV_SLOT_EMPTY);

    /* --- columns: the grid grows one at a time and shrinks only when the end is empty --- */
    CHECK(d.columns == TV_COLUMNS_MIN);
    tv_deck_set_slot(&d, 0, TV_COLUMNS_MIN, TV_SLOT_CLIP, "beyond.mov"); /* not there yet: ignored */
    CHECK(d.layers[0].slots[TV_COLUMNS_MIN].kind == TV_SLOT_EMPTY);
    CHECK(tv_deck_remove_column(&d) == 0); /* never below the minimum */
    CHECK(tv_deck_add_column(&d) == TV_COLUMNS_MIN && d.columns == TV_COLUMNS_MIN + 1);
    CHECK(tv_deck_add_column(&d) == TV_COLUMNS_MIN + 1);
    tv_deck_set_slot(&d, 3, TV_COLUMNS_MIN + 1, TV_SLOT_CLIP, "ninth.mov");
    CHECK(tv_deck_trigger(&d, 3, TV_COLUMNS_MIN + 1, 60.0) == 1);
    CHECK(tv_deck_remove_column(&d) == 0); /* the last column holds a clip */
    tv_deck_clear_layer(&d, 3, 61.0);
    tv_deck_end_transition(&d, 3);

    /* --- save / load round trip --- */
    tv_deck_set_slot(&d, 1, 4, TV_SLOT_CLIP, "name with spaces.mov");
    d.layers[1].slots[4].params[1] = 0.25f;
    snprintf(d.layers[1].fx[1].name, sizeof d.layers[1].fx[1].name, "blur.frag");
    d.layers[1].fx[1].enabled = 1;
    d.layers[1].fx[1].params[0] = 0.75f;
    d.layers[1].fx[1].params[7] = 0.125f;
    d.layers[1].blend = TV_BLEND_SCREEN;
    d.layers[3].blend = TV_BLEND_CHROMAKEY;
    tv_deck_set_slot(&d, 2, 0, TV_SLOT_SOURCE, "text.frag");
    tv_deck_set_text(&d, 2, 0, "Dobr\303\275 ve\304\215er | Praha");
    tv_deck_set_text(&d, 9, 0, "ignored");
    snprintf(d.master_fx[0].name, sizeof d.master_fx[0].name, "vignette.frag");
    d.master_fx[0].enabled = 1;

    /* a text is cut at a character boundary, control characters become spaces, a new slot has none */
    char longtext[2 * TV_TEXT_LEN];
    memset(longtext, 'a', sizeof longtext);
    memcpy(longtext + TV_TEXT_LEN - 2, "\304\215", 2); /* a two-byte character across the limit */
    longtext[sizeof longtext - 1] = 0;
    longtext[3] = '\t';
    tv_deck_set_slot(&d, 2, 1, TV_SLOT_SOURCE, "text.frag");
    tv_deck_set_text(&d, 2, 1, longtext);
    CHECK(strlen(d.layers[2].slots[1].text) == TV_TEXT_LEN - 2 && d.layers[2].slots[1].text[3] == ' ');
    tv_deck_set_slot(&d, 2, 1, TV_SLOT_SOURCE, "plazma.frag");
    CHECK(d.layers[2].slots[1].text[0] == 0);
    CHECK(strcmp(tv_blend_name(TV_BLEND_LUMAKEY), "?") != 0 && strcmp(tv_blend_name(TV_BLEND_CHROMAKEY), "?") != 0);

    /* transition kinds: tokens round-trip, bad values fall back to the fade */
    CHECK(d.layers[0].xition == TV_XITION_FADE);
    for (int k = 0; k < TV_XITION_COUNT; k++) {
        CHECK(tv_xition_from_id(tv_xition_id((tv_xition)k)) == k);
        CHECK(strcmp(tv_xition_name((tv_xition)k), "?") != 0 && strlen(tv_xition_name((tv_xition)k)) <= 12);
    }
    CHECK(tv_xition_from_id("nonsense") == TV_XITION_FADE && tv_xition_from_id(NULL) == TV_XITION_FADE);
    CHECK(tv_xition_from_id("clock") == TV_XITION_CLOCK && !strcmp(tv_xition_id(TV_XITION_WIPE_V), "wipev"));
    CHECK(strcmp(tv_xition_name(TV_XITION_COUNT), "?") == 0);
    tv_deck_set_xition(&d, 1, TV_XITION_CLOCK);
    CHECK(d.layers[1].xition == TV_XITION_CLOCK);
    tv_deck_set_xition(&d, 1, 99);
    CHECK(d.layers[1].xition == TV_XITION_FADE);
    tv_deck_set_xition(&d, 1, -3);
    CHECK(d.layers[1].xition == TV_XITION_FADE);
    tv_deck_set_xition(&d, 9, TV_XITION_IRIS); /* no such layer: ignored */
    tv_deck_set_xition(&d, 1, TV_XITION_BLOCKS);
    tv_deck_set_xition(&d, 3, TV_XITION_DIP);

    static char text[65536];
    size_t n = tv_comp_write(&d, text, sizeof text);
    CHECK(n > 0 && n < sizeof text);
    CHECK(strstr(text, "slicelayers") == NULL); /* all layers: not written */
    d.slice_layers = 5;
    d.slice = 8; /* a held slicer is not stored */
    CHECK(strstr(text, "xition 1 blocks\n") != NULL && strstr(text, "xition 3 dip\n") != NULL);
    CHECK(strstr(text, "xition 0 ") == NULL && strstr(text, "xition 2 ") == NULL); /* fade is not written */
    CHECK(tv_comp_write(&d, text, 10) == 0); /* too small: reported, not overflowed */
    n = tv_comp_write(&d, text, sizeof text);
    char err[64];
    CHECK(tv_comp_parse(text, &e, err, sizeof err) == 0);
    CHECK(near(e.master, 0.25f) && near(e.crossfade, 1.0f) && near(e.bpm, 30.0f));
    CHECK(strstr(text, "slicelayers 5\n") != NULL && e.slice_layers == 5 && e.slice == 0);
    CHECK(tv_comp_parse("turvj 1\nslicelayers 255\n", &e, err, sizeof err) == 0 && e.slice_layers == 15);
    CHECK(tv_comp_parse(text, &e, err, sizeof err) == 0);
    CHECK(e.layers[1].blend == TV_BLEND_SCREEN && e.layers[0].side == TV_XFADE_A && e.layers[2].bypass == 1);
    CHECK(e.layers[3].blend == TV_BLEND_CHROMAKEY);
    CHECK(e.layers[0].xition == TV_XITION_FADE && e.layers[1].xition == TV_XITION_BLOCKS &&
          e.layers[2].xition == TV_XITION_FADE && e.layers[3].xition == TV_XITION_DIP);
    CHECK(!strcmp(e.layers[2].slots[0].text, "Dobr\303\275 ve\304\215er | Praha") && !e.layers[1].slots[4].text[0]);
    CHECK(e.layers[1].slots[4].kind == TV_SLOT_CLIP);
    CHECK(!strcmp(e.layers[1].slots[4].name, "name with spaces.mov"));
    CHECK(near(e.layers[1].slots[4].params[1], 0.25f) && e.layers[1].slots[4].params[0] == TV_PARAM_DEFAULT);
    CHECK(!strcmp(e.layers[1].fx[1].name, "blur.frag") && e.layers[1].fx[1].enabled == 1);
    CHECK(near(e.layers[1].fx[1].params[0], 0.75f) && near(e.layers[1].fx[1].params[7], 0.125f));
    CHECK(e.layers[1].fx[1].params[3] == TV_PARAM_DEFAULT);
    CHECK(!strcmp(e.master_fx[0].name, "vignette.frag") && e.master_fx[0].enabled == 1);
    CHECK(e.layers[0].slots[1].kind == TV_SLOT_SOURCE && !strcmp(e.layers[0].slots[1].name, "plazma.frag"));
    CHECK(near(e.layers[0].transition, 5.0f));
    /* play state is not stored */
    CHECK(e.layers[0].active == -1 && e.blackout == 0 && e.freeze == 0);
    /* the width of the grid and what is in the added columns come back */
    CHECK(e.columns == TV_COLUMNS_MIN + 2 && !strcmp(e.layers[3].slots[TV_COLUMNS_MIN + 1].name, "ninth.mov"));
    /* a file without a "columns" line is 8 wide; a slot beyond the stated width widens the grid;
     * a width beyond the limit is clamped */
    CHECK(tv_comp_parse("turvj 1\nslot 0 2 clip 0 a.mov\n", &e, err, sizeof err) == 0 && e.columns == TV_COLUMNS_MIN);
    CHECK(tv_comp_parse("turvj 1\ncolumns 9\nslot 0 11 clip 0 a.mov\n", &e, err, sizeof err) == 0 && e.columns == 12);
    CHECK(e.layers[0].slots[11].kind == TV_SLOT_CLIP);
    CHECK(tv_comp_parse("turvj 1\ncolumns 500\nslot 0 40 clip 0 a.mov\n", &e, err, sizeof err) == 0);
    CHECK(e.columns == TV_COLUMNS);
    /* a full-width grid with every slot filled still fits the buffer */
    tv_deck_init(&e);
    tv_deck_want_columns(&e, TV_COLUMNS);
    for (int li = 0; li < TV_LAYERS; li++) {
        for (int c = 0; c < TV_COLUMNS; c++) {
            tv_deck_set_slot(&e, li, c, TV_SLOT_SOURCE, longname);
            tv_deck_set_text(&e, li, c, longtext);
        }
    }
    CHECK(tv_comp_write(&e, text, sizeof text) > 0);

    /* an old file has no xition line (fade); an unknown token or layer is harmless */
    CHECK(tv_comp_parse("turvj 1\nlayer 0 1 0 0 0.5 0\n", &e, err, sizeof err) == 0);
    CHECK(e.layers[0].xition == TV_XITION_FADE);
    CHECK(tv_comp_parse("turvj 1\nxition 0 wipe\nxition 1 bogus\nxition 9 iris\nxition 2\nxition 3 glitch extra\n", &e,
                        err, sizeof err) == 0);
    CHECK(e.layers[0].xition == TV_XITION_WIPE && e.layers[1].xition == TV_XITION_FADE &&
          e.layers[2].xition == TV_XITION_FADE && e.layers[3].xition == TV_XITION_GLITCH);

    /* hostile / broken files */
    CHECK(tv_comp_parse("hello", &e, err, sizeof err) == -1);
    CHECK(tv_comp_parse("", &e, err, sizeof err) == -1);
    CHECK(tv_comp_parse("turvj 999\n", &e, err, sizeof err) == -1);
    CHECK(tv_comp_parse("turvj 1\nslot 99 0 clip 0,0 x.mov\nslot 0 -3 clip 0 y.mov\n"
                        "layer 7 1 0 0 0 0\nfx 0 9 1 0,0,0,0 z.frag\nmaster 55\nlayer 0 9 99 9 -4 1\n"
                        "slot 1 1 weird 0 q\nslot 1 2 clip 5,-2,x,0.5,,0.25,9,9,9,9,9 7 days.mov\ngarbage line\n",
                        &e, err, sizeof err) == 0);
    CHECK(near(e.master, 1.0f));
    CHECK(near(e.layers[0].opacity, 1.0f) && e.layers[0].blend == TV_BLEND_ALPHA && e.layers[0].side == TV_XFADE_NONE);
    CHECK(near(e.layers[0].transition, 0.0f) && e.layers[0].bypass == 1);
    CHECK(e.layers[1].slots[1].kind == TV_SLOT_EMPTY);
    CHECK(e.layers[1].slots[2].kind == TV_SLOT_CLIP && near(e.layers[1].slots[2].params[0], 1.0f));
    CHECK(e.layers[1].slots[2].params[1] == TV_PARAM_DEFAULT && e.layers[1].slots[2].params[2] == TV_PARAM_DEFAULT);
    CHECK(near(e.layers[1].slots[2].params[3], 0.5f) && e.layers[1].slots[2].params[4] == TV_PARAM_DEFAULT);
    CHECK(near(e.layers[1].slots[2].params[5], 0.25f) && near(e.layers[1].slots[2].params[7], 1.0f));
    CHECK(!strcmp(e.layers[1].slots[2].name, "7 days.mov")); /* a name may start with a digit */

    T_DONE();
}
