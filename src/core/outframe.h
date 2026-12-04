/* outframe.h - crop and mask of the show output.
 *
 * Two things the operator sets for a place and a projector, next to the corner
 * pin (core/warp.h), each as four amounts, one per edge of the picture:
 *
 *   crop  cuts that much of the finished picture away at an edge; what is left
 *         is stretched over the whole output (a zoom). For something at the
 *         edge of the composition that must not be seen.
 *   mask  blacks that much of the output out at an edge; the picture keeps its
 *         size. For light that would fall beside the screen.
 *
 * Both are applied before the corner pin, in the picture's own space, so a
 * masked edge stays on the edge of the pinned picture. Amounts are fractions
 * of the picture's width (left, right) or height (bottom, top).
 *
 * Pure C, unit-tested (tests/test_outframe.c).
 */
#ifndef TV_OUTFRAME_H
#define TV_OUTFRAME_H

#include <stddef.h>

#define TV_OUTFRAME_MAX 0.45f /* per edge: two opposite edges can never meet */
#define TV_OUTFRAME_EDGES 8   /* crop left, right, bottom, top, then mask left, right, bottom, top */

enum { TV_EDGE_LEFT = 0, TV_EDGE_RIGHT, TV_EDGE_BOTTOM, TV_EDGE_TOP };

typedef struct {
    float crop[4];
    float mask[4];
} tv_outframe;

/* Nothing cropped, nothing masked. */
void tv_outframe_init(tv_outframe *f);

/* 1 if every amount is below 1e-4. */
int tv_outframe_is_identity(const tv_outframe *f);

/* The amount of edge `which` (0..TV_OUTFRAME_EDGES-1, crop edges first);
 * 0 for any other number. */
float tv_outframe_get(const tv_outframe *f, int which);

/* Sets that amount, clamped to 0..TV_OUTFRAME_MAX. Other numbers are ignored. */
void tv_outframe_set(tv_outframe *f, int which, float amount);

/* For the renderer, with (u,v) the position in the output picture, 0..1,
 * origin bottom-left:
 *   crop[4]: the picture is sampled at (crop[0] + u*crop[2], crop[1] + v*crop[3]);
 *   mask[4]: black outside mask[0] <= u <= mask[2], mask[1] <= v <= mask[3]. */
void tv_outframe_rects(const tv_outframe *f, float crop[4], float mask[4]);

/* Text form for the settings file: eight amounts, "l,r,b,t,l,r,b,t" (crop,
 * then mask), 4 decimals. Returns 0, or -1 if cap is too small (out is then an
 * empty string when cap > 0). */
int tv_outframe_write(const tv_outframe *f, char *out, size_t cap);

/* Parses that text (spaces around numbers are fine). Returns 0 on success; on
 * any failure (missing or extra values, not a number, outside 0..MAX) returns
 * -1 and leaves f unchanged. */
int tv_outframe_parse(const char *text, tv_outframe *f);

#endif
