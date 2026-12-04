/* draw.h - 2D drawing for the panel UI: rectangles, text, textured quads.
 *
 * Coordinates are pixels with the origin in the top-left corner. Rectangles and
 * text are collected into one vertex batch, uploaded once per frame and drawn by
 * tv_draw_end(), because draw calls and buffer updates are what costs CPU time
 * in the Panfrost driver. At most 4096 quads per frame; more are dropped.
 *
 * Text is UTF-8. Glyphs for Basic Latin, Latin-1 and Latin Extended-A (all Czech
 * letters) plus a few symbols are rasterised once at start-up with FreeType into
 * one atlas texture. Other characters are drawn as '?'.
 *
 * Colours are 0xRRGGBBAA.
 */
#ifndef TV_DRAW_H
#define TV_DRAW_H

#include "gl.h"

#include <stdint.h>

typedef enum {
    TV_FONT_SMALL = 0, /* 13 px regular: secondary labels */
    TV_FONT_NORMAL,    /* 16 px regular */
    TV_FONT_BOLD,      /* 16 px bold */
    TV_FONT_BIG,       /* 26 px bold: headings, big read-outs */
    TV_FONT_COUNT
} tv_font;

/* Loads the fonts and builds the atlas. Paths are TrueType files.
 * Returns 0, or -1 with the reason in err. */
int tv_draw_init(const char *font_regular, const char *font_bold, char *err, int err_len);

/* Starts a frame of 2D drawing into the bound framebuffer of the given size.
 * Sets the viewport and enables alpha blending. */
void tv_draw_begin(int width, int height);

/* Filled rectangle. */
void tv_draw_rect(float x, float y, float w, float h, uint32_t rgba);

/* Rectangle outline of the given thickness, drawn inside the rectangle. */
void tv_draw_frame(float x, float y, float w, float h, float thickness, uint32_t rgba);

/* Draws one line of text with its top-left corner at (x, y).
 * Returns the x position after the last glyph. */
float tv_draw_text(tv_font font, float x, float y, const char *utf8, uint32_t rgba);

/* Width in pixels the text would take. */
float tv_draw_text_width(tv_font font, const char *utf8);

/* Line height of a font in pixels. */
float tv_draw_line_height(tv_font font);

/* Draws an RGBA texture into the rectangle, in order with the other calls
 * (at most 64 per frame; nothing is sent to the GPU before tv_draw_end()).
 * flip_y = 1 for textures whose first row is the top (images); 0 for render
 * targets (first row is the bottom). */
void tv_draw_texture(GLuint tex, float x, float y, float w, float h, int flip_y);

/* Flushes the batch and restores blending to "off". */
void tv_draw_end(void);

#endif
