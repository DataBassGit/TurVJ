/* textgen.h - one line (or a few lines) of big text as a GPU texture.
 *
 * For the text generator: shaders marked "// @text" (core/shader_meta.h) get
 * the slot's text as their input picture. The text is rasterised with FreeType
 * in a bold face at a large size into a one-channel texture (coverage in red),
 * first row on top, with a transparent margin all round so outlines and glows
 * have room.
 *
 * The character '|' starts a new line (at most TV_TEXTGEN_LINES); lines are
 * centred. Text is UTF-8; characters the font lacks are skipped.
 */
#ifndef TV_TEXTGEN_H
#define TV_TEXTGEN_H

#include "gl.h"

#define TV_TEXTGEN_LINES 4

typedef struct {
    GLuint tex; /* 0 = nothing */
    int width, height;
    int lines, chars; /* chars: the longest line, in characters */
} tv_textgen;

/* Loads the font. Returns 0, or -1 with the reason in err. */
int tv_textgen_init(const char *font_path, char *err, int err_len);

/* Rasterises `utf8` into t (replacing what it held). An empty text gives a
 * small empty texture. Returns 0, or -1 if the generator is not initialised
 * or memory ran out (t is then left as it was). Takes a few milliseconds:
 * call it when the text changes, not every frame. */
int tv_textgen_render(tv_textgen *t, const char *utf8);

void tv_textgen_free(tv_textgen *t);

#endif
