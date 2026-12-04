/* shader_meta.c - see shader_meta.h. */
#include "shader_meta.h"

#include "../gfx/xition_glsl.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Everything a shader file can rely on. Kept in one place so docs/SHADERS.md
 * and this preamble can be compared line by line. */
static const char *const PREAMBLE =
    "#version 300 es\n"
    "precision highp float;\n"
    "precision mediump sampler2D;\n"
    "in vec2 uv;\n"
    "out vec4 tv_out_color;\n"
    "uniform float u_time;\n"   /* seconds: since the app started (effects), since trigger (sources) */
    "uniform float u_beat;\n"   /* beats since tempo start; fract() = phase */
    "uniform vec2 u_res;\n"     /* size of the render target in pixels */
    "uniform float u_aspect;\n" /* width / height of the composition */
    "uniform vec4 u_p;\n"       /* declared parameters 1-4, in order */
    "uniform vec4 u_q;\n"       /* declared parameters 5-8 */
    "uniform sampler2D u_noise;\n"
    "uniform sampler2D u_tex;\n"
    "uniform sampler2D u_prev;\n" /* the previous finished frame of the composition */
    "uniform vec4 u_text;\n"      /* @text sources: text picture width, height (pixels), lines, characters */
    /* Set by the engine, not for shader authors: */
    "uniform float tv_flip;\n"  /* 1 = input is a video texture (first row on top) */
    "uniform float tv_gain;\n"  /* layer gain when this pass blends into the composition */
    "uniform int tv_outmode;\n" /* colour form for the blend mode, see gfx/vidtex.h */
    "vec4 noise(vec2 p){ return texture(u_noise, p); }\n"
    "vec4 prev(vec2 p){ return texture(u_prev, p); }\n"
    "vec4 src(vec2 p){ return texture(u_tex, vec2(p.x, mix(p.y, 1.0 - p.y, tv_flip))); }\n";

/* @prepare: five values computed once per frame in the vertex stage. */
static const char *const FS_FRAME_IN = "flat in vec4 k0;\nflat in vec4 k1;\nflat in vec4 k2;\nflat in vec4 k3;\n"
                                       "flat in vec4 k4;\n";

static const char *const VS_PREAMBLE =
    "#version 300 es\n"
    "#define TV_VERTEX 1\n"
    "precision highp float;\n"
    "precision mediump sampler2D;\n"
    "layout(location=0) in vec2 a_pos;\n"
    "out vec2 uv;\n"
    "flat out vec4 k0;\nflat out vec4 k1;\nflat out vec4 k2;\nflat out vec4 k3;\nflat out vec4 k4;\n"
    "uniform float u_time;\n"
    "uniform float u_beat;\n"
    "uniform vec2 u_res;\n"
    "uniform float u_aspect;\n"
    "uniform vec4 u_p;\n"
    "uniform vec4 u_q;\n"
    "uniform vec4 u_text;\n"
    "uniform sampler2D u_noise;\n"
    "vec4 noise(vec2 p){ return textureLod(u_noise, p, 0.0); }\n";

static const char *const VS_POSTAMBLE =
    "\nvoid main(){ uv = a_pos*0.5+0.5; gl_Position = vec4(a_pos,0.0,1.0);\n"
    "  k0 = vec4(0.0); k1 = vec4(0.0); k2 = vec4(0.0); k3 = vec4(0.0); k4 = vec4(0.0); prepare(); }\n";

/* The last pass of a layer writes straight into the composition, so it must
 * apply the gain, the transition mask and the colour form itself; intermediate
 * passes use mode 2. The mask comes after the user's code, so the line numbers
 * of its error messages stay what they were. */
static const char *const POSTAMBLE =
    "\n" TV_XITION_GLSL "void main(){ vec4 c = render(uv); float a = c.a * tv_gain * tv_xmask(uv);\n"
    "  if (tv_outmode == 2) tv_out_color = c;\n"
    "  else if (tv_outmode == 1) tv_out_color = vec4(1.0 - a + c.rgb * a, 1.0);\n"
    "  else tv_out_color = vec4(c.rgb * a, a); }\n";

static void set_err(char *err, size_t err_len, int line, const char *msg)
{
    if (err && err_len) {
        snprintf(err, err_len, "line %d: %s", line, msg);
    }
}

static const char *skip_ws(const char *p)
{
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    return p;
}

/* Copies one whitespace-delimited word; returns the position after it. */
static const char *word(const char *p, char *out, size_t cap)
{
    size_t n = 0;
    p = skip_ws(p);
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        if (n + 1 < cap) {
            out[n++] = *p;
        }
        p++;
    }
    out[n] = 0;
    return p;
}

/* Copies the rest of the line, trimmed. */
static void rest(const char *p, char *out, size_t cap)
{
    size_t n = 0;
    p = skip_ws(p);
    while (*p && *p != '\r' && *p != '\n') {
        if (n + 1 < cap) {
            out[n++] = *p;
        }
        p++;
    }
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '\t')) {
        n--;
    }
    out[n] = 0;
}

static int is_identifier(const char *s)
{
    if (!(isalpha((unsigned char)s[0]) || s[0] == '_')) {
        return 0;
    }
    for (const char *p = s; *p; p++) {
        if (!(isalnum((unsigned char)*p) || *p == '_')) {
            return 0;
        }
    }
    return 1;
}

static int number(const char *s, float *out)
{
    char *end;
    if (!s[0]) {
        return 0;
    }
    double v = strtod(s, &end);
    if (*end != 0) {
        return 0;
    }
    *out = (float)v;
    return 1;
}

