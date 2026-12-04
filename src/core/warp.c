/* warp.c - corner pin maths. See warp.h. */
#include "warp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define IDENT_EPS 1e-4f
/* Smallest turn (cross product of two edges) that still counts as a real corner. */
#define CONVEX_EPS 1e-6

static const float unit_x[4] = {0.0f, 1.0f, 1.0f, 0.0f};
static const float unit_y[4] = {0.0f, 0.0f, 1.0f, 1.0f};

static float clampf(float v)
{
    if (v < TV_WARP_MIN) {
        return TV_WARP_MIN;
    }
    if (v > TV_WARP_MAX) {
        return TV_WARP_MAX;
    }
    return v;
}

void tv_warp_init(tv_warp *w)
{
    for (int i = 0; i < 4; i++) {
        w->x[i] = unit_x[i];
        w->y[i] = unit_y[i];
    }
}

int tv_warp_is_identity(const tv_warp *w)
{
    for (int i = 0; i < 4; i++) {
        if (fabsf(w->x[i] - unit_x[i]) > IDENT_EPS || fabsf(w->y[i] - unit_y[i]) > IDENT_EPS) {
            return 0;
        }
    }
    return 1;
}

void tv_warp_move(tv_warp *w, int corner, float dx, float dy)
{
    if (corner < 0 || corner > 3) {
        return;
    }
    w->x[corner] = clampf(w->x[corner] + dx);
    w->y[corner] = clampf(w->y[corner] + dy);
}

static void set_identity(float h[9])
{
    for (int i = 0; i < 9; i++) {
        h[i] = (i % 4 == 0) ? 1.0f : 0.0f;
    }
}

int tv_warp_matrix(const tv_warp *w, float h[9])
{
    /* Maths in double: the cross products of nearly flat quads lose too much in float. */
    double x[4];
    double y[4];
    for (int i = 0; i < 4; i++) {
        x[i] = (double)w->x[i];
        y[i] = (double)w->y[i];
    }

    /* Convex and counter-clockwise: every corner turns left by a real amount. */
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        int k = (i + 2) % 4;
        double cross = (x[j] - x[i]) * (y[k] - y[j]) - (y[j] - y[i]) * (x[k] - x[j]);
        if (!(cross > CONVEX_EPS)) {
            set_identity(h);
            return -1;
        }
    }

    double sx = x[0] - x[1] + x[2] - x[3];
    double sy = y[0] - y[1] + y[2] - y[3];
    double g = 0.0;
    double hh = 0.0;
    if (fabs(sx) > 1e-12 || fabs(sy) > 1e-12) {
        double dx1 = x[1] - x[2];
        double dx2 = x[3] - x[2];
        double dy1 = y[1] - y[2];
        double dy2 = y[3] - y[2];
        double den = dx1 * dy2 - dx2 * dy1;
        if (fabs(den) < 1e-12) {
            set_identity(h);
            return -1;
        }
        g = (sx * dy2 - dx2 * sy) / den;
        hh = (dx1 * sy - sx * dy1) / den;
    }

    h[0] = (float)(x[1] - x[0] + g * x[1]);
    h[1] = (float)(x[3] - x[0] + hh * x[3]);
    h[2] = (float)x[0];
    h[3] = (float)(y[1] - y[0] + g * y[1]);
    h[4] = (float)(y[3] - y[0] + hh * y[3]);
    h[5] = (float)y[0];
    h[6] = (float)g;
    h[7] = (float)hh;
    h[8] = 1.0f;
    return 0;
}

int tv_warp_write(const tv_warp *w, char *out, size_t cap)
{
    if (cap == 0) {
        return -1;
    }
    int n =
        snprintf(out, cap, "%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f", (double)w->x[0], (double)w->y[0], (double)w->x[1],
                 (double)w->y[1], (double)w->x[2], (double)w->y[2], (double)w->x[3], (double)w->y[3]);
    if (n < 0 || (size_t)n >= cap) {
        out[0] = '\0';
        return -1;
    }
    return 0;
}

int tv_warp_parse(const char *text, tv_warp *w)
{
    if (text == NULL) {
        return -1;
    }
    float v[8];
    const char *p = text;
    for (int i = 0; i < 8; i++) {
        char *end = NULL;
        float f = strtof(p, &end);
        if (end == p || !isfinite(f) || f < TV_WARP_MIN - IDENT_EPS || f > TV_WARP_MAX + IDENT_EPS) {
            return -1;
        }
        v[i] = f;
        p = end;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (i < 7) {
            if (*p != ',') {
                return -1;
            }
            p++;
        }
    }
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
        p++;
    }
    if (*p != '\0') {
        return -1;
    }
    for (int i = 0; i < 4; i++) {
        w->x[i] = clampf(v[2 * i]);
        w->y[i] = clampf(v[2 * i + 1]);
    }
    return 0;
}
