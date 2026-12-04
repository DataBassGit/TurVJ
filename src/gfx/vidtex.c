/* vidtex.c - see vidtex.h. */
#include "vidtex.h"

#include "xition_glsl.h"

#include <stdio.h>
#include <string.h>

/* Shared tail of every video shader: applies opacity and writes the colour in
 * the form the blend mode of the caller needs (see tv_vid_out in vidtex.h).
 * Video rows are stored top-first, GL textures are bottom-first: v is flipped. */
#define FS_HEAD                                                                                                        \
    "#version 300 es\n"                                                                                                \
    "precision highp float;\n"                                                                                         \
    "in vec2 uv; out vec4 o;\n"                                                                                        \
    "uniform sampler2D t0; uniform float opacity; uniform int outmode;\n"                                              \
    "uniform float u_aspect;\n" TV_XITION_GLSL                                                                         \
    "vec4 tv_final(vec3 rgb, float a0){ float a = a0*opacity*tv_xmask(uv);\n"                                          \
    "  if (outmode == 1) return vec4(1.0 - a + rgb*a, 1.0);\n"                                                         \
    "  if (outmode == 2) return vec4(rgb, a);\n"                                                                       \
    "  return vec4(rgb*a, a); }\n"

static const char *const FS_RGB = FS_HEAD "void main(){ vec4 c = texture(t0, vec2(uv.x, 1.0-uv.y));\n"
                                          "  o = tv_final(c.rgb, 1.0); }\n";

static const char *const FS_RGBA = FS_HEAD "void main(){ vec4 c = texture(t0, vec2(uv.x, 1.0-uv.y));\n"
                                           "  o = tv_final(c.rgb, c.a); }\n";

/* DXV with alpha: the colour is stored multiplied by alpha. */
static const char *const FS_RGBA_PM = FS_HEAD "void main(){ vec4 c = texture(t0, vec2(uv.x, 1.0-uv.y));\n"
                                              "  o = tv_final(c.a > 0.0 ? min(c.rgb / c.a, 1.0) : vec3(0.0), c.a); }\n";

/* Hap Q: scaled YCoCg stored in DXT5 (Co in r, Cg in g, scale in b, Y in a). */
static const char *const FS_YCOCG = FS_HEAD "void main(){ vec4 c = texture(t0, vec2(uv.x, 1.0-uv.y));\n"
                                            "  float scale = (c.b * (255.0/8.0)) + 1.0;\n"
                                            "  float co = (c.r - (0.5*256.0/255.0)) / scale;\n"
                                            "  float cg = (c.g - (0.5*256.0/255.0)) / scale;\n"
                                            "  float y = c.a;\n"
                                            "  o = tv_final(vec3(y+co-cg, y+cg, y-co-cg), 1.0); }\n";

/* yuv_off moves the stored range to zero; m is the YCbCr->RGB matrix. */
static const char *const FS_YUV =
    FS_HEAD "uniform sampler2D t1; uniform sampler2D t2;\n"
            "uniform vec3 yuv_off; uniform mat3 m;\n"
            "void main(){ vec2 p = vec2(uv.x, 1.0-uv.y);\n"
            "  vec3 yuv = vec3(texture(t0,p).r, texture(t1,p).r, texture(t2,p).r) - yuv_off;\n"
            "  o = tv_final(clamp(m*yuv, 0.0, 1.0), 1.0); }\n";

enum { P_RGB, P_RGBA, P_RGBA_PM, P_YCOCG, P_YUV, P_COUNT };
static GLuint progs[P_COUNT];
static GLint u_opacity[P_COUNT], u_outmode[P_COUNT], u_xmode[P_COUNT], u_xprog[P_COUNT], u_asp[P_COUNT];
static GLint u_yuv_off, u_m;

int tv_vidtex_init(char *err, int err_len)
{
    const char *src[P_COUNT] = {FS_RGB, FS_RGBA, FS_RGBA_PM, FS_YCOCG, FS_YUV};
    for (int i = 0; i < P_COUNT; i++) {
        char log[512];
        progs[i] = tv_gl_program(TV_GL_FULLSCREEN_VS, src[i], log, sizeof log);
        if (!progs[i]) {
            snprintf(err, (size_t)err_len, "video shader %d: %s", i, log);
            return -1;
        }
        glUseProgram(progs[i]);
        glUniform1i(glGetUniformLocation(progs[i], "t0"), 0);
        u_opacity[i] = glGetUniformLocation(progs[i], "opacity");
        u_outmode[i] = glGetUniformLocation(progs[i], "outmode");
        u_xmode[i] = glGetUniformLocation(progs[i], "tv_xmode");
        u_xprog[i] = glGetUniformLocation(progs[i], "tv_xprog");
        u_asp[i] = glGetUniformLocation(progs[i], "u_aspect");
    }
    glUseProgram(progs[P_YUV]);
    glUniform1i(glGetUniformLocation(progs[P_YUV], "t1"), 1);
    glUniform1i(glGetUniformLocation(progs[P_YUV], "t2"), 2);
    u_yuv_off = glGetUniformLocation(progs[P_YUV], "yuv_off");
    u_m = glGetUniformLocation(progs[P_YUV], "m");
    if (!tv_gl_has_extension("GL_EXT_texture_compression_s3tc")) {
        snprintf(err, (size_t)err_len, "GPU lacks S3TC textures: HAP clips will not show");
        return 1; /* not fatal: software-decoded clips still work */
    }
    return 0;
}

