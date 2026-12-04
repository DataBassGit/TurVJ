/* outframe.c - see outframe.h. */
#include "outframe.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EPS 1e-4f

void tv_outframe_init(tv_outframe *f)
{
    memset(f, 0, sizeof *f);
}

int tv_outframe_is_identity(const tv_outframe *f)
{
    for (int i = 0; i < 4; i++) {
        if (f->crop[i] >= EPS || f->mask[i] >= EPS) {
            return 0;
        }
    }
    return 1;
}

float tv_outframe_get(const tv_outframe *f, int which)
{
    if (which < 0 || which >= TV_OUTFRAME_EDGES) {
        return 0.0f;
    }
    return which < 4 ? f->crop[which] : f->mask[which - 4];
}

void tv_outframe_set(tv_outframe *f, int which, float amount)
{
    if (which < 0 || which >= TV_OUTFRAME_EDGES || !isfinite(amount)) {
        return;
    }
    if (amount < 0.0f) {
        amount = 0.0f;
    }
    if (amount > TV_OUTFRAME_MAX) {
        amount = TV_OUTFRAME_MAX;
    }
    if (which < 4) {
        f->crop[which] = amount;
    } else {
        f->mask[which - 4] = amount;
    }
}

void tv_outframe_rects(const tv_outframe *f, float crop[4], float mask[4])
{
    crop[0] = f->crop[TV_EDGE_LEFT];
    crop[1] = f->crop[TV_EDGE_BOTTOM];
    crop[2] = 1.0f - f->crop[TV_EDGE_LEFT] - f->crop[TV_EDGE_RIGHT];
    crop[3] = 1.0f - f->crop[TV_EDGE_BOTTOM] - f->crop[TV_EDGE_TOP];
    mask[0] = f->mask[TV_EDGE_LEFT];
    mask[1] = f->mask[TV_EDGE_BOTTOM];
    mask[2] = 1.0f - f->mask[TV_EDGE_RIGHT];
    mask[3] = 1.0f - f->mask[TV_EDGE_TOP];
}

int tv_outframe_write(const tv_outframe *f, char *out, size_t cap)
{
    int n = snprintf(out, cap, "%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f", (double)f->crop[0], (double)f->crop[1],
                     (double)f->crop[2], (double)f->crop[3], (double)f->mask[0], (double)f->mask[1], (double)f->mask[2],
                     (double)f->mask[3]);
    if (n < 0 || (size_t)n >= cap) {
        if (cap > 0) {
            out[0] = 0;
        }
        return -1;
    }
    return 0;
}

int tv_outframe_parse(const char *text, tv_outframe *f)
{
    if (text == NULL) {
        return -1;
    }
    float v[TV_OUTFRAME_EDGES];
    const char *p = text;
    for (int i = 0; i < TV_OUTFRAME_EDGES; i++) {
        char *end = NULL;
        float x = strtof(p, &end);
        if (end == p || !isfinite(x) || x < -EPS || x > TV_OUTFRAME_MAX + EPS) {
            return -1;
        }
        v[i] = x < 0.0f ? 0.0f : (x > TV_OUTFRAME_MAX ? TV_OUTFRAME_MAX : x);
        p = end;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (i < TV_OUTFRAME_EDGES - 1) {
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
        f->crop[i] = v[i];
        f->mask[i] = v[i + 4];
    }
    return 0;
}
