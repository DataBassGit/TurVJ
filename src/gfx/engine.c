/* engine.c - see engine.h. */
#include "engine.h"

#include "../core/slice.h"
#include "../video/camera.h"
#include "../video/clip.h"
#include "textgen.h"
#include "vidtex.h"
#include "xition_glsl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The GLSL mask in xition_glsl.h switches on these numbers. */
_Static_assert(TV_XITION_WIPE == 1 && TV_XITION_CLOCK == 5 && TV_XITION_GLITCH == 10 && TV_XITION_DIP == 11,
               "tv_xition numbers changed: update gfx/xition_glsl.h");

enum { P_NONE = 0, P_CLIP, P_SOURCE };

/* The beat slicer's hold on one player (core/slice.h): the pictures a clip
 * showed during the first pass of the slice, copied as they came from the
 * decoder (for HAP that is the compressed texture, 115 kB at 640x360), so the
 * later passes cost one texture upload each and no decoding. The clip itself
 * keeps playing underneath, unseen. A generator keeps nothing: its picture is
 * a function of its time, which is wound back instead. */
#define SLICE_MAX_BYTES ((size_t)48 << 20) /* per player; a slice that needs more holds its last kept picture */

typedef struct {
    int on;
    int serial;   /* the engine's slice_serial this recording belongs to */
    double start; /* when the first pass began */
    tv_frame *frames;
    double *at;   /* when each appeared, seconds into the first pass */
    size_t *room; /* bytes allocated for each */
    int n, cap;   /* kept in this recording / entries allocated (their buffers are reused) */
    size_t bytes; /* kept in this recording */
    int shown;    /* which one the texture holds, -1 = none of them */
    /* The newest picture the clip delivered while the kept ones were on
     * screen. A clip slower than the output would otherwise show an old kept
     * picture after the slicer lets go, until its next one is due. */
    tv_frame live;
    size_t live_room;
    int live_set;
} slicer;

/* One piece of content being shown: a clip with its textures, or a generator. */
typedef struct {
    int kind;
    tv_clip *clip;
    tv_vidtex vt;
    int shader;                /* P_SOURCE: index in the shader library */
    int column;                /* slot it came from (its parameters live in the deck) */
    tv_textgen text;           /* P_SOURCE of a text generator: the rasterised text */
    char text_is[TV_TEXT_LEN]; /* what `text` shows */
    double t0;                 /* trigger time; set on the first draw, as opening a clip takes time */
    slicer sl;
} player;

typedef struct {
    player cur, prev;
    int serial; /* deck layer serial this state corresponds to */
    char error[160];
    int from_nothing;  /* `cur` was triggered on a layer that showed nothing: it comes in through the mask alone */
    double nothing_t0; /* when that trigger happened */
} layer_rt;

#define N_TARGETS 4
#define MAX_SCALED 8

struct tv_engine {
    int w, h;
    char clip_dir[512];
    tv_shaderlib *lib;
    tv_gl_target targets[N_TARGETS]; /* composition, two scratch, last frame; roles rotate */
    GLuint prev_tex;                 /* the last finished frame, for prev() */
    int comp;                        /* index of the target holding the composition */
    tv_gl_target scaled[MAX_SCALED]; /* reduced-size targets for generators */
    int n_scaled;
    GLuint comp_prog, diff_prog, key_prog;
    GLint comp_opacity, comp_outmode, diff_opacity, key_opacity, key_mode;
    GLint comp_xmode, comp_xprog, diff_xmode, diff_xprog, key_xmode, key_xprog; /* transition mask uniforms */
    /* where the user shaders keep tv_xmode / tv_xprog, by library index; valid while `key` matches the compiled
     * version (the same key the thumbnails use). A shader built without the mask has -1 there. */
    struct {
        long long key;
        GLint mode, prog;
    } xloc[TV_SHADERLIB_MAX];
    layer_rt layers[TV_LAYERS];
    double t_start;
    int started;
    /* the beat slicer, as of this frame */
    int slice_div;    /* the deck's `slice` last frame, to notice a change */
    int slice_serial; /* increases whenever a new slice must be recorded */
    double slice_len; /* seconds; 0 = off */
    int slice_mask;   /* layers it covers */
    /* thumbnails of shaders, by library index */
    struct {
        tv_gl_target target; /* fbo = 0: not created yet */
        long long key;       /* identifies the compiled version it shows */
        int stamp;
        uint8_t *rgba;
    } thumbs[TV_SHADERLIB_MAX];
    int thumb_stamp;
    tv_gl_target card;     /* the test picture effects are shown on */
    tv_textgen thumb_text; /* sample text for thumbnails of text generators */
    float text_info[4];    /* u_text for the next run_shader() */
    GLuint card_prog;
    /* the control panel's live preview of one generator slot */
    tv_gl_target preview; /* fbo = 0: not created yet */
    player preview_pl;    /* only its text cache is used, so the on-air layer's cache stays untouched */
    int preview_layer, preview_column, preview_shader; /* what the preview shows now (layer -1: nothing yet) */
    double preview_t0;                                 /* when it started showing: its u_time counts from there */
};

/* The test picture for effect thumbnails: a rainbow that darkens downwards,
 * a faint checker, a white ring and a yellow disc - something for every kind
 * of effect (colour, geometry, edges) to show itself on. */
static const char *const FS_CARD = "#version 300 es\n"
                                   "precision highp float;\n"
                                   "in vec2 uv; out vec4 o;\n"
                                   "void main(){ vec2 p = uv*vec2(16.0, 9.0);\n"
                                   "  vec3 c = 0.5 + 0.5*cos(6.2832*(uv.x + vec3(0.0, 0.33, 0.67)));\n"
                                   "  c *= 0.3 + 0.7*uv.y;\n"
                                   "  c *= 1.0 - 0.25*mod(floor(p.x) + floor(p.y), 2.0);\n"
                                   "  float d = length((uv - 0.5)*vec2(16.0/9.0, 1.0));\n"
                                   "  c = mix(c, vec3(1.0), smoothstep(0.27, 0.26, d)*smoothstep(0.19, 0.20, d));\n"
                                   "  c = mix(c, vec3(1.0, 0.85, 0.2), smoothstep(0.10, 0.09, d));\n"
                                   "  o = vec4(c, 1.0); }\n";

