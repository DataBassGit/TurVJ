/* Tests for core/warp.c: corner pin homography and its text form. */
#include "core/warp.h"
#include "t.h"

#include <math.h>
#include <string.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

/* Maps (u,v) through h and divides by w. */
static void apply(const float h[9], float u, float v, float *x, float *y)
{
    float xx = h[0] * u + h[1] * v + h[2];
    float yy = h[3] * u + h[4] * v + h[5];
    float ww = h[6] * u + h[7] * v + h[8];
    *x = xx / ww;
    *y = yy / ww;
}

int main(void)
{
    tv_warp w;
    float h[9];
    float x;
    float y;

    /* identity */
    tv_warp_init(&w);
    CHECK(tv_warp_is_identity(&w));
    CHECK(tv_warp_matrix(&w, h) == 0);
    for (int i = 0; i < 9; i++) {
        CHECK(near(h[i], (i % 4 == 0) ? 1.0f : 0.0f));
    }
    w.x[2] += 0.001f;
    CHECK(!tv_warp_is_identity(&w));

    /* an arbitrary convex, counter-clockwise quad: corners land on corners */
    tv_warp q = {{0.10f, 0.95f, 0.80f, 0.20f}, {0.05f, 0.15f, 0.90f, 0.70f}};
    CHECK(tv_warp_matrix(&q, h) == 0);
    static const float cu[4] = {0.0f, 1.0f, 1.0f, 0.0f};
    static const float cv[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    for (int i = 0; i < 4; i++) {
        apply(h, cu[i], cv[i], &x, &y);
        CHECK(near(x, q.x[i]));
        CHECK(near(y, q.y[i]));
    }
    CHECK(h[6] != 0.0f || h[7] != 0.0f); /* a true perspective quad */

    /* pure scale and translation: the centre goes to the centre of the box */
    tv_warp s = {{0.2f, 0.6f, 0.6f, 0.2f}, {0.1f, 0.1f, 0.9f, 0.9f}};
    CHECK(tv_warp_matrix(&s, h) == 0);
    CHECK(near(h[6], 0.0f) && near(h[7], 0.0f));
    apply(h, 0.5f, 0.5f, &x, &y);
    CHECK(near(x, 0.4f));
    CHECK(near(y, 0.5f));

    /* trapezoid: the centre of the texture is above the middle of the box (top is narrower) */
    tv_warp t = {{0.0f, 1.0f, 0.8f, 0.2f}, {0.0f, 0.0f, 1.0f, 1.0f}};
    CHECK(tv_warp_matrix(&t, h) == 0);
    apply(h, 0.5f, 0.5f, &x, &y);
    CHECK(near(x, 0.5f));
    CHECK(y > 0.5f && y < 1.0f);

    /* degenerate: three collinear corners; the matrix is then the identity */
    tv_warp d = {{0.0f, 0.5f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    CHECK(tv_warp_matrix(&d, h) == -1);
    CHECK(near(h[0], 1.0f) && near(h[4], 1.0f) && near(h[8], 1.0f) && near(h[1], 0.0f) && near(h[6], 0.0f));
    /* all four corners the same */
    tv_warp z = {{0.5f, 0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f, 0.5f}};
    CHECK(tv_warp_matrix(&z, h) == -1);

    /* concave: top-right corner pushed inside the quad */
    tv_warp c = {{0.0f, 1.0f, 0.3f, 0.0f}, {0.0f, 0.0f, 0.3f, 1.0f}};
    CHECK(tv_warp_matrix(&c, h) == -1);
    CHECK(near(h[0], 1.0f) && near(h[8], 1.0f));
    /* mirrored (clockwise) */
    tv_warp m = {{1.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}};
    CHECK(tv_warp_matrix(&m, h) == -1);

    /* move and clamp */
    tv_warp_init(&w);
    tv_warp_move(&w, 1, -0.1f, 0.2f);
    CHECK(near(w.x[1], 0.9f) && near(w.y[1], 0.2f));
    CHECK(near(w.x[0], 0.0f) && near(w.x[2], 1.0f));
    tv_warp_move(&w, 1, 5.0f, -5.0f);
    CHECK(near(w.x[1], TV_WARP_MAX) && near(w.y[1], TV_WARP_MIN));
    tv_warp_move(&w, 7, 0.1f, 0.1f); /* no such corner: nothing changes */
    tv_warp_move(&w, -1, 0.1f, 0.1f);
    CHECK(near(w.x[0], 0.0f) && near(w.y[3], 1.0f));

    /* text round trip */
    char buf[128];
    CHECK(tv_warp_write(&q, buf, sizeof buf) == 0);
    CHECK(strcmp(buf, "0.1000,0.0500,0.9500,0.1500,0.8000,0.9000,0.2000,0.7000") == 0);
    tv_warp r;
    tv_warp_init(&r);
    CHECK(tv_warp_parse(buf, &r) == 0);
    for (int i = 0; i < 4; i++) {
        CHECK(near(r.x[i], q.x[i]));
        CHECK(near(r.y[i], q.y[i]));
    }
    CHECK(tv_warp_write(&q, buf, 10) == -1); /* too small */
    CHECK(buf[0] == '\0');
    CHECK(tv_warp_write(&q, buf, 0) == -1);
    CHECK(tv_warp_parse(" 0, 0 , 1,0,1,1,0,1 \n", &r) == 0);
    CHECK(tv_warp_is_identity(&r));

    /* garbage and short input leave the target unchanged */
    tv_warp_init(&r);
    r.x[0] = 0.25f;
    CHECK(tv_warp_parse("", &r) == -1);
    CHECK(tv_warp_parse("hello", &r) == -1);
    CHECK(tv_warp_parse("0,0,1,0,1,1,0", &r) == -1);
    CHECK(tv_warp_parse("0,0,1,0,1,1,0,1,0", &r) == -1);
    CHECK(tv_warp_parse("0,0,1,0,1,1,0,x", &r) == -1);
    CHECK(tv_warp_parse("0;0;1;0;1;1;0;1", &r) == -1);
    CHECK(tv_warp_parse("0,0,1,0,1,1,0,nan", &r) == -1);
    CHECK(tv_warp_parse("0,0,1,0,1,1,0,9", &r) == -1);
    CHECK(tv_warp_parse(NULL, &r) == -1);
    CHECK(near(r.x[0], 0.25f) && near(r.x[1], 1.0f) && near(r.y[3], 1.0f));

    T_DONE();
}
