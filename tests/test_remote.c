/* Tests for core/cues.c (the programmed show) and core/remote.c (web commands
 * and the JSON state). */
#include "core/cues.h"
#include "core/remote.h"
#include "t.h"

#include <math.h>
#include <string.h>

static int near(double a, double b)
{
    return fabs(a - b) < 1e-3;
}

int main(void)
{
    static tv_deck d;
    static tv_cues c, c2;
    tv_tempo t;
    tv_control ctl;
    tv_deck_init(&d);
    tv_tempo_init(&t, 0.0);
    tv_control_init(&ctl, &d, &t);
    tv_cues_init(&c);
    tv_remote r = {&ctl, &c, 0};

    tv_deck_set_slot(&d, 0, 0, TV_SLOT_CLIP, "a.mov");
    tv_deck_set_slot(&d, 0, 1, TV_SLOT_CLIP, "b.mov");
    tv_deck_set_slot(&d, 1, 0, TV_SLOT_SOURCE, "plazma.frag");

    /* --- cue list --- */
    CHECK(c.count == 0 && c.index == -1 && c.loop == 1);
    CHECK(tv_cues_play(&c, 0.0) == -1); /* empty list */
    tv_cue q = {"Intro", 2.0f, 0, {0, TV_CUE_KEEP, TV_CUE_KEEP, TV_CUE_KEEP}};
    CHECK(tv_cues_add(&c, &q) == 0);
    tv_cue q2 = {"Second", 4.0f, 1, {1, 0, 99, TV_CUE_STOP}}; /* 4 beats; 99 is invalid -> keep */
    CHECK(tv_cues_add(&c, &q2) == 1 && c.list[1].cols[2] == TV_CUE_KEEP && c.list[1].cols[3] == TV_CUE_STOP);
    tv_cue q3 = {"End", -5.0f, 0, {TV_CUE_STOP, TV_CUE_STOP, TV_CUE_KEEP, TV_CUE_KEEP}};
    CHECK(tv_cues_add(&c, &q3) == 2 && near(c.list[2].duration, 0.1)); /* clamped */

    CHECK(tv_cues_play(&c, 10.0) == 0 && c.running == 1 && c.index == 0);
    CHECK(tv_cues_apply(&c, 0, &d, 10.0) == 1 && d.layers[0].active == 0);
    CHECK(tv_cues_tick(&c, 11.9, 120.0) == -1);
    CHECK(tv_cues_tick(&c, 12.0, 120.0) == 1 && c.index == 1); /* after 2 s */
    CHECK(tv_cues_apply(&c, 1, &d, 12.0) == 2 && d.layers[0].active == 1 && d.layers[1].active == 0);
    CHECK(near(tv_cues_current_seconds(&c, 120.0), 2.0)); /* 4 beats at 120 BPM */
    CHECK(near(tv_cues_current_seconds(&c, 60.0), 4.0));
    CHECK(tv_cues_tick(&c, 13.9, 120.0) == -1 && tv_cues_tick(&c, 14.0, 120.0) == 2);
    CHECK(tv_cues_apply(&c, 2, &d, 14.0) == 2 && d.layers[0].active == -1 && d.layers[1].active == -1);
    CHECK(tv_cues_tick(&c, 14.2, 120.0) == 0); /* loops to the top */
    c.loop = 0;
    tv_cues_go(&c, 2, 20.0);
    CHECK(tv_cues_tick(&c, 21.0, 120.0) == -1 && c.running == 0); /* end of a non-looping list */
    CHECK(tv_cues_next(&c, 22.0) == -1 && tv_cues_prev(&c, 22.0) == 1);
    c.loop = 1;
    tv_cues_go(&c, 2, 23.0);
    CHECK(tv_cues_next(&c, 23.0) == 0 && tv_cues_prev(&c, 23.0) == 2);
    CHECK(tv_cues_go(&c, 7, 0.0) == -1 && tv_cues_apply(&c, 7, &d, 0.0) == 0);
    /* a cue naming the column already on air does not restart it */
    tv_deck_trigger(&d, 0, 0, 30.0);
    int serial = d.layers[0].serial;
    CHECK(tv_cues_apply(&c, 0, &d, 31.0) == 0 && d.layers[0].serial == serial);

    /* editing keeps `index` on the same cue */
    tv_cues_go(&c, 2, 40.0);
    CHECK(tv_cues_move(&c, 0, 2) == 2 && c.index == 1 && !strcmp(c.list[2].name, "Intro"));
    CHECK(tv_cues_move(&c, 2, 0) == 0 && c.index == 2);
    CHECK(tv_cues_del(&c, 0) == 0 && c.count == 2 && c.index == 1 && !strcmp(c.list[1].name, "End"));
    CHECK(tv_cues_del(&c, 1) == 1 && c.index == -1 && c.running == 0);
    CHECK(tv_cues_del(&c, 5) == -1 && tv_cues_move(&c, 0, 9) == -1 && tv_cues_set(&c, 3, &q) == -1);

    /* text round trip, embedded among other lines */
    tv_cues_add(&c, &q);
    static char text[8192];
    size_t n = tv_cues_write(&c, text, sizeof text);
    CHECK(n > 0 && tv_cues_write(&c, text, 8) == 0);
    n = tv_cues_write(&c, text, sizeof text);
    static char mixed[9000];
    snprintf(mixed, sizeof mixed, "turvj 1\nmaster 1.0\n%sgarbage\ncue x y z\n", text);
    CHECK(tv_cues_parse(&c2, mixed) == 2 && c2.loop == 1);
    CHECK(!strcmp(c2.list[0].name, "Second") && c2.list[0].in_beats == 1 && c2.list[0].cols[3] == TV_CUE_STOP);
    CHECK(!strcmp(c2.list[1].name, "Intro") && near(c2.list[1].duration, 2.0));
    for (int i = 0; i < TV_CUES_MAX + 5; i++) {
        tv_cues_add(&c2, &q);
    }
    CHECK(c2.count == TV_CUES_MAX); /* full list refuses more */

    /* --- remote commands --- */
    tv_cues_init(&c);
    CHECK(tv_remote_apply(&r, "ctl trigger 0 1 1", 50.0) == 1 && d.layers[0].active == 1);
    CHECK(tv_remote_apply(&r, "ctl opacity 1 0 0.25", 50.0) == 1 && near(d.layers[1].opacity, 0.25));
    CHECK(tv_remote_apply(&r, "ctl bogus 0 0 1", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "ctl trigger 0", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "nonsense", 50.0) == 0 && tv_remote_apply(&r, "", 50.0) == 0);

    CHECK(tv_remote_apply(&r, "slot 2 3 clip my clip with spaces.mov", 50.0) == 1);
    CHECK(d.layers[2].slots[3].kind == TV_SLOT_CLIP && !strcmp(d.layers[2].slots[3].name, "my clip with spaces.mov"));
    CHECK(tv_remote_apply(&r, "slot 2 3 empty", 50.0) == 1 && d.layers[2].slots[3].kind == TV_SLOT_EMPTY);
    CHECK(tv_remote_apply(&r, "slot 9 0 clip a.mov", 50.0) == 0);
    /* text of a slot: needs a filled slot; empty text is allowed; shown in the state */
    CHECK(tv_remote_apply(&r, "text 3 6 nobody home", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 3 6 source text.frag", 50.0) == 1);
    CHECK(tv_remote_apply(&r, "text 3 6   Hello \"Brno\" | 2026  ", 50.0) == 1);
    CHECK(!strcmp(d.layers[3].slots[6].text, "Hello \"Brno\" | 2026"));
    {
        tv_remote_extra tx = {60.0, "", 0, {"", "", "", ""}};
        static char tj[32768];
        CHECK(tv_remote_state_json(&r, &tx, 50.0, tj, sizeof tj) > 0);
        CHECK(strstr(tj, "\"text\":\"Hello \\\"Brno\\\" | 2026\"") != NULL);
    }
    CHECK(tv_remote_apply(&r, "text 3 6", 50.0) == 1 && d.layers[3].slots[6].text[0] == 0);
    /* columns: one more, usable at once; the last one goes only while it is empty */
    CHECK(tv_remote_apply(&r, "slot 0 8 clip late.mov", 50.0) == 0); /* no ninth column yet */
    CHECK(tv_remote_apply(&r, "columns remove", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "columns add", 50.0) == 1 && d.columns == TV_COLUMNS_MIN + 1);
    CHECK(tv_remote_apply(&r, "slot 0 8 clip late.mov", 50.0) == 1);
    CHECK(tv_remote_apply(&r, "columns remove", 50.0) == 0);
    {
        tv_remote_extra tx = {60.0, "", 0, {"", "", "", ""}};
        static char tj[32768];
        CHECK(tv_remote_state_json(&r, &tx, 50.0, tj, sizeof tj) > 0 && strstr(tj, "\"columns\":9") != NULL);
    }
    CHECK(tv_remote_apply(&r, "slot 0 8 empty", 50.0) == 1 && tv_remote_apply(&r, "columns remove", 50.0) == 1);
    CHECK(d.columns == TV_COLUMNS_MIN);
    CHECK(tv_remote_apply(&r, "text 4 0 x", 50.0) == 0 && tv_remote_apply(&r, "text 0 8 x", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 3 6 empty", 50.0) == 1);
    CHECK(tv_remote_apply(&r, "slot 0 8 clip a.mov", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 movie a.mov", 50.0) == 0);
    /* names from the network must not leave the clip folder */
    CHECK(tv_remote_apply(&r, "slot 0 0 clip ../../etc/passwd", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip /etc/passwd", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip .hidden", 50.0) == 0);
    /* a clip may sit one folder deep, no deeper, and nothing hidden */
    CHECK(tv_remote_apply(&r, "slot 0 0 clip news/moon.mov", 50.0) == 1);
    CHECK(!strcmp(d.layers[0].slots[0].name, "news/moon.mov"));
    CHECK(tv_remote_apply(&r, "slot 0 0 clip a/b/moon.mov", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip news/../moon.mov", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip news/.moon.mov", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip ./moon.mov", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip news/", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip news\\moon.mov", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 source news/moon.frag", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "slot 0 0 clip a.mov", 50.0) == 1);
    CHECK(tv_remote_apply(&r, "fx 0 0 ../x.frag", 50.0) == 0);
    CHECK(!strcmp(d.layers[0].slots[0].name, "a.mov"));
    /* replacing the slot on air plays the new content; emptying it stops the layer */
    CHECK(tv_remote_apply(&r, "slot 0 1 source plazma.frag", 51.0) == 1 && d.layers[0].active == 1);
    CHECK(d.layers[0].slots[1].kind == TV_SLOT_SOURCE);
    CHECK(tv_remote_apply(&r, "slot 0 1 empty", 52.0) == 1 && d.layers[0].active == -1);

    CHECK(tv_remote_apply(&r, "fx 1 0 blur.frag", 50.0) == 1 && d.layers[1].fx[0].enabled == 1);
    CHECK(tv_remote_apply(&r, "fx -1 1 vignette.frag", 50.0) == 1 && !strcmp(d.master_fx[1].name, "vignette.frag"));
    CHECK(tv_remote_apply(&r, "fx 1 0 none", 50.0) == 1 && d.layers[1].fx[0].name[0] == 0 &&
          d.layers[1].fx[0].enabled == 0);
    CHECK(tv_remote_apply(&r, "fx 1 5 blur.frag", 50.0) == 0 && tv_remote_apply(&r, "fx 1 0", 50.0) == 0);

    CHECK(tv_remote_apply(&r, "param slot 1 0 7 0.5", 50.0) == 1 && near(d.layers[1].slots[0].params[7], 0.5));
    CHECK(tv_remote_apply(&r, "param mfx 0 1 0 3.5", 50.0) == 1 && near(d.master_fx[1].params[0], 1.0));
    CHECK(tv_remote_apply(&r, "param fx 1 1 2 -1", 50.0) == 1 && d.layers[1].fx[1].params[2] == TV_PARAM_DEFAULT);
    CHECK(tv_remote_apply(&r, "param slot 1 0 8 0.5", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "param other 1 0 0 0.5", 50.0) == 0);
    CHECK(tv_remote_apply(&r, "param slot 4 0 0 0.5", 50.0) == 0);

    /* transition kind: by token; an unknown token means the fade, a bad layer is refused */
    CHECK(tv_remote_apply(&r, "xition 2 iris", 60.0) == 1 && d.layers[2].xition == TV_XITION_IRIS);
    CHECK(tv_remote_apply(&r, "xition 2 dip", 60.0) == 1 && d.layers[2].xition == TV_XITION_DIP);
    CHECK(tv_remote_apply(&r, "xition 2 bogus", 60.0) == 1 && d.layers[2].xition == TV_XITION_FADE);
    CHECK(tv_remote_apply(&r, "xition 4 iris", 60.0) == 0 && tv_remote_apply(&r, "xition -1 iris", 60.0) == 0);
    CHECK(tv_remote_apply(&r, "xition 1", 60.0) == 0);
    CHECK(tv_remote_apply(&r, "ctl xition 1 1 1", 60.0) == 1 && d.layers[1].xition == TV_XITION_WIPE);
    tv_deck_set_xition(&d, 3, TV_XITION_GLITCH);
    {
        tv_remote_extra tx = {60.0, "", 0, {"", "", "", ""}};
        static char xj[32768];
        CHECK(tv_remote_state_json(&r, &tx, 60.0, xj, sizeof xj) > 0);
        CHECK(strstr(xj, "\"xition\":\"wipe\"") != NULL && strstr(xj, "\"xition\":\"glitch\"") != NULL);
        CHECK(strstr(xj, "\"xition\":\"fade\"") != NULL);
    }
    tv_deck_set_xition(&d, 1, TV_XITION_FADE);
    tv_deck_set_xition(&d, 3, TV_XITION_FADE);

    CHECK(tv_remote_apply(&r, "cue add 8 b 0 -1 -1 -2 First step", 60.0) == 1 && c.count == 1);
    CHECK(!strcmp(c.list[0].name, "First step") && c.list[0].in_beats && c.list[0].cols[3] == TV_CUE_STOP);
    CHECK(tv_remote_apply(&r, "cue add 2 s -2 0 -1 -1 B", 60.0) == 1);
    CHECK(tv_remote_apply(&r, "cue add 2 x 0 0 0 0 bad unit", 60.0) == 0);
    CHECK(tv_remote_apply(&r, "cue add 2 s 0 0", 60.0) == 0);
    CHECK(tv_remote_apply(&r, "cue set 1 3 s -1 0 -1 -1 B2", 60.0) == 1 && near(c.list[1].duration, 3.0));
    CHECK(tv_remote_apply(&r, "cue set 9 3 s -1 0 -1 -1 X", 60.0) == 0);
    CHECK(tv_remote_apply(&r, "cue go 1", 61.0) == 1 && c.index == 1 && d.layers[1].active == 0);
    CHECK(tv_remote_apply(&r, "cue go 5", 61.0) == 0);
    CHECK(tv_remote_apply(&r, "cue play", 62.0) == 1 && c.running == 1 && c.index == 0 && d.layers[0].active == 0);
    CHECK(tv_remote_apply(&r, "cue next", 63.0) == 1 && c.index == 1);
    CHECK(tv_remote_apply(&r, "cue prev", 63.0) == 1 && c.index == 0);
    CHECK(tv_remote_apply(&r, "cue stop", 63.0) == 1 && c.running == 0);
    CHECK(tv_remote_apply(&r, "cue loop 0", 63.0) == 1 && c.loop == 0);
    CHECK(tv_remote_apply(&r, "cue move 0 1", 63.0) == 1 && !strcmp(c.list[1].name, "First step"));
    CHECK(tv_remote_apply(&r, "cue del 0", 63.0) == 1 && c.count == 1);
    CHECK(tv_remote_apply(&r, "cue dance", 63.0) == 0);
    CHECK(tv_remote_apply(&r, "save", 63.0) == 1 && r.want_save == 1);
    CHECK(tv_remote_apply(&r, "saveme", 63.0) == 0);
    CHECK(tv_remote_apply(&r, "tap", 70.0) == 1 && tv_remote_apply(&r, "tap", 70.5) == 1 && near(t.bpm, 120.0));

    /* --- JSON --- */
    static char json[32768];
    tv_deck_set_slot(&d, 3, 7, TV_SLOT_CLIP, "quote\"back\\slash.mov");
    tv_remote_extra x = {59.9, "HDMI 1280x720", 4, {"", NULL, "error \"x\"", ""}};
    n = tv_remote_state_json(&r, &x, 80.0, json, sizeof json);
    CHECK(n > 0 && n == strlen(json) && json[0] == '{' && json[n - 1] == '}');
    CHECK(strstr(json, "\"output\":\"HDMI 1280x720\"") != NULL && strstr(json, "\"librev\":4") != NULL);
    CHECK(strstr(json, "quote\\\"back\\\\slash.mov") != NULL); /* escaped */
    CHECK(strstr(json, "\"error\":\"error \\\"x\\\"\"") != NULL);
    CHECK(strstr(json, "\"name\":\"First step\"") != NULL && strstr(json, "\"unit\":\"b\"") != NULL);
    CHECK(strstr(json, "\"cols\":[0,-1,-1,-2]") != NULL);
    /* braces and brackets balance outside strings */
    int depth = 0, in_str = 0, balanced = 1;
    for (size_t i = 0; i < n; i++) {
        if (in_str) {
            if (json[i] == '\\') {
                i++;
            } else if (json[i] == '"') {
                in_str = 0;
            }
        } else if (json[i] == '"') {
            in_str = 1;
        } else if (json[i] == '{' || json[i] == '[') {
            depth++;
        } else if (json[i] == '}' || json[i] == ']') {
            if (--depth < 0) {
                balanced = 0;
            }
        }
    }
    CHECK(balanced && depth == 0 && !in_str);
    CHECK(tv_remote_state_json(&r, &x, 80.0, json, 100) == 0); /* too small: reported */
    char small[8];
    CHECK(tv_json_string(small, sizeof small, 0, "too long for this") == 0);

    T_DONE();
}