static const char *const FS_COMPOSITE = "#version 300 es\n"
                                        "precision highp float;\n"
                                        "in vec2 uv; out vec4 o;\n"
                                        "uniform sampler2D t0; uniform float opacity; uniform int outmode;\n"
                                        "uniform float u_aspect;\n" TV_XITION_GLSL
                                        "void main(){ vec4 c = texture(t0, uv); float a = c.a*opacity*tv_xmask(uv);\n"
                                        "  o = outmode == 1 ? vec4(1.0 - a + c.rgb*a, 1.0) : vec4(c.rgb*a, a); }\n";

/* Difference needs the colour already in the target: framebuffer fetch. */
static const char *const FS_DIFFERENCE = "#version 300 es\n"
                                         "#extension GL_EXT_shader_framebuffer_fetch : require\n"
                                         "precision highp float;\n"
                                         "in vec2 uv; inout vec4 o;\n"
                                         "uniform sampler2D t0; uniform float opacity;\n"
                                         "uniform float u_aspect;\n" TV_XITION_GLSL
                                         "void main(){ vec4 c = texture(t0, uv); float a = c.a*opacity*tv_xmask(uv);\n"
                                         "  o = vec4(abs(o.rgb - c.rgb*a), 1.0); }\n";

/* The keying blend modes: the layer's own picture decides where it is
 * transparent. Luma key (mode 0): black is fully transparent, anything brighter
 * than a dark grey fully opaque, a soft edge between. Chroma key (mode 1):
 * transparent where green clearly dominates red and blue; what green remains
 * on the edges is pulled down to the other channels (spill removal). */
static const char *const FS_KEY =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 uv; out vec4 o;\n"
    "uniform sampler2D t0; uniform float opacity; uniform int mode;\n"
    "uniform float u_aspect;\n" TV_XITION_GLSL "void main(){ vec4 c = texture(t0, uv); float k;\n"
    "  if (mode == 0) { k = smoothstep(0.06, 0.25, dot(c.rgb, vec3(0.299, 0.587, 0.114))); }\n"
    "  else { float m = max(c.r, c.b); k = 1.0 - smoothstep(0.06, 0.28, c.g - m);\n"
    "    c.g = min(c.g, m + 0.06); }\n"
    "  float a = c.a*opacity*k*tv_xmask(uv); o = vec4(c.rgb*a, a); }\n";

static int is_key(tv_blend b)
{
    return b == TV_BLEND_LUMAKEY || b == TV_BLEND_CHROMAKEY;
}

