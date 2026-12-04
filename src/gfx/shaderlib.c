/* shaderlib.c - see shaderlib.h. */
#include "shaderlib.h"

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define MAX_FILE_BYTES 32768

/* Reads a whole shader file. Returns NULL if it cannot be read; *too_big is set when it is longer than
 * MAX_FILE_BYTES (reading it cut off would only give a confusing compile error). */
static char *read_file(const char *path, int *too_big)
{
    *too_big = 0;
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    char *buf = malloc(MAX_FILE_BYTES + 2);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1, MAX_FILE_BYTES + 1, f);
    fclose(f);
    if (n > MAX_FILE_BYTES) {
        *too_big = 1;
        free(buf);
        return NULL;
    }
    buf[n] = 0;
    return buf;
}

/* Compiles the file behind `s`. On failure keeps the old program. */
static void compile(tv_shader *s, tv_shader_type type)
{
    char err[200];
    int too_big;
    char *text = read_file(s->path, &too_big);
    if (!text) {
        if (too_big) {
            snprintf(s->error, sizeof s->error, "file too large (over %d bytes)", MAX_FILE_BYTES);
        } else {
            snprintf(s->error, sizeof s->error, "cannot read file");
        }
        return;
    }
    tv_shader_meta meta;
    if (tv_shader_meta_parse(text, s->file, &meta, err, sizeof err) != 0) {
        snprintf(s->error, sizeof s->error, "%s", err);
        free(text);
        return;
    }
    meta.type = type; /* the folder decides, whatever the header says */
    size_t cap = strlen(text) + 4096;
    char *full = malloc(cap);
    if (!full || tv_shader_build_fragment(&meta, text, full, cap) == 0) {
        snprintf(s->error, sizeof s->error, "out of memory");
        free(full);
        free(text);
        return;
    }
    char *vs = NULL;
    if (meta.prepare) {
        vs = malloc(cap);
        if (!vs || tv_shader_build_vertex(&meta, text, vs, cap) == 0) {
            snprintf(s->error, sizeof s->error, "out of memory");
            free(vs);
            free(full);
            free(text);
            return;
        }
    }
    GLuint prog = tv_gl_program(vs ? vs : TV_GL_FULLSCREEN_VS, full, err, sizeof err);
    free(vs);
    free(full);
    free(text);
    if (!prog) {
        /* Keep the first line of the log: it names the line of the file. */
        char *nl = strchr(err, '\n');
        if (nl) {
            *nl = 0;
        }
        snprintf(s->error, sizeof s->error, "%s", err[0] ? err : "does not compile");
        fprintf(stderr, "turvj: shader %s: %s\n", s->file, s->error);
        return;
    }
    if (s->prog) {
        glDeleteProgram(s->prog);
    }
    s->prog = prog;
    s->meta = meta;
    s->error[0] = 0;
    s->u_time = glGetUniformLocation(prog, "u_time");
    s->u_beat = glGetUniformLocation(prog, "u_beat");
    s->u_res = glGetUniformLocation(prog, "u_res");
    s->u_aspect = glGetUniformLocation(prog, "u_aspect");
    s->u_p = glGetUniformLocation(prog, "u_p");
    s->u_q = glGetUniformLocation(prog, "u_q");
    s->u_text = glGetUniformLocation(prog, "u_text");
    s->u_flip = glGetUniformLocation(prog, "tv_flip");
    s->u_gain = glGetUniformLocation(prog, "tv_gain");
    s->u_outmode = glGetUniformLocation(prog, "tv_outmode");
    glUseProgram(prog);
    glUniform1i(glGetUniformLocation(prog, "u_tex"), 0);
    glUniform1i(glGetUniformLocation(prog, "u_noise"), 1);
    glUniform1i(glGetUniformLocation(prog, "u_prev"), 2);
}

static int has_frag_ext(const char *name)
{
    size_t n = strlen(name);
    return n > 5 && strcmp(name + n - 5, ".frag") == 0;
}

static int find_entry(const tv_shaderlib *lib, tv_shader_type type, const char *file)
{
    for (int i = 0; i < lib->count; i++) {
        if (lib->items[i].meta.type == type && strcmp(lib->items[i].file, file) == 0) {
            return i;
        }
    }
    return -1;
}

/* Scans one <base>/sources or <base>/effects folder. Files whose entry is
 * already marked in `seen` are skipped: a directory scanned earlier in this
 * pass (the user's) has provided that name. */
