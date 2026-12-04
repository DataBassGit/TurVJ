/* Tests for core/outframe.c: crop and mask of the show output and their text form. */
#include "core/outframe.h"
#include "t.h"

#include <math.h>
#include <string.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

int main(void)
{
    tv_outframe f, g;
    float crop[4], mask[4];
    char text[128];

    /* nothing set */
    tv_outframe_init(&f);
    CHECK(tv_outframe_is_identity(&f));
    tv_outframe_rects(&f, crop, mask);
    CHECK(near(crop[0], 0) && near(crop[1], 0) && near(crop[2], 1) && near(crop[3], 1));
    CHECK(near(mask[0], 0) && near(mask[1], 0) && near(mask[2], 1) && near(mask[3], 1));

    /* edges by number: crop first, then mask */
    tv_outframe_set(&f, 0, 0.10f);
    tv_outframe_set(&f, 1, 0.20f);
    tv_outframe_set(&f, 2, 0.05f);
    tv_outframe_set(&f, 3, 0.15f);
    tv_outframe_set(&f, 4, 0.01f);
    tv_outframe_set(&f, 5, 0.02f);
    tv_outframe_set(&f, 6, 0.03f);
    tv_outframe_set(&f, 7, 0.04f);
    CHECK(!tv_outframe_is_identity(&f));
    CHECK(near(f.crop[TV_EDGE_LEFT], 0.10f) && near(f.crop[TV_EDGE_RIGHT], 0.20f));
    CHECK(near(f.crop[TV_EDGE_BOTTOM], 0.05f) && near(f.crop[TV_EDGE_TOP], 0.15f));
    CHECK(near(f.mask[TV_EDGE_LEFT], 0.01f) && near(f.mask[TV_EDGE_TOP], 0.04f));
    for (int i = 0; i < TV_OUTFRAME_EDGES; i++) {
        CHECK(near(tv_outframe_get(&f, i), i < 4 ? f.crop[i] : f.mask[i - 4]));
    }
    CHECK(near(tv_outframe_get(&f, -1), 0) && near(tv_outframe_get(&f, 8), 0));

    /* what the renderer gets: the left edge of the output shows the picture
     * 10 % in, the right edge 20 % short of its end */
    tv_outframe_rects(&f, crop, mask);
    CHECK(near(crop[0], 0.10f) && near(crop[0] + crop[2], 0.80f));
    CHECK(near(crop[1], 0.05f) && near(crop[1] + crop[3], 0.85f));
    CHECK(near(mask[0], 0.01f) && near(mask[2], 0.98f) && near(mask[1], 0.03f) && near(mask[3], 0.96f));

    /* clamping, and numbers that are no edge */
    tv_outframe_set(&f, 0, -1.0f);
    CHECK(near(f.crop[0], 0));
    tv_outframe_set(&f, 0, 9.0f);
    CHECK(near(f.crop[0], TV_OUTFRAME_MAX));
    tv_outframe_set(&f, 1, 9.0f);
    tv_outframe_rects(&f, crop, mask);
    CHECK(crop[2] > 0.05f); /* opposite edges never meet */
    g = f;
    tv_outframe_set(&f, 8, 0.2f);
    tv_outframe_set(&f, -1, 0.2f);
    tv_outframe_set(&f, 2, NAN);
    CHECK(!memcmp(&f, &g, sizeof f));
    f.mask[0] = 0.00005f;
    tv_outframe_init(&g);
    g.mask[0] = 0.00005f;
    CHECK(tv_outframe_is_identity(&g));

    /* text form, there and back */
    tv_outframe_init(&f);
    f.crop[TV_EDGE_BOTTOM] = 0.04f;
    f.mask[TV_EDGE_RIGHT] = 0.125f;
    CHECK(tv_outframe_write(&f, text, sizeof text) == 0);
    CHECK(!strcmp(text, "0.0000,0.0000,0.0400,0.0000,0.0000,0.1250,0.0000,0.0000"));
    tv_outframe_init(&g);
    CHECK(tv_outframe_parse(text, &g) == 0);
    CHECK(near(g.crop[TV_EDGE_BOTTOM], 0.04f) && near(g.mask[TV_EDGE_RIGHT], 0.125f) && near(g.crop[0], 0));
    CHECK(tv_outframe_parse(" 0.1 , 0,0,0, 0,0,0,0.2 \n", &g) == 0 && near(g.crop[0], 0.1f) && near(g.mask[3], 0.2f));
    CHECK(tv_outframe_write(&f, text, 10) == -1 && text[0] == 0);

    /* damaged text leaves the frame alone */
    f = g;
    CHECK(tv_outframe_parse(NULL, &g) == -1);
    CHECK(tv_outframe_parse("", &g) == -1);
    CHECK(tv_outframe_parse("0,0,0,0,0,0,0", &g) == -1);
    CHECK(tv_outframe_parse("0,0,0,0,0,0,0,0,0", &g) == -1);
    CHECK(tv_outframe_parse("0,0,0,0,0,0,0,x", &g) == -1);
    CHECK(tv_outframe_parse("0,0,0,0,0,0,0,0.9", &g) == -1);
    CHECK(tv_outframe_parse("-0.2,0,0,0,0,0,0,0", &g) == -1);
    CHECK(tv_outframe_parse("nan,0,0,0,0,0,0,0", &g) == -1);
    CHECK(tv_outframe_parse("0;0;0;0;0;0;0;0", &g) == -1);
    CHECK(!memcmp(&f, &g, sizeof f));

    T_DONE();
}