tv_engine *tv_engine_create(int width, int height, const char *clip_dir, tv_shaderlib *lib, char *err, int err_len)
{
    tv_engine *e = calloc(1, sizeof *e);
    if (!e) {
        snprintf(err, (size_t)err_len, "out of memory");
        return NULL;
    }
    e->w = width;
    e->h = height;
    e->lib = lib;
    snprintf(e->clip_dir, sizeof e->clip_dir, "%s", clip_dir);
    for (int i = 0; i < N_TARGETS; i++) {
        if (tv_gl_target_create(&e->targets[i], width, height) != 0) {
            snprintf(err, (size_t)err_len, "cannot create %dx%d render target", width, height);
            tv_engine_destroy(e);
            return NULL;
        }
        /* Fresh texture storage is undefined; prev() reads it on frame one. */
        glBindFramebuffer(GL_FRAMEBUFFER, e->targets[i].fbo);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    char log[400];
    e->comp_prog = tv_gl_program(TV_GL_FULLSCREEN_VS, FS_COMPOSITE, log, sizeof log);
    if (!e->comp_prog) {
        snprintf(err, (size_t)err_len, "composite shader: %s", log);
        tv_engine_destroy(e);
        return NULL;
    }
    glUseProgram(e->comp_prog);
    glUniform1i(glGetUniformLocation(e->comp_prog, "t0"), 0);
    e->comp_opacity = glGetUniformLocation(e->comp_prog, "opacity");
    e->comp_outmode = glGetUniformLocation(e->comp_prog, "outmode");
    e->comp_xmode = glGetUniformLocation(e->comp_prog, "tv_xmode");
    e->comp_xprog = glGetUniformLocation(e->comp_prog, "tv_xprog");
    glUniform1f(glGetUniformLocation(e->comp_prog, "u_aspect"), (float)width / (float)height);
    e->key_prog = tv_gl_program(TV_GL_FULLSCREEN_VS, FS_KEY, log, sizeof log);
    if (!e->key_prog) {
        snprintf(err, (size_t)err_len, "key shader: %s", log);
        tv_engine_destroy(e);
        return NULL;
    }
    glUseProgram(e->key_prog);
    glUniform1i(glGetUniformLocation(e->key_prog, "t0"), 0);
    e->key_opacity = glGetUniformLocation(e->key_prog, "opacity");
    e->key_mode = glGetUniformLocation(e->key_prog, "mode");
    e->key_xmode = glGetUniformLocation(e->key_prog, "tv_xmode");
    e->key_xprog = glGetUniformLocation(e->key_prog, "tv_xprog");
    glUniform1f(glGetUniformLocation(e->key_prog, "u_aspect"), (float)width / (float)height);
    if (tv_gl_has_extension("GL_EXT_shader_framebuffer_fetch")) {
        e->diff_prog = tv_gl_program(TV_GL_FULLSCREEN_VS, FS_DIFFERENCE, log, sizeof log);
        if (e->diff_prog) {
            glUseProgram(e->diff_prog);
            glUniform1i(glGetUniformLocation(e->diff_prog, "t0"), 0);
            e->diff_opacity = glGetUniformLocation(e->diff_prog, "opacity");
            e->diff_xmode = glGetUniformLocation(e->diff_prog, "tv_xmode");
            e->diff_xprog = glGetUniformLocation(e->diff_prog, "tv_xprog");
            glUniform1f(glGetUniformLocation(e->diff_prog, "u_aspect"), (float)width / (float)height);
        } else {
            fprintf(stderr, "turvj: difference shader: %s\n", log);
        }
    }
    for (int i = 0; i < TV_LAYERS; i++) {
        e->layers[i].serial = -1; /* forces a sync with the deck on first render */
    }
    e->preview_layer = -1;
    return e;
}

static void slice_free(slicer *s)
{
    for (int i = 0; i < s->cap; i++) {
        free(s->frames[i].data);
    }
    free(s->frames);
    free(s->at);
    free(s->room);
    free(s->live.data);
    memset(s, 0, sizeof *s);
}

/* Remembers the picture the clip delivered during a replay (see `live`). */
static void slice_keep_live(slicer *s, const tv_frame *f)
{
    uint8_t *data = s->live.data;
    if (s->live_room < f->size) {
        uint8_t *more = realloc(data, f->size);
        if (!more) {
            s->live_set = 0;
            return;
        }
        data = more;
        s->live_room = f->size;
    }
    memcpy(data, f->data, f->size);
    s->live = *f;
    s->live.data = data;
    s->live_set = 1;
}

/* Puts that picture back on the clip's texture when the replay ends. */
static void slice_restore_live(player *p)
{
    if (p->kind == P_CLIP && p->sl.live_set) {
        tv_vidtex_upload(&p->vt, &p->sl.live);
    }
    p->sl.live_set = 0;
    p->sl.shown = -1;
}

/* Keeps a copy of a picture that appeared `at` seconds into the first pass. */
static void slice_keep(slicer *s, const tv_frame *f, double at)
{
    if (s->bytes + f->size > SLICE_MAX_BYTES) {
        return;
    }
    if (s->n == s->cap) {
        int cap = s->cap ? s->cap * 2 : 32;
        tv_frame *frames = realloc(s->frames, (size_t)cap * sizeof *frames);
        if (frames) {
            s->frames = frames;
        }
        double *when = realloc(s->at, (size_t)cap * sizeof *when);
        if (when) {
            s->at = when;
        }
        size_t *room = realloc(s->room, (size_t)cap * sizeof *room);
        if (room) {
            s->room = room;
        }
        if (!frames || !when || !room) {
            return; /* out of memory: the slice holds what it has */
        }
        for (int i = s->cap; i < cap; i++) {
            s->frames[i].data = NULL;
            s->room[i] = 0;
        }
        s->cap = cap;
    }
    uint8_t *data = s->frames[s->n].data;
    if (s->room[s->n] < f->size) {
        uint8_t *more = realloc(data, f->size);
        if (!more) {
            return;
        }
        data = more;
        s->frames[s->n].data = data;
        s->room[s->n] = f->size;
    }
    memcpy(data, f->data, f->size);
    s->frames[s->n] = *f;
    s->frames[s->n].data = data;
    s->at[s->n] = at;
    s->bytes += f->size;
    s->shown = s->n++;
}

/* Starts, continues or ends the slicer's hold on a player, as the engine's
 * state for this frame says. Returns where in the slice this frame is and sets
 * *replay: 1 = show what the first pass showed then, 0 = show the content
 * live (and keep it, if the hold is on). */
static double slice_step(const tv_engine *e, int li, player *p, double now, int *replay)
{
    slicer *s = &p->sl;
    *replay = 0;
    if (e->slice_len <= 0.0 || !(e->slice_mask >> li & 1)) {
        if (s->on || s->cap) {
            slice_restore_live(p);
            slice_free(s);
        }
        return 0.0;
    }
    if (!s->on || s->serial != e->slice_serial) {
        slice_restore_live(p); /* a new recording starts from the live picture */
        s->on = 1;
        s->serial = e->slice_serial;
        s->start = now;
        s->n = 0;
        s->bytes = 0;
        s->shown = -1;
    }
    return tv_slice_phase(s->start, e->slice_len, now, replay);
}

static void free_player(player *p)
{
    slice_free(&p->sl);
    if (p->kind == P_CLIP) {
        tv_clip_close(p->clip);
        tv_vidtex_free(&p->vt);
    }
    tv_textgen_free(&p->text);
    memset(p, 0, sizeof *p);
}

void tv_engine_destroy(tv_engine *e)
{
    if (!e) {
        return;
    }
    for (int i = 0; i < TV_LAYERS; i++) {
        free_player(&e->layers[i].cur);
        free_player(&e->layers[i].prev);
    }
    for (int i = 0; i < N_TARGETS; i++) {
        tv_gl_target_destroy(&e->targets[i]);
    }
    for (int i = 0; i < e->n_scaled; i++) {
        tv_gl_target_destroy(&e->scaled[i]);
    }
    if (e->comp_prog) {
        glDeleteProgram(e->comp_prog);
    }
    if (e->diff_prog) {
        glDeleteProgram(e->diff_prog);
    }
    if (e->key_prog) {
        glDeleteProgram(e->key_prog);
    }
    for (int i = 0; i < TV_SHADERLIB_MAX; i++) {
        if (e->thumbs[i].target.fbo) {
            tv_gl_target_destroy(&e->thumbs[i].target);
        }
        free(e->thumbs[i].rgba);
    }
    if (e->card.fbo) {
        tv_gl_target_destroy(&e->card);
    }
    if (e->card_prog) {
        glDeleteProgram(e->card_prog);
    }
    tv_textgen_free(&e->thumb_text);
    tv_textgen_free(&e->preview_pl.text);
    if (e->preview.fbo) {
        tv_gl_target_destroy(&e->preview);
    }
    free(e);
}

/* Opens the content of a slot. Returns 1, or 0 with the reason in err. */
static int open_player(tv_engine *e, const tv_slot *slot, player *p, double now, char *err, size_t err_len)
{
    memset(p, 0, sizeof *p);
    p->t0 = now;
    if (slot->kind == TV_SLOT_CLIP) {
        char path[700], why[120];
        if (tv_camera_device(slot->name, path, sizeof path) != 0) { /* not a camera: a file */
            snprintf(path, sizeof path, "%s/%s", e->clip_dir, slot->name);
        }
        p->clip = tv_clip_open(path, why, sizeof why);
        if (!p->clip) {
            snprintf(err, err_len, "%.30s: %s", slot->name, why);
            return 0;
        }
        p->kind = P_CLIP;
        return 1;
    }
    if (slot->kind == TV_SLOT_SOURCE) {
        int idx = tv_shaderlib_find(e->lib, TV_SHADER_SOURCE, slot->name);
        if (idx < 0) {
            snprintf(err, err_len, "%.40s: generator not found", slot->name);
            return 0;
        }
        if (!e->lib->items[idx].prog) {
            snprintf(err, err_len, "%.30s: %.100s", slot->name, e->lib->items[idx].error);
            return 0;
        }
        p->kind = P_SOURCE;
        p->shader = idx;
        return 1;
    }
    snprintf(err, err_len, "empty slot");
    return 0;
}

/* Brings the layer's players in line with the deck after a trigger/clear. */
static void sync_layer(tv_engine *e, tv_deck *deck, int li, double now)
{
    tv_layer *l = &deck->layers[li];
    layer_rt *rt = &e->layers[li];
    if (rt->serial == l->serial) {
        return;
    }
    rt->serial = l->serial;
    player np;
    memset(&np, 0, sizeof np);
    if (l->active >= 0) {
        if (!open_player(e, &l->slots[l->active], &np, now, rt->error, sizeof rt->error)) {
            /* Show safety: keep what was playing, undo the trigger in the deck. */
            fprintf(stderr, "turvj: layer %d: %s\n", li + 1, rt->error);
            l->active = rt->cur.kind != P_NONE ? rt->cur.column : -1;
            l->previous = -1;
            return;
        }
        np.column = l->active;
    }
    rt->error[0] = 0;
    free_player(&rt->prev);
    rt->prev = rt->cur;
    rt->cur = np;
    /* Content that arrives on a layer showing nothing has no outgoing picture to wipe against: the mask alone
     * brings it in (see tv_engine_render). */
    rt->from_nothing = rt->prev.kind == P_NONE && np.kind != P_NONE;
    rt->nothing_t0 = l->trigger_time;
}

static tv_gl_target *scaled_target(tv_engine *e, float scale)
{
    int w = (int)((float)e->w * scale + 0.5f), h = (int)((float)e->h * scale + 0.5f);
    if (w < 16) {
        w = 16;
    }
    if (h < 16) {
        h = 16;
    }
    for (int i = 0; i < e->n_scaled; i++) {
        if (e->scaled[i].width == w && e->scaled[i].height == h) {
            return &e->scaled[i];
        }
    }
    if (e->n_scaled < MAX_SCALED && tv_gl_target_create(&e->scaled[e->n_scaled], w, h) == 0) {
        return &e->scaled[e->n_scaled++];
    }
    /* Out of slots (more than MAX_SCALED different scales in use): full size. */
    return NULL;
}

static void bind_target(const tv_gl_target *t)
{
    glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
    glViewport(0, 0, t->width, t->height);
}

/* For a pass that overwrites every pixel of the bound target without blending: tells a tile-based GPU not to load
 * the old contents from memory first. */
static void discard_target(void)
{
    static const GLenum attachment[1] = {GL_COLOR_ATTACHMENT0};
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, attachment);
}

