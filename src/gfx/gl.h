/* gl.h - small OpenGL ES 3.0 helpers shared by the renderer and the UI.
 *
 * TurVJ targets OpenGL ES 3.0 (the device offers 3.1 through Mesa/Panfrost).
 * Everything here needs a current GL context.
 */
#ifndef TV_GL_H
#define TV_GL_H

#include <GLES3/gl3.h>

/* S3TC formats (EXT_texture_compression_s3tc); not in the core ES headers. */
#define TV_GL_DXT1 0x83F0
#define TV_GL_DXT5 0x83F3

/* Compiles and links a program from a vertex and a fragment source.
 * Returns the program, or 0 on error with the compiler log copied to `log`
 * (always NUL-terminated when log_len > 0). Never aborts. */
GLuint tv_gl_program(const char *vs, const char *fs, char *log, int log_len);

/* Vertex shader shared by every full-frame pass: attribute 0 = clip-space
 * position; passes `uv` (0..1, origin bottom-left). */
extern const char *const TV_GL_FULLSCREEN_VS;

/* Draws one quad covering the whole viewport with the bound program.
 * tv_gl_quad_init() must have been called once per context. */
void tv_gl_quad_init(void);
void tv_gl_quad_draw(void);

/* An off-screen colour target (RGBA8, linear filtering, clamp to edge). */
typedef struct {
    GLuint fbo, tex;
    int width, height;
} tv_gl_target;

/* Creates the target. Returns 0 on success, -1 if the framebuffer is incomplete. */
int tv_gl_target_create(tv_gl_target *t, int width, int height);
void tv_gl_target_destroy(tv_gl_target *t);

/* 1 if the extension is advertised by the current context. */
int tv_gl_has_extension(const char *name);

#endif
