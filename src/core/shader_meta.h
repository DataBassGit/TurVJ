/* shader_meta.h - the header of a TurVJ shader file, and the final GLSL source.
 *
 * A TurVJ shader is one text file: a comment header that declares what it is
 * and which parameters it has, followed by GLSL ES 3.00 code that defines
 *
 *     vec4 render(vec2 uv)
 *
 * Header lines (each starts with "// @", order free, before any code):
 *
 *     // @name Plazma                      shown in the UI (default: file name)
 *     // @type source                      "source" (generator) or "effect"
 *     // @scale 0.5                        sources only: render at this fraction
 *                                          of the composition size (0.125..1)
 *     // @filter nearest                   sources only: when scaled up, keep
 *                                          hard pixels instead of smoothing
 *     // @text                             sources only: a text generator. Its
 *                                          input picture src() is the slot's
 *                                          text (see docs/SHADERS.md)
 *     // @prepare                          the file also defines void prepare(),
 *                                          run once per frame instead of once
 *                                          per pixel (see docs/SHADERS.md)
 *     // @param speed 0 4 1 Rychlost       name min max default [label]
 *
 * At most 8 parameters. Inside render() a parameter is used by its name, as a
 * float. The full list of what render() may use is in docs/SHADERS.md.
 *
 * This module parses the header and assembles the complete fragment shader
 * (preamble + the file's code + main). It does not touch OpenGL: pure C,
 * unit-tested (tests/test_shader_meta.c).
 */
#ifndef TV_SHADER_META_H
#define TV_SHADER_META_H

#include <stddef.h>

#define TV_SHADER_MAX_PARAMS 8

typedef enum { TV_SHADER_SOURCE = 0, TV_SHADER_EFFECT = 1 } tv_shader_type;

typedef struct {
    char name[24];  /* GLSL identifier */
    char label[32]; /* UI text; defaults to name */
    float min, max, def;
} tv_shader_param;

typedef struct {
    char name[32];
    tv_shader_type type;
    float scale; /* 1.0 unless @scale is given */
    int nearest; /* 1 = @filter nearest: scale up without smoothing (pixel art) */
    int text;    /* 1 = @text: the engine supplies the slot's text as the input picture */
    int prepare; /* 1 = @prepare: the file has a prepare() for the vertex stage */
    int n_params;
    tv_shader_param params[TV_SHADER_MAX_PARAMS];
} tv_shader_meta;

/* Parses the header of `text` (NUL-terminated file contents).
 * `fallback_name` is used when there is no @name line.
 * Returns 0 on success. On a malformed header returns -1 and writes the reason,
 * with the line number, to err; *meta is then unspecified. */
int tv_shader_meta_parse(const char *text, const char *fallback_name, tv_shader_meta *meta, char *err, size_t err_len);

/* Writes the complete fragment shader source for `text` into out.
 * Line numbers reported by the GLSL compiler match the lines of the file
 * (a #line directive precedes the file's code).
 * Returns the length written (excluding the NUL), or 0 if out_cap is too small. */
size_t tv_shader_build_fragment(const tv_shader_meta *meta, const char *text, char *out, size_t out_cap);

/* Writes the vertex shader for a file with @prepare: the same file text, with
 * TV_VERTEX defined, and a main that calls prepare(). Returns the length, or 0
 * if out_cap is too small. Files without @prepare use the engine's ordinary
 * full-frame vertex shader instead. */
size_t tv_shader_build_vertex(const tv_shader_meta *meta, const char *text, char *out, size_t out_cap);

/* Maps a normalised value 0..1 to the parameter's range and back (clamped). */
float tv_shader_param_value(const tv_shader_param *p, float normalised);
float tv_shader_param_normalised(const tv_shader_param *p, float value);

#endif