/* Where the compiled shader keeps its transition mask uniforms (-1: it was built without the mask). */
static void xition_locs(tv_engine *e, const tv_shader *s, GLint *mode, GLint *prog)
{
    int idx = (int)(s - e->lib->items);
    if (idx < 0 || idx >= TV_SHADERLIB_MAX) {
        *mode = glGetUniformLocation(s->prog, "tv_xmode");
        *prog = glGetUniformLocation(s->prog, "tv_xprog");
        return;
    }
    long long key = s->mtime_ns + (long long)s->prog;
    if (e->xloc[idx].key != key) {
        e->xloc[idx].key = key;
        e->xloc[idx].mode = glGetUniformLocation(s->prog, "tv_xmode");
        e->xloc[idx].prog = glGetUniformLocation(s->prog, "tv_xprog");
    }
    *mode = e->xloc[idx].mode;
    *prog = e->xloc[idx].prog;
}

/* Runs a shader file over the bound target with the current blend state.
 * `stored` are the TV_FX_PARAMS stored parameter values; input = 0 for generators;
 * flip = 1 if the input is a video texture; out/gain: see the shader postamble
 * (TV_VID_STRAIGHT for a pass into an intermediate target); xmode/xprog: the transition mask of the final pass
 * (0 / 1.0 everywhere else, see gfx/xition_glsl.h). */
static void run_shader(tv_engine *e, const tv_shader *s, const float *stored, GLuint input, int flip, int tw, int th,
                       double time, double beat, tv_vid_out out, float gain, int xmode, float xprog)
{
    GLint u_xmode, u_xprog;
    xition_locs(e, s, &u_xmode, &u_xprog);
    if (xmode != 0 && u_xmode < 0) {
        /* This shader was built without the mask: a plain crossfade by gain instead. */
        gain *= xmode > 0 ? xprog : 1.0f - xprog;
        xmode = 0;
    }
    glUseProgram(s->prog);
    if (u_xmode >= 0) {
        glUniform1i(u_xmode, xmode);
        glUniform1f(u_xprog, xprog);
    }
    glUniform1f(s->u_time, (float)time);
    glUniform1f(s->u_beat, (float)beat);
    glUniform2f(s->u_res, (float)tw, (float)th);
    glUniform1f(s->u_aspect, (float)e->w / (float)e->h);
    glUniform4f(s->u_p, tv_shaderlib_param(s, 0, stored[0]), tv_shaderlib_param(s, 1, stored[1]),
                tv_shaderlib_param(s, 2, stored[2]), tv_shaderlib_param(s, 3, stored[3]));
    glUniform4f(s->u_q, tv_shaderlib_param(s, 4, stored[4]), tv_shaderlib_param(s, 5, stored[5]),
                tv_shaderlib_param(s, 6, stored[6]), tv_shaderlib_param(s, 7, stored[7]));
    glUniform4fv(s->u_text, 1, e->text_info);
    glUniform1f(s->u_flip, flip ? 1.0f : 0.0f);
    glUniform1f(s->u_gain, gain);
    glUniform1i(s->u_outmode, (int)out);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, e->prev_tex);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, e->lib->noise_tex);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, input);
    tv_gl_quad_draw();
}