static int scan_dir(tv_shaderlib *lib, const char *base, tv_shader_type type, unsigned char *seen)
{
    char dir[300];
    int compiled = 0;
    snprintf(dir, sizeof dir, "%s/%s", base, type == TV_SHADER_SOURCE ? "sources" : "effects");
    DIR *d = opendir(dir);
    if (!d) {
        return 0;
    }
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || !has_frag_ext(e->d_name) || strlen(e->d_name) >= sizeof lib->items[0].file) {
            continue;
        }
        char path[600];
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (strlen(path) >= sizeof lib->items[0].path || stat(path, &st) != 0) {
            continue;
        }
        long long mtime = (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec;
        int i = find_entry(lib, type, e->d_name);
        if (i >= 0 && seen[i]) {
            continue;
        }
        if (i < 0) {
            if (lib->count >= TV_SHADERLIB_MAX) {
                continue;
            }
            i = lib->count++;
            tv_shader *n = &lib->items[i];
            memset(n, 0, sizeof *n);
            snprintf(n->file, sizeof n->file, "%s", e->d_name);
            snprintf(n->meta.name, sizeof n->meta.name, "%.31s", e->d_name);
            n->meta.type = type;
            n->meta.scale = 1.0f;
        }
        tv_shader *s = &lib->items[i];
        seen[i] = 1;
        if (s->mtime_ns != mtime || strcmp(s->path, path) != 0 || s->missing) {
            snprintf(s->path, sizeof s->path, "%s", path);
            s->mtime_ns = mtime;
            s->missing = 0;
            compile(s, type);
            compiled++;
        }
    }
    closedir(d);
    return compiled;
}

static int scan(tv_shaderlib *lib)
{
    unsigned char seen[TV_SHADERLIB_MAX] = {0};
    int compiled = 0;
    /* Last directory first: its files win over the same names earlier in the list. */
    for (int i = lib->n_dirs - 1; i >= 0; i--) {
        compiled += scan_dir(lib, lib->dirs[i], TV_SHADER_SOURCE, seen);
        compiled += scan_dir(lib, lib->dirs[i], TV_SHADER_EFFECT, seen);
    }
    for (int i = 0; i < lib->count; i++) {
        if (!seen[i] && !lib->items[i].missing) {
            lib->items[i].missing = 1;
            snprintf(lib->items[i].error, sizeof lib->items[i].error, "file removed");
        }
    }
    if (compiled) {
        lib->generation++;
    }
    return compiled;
}

void tv_shaderlib_init(tv_shaderlib *lib, const char *const *dirs, int n_dirs)
{
    memset(lib, 0, sizeof *lib);
    lib->n_dirs = n_dirs > 2 ? 2 : n_dirs;
    for (int i = 0; i < lib->n_dirs; i++) {
        snprintf(lib->dirs[i], sizeof lib->dirs[i], "%s", dirs[i]);
    }
    /* 256x256 RGBA noise, fixed seed so a shader looks the same on every run. */
    uint8_t *px = malloc(256 * 256 * 4);
    if (px) {
        uint32_t x = 0x1234567u;
        for (int i = 0; i < 256 * 256 * 4; i++) {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            px[i] = (uint8_t)(x >> 11);
        }
        glGenTextures(1, &lib->noise_tex);
        glBindTexture(GL_TEXTURE_2D, lib->noise_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        free(px);
    }
    scan(lib);
}

int tv_shaderlib_poll(tv_shaderlib *lib, double now)
{
    if (now - lib->last_scan < 1.0) {
        return 0;
    }
    lib->last_scan = now;
    return scan(lib);
}

int tv_shaderlib_find(const tv_shaderlib *lib, tv_shader_type type, const char *file)
{
    return file && file[0] ? find_entry(lib, type, file) : -1;
}

int tv_shaderlib_error_count(const tv_shaderlib *lib)
{
    int n = 0;
    for (int i = 0; i < lib->count; i++) {
        n += lib->items[i].error[0] != 0;
    }
    return n;
}

float tv_shaderlib_param(const tv_shader *s, int index, float stored)
{
    if (index < 0 || index >= s->meta.n_params) {
        return 0.0f;
    }
    const tv_shader_param *p = &s->meta.params[index];
    return stored < 0.0f ? p->def : tv_shader_param_value(p, stored);
}