static void tex_params(void)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static void alloc_textures(tv_vidtex *vt, const tv_frame *f)
{
    tv_vidtex_free(vt);
    vt->fmt = f->fmt;
    vt->width = f->width;
    vt->height = f->height;
    if (f->fmt == TV_FRAME_YUV420) {
        int cw = (f->width + 1) / 2, ch = (f->height + 1) / 2;
        glGenTextures(3, vt->tex);
        for (int i = 0; i < 3; i++) {
            glBindTexture(GL_TEXTURE_2D, vt->tex[i]);
            glTexStorage2D(GL_TEXTURE_2D, 1, GL_R8, i ? cw : f->width, i ? ch : f->height);
            tex_params();
        }
    } else {
        glGenTextures(1, vt->tex);
        glBindTexture(GL_TEXTURE_2D, vt->tex[0]);
        glTexStorage2D(GL_TEXTURE_2D, 1, f->fmt == TV_FRAME_DXT1 ? TV_GL_DXT1 : TV_GL_DXT5, f->width, f->height);
        tex_params();
    }
}

void tv_vidtex_upload(tv_vidtex *vt, const tv_frame *f)
{
    if (!f || f->fmt == TV_FRAME_NONE) {
        return;
    }
    if (vt->fmt != f->fmt || vt->width != f->width || vt->height != f->height) {
        alloc_textures(vt, f);
    }
    vt->full_range = f->full_range;
    vt->bt709 = f->bt709;
    if (f->fmt == TV_FRAME_YUV420) {
        int w = f->width, h = f->height;
        int cw = (w + 1) / 2, ch = (h + 1) / 2;
        const uint8_t *p = f->data;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glBindTexture(GL_TEXTURE_2D, vt->tex[0]);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED, GL_UNSIGNED_BYTE, p);
        p += (size_t)w * (size_t)h;
        glBindTexture(GL_TEXTURE_2D, vt->tex[1]);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, cw, ch, GL_RED, GL_UNSIGNED_BYTE, p);
        p += (size_t)cw * (size_t)ch;
        glBindTexture(GL_TEXTURE_2D, vt->tex[2]);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, cw, ch, GL_RED, GL_UNSIGNED_BYTE, p);
    } else {
        glBindTexture(GL_TEXTURE_2D, vt->tex[0]);
        glCompressedTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, f->width, f->height,
                                  f->fmt == TV_FRAME_DXT1 ? TV_GL_DXT1 : TV_GL_DXT5, (GLsizei)f->size, f->data);
    }
    vt->has_frame = 1;
}

void tv_vidtex_draw(const tv_vidtex *vt, float opacity, tv_vid_out out)
{
    tv_vidtex_draw_x(vt, opacity, out, 0, 1.0f, 1.0f);
}

void tv_vidtex_draw_x(const tv_vidtex *vt, float opacity, tv_vid_out out, int xmode, float xprog, float aspect)
{
    if (!vt->has_frame) {
        return;
    }
    int p = vt->fmt == TV_FRAME_YUV420        ? P_YUV
            : vt->fmt == TV_FRAME_YCOCG_DXT5  ? P_YCOCG
            : vt->fmt == TV_FRAME_DXT5        ? P_RGBA
            : vt->fmt == TV_FRAME_DXT5_PREMUL ? P_RGBA_PM
                                              : P_RGB;
    glUseProgram(progs[p]);
    glUniform1f(u_opacity[p], opacity);
    glUniform1i(u_outmode[p], (int)out);
    glUniform1i(u_xmode[p], xmode);
    glUniform1f(u_xprog[p], xprog);
    if (xmode != 0) {
        glUniform1f(u_asp[p], aspect);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, vt->tex[0]);
    if (p == P_YUV) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, vt->tex[1]);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, vt->tex[2]);
        glActiveTexture(GL_TEXTURE0);
        /* Column-major matrices: columns are the Y, Cb, Cr contributions. */
        float ys = vt->full_range ? 1.0f : 255.0f / 219.0f;
        float cs = vt->full_range ? 1.0f : 255.0f / 224.0f;
        float kr_v = vt->bt709 ? 1.5748f : 1.402f;
        float kg_u = vt->bt709 ? -0.1873f : -0.3441f;
        float kg_v = vt->bt709 ? -0.4681f : -0.7141f;
        float kb_u = vt->bt709 ? 1.8556f : 1.772f;
        float m[9] = {ys, ys, ys, 0.0f, kg_u * cs, kb_u * cs, kr_v * cs, kg_v * cs, 0.0f};
        glUniformMatrix3fv(u_m, 1, GL_FALSE, m);
        glUniform3f(u_yuv_off, vt->full_range ? 0.0f : 16.0f / 255.0f, 128.0f / 255.0f, 128.0f / 255.0f);
    }
    tv_gl_quad_draw();
}

void tv_vidtex_free(tv_vidtex *vt)
{
    if (vt->tex[0]) {
        glDeleteTextures(vt->fmt == TV_FRAME_YUV420 ? 3 : 1, vt->tex);
    }
    memset(vt, 0, sizeof *vt);
}