static void set_text_info(tv_engine *e, const tv_textgen *t)
{
    e->text_info[0] = (float)t->width;
    e->text_info[1] = (float)t->height;
    e->text_info[2] = (float)t->lines;
    e->text_info[3] = (float)t->chars;
}

/* The text picture of a text generator's player, rasterised again when the
 * slot's text changed. Sets u_text for the next run_shader(). Returns the
 * texture, 0 if there is none. */
static GLuint player_text(tv_engine *e, player *p, const char *text)
{
    if (!text[0]) {
        text = "TurVJ";
    }
    if (!p->text.tex || strcmp(p->text_is, text) != 0) {
        if (tv_textgen_render(&p->text, text) != 0) {
            return 0;
        }
        snprintf(p->text_is, sizeof p->text_is, "%s", text);
    }
    set_text_info(e, &p->text);
    return p->text.tex;
}

/* Sets fixed-function blending for a mode; returns the colour form the
 * fragment shader must write. Difference is handled by the caller. */
static tv_vid_out set_blend(tv_blend b)
{
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    switch (b) {
    case TV_BLEND_ADD:
        glBlendFunc(GL_ONE, GL_ONE);
        return TV_VID_PREMULT;
    case TV_BLEND_SCREEN:
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
        return TV_VID_PREMULT;
    case TV_BLEND_MULTIPLY:
        glBlendFunc(GL_DST_COLOR, GL_ZERO);
        return TV_VID_MULTIPLY;
    case TV_BLEND_SUBTRACT:
        glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
        glBlendFunc(GL_ONE, GL_ONE);
        return TV_VID_PREMULT;
    case TV_BLEND_LIGHTEN:
        glBlendEquation(GL_MAX);
        glBlendFunc(GL_ONE, GL_ONE);
        return TV_VID_PREMULT;
    case TV_BLEND_DARKEN:
        glBlendEquation(GL_MIN);
        glBlendFunc(GL_ONE, GL_ONE);
        return TV_VID_MULTIPLY;
    default:
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        return TV_VID_PREMULT;
    }
}

static void end_blend(void)
{
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_BLEND);
}

/* How the two players of a layer are drawn this frame while its content changes. The in_ fields belong to the
 * incoming and the out_ fields to the outgoing player: the gain, and the mask mode for the final pass (0 = none,
 * k = the incoming picture of kind k, -k = the outgoing one). prog is the progress the mask is evaluated at. */
typedef struct {
    float out_gain, in_gain;
    int out_mode, in_mode;
    float prog;
} xplan;

/* `covers`: with alpha blending the outgoing content stays at full level under the incoming one. The fade is
 * exactly the old scalar crossfade (mode 0). The masks leave the gain alone and let the mask do the work, in the
 * same places the old gain did: the incoming picture shows where the mask is, the outgoing one where it is not,
 * or all of it when it is covered. Dip falls to nothing, then rises, on gains alone. */
static xplan xition_plan(tv_xition kind, int covers, float t, float gain)
{
    xplan x;
    x.prog = t;
    x.out_mode = 0;
    x.in_mode = 0;
    x.out_gain = covers ? gain : gain * (1.0f - t);
    x.in_gain = gain * t;
    if (kind == TV_XITION_DIP) {
        x.out_gain = t < 0.5f ? gain * (1.0f - 2.0f * t) : 0.0f;
        x.in_gain = t > 0.5f ? gain * (2.0f * t - 1.0f) : 0.0f;
    } else if (kind != TV_XITION_FADE) {
        x.out_gain = gain;
        x.in_gain = gain;
        x.out_mode = covers ? 0 : -(int)kind;
        x.in_mode = (int)kind;
    }
    return x;
}

/* Draws one player into the composition with the layer's effects and blend. xmode/xprog: the transition mask
 * applied by the final pass (see xition_plan). */
