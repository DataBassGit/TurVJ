/* vidtex.h - GPU textures of one video clip and the shaders that show them.
 *
 * A tv_vidtex owns the textures for whatever frame format its clip delivers:
 * one S3TC texture for HAP frames, or three R8 textures (Y, U, V) for software-
 * decoded frames. tv_vidtex_upload() moves a new frame to the GPU;
 * tv_vidtex_draw() draws the current frame over the whole viewport, doing the
 * colour conversion (YUV or YCoCg to RGB) in the fragment shader.
 *
 * The shaders here are built into the binary on purpose: they are part of the
 * "can never break" core, unlike the user shaders loaded from files.
 */
#ifndef TV_VIDTEX_H
#define TV_VIDTEX_H

#include "../video/clip.h"
#include "gl.h"

typedef struct {
    tv_frame_fmt fmt; /* format of the allocated textures; NONE = nothing yet */
    int width, height;
    int full_range, bt709;
    GLuint tex[3];
    int has_frame;
} tv_vidtex;

/* Compiles the built-in video shaders. Call once per context.
 * Returns 0; -1 with the reason in err if the shaders do not compile; 1 with a
 * warning in err if the GPU lacks S3TC (HAP clips will not show, the rest works). */
int tv_vidtex_init(char *err, int err_len);

/* Uploads a frame; (re)allocates textures when format or size changed. */
void tv_vidtex_upload(tv_vidtex *vt, const tv_frame *frame);

/* How the fragment colour is written, to suit the caller's blend state:
 *   TV_VID_PREMULT   (rgb*a, a)        for ONE / ONE_MINUS_SRC_ALPHA and the
 *                                      additive modes (add, screen, max ...)
 *   TV_VID_MULTIPLY  (1 - a + rgb*a)   for multiply / darken: a factor that is
 *                                      1 (no change) where the layer is absent
 *   TV_VID_STRAIGHT  (rgb, a)          into an intermediate target for effects
 * where a = the frame's alpha (1 for opaque video) times `opacity`. */
typedef enum { TV_VID_PREMULT = 0, TV_VID_MULTIPLY = 1, TV_VID_STRAIGHT = 2 } tv_vid_out;

/* Draws the current frame to the bound framebuffer, stretched over the
 * viewport and the right way up. Does nothing if no frame was uploaded yet.
 * Leaves the blending state untouched. */
void tv_vidtex_draw(const tv_vidtex *vt, float opacity, tv_vid_out out);

/* The same, during a transition (see gfx/xition_glsl.h): the picture's alpha is also multiplied by the transition
 * mask. xmode 0 = no mask (what tv_vidtex_draw() does), k = the incoming picture of kind k, -k = the outgoing one;
 * xprog = progress 0..1; aspect = width / height of the composition. */
void tv_vidtex_draw_x(const tv_vidtex *vt, float opacity, tv_vid_out out, int xmode, float xprog, float aspect);

/* Frees the textures. */
void tv_vidtex_free(tv_vidtex *vt);

#endif