int tv_shader_meta_parse(const char *text, const char *fallback_name, tv_shader_meta *m, char *err, size_t err_len)
{
    memset(m, 0, sizeof *m);
    snprintf(m->name, sizeof m->name, "%s", fallback_name ? fallback_name : "shader");
    m->type = TV_SHADER_SOURCE;
    m->scale = 1.0f;

    int line = 0;
    const char *p = text;
    while (*p) {
        line++;
        const char *eol = strchr(p, '\n');
        const char *s = skip_ws(p);
        if (s[0] == '/' && s[1] == '/') {
            s = skip_ws(s + 2);
            if (s[0] == '@') {
                char key[16], a[32], b[32], c[32], d[32];
                s = word(s + 1, key, sizeof key);
                if (!strcmp(key, "name")) {
                    rest(s, m->name, sizeof m->name);
                    if (!m->name[0]) {
                        set_err(err, err_len, line, "@name needs a name");
                        return -1;
                    }
                } else if (!strcmp(key, "type")) {
                    word(s, a, sizeof a);
                    if (!strcmp(a, "source")) {
                        m->type = TV_SHADER_SOURCE;
                    } else if (!strcmp(a, "effect")) {
                        m->type = TV_SHADER_EFFECT;
                    } else {
                        set_err(err, err_len, line, "@type must be 'source' or 'effect'");
                        return -1;
                    }
                } else if (!strcmp(key, "scale")) {
                    word(s, a, sizeof a);
                    if (!number(a, &m->scale) || !(m->scale >= 0.125f && m->scale <= 1.0f)) {
                        set_err(err, err_len, line, "@scale must be a number from 0.125 to 1");
                        return -1;
                    }
                } else if (!strcmp(key, "filter")) {
                    word(s, a, sizeof a);
                    if (!strcmp(a, "nearest")) {
                        m->nearest = 1;
                    } else if (!strcmp(a, "linear")) {
                        m->nearest = 0;
                    } else {
                        set_err(err, err_len, line, "@filter must be 'nearest' or 'linear'");
                        return -1;
                    }
                } else if (!strcmp(key, "text")) {
                    m->text = 1;
                } else if (!strcmp(key, "prepare")) {
                    m->prepare = 1;
                } else if (!strcmp(key, "param")) {
                    if (m->n_params >= TV_SHADER_MAX_PARAMS) {
                        set_err(err, err_len, line, "more than 8 @param lines");
                        return -1;
                    }
                    tv_shader_param *q = &m->params[m->n_params];
                    s = word(s, a, sizeof a);
                    s = word(s, b, sizeof b);
                    s = word(s, c, sizeof c);
                    s = word(s, d, sizeof d);
                    if (!is_identifier(a) || strlen(a) >= sizeof q->name) {
                        set_err(err, err_len, line, "@param name must be a short identifier");
                        return -1;
                    }
                    if (!number(b, &q->min) || !number(c, &q->max) || !number(d, &q->def)) {
                        set_err(err, err_len, line, "@param needs: name min max default");
                        return -1;
                    }
                    if (!(q->min < q->max) || !(q->def >= q->min && q->def <= q->max)) {
                        set_err(err, err_len, line, "@param needs min < max and min <= default <= max");
                        return -1;
                    }
                    for (int i = 0; i < m->n_params; i++) {
                        if (!strcmp(m->params[i].name, a)) {
                            set_err(err, err_len, line, "@param name used twice");
                            return -1;
                        }
                    }
                    snprintf(q->name, sizeof q->name, "%s", a);
                    rest(s, q->label, sizeof q->label);
                    if (!q->label[0]) {
                        snprintf(q->label, sizeof q->label, "%s", a);
                    }
                    m->n_params++;
                } else {
                    set_err(err, err_len, line, "unknown @ line (name, type, scale, filter, text, prepare, param)");
                    return -1;
                }
            }
        } else if (s[0] != '\r' && s[0] != '\n' && s[0] != 0) {
            break; /* first line of code ends the header */
        }
        if (!eol) {
            break;
        }
        p = eol + 1;
    }
    return 0;
}

/* head + one #define per parameter + "#line 1" + the file + tail. */
static size_t build(const tv_shader_meta *m, const char *head, const char *head2, const char *text, const char *tail,
                    char *out, size_t out_cap)
{
    static const char comp[4] = {'x', 'y', 'z', 'w'};
    size_t n = 0;
    int w = snprintf(out, out_cap, "%s%s", head, head2);
    if (w < 0 || (size_t)w >= out_cap) {
        return 0;
    }
    n = (size_t)w;
    for (int i = 0; i < m->n_params; i++) {
        w = snprintf(out + n, out_cap - n, "#define %s (u_%c.%c)\n", m->params[i].name, i < 4 ? 'p' : 'q', comp[i % 4]);
        if (w < 0 || (size_t)w >= out_cap - n) {
            return 0;
        }
        n += (size_t)w;
    }
    w = snprintf(out + n, out_cap - n, "#line 1\n%s%s", text, tail);
    if (w < 0 || (size_t)w >= out_cap - n) {
        return 0;
    }
    return n + (size_t)w;
}

size_t tv_shader_build_fragment(const tv_shader_meta *m, const char *text, char *out, size_t out_cap)
{
    return build(m, PREAMBLE, m->prepare ? FS_FRAME_IN : "", text, POSTAMBLE, out, out_cap);
}

size_t tv_shader_build_vertex(const tv_shader_meta *m, const char *text, char *out, size_t out_cap)
{
    return build(m, VS_PREAMBLE, "", text, VS_POSTAMBLE, out, out_cap);
}

float tv_shader_param_value(const tv_shader_param *p, float t)
{
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    return p->min + (p->max - p->min) * t;
}

float tv_shader_param_normalised(const tv_shader_param *p, float v)
{
    float t = (v - p->min) / (p->max - p->min);
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}