static void draw_player(tv_engine *e, const tv_deck *deck, int li, player *p, float gain, int xmode, float xprog,
                        double now, double beat)
{
    const tv_layer *l = &deck->layers[li];
    int replay = 0;
    double phase = p->kind != P_NONE ? slice_step(e, li, p, now, &replay) : 0.0;
    if (p->kind == P_CLIP) {
        /* Always advance the clip, even when invisible: otherwise it would
         * have to catch up with a burst of decoding when it becomes visible.
         * The same goes for a clip the slicer is replaying: it runs on unseen
         * and is where it should be when the slicer lets go. */
        const tv_frame *f = tv_clip_frame(p->clip, now - p->t0);
        if (replay) {
            int k = tv_slice_pick(p->sl.at, p->sl.n, phase);
            if (k >= 0 && k != p->sl.shown) {
                tv_vidtex_upload(&p->vt, &p->sl.frames[k]);
                p->sl.shown = k;
            }
            if (f) {
                slice_keep_live(&p->sl, f);
            }
        } else if (f) {
            tv_vidtex_upload(&p->vt, f);
            p->sl.shown = -1; /* slice_keep() names it if it keeps it */
            p->sl.live_set = 0;
            if (p->sl.on) {
                slice_keep(&p->sl, f, phase);
            }
        }
        if (!p->vt.has_frame) {
            return;
        }
    }
    if (p->kind == P_NONE || gain <= 0.001f) {
        return;
    }

    const tv_shader *fx[TV_LAYER_FX];
    const float *fx_params[TV_LAYER_FX];
    int n_fx = 0;
    for (int i = 0; i < TV_LAYER_FX; i++) {
        if (!l->fx[i].enabled) {
            continue;
        }
        int idx = tv_shaderlib_find(e->lib, TV_SHADER_EFFECT, l->fx[i].name);
        if (idx >= 0 && e->lib->items[idx].prog) {
            fx[n_fx] = &e->lib->items[idx];
            fx_params[n_fx++] = l->fx[i].params;
        }
    }
    tv_blend blend = l->blend;
    if (blend == TV_BLEND_DIFFERENCE && !e->diff_prog) {
        blend = TV_BLEND_ADD; /* GPU cannot do it; the UI says so */
    }
    tv_gl_target *comp = &e->targets[e->comp];

    /* Difference and the keys need the finished layer picture as a texture:
     * it goes through an intermediate target and one more pass. */
    int direct = blend != TV_BLEND_DIFFERENCE && !is_key(blend);
    if (p->kind == P_CLIP && n_fx == 0 && direct) {
        /* The cheap path: video straight into the composition, one pass. */
        bind_target(comp);
        tv_vid_out out = set_blend(blend);
        tv_vidtex_draw_x(&p->vt, gain, out, xmode, xprog, (float)e->w / (float)e->h);
        end_blend();
        return;
    }

    /* With effects, or a generator, the layer is a chain of passes. Passes are
     * expensive here (each full-size pass costs 1.3 ms and up at 960x540), so:
     *  - a HAP frame is an ordinary RGB(A) texture: the first effect samples
     *    it directly instead of copying it into a target first;
     *  - the last shader of the chain draws straight into the composition
     *    with blending, instead of into a target followed by a composite pass.
     * A HAP clip with one effect therefore costs one pass, like a bare clip. */
    tv_gl_target *scratch[2] = {&e->targets[(e->comp + 1) % N_TARGETS], &e->targets[(e->comp + 2) % N_TARGETS]};
    int next = 0, flip = 0;
    double t_fx = now - e->t_start;
    GLuint tex;
    if (p->kind == P_CLIP) {
        if (n_fx > 0 && (p->vt.fmt == TV_FRAME_DXT1 || p->vt.fmt == TV_FRAME_DXT5)) {
            tex = p->vt.tex[0];
            flip = 1;
        } else {
            /* YUV and YCoCg need their conversion shader first. */
            bind_target(scratch[next]);
            discard_target();
            glDisable(GL_BLEND);
            tv_vidtex_draw(&p->vt, 1.0f, TV_VID_STRAIGHT);
            tex = scratch[next]->tex;
            next ^= 1;
        }
    } else {
        const tv_shader *s = &e->lib->items[p->shader];
        if (!s->prog) {
            return;
        }
        /* Generators get time since their trigger: a re-trigger restarts them. */
        double t_src = replay ? p->sl.start - p->t0 + phase : now - p->t0;
        const float *params = l->slots[p->column].params;
        GLuint text_tex = s->meta.text ? player_text(e, p, l->slots[p->column].text) : 0;
        tv_gl_target *t = s->meta.scale < 0.999f ? scaled_target(e, s->meta.scale) : NULL;
        if (!t && n_fx == 0 && direct) {
            /* Full-size generator without effects: one pass into the composition. */
            bind_target(comp);
            tv_vid_out out = set_blend(blend);
            run_shader(e, s, params, text_tex, text_tex != 0, e->w, e->h, t_src, beat, out, gain, xmode, xprog);
            memset(e->text_info, 0, sizeof e->text_info);
            end_blend();
            return;
        }
        int own_target = t != NULL;
        if (!t) {
            t = scratch[next];
            next ^= 1;
        }
        bind_target(t);
        discard_target();
        glDisable(GL_BLEND);
        run_shader(e, s, params, text_tex, text_tex != 0, t->width, t->height, t_src, beat, TV_VID_STRAIGHT, 1.0f, 0,
                   1.0f);
        memset(e->text_info, 0, sizeof e->text_info);
        tex = t->tex;
        if (own_target) {
            /* Reduced-size targets are shared between generators, so the filter is set on every use: smooth for
             * soft content, hard pixels for pixel art. The full-size scratch targets keep their linear filter. */
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, s->meta.nearest ? GL_NEAREST : GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, s->meta.nearest ? GL_NEAREST : GL_LINEAR);
        }
    }
    for (int i = 0; i < n_fx; i++) {
        if (i == n_fx - 1 && direct) {
            bind_target(comp);
            tv_vid_out out = set_blend(blend);
            run_shader(e, fx[i], fx_params[i], tex, flip, e->w, e->h, t_fx, beat, out, gain, xmode, xprog);
            end_blend();
            return;
        }
        bind_target(scratch[next]);
        discard_target();
        glDisable(GL_BLEND);
        run_shader(e, fx[i], fx_params[i], tex, flip, e->w, e->h, t_fx, beat, TV_VID_STRAIGHT, 1.0f, 0, 1.0f);
        tex = scratch[next]->tex;
        flip = 0;
        next ^= 1;
    }

    /* What is left: a reduced-size generator without effects (scale it up),
     * or the Difference and key modes (they need their own shader). */
    bind_target(comp);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    if (blend == TV_BLEND_DIFFERENCE) {
        glDisable(GL_BLEND);
        glUseProgram(e->diff_prog);
        glUniform1f(e->diff_opacity, gain);
        glUniform1i(e->diff_xmode, xmode);
        glUniform1f(e->diff_xprog, xprog);
        tv_gl_quad_draw();
    } else if (is_key(blend)) {
        set_blend(TV_BLEND_ALPHA);
        glUseProgram(e->key_prog);
        glUniform1f(e->key_opacity, gain);
        glUniform1i(e->key_mode, blend == TV_BLEND_CHROMAKEY);
        glUniform1i(e->key_xmode, xmode);
        glUniform1f(e->key_xprog, xprog);
        tv_gl_quad_draw();
        end_blend();
    } else {
        tv_vid_out out = set_blend(blend);
        glUseProgram(e->comp_prog);
        glUniform1f(e->comp_opacity, gain);
        glUniform1i(e->comp_outmode, (int)out);
        glUniform1i(e->comp_xmode, xmode);
        glUniform1f(e->comp_xprog, xprog);
        tv_gl_quad_draw();
        end_blend();
    }
}

