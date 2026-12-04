/* shaderlib.h - the shader files on disk as compiled GPU programs, hot-reloaded.
 *
 * Scans <dir>/sources/ and <dir>/effects/ of every given directory for *.frag
 * files (format: core/shader_meta.h, docs/SHADERS.md), compiles them, and
 * re-checks the folders about once a second: a changed or new file is compiled
 * again while the app runs.
 *
 * Show safety: if a file stops compiling, the program compiled from its last
 * good version stays in use and `error` holds the compiler's message. A shader
 * that never compiled has `prog` = 0; the engine then skips it (an effect
 * passes its input through, a source draws nothing). Entries are never removed
 * or reordered, so an index stays valid for the life of the library.
 */
#ifndef TV_SHADERLIB_H
#define TV_SHADERLIB_H

#include "../core/shader_meta.h"
#include "gl.h"

#define TV_SHADERLIB_MAX 128

typedef struct {
    char file[64]; /* file name without folder, e.g. "plazma.frag" */
    char path[300];
    tv_shader_meta meta; /* of the version that is compiled (or last parsed) */
    GLuint prog;         /* 0 = never compiled successfully */
    GLint u_time, u_beat, u_res, u_aspect, u_p, u_q, u_flip, u_gain, u_outmode, u_text;
    char error[240]; /* "" = the file on disk is what runs */
    long long mtime_ns;
    int missing; /* file was deleted; prog (if any) keeps working */
} tv_shader;

typedef struct {
    tv_shader items[TV_SHADERLIB_MAX];
    int count;
    char dirs[2][256];
    int n_dirs;
    double last_scan;
    int generation; /* increases whenever anything was (re)compiled */
    GLuint noise_tex;
} tv_shaderlib;

/* Creates the noise texture and does the first scan. `dirs` are searched in
 * order; a file name found in a later directory (the user's) replaces the same
 * name from an earlier one (built-in). n_dirs <= 2. */
void tv_shaderlib_init(tv_shaderlib *lib, const char *const *dirs, int n_dirs);

/* Rescans if at least a second has passed since the last scan.
 * Returns the number of shaders (re)compiled. */
int tv_shaderlib_poll(tv_shaderlib *lib, double now);

/* Index of the shader of the given type and file name, or -1. */
int tv_shaderlib_find(const tv_shaderlib *lib, tv_shader_type type, const char *file);

/* Number of shaders whose file currently fails to compile. */
int tv_shaderlib_error_count(const tv_shaderlib *lib);

/* Resolves a stored parameter (normalised 0..1, or negative = default) to the
 * value the shader gets. */
float tv_shaderlib_param(const tv_shader *s, int index, float stored);

#endif
