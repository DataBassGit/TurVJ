/* engine.h - renders the composition (core/deck.h) once per frame.
 *
 * For every layer, bottom to top:
 *   1. the layer's content becomes a texture: a clip frame (video/clip.h) or a
 *      generator shader rendered at its own scale;
 *   2. the layer's enabled effects run over it, ping-ponging between two
 *      scratch targets;
 *   3. the result is blended into the composition with the layer's blend mode
 *      and gain. While a layer crossfades, the old content is drawn first.
 * Then the master effects run over the whole composition.
 *
 * Cost-saving rules (the GPU is the bottleneck, see docs/DESIGN.md):
 *   - a clip without effects is drawn straight into the composition: one pass;
 *   - blend modes use fixed-function blending, which is free on a tile-based
 *     GPU; only Difference reads the destination (framebuffer fetch);
 *   - a layer with zero gain is not drawn (its clip keeps running).
 *
 * Show safety:
 *   - a clip that cannot be opened leaves the layer as it was and reports the
 *     reason through tv_engine_layer_status();
 *   - a shader that does not compile is skipped (effect) or keeps its last
 *     working version (see gfx/shaderlib.h);
 *   - with freeze on, nothing is rendered and the last picture stays.
 */
#ifndef TV_ENGINE_H
#define TV_ENGINE_H

#include "../core/deck.h"
#include "gl.h"
#include "shaderlib.h"
#include <stdint.h>

typedef struct tv_engine tv_engine;

typedef struct {
    int playing;     /* 1 if the layer has content */
    int is_clip;     /* 1 clip, 0 generator */
    int gpu_decoded; /* clip decoded by the GPU (HAP) */
    int width, height;
    double fps;
    char codec[32];
    char error[160]; /* last problem of this layer, "" if none */
} tv_layer_status;

/* Creates the engine with a composition of width x height pixels.
 * clip_dir is where slot names of clips are looked up. The shader library must
 * outlive the engine. Returns NULL with the reason in err on failure. */
tv_engine *tv_engine_create(int width, int height, const char *clip_dir, tv_shaderlib *lib, char *err, int err_len);
void tv_engine_destroy(tv_engine *e);

/* Renders one frame of `deck` at time `now` (seconds, monotonic) and beat
 * position `beat`. May change the deck in two ways only: it ends finished
 * transitions, and it reverts a trigger whose content could not be opened.
 * Leaves an unspecified framebuffer bound. */
void tv_engine_render(tv_engine *e, tv_deck *deck, double now, double beat);

/* The finished composition (straight RGB, origin bottom-left). The master
 * level and blackout are not applied: the presenter applies them, so the
 * preview can show what is behind a blackout. Valid until the next render. */
GLuint tv_engine_texture(const tv_engine *e);
int tv_engine_width(const tv_engine *e);
int tv_engine_height(const tv_engine *e);

void tv_engine_layer_status(const tv_engine *e, int layer, tv_layer_status *out);

/* Moves every playing clip and generator `seconds` later in time. Call it with
 * the length of a freeze when the freeze ends, so clips resume where they
 * stopped instead of decoding the missed stretch in a burst. */
void tv_engine_shift_time(tv_engine *e, double seconds);

/* ---- thumbnails of shaders ----------------------------------------------
 * A small still picture of every generator (with its default parameters) and
 * of every effect (applied to a fixed test picture), for the grid on the panel
 * and for the web page. */
#define TV_SHADER_THUMB_W 160
#define TV_SHADER_THUMB_H 90

/* Renders the thumbnails that are missing or whose shader was recompiled, at
 * most `budget` per call (each costs one small draw and one read-back). Call
 * once per frame, outside tv_engine_render(). Returns how many were made. */
int tv_engine_thumbs_poll(tv_engine *e, int budget);

/* Texture of the thumbnail of library shader `index` (rows bottom-up, as GL
 * renders), or 0 if there is none yet. */
GLuint tv_engine_shader_thumb(const tv_engine *e, int index);

/* The same picture as TV_SHADER_THUMB_W x TV_SHADER_THUMB_H RGBA bytes, rows
 * bottom-up; NULL if there is none yet. *stamp changes whenever the picture
 * was rendered anew. The pointer stays valid for the life of the engine. */
const uint8_t *tv_engine_shader_thumb_pixels(const tv_engine *e, int index, int *stamp);

/* ---- preview of one generator ---------------------------------------------
 * A small live picture of the generator in a slot, so the operator sees what
 * the parameters they are editing do while the slot is not on air. */
#define TV_PREVIEW_W 192
#define TV_PREVIEW_H 108

/* Renders the generator in slot (layer, column) of the deck, with that slot's own parameters and text, into a
 * small private target and returns its texture (rows bottom-up, like tv_engine_texture()). Returns 0 if the slot
 * is not a generator, its shader is missing/has no working program, or the target could not be made. Does not
 * touch the composition or any layer's playback state. A generator that reads prev() sees the last on-air
 * composition. Leaves an unspecified framebuffer bound and viewport set. */
GLuint tv_engine_preview(tv_engine *e, const tv_deck *deck, int layer, int column, double now, double beat);

/* 1 if the Difference blend mode works on this GPU. */
int tv_engine_has_difference(const tv_engine *e);

#endif