void tv_engine_render(tv_engine *e, tv_deck *deck, double now, double beat)
{
    if (!e->started) {
        e->t_start = now;
        e->started = 1;
    }
    /* Feedback: the target that holds the last finished frame stays untouched
     * during this frame, so shaders can read it with prev(). The composition
     * moves on to the next target; the two after it are scratch. With four
     * targets and at most two master effects none of them is the old frame. */
    e->prev_tex = e->targets[e->comp].tex;
    e->comp = (e->comp + 1) % N_TARGETS;
    /* The beat slicer. A shorter note than the one held takes over the slice
     * that is being repeated (its first part); a longer one, or the first key,
     * needs a new recording. */
    if (deck->slice != e->slice_div) {
        if (deck->slice > 0 && (e->slice_div == 0 || deck->slice < e->slice_div)) {
            e->slice_serial++;
        }
        e->slice_div = deck->slice;
    }
    e->slice_len = tv_slice_seconds((double)deck->bpm, deck->slice);
    e->slice_mask = deck->slice_layers;
    bind_target(&e->targets[e->comp]);
    glDisable(GL_BLEND);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    for (int li = 0; li < TV_LAYERS; li++) {
        sync_layer(e, deck, li, now);
        layer_rt *rt = &e->layers[li];
        const tv_layer *l = &deck->layers[li];
        float gain = tv_deck_layer_gain(deck, li);
        float t = tv_deck_transition_progress(deck, li, now);
        if (rt->prev.kind != P_NONE && t >= 1.0f) {
            free_player(&rt->prev);
            tv_deck_end_transition(deck, li);
        }
        if (rt->prev.kind != P_NONE) {
            /* Transition. With alpha blending the old content stays at full
             * level under the incoming one (a true dissolve); with the other
             * modes, and when the layer is being cleared, it is scaled down.
             * The kinds other than the fade replace that scalar by a mask. */
            int covers = l->blend == TV_BLEND_ALPHA && rt->cur.kind != P_NONE;
            xplan x = xition_plan(l->xition, covers, t, gain);
            draw_player(e, deck, li, &rt->prev, x.out_gain, x.out_mode, x.prog, now, beat);
            draw_player(e, deck, li, &rt->cur, x.in_gain, x.in_mode, x.prog, now, beat);
        } else if (rt->from_nothing && rt->cur.kind != P_NONE && l->transition > 0.0f &&
                   now - rt->nothing_t0 < (double)l->transition) {
            /* First content after nothing: only the incoming side exists. A fade brings it up from black; so does
             * a dip, which has no first half here to fall through (it would hold black for half the time). */
            double u = (now - rt->nothing_t0) / (double)l->transition;
            tv_xition kind = l->xition == TV_XITION_DIP ? TV_XITION_FADE : l->xition;
            xplan x = xition_plan(kind, 0, u > 0.0 ? (float)u : 0.0f, gain);
            draw_player(e, deck, li, &rt->cur, x.in_gain, x.in_mode, x.prog, now, beat);
        } else {
            draw_player(e, deck, li, &rt->cur, gain, 0, 1.0f, now, beat);
        }
    }

    /* Master effects over the finished composition. */
    for (int i = 0; i < TV_MASTER_FX; i++) {
        const tv_fx *f = &deck->master_fx[i];
        if (!f->enabled) {
            continue;
        }
        int idx = tv_shaderlib_find(e->lib, TV_SHADER_EFFECT, f->name);
        if (idx < 0 || !e->lib->items[idx].prog) {
            continue;
        }
        int dst = (e->comp + 1) % N_TARGETS;
        bind_target(&e->targets[dst]);
        discard_target();
        glDisable(GL_BLEND);
        run_shader(e, &e->lib->items[idx], f->params, e->targets[e->comp].tex, 0, e->w, e->h, now - e->t_start, beat,
                   TV_VID_STRAIGHT, 1.0f, 0, 1.0f);
        e->comp = dst;
    }
}

/* Draws the test picture once. Returns 1 if it is there. */
static int card_ready(tv_engine *e)
{
    if (e->card.fbo) {
        return 1;
    }
    char log[300];
    if (!e->card_prog) {
        e->card_prog = tv_gl_program(TV_GL_FULLSCREEN_VS, FS_CARD, log, sizeof log);
        if (!e->card_prog) {
            fprintf(stderr, "turvj: thumbnail test picture: %s\n", log);
            return 0;
        }
    }
    if (tv_gl_target_create(&e->card, TV_SHADER_THUMB_W, TV_SHADER_THUMB_H) != 0) {
        e->card.fbo = 0;
        return 0;
    }
    bind_target(&e->card);
    glDisable(GL_BLEND);
    glUseProgram(e->card_prog);
    tv_gl_quad_draw();
    return 1;
}

