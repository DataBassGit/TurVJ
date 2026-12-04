/* warp.h - corner pin of the projector output.
 *
 * The finished picture is drawn as one quad whose four corners the operator can
 * move, to square it up on a wall or screen that is not facing the projector.
 * tv_warp_matrix() gives the 3x3 homography H that takes the unit square to that
 * quad. The intended use: the renderer places each vertex of its full-screen
 * quad at H*(u,v,1) and passes the result as clip-space x, y and w (z = 0), so
 * the GPU's own perspective-correct interpolation does the rest. That costs
 * nothing extra per pixel: it is the same single textured quad as without a
 * warp, only with different vertex positions. Corners are in output space 0..1,
 * origin bottom-left (clip x = 2x-1, y = 2y-1 - the renderer does that part).
 *
 * Pure C, unit-tested (tests/test_warp.c).
 */
#ifndef TV_WARP_H
#define TV_WARP_H

#include <stddef.h>

#define TV_WARP_MIN (-0.25f) /* corners may leave the screen a little, never far */
#define TV_WARP_MAX 1.25f

/* Corner order: 0 bottom-left, 1 bottom-right, 2 top-right, 3 top-left. */
typedef struct {
    float x[4];
    float y[4];
} tv_warp;

/* Identity: the corners sit on the unit square. */
void tv_warp_init(tv_warp *w);

/* 1 if every corner is within 1e-4 of the unit square. */
int tv_warp_is_identity(const tv_warp *w);

/* Moves one corner (0..3, others are ignored) and clamps each coordinate to
 * TV_WARP_MIN..TV_WARP_MAX. */
void tv_warp_move(tv_warp *w, int corner, float dx, float dy);

/* Fills h (row-major 3x3) with the homography that maps the unit square (u,v) to
 * the quad: (x,y,w) = H*(u,v,1), screen position = (x/w, y/w). Square to quad
 * mapping after Heckbert. Returns 0, or -1 if the quad is degenerate, not convex
 * or wound clockwise (mirrored); h is then the identity. */
int tv_warp_matrix(const tv_warp *w, float h[9]);

/* Text form for the settings file: "x0,y0,x1,y1,x2,y2,x3,y3", 4 decimals. Returns
 * 0, or -1 if cap is too small (out is then an empty string when cap > 0). */
int tv_warp_write(const tv_warp *w, char *out, size_t cap);

/* Parses that text (spaces around numbers are fine). Returns 0 on success; on
 * any failure (missing or extra values, not a number, outside the clamp range)
 * returns -1 and leaves w unchanged. */
int tv_warp_parse(const char *text, tv_warp *w);

#endif