int tv_engine_thumbs_poll(tv_engine *e, int budget)
{
    static const float defaults[TV_FX_PARAMS] = {TV_PARAM_DEFAULT, TV_PARAM_DEFAULT, TV_PARAM_DEFAULT,
                                                 TV_PARAM_DEFAULT, TV_PARAM_DEFAULT, TV_PARAM_DEFAULT,
                                                 TV_PARAM_DEFAULT, TV_PARAM_DEFAULT};
    int made = 0;
    for (int i = 0; i < e->lib->count && i < TV_SHADERLIB_MAX && made < budget; i++) {
        const tv_shader *s = &e->lib->items[i];
        /* A recompiled shader has a new program object and a new file time. */
        long long key = s->mtime_ns + (long long)s->prog;
        if (!s->prog || (e->thumbs[i].target.fbo && e->thumbs[i].key == key)) {
            continue;
        }
        GLuint input = 0;
        if (s->meta.type == TV_SHADER_EFFECT) {
            if (!card_ready(e)) {
                return made;
            }
            input = e->card.tex;
        }
        if (!e->thumbs[i].target.fbo &&
            tv_gl_target_create(&e->thumbs[i].target, TV_SHADER_THUMB_W, TV_SHADER_THUMB_H) != 0) {
            e->thumbs[i].target.fbo = 0;
            return made;
        }
        if (!e->thumbs[i].rgba) {
            e->thumbs[i].rgba = malloc((size_t)TV_SHADER_THUMB_W * TV_SHADER_THUMB_H * 4);
            if (!e->thumbs[i].rgba) {
                return made;
            }
        }
        if (!e->prev_tex) {
            e->prev_tex = e->targets[e->comp].tex; /* before the first frame: prev() reads black */
        }
        int flip = 0;
        if (s->meta.text && (e->thumb_text.tex || tv_textgen_render(&e->thumb_text, "TEXT") == 0)) {
            input = e->thumb_text.tex;
            flip = 1;
            set_text_info(e, &e->thumb_text);
        }
        bind_target(&e->thumbs[i].target);
        glDisable(GL_BLEND);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        /* A fixed moment, so a shader always gets the same picture: a few
         * seconds in (most generators have something on screen by then) and a
         * quarter into a beat. */
        run_shader(e, s, defaults, input, flip, TV_SHADER_THUMB_W, TV_SHADER_THUMB_H, 7.3, 7.25, TV_VID_STRAIGHT, 1.0f,
                   0, 1.0f);
        memset(e->text_info, 0, sizeof e->text_info);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, TV_SHADER_THUMB_W, TV_SHADER_THUMB_H, GL_RGBA, GL_UNSIGNED_BYTE, e->thumbs[i].rgba);
        e->thumbs[i].key = key;
        e->thumbs[i].stamp = ++e->thumb_stamp;
        made++;
    }
    return made;
}

GLuint tv_engine_shader_thumb(const tv_engine *e, int index)
{
    if (index < 0 || index >= TV_SHADERLIB_MAX || !e->thumbs[index].stamp) {
        return 0;
    }
    return e->thumbs[index].target.tex;
}

const uint8_t *tv_engine_shader_thumb_pixels(const tv_engine *e, int index, int *stamp)
{
    if (index < 0 || index >= TV_SHADERLIB_MAX || !e->thumbs[index].stamp) {
        return NULL;
    }
    *stamp = e->thumbs[index].stamp;
    return e->thumbs[index].rgba;
}

GLuint tv_engine_preview(tv_engine *e, const tv_deck *deck, int layer, int column, double now, double beat)
{
    if (layer < 0 || layer >= TV_LAYERS || column < 0 || column >= deck->columns) {
        return 0;
    }
    const tv_slot *slot = &deck->layers[layer].slots[column];
    if (slot->kind != TV_SLOT_SOURCE) {
        return 0;
    }
    int idx = tv_shaderlib_find(e->lib, TV_SHADER_SOURCE, slot->name);
    if (idx < 0 || !e->lib->items[idx].prog) {
        return 0;
    }
    const tv_shader *s = &e->lib->items[idx];
    if (!e->preview.fbo) {
        if (tv_gl_target_create(&e->preview, TV_PREVIEW_W, TV_PREVIEW_H) != 0) {
            e->preview.fbo = 0;
            return 0;
        }
    }
    GLuint text_tex = s->meta.text ? player_text(e, &e->preview_pl, slot->text) : 0;
    if (!e->prev_tex) {
        e->prev_tex = e->targets[e->comp].tex; /* before the first frame: prev() reads black */
    }
    if (layer != e->preview_layer || column != e->preview_column || idx != e->preview_shader) {
        e->preview_layer = layer;
        e->preview_column = column;
        e->preview_shader = idx;
        e->preview_t0 = now;
    }
    bind_target(&e->preview);
    discard_target();
    glDisable(GL_BLEND);
    /* A feedback generator reads the last on-air composition through prev(): a harmless picture, and it needs
     * no second target. The preview never reads its own texture, so there is no feedback loop on the GPU. */
    run_shader(e, s, slot->params, text_tex, text_tex != 0, TV_PREVIEW_W, TV_PREVIEW_H, now - e->preview_t0, beat,
               TV_VID_STRAIGHT, 1.0f, 0, 1.0f);
    memset(e->text_info, 0, sizeof e->text_info);
    return e->preview.tex;
}

GLuint tv_engine_texture(const tv_engine *e)
{
    return e->targets[e->comp].tex;
}

int tv_engine_width(const tv_engine *e)
{
    return e->w;
}

int tv_engine_height(const tv_engine *e)
{
    return e->h;
}

void tv_engine_layer_status(const tv_engine *e, int layer, tv_layer_status *out)
{
    memset(out, 0, sizeof *out);
    if (layer < 0 || layer >= TV_LAYERS) {
        return;
    }
    const layer_rt *rt = &e->layers[layer];
    snprintf(out->error, sizeof out->error, "%s", rt->error);
    if (rt->cur.kind == P_CLIP) {
        const tv_clip_info *in = tv_clip_get_info(rt->cur.clip);
        out->playing = 1;
        out->is_clip = 1;
        out->gpu_decoded = in->gpu_decoded;
        out->width = in->width;
        out->height = in->height;
        out->fps = in->fps;
        snprintf(out->codec, sizeof out->codec, "%s", in->codec);
        if (!out->error[0]) {
            tv_clip_stats(rt->cur.clip, NULL, NULL, out->error, sizeof out->error);
        }
    } else if (rt->cur.kind == P_SOURCE) {
        const tv_shader *s = &e->lib->items[rt->cur.shader];
        out->playing = 1;
        out->width = (int)((float)e->w * s->meta.scale + 0.5f);
        out->height = (int)((float)e->h * s->meta.scale + 0.5f);
        snprintf(out->codec, sizeof out->codec, "shader");
        if (!out->error[0] && s->error[0]) {
            snprintf(out->error, sizeof out->error, "%.20s: %.120s", s->file, s->error);
        }
    }
}

int tv_engine_has_difference(const tv_engine *e)
{
    return e->diff_prog != 0;
}

void tv_engine_shift_time(tv_engine *e, double seconds)
{
    for (int i = 0; i < TV_LAYERS; i++) {
        e->layers[i].cur.t0 += seconds;
        e->layers[i].prev.t0 += seconds;
        e->layers[i].cur.sl.start += seconds;
        e->layers[i].prev.sl.start += seconds;
    }
}
