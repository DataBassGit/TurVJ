/* draw.c - see draw.h. */
#include "draw.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ATLAS_W 1024
#define ATLAS_H 1024
#define BASE_FIRST 0x20
#define BASE_LAST 0x17F
#define BASE_COUNT (BASE_LAST - BASE_FIRST + 1)
#define MAX_QUADS 4096

/* Symbols used by the UI outside the Latin ranges. */
static const uint32_t EXTRA[] = {0x2190, 0x2191, 0x2192, 0x2193, 0x25A0, 0x25B6,
                                 0x25CF, 0x2022, 0x2026, 0x2713, 0x00D7};
#define EXTRA_COUNT ((int)(sizeof EXTRA / sizeof EXTRA[0]))
#define GLYPH_COUNT (BASE_COUNT + EXTRA_COUNT)

typedef struct {
    float u0, v0, u1, v1; /* atlas coordinates */
    float w, h;           /* bitmap size in pixels */
    float bx, by;         /* bitmap offset from the pen (by = distance above baseline) */
    float advance;
    int present;
} glyph;

typedef struct {
    glyph g[GLYPH_COUNT];
    float ascent, line_height;
} font_data;

typedef struct {
    float x, y, u, v;
    uint8_t r, g, b, a;
} vertex;

static const int FONT_PX[TV_FONT_COUNT] = {13, 16, 16, 26};
static const int FONT_IS_BOLD[TV_FONT_COUNT] = {0, 0, 1, 1};

static font_data fonts[TV_FONT_COUNT];
static GLuint atlas_tex, batch_prog, blit_prog, vao, vbo;
static GLint u_batch_size, u_blit_rect, u_blit_flip;
static vertex *verts;
static int n_verts;
static int view_w, view_h;

static const char *const BATCH_VS = "#version 300 es\n"
                                    "layout(location=0) in vec2 a_pos; layout(location=1) in vec2 a_uv;\n"
                                    "layout(location=2) in vec4 a_col;\n"
                                    "uniform vec2 size; out vec2 uv; out vec4 col;\n"
                                    "void main(){ uv=a_uv; col=a_col;\n"
                                    "  gl_Position=vec4(a_pos.x/size.x*2.0-1.0, 1.0-a_pos.y/size.y*2.0, 0.0, 1.0); }\n";
static const char *const BATCH_FS = "#version 300 es\n"
                                    "precision highp float;\n"
                                    "in vec2 uv; in vec4 col; out vec4 o; uniform sampler2D atlas;\n"
                                    "void main(){ o = vec4(col.rgb, col.a * texture(atlas, uv).r); }\n";
/* rect = x0,y0,x1,y1 in clip space. */
static const char *const BLIT_VS =
    "#version 300 es\n"
    "layout(location=0) in vec2 a_pos; uniform vec4 rect; uniform float flip; out vec2 uv;\n"
    "void main(){ vec2 t=a_pos*0.5+0.5; uv=vec2(t.x, mix(t.y, 1.0-t.y, flip));\n"
    "  gl_Position=vec4(mix(rect.xy, rect.zw, t), 0.0, 1.0); }\n";
static const char *const BLIT_FS = "#version 300 es\n"
                                   "precision highp float;\n"
                                   "in vec2 uv; out vec4 o; uniform sampler2D tex;\n"
                                   "void main(){ o = vec4(texture(tex, uv).rgb, 1.0); }\n";

static int glyph_index(uint32_t cp)
{
    if (cp >= BASE_FIRST && cp <= BASE_LAST) {
        return (int)(cp - BASE_FIRST);
    }
    for (int i = 0; i < EXTRA_COUNT; i++) {
        if (EXTRA[i] == cp) {
            return BASE_COUNT + i;
        }
    }
    return '?' - BASE_FIRST;
}

static uint32_t glyph_codepoint(int index)
{
    return index < BASE_COUNT ? (uint32_t)(BASE_FIRST + index) : EXTRA[index - BASE_COUNT];
}

/* Decodes one UTF-8 sequence; malformed bytes come out as U+FFFD ('?' on screen). */
static uint32_t utf8_next(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    uint32_t cp;
    int extra;
    if (p[0] < 0x80) {
        cp = p[0];
        extra = 0;
    } else if ((p[0] & 0xE0) == 0xC0) {
        cp = p[0] & 0x1F;
        extra = 1;
    } else if ((p[0] & 0xF0) == 0xE0) {
        cp = p[0] & 0x0F;
        extra = 2;
    } else if ((p[0] & 0xF8) == 0xF0) {
        cp = p[0] & 0x07;
        extra = 3;
    } else {
        *s += 1;
        return 0xFFFD;
    }
    for (int i = 1; i <= extra; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            *s += i;
            return 0xFFFD;
        }
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    *s += extra + 1;
    return cp;
}

int tv_draw_init(const char *font_regular, const char *font_bold, char *err, int err_len)
{
    FT_Library ft;
    if (FT_Init_FreeType(&ft)) {
        snprintf(err, (size_t)err_len, "FreeType init failed");
        return -1;
    }
    uint8_t *atlas = calloc(ATLAS_W, ATLAS_H);
    verts = malloc(sizeof(vertex) * MAX_QUADS * 6);
    if (!atlas || !verts) {
        snprintf(err, (size_t)err_len, "out of memory");
        return -1;
    }
    /* A 2x2 white block at the origin: rectangles sample it. */
    atlas[0] = atlas[1] = atlas[ATLAS_W] = atlas[ATLAS_W + 1] = 255;
    int pen_x = 4, pen_y = 0, row_h = 0;

    for (int f = 0; f < TV_FONT_COUNT; f++) {
        FT_Face face;
        const char *path = FONT_IS_BOLD[f] ? font_bold : font_regular;
        if (FT_New_Face(ft, path, 0, &face)) {
            snprintf(err, (size_t)err_len, "cannot load font %s", path);
            free(atlas);
            return -1;
        }
        FT_Set_Pixel_Sizes(face, 0, (FT_UInt)FONT_PX[f]);
        fonts[f].ascent = (float)(face->size->metrics.ascender >> 6);
        fonts[f].line_height = (float)(face->size->metrics.height >> 6);
        for (int i = 0; i < GLYPH_COUNT; i++) {
            glyph *g = &fonts[f].g[i];
            FT_UInt gi = FT_Get_Char_Index(face, glyph_codepoint(i));
            if (gi == 0 || FT_Load_Glyph(face, gi, FT_LOAD_RENDER)) {
                continue;
            }
            FT_GlyphSlot s = face->glyph;
            int bw = (int)s->bitmap.width, bh = (int)s->bitmap.rows;
            if (pen_x + bw + 1 > ATLAS_W) {
                pen_x = 0;
                pen_y += row_h + 1;
                row_h = 0;
            }
            if (pen_y + bh + 1 > ATLAS_H) {
                break; /* atlas full: remaining glyphs stay absent */
            }
            for (int y = 0; y < bh; y++) {
                memcpy(atlas + (size_t)(pen_y + y) * ATLAS_W + pen_x, s->bitmap.buffer + (ptrdiff_t)y * s->bitmap.pitch,
                       (size_t)bw);
            }
            g->u0 = (float)pen_x / ATLAS_W;
            g->v0 = (float)pen_y / ATLAS_H;
            g->u1 = (float)(pen_x + bw) / ATLAS_W;
            g->v1 = (float)(pen_y + bh) / ATLAS_H;
            g->w = (float)bw;
            g->h = (float)bh;
            g->bx = (float)s->bitmap_left;
            g->by = (float)s->bitmap_top;
            g->advance = (float)(s->advance.x >> 6);
            g->present = 1;
            pen_x += bw + 1;
            if (bh > row_h) {
                row_h = bh;
            }
        }
        FT_Done_Face(face);
    }
    FT_Done_FreeType(ft);

    glGenTextures(1, &atlas_tex);
    glBindTexture(GL_TEXTURE_2D, atlas_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS_W, ATLAS_H, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    free(atlas);

    char log[512];
    batch_prog = tv_gl_program(BATCH_VS, BATCH_FS, log, sizeof log);
    blit_prog = batch_prog ? tv_gl_program(BLIT_VS, BLIT_FS, log, sizeof log) : 0;
    if (!batch_prog || !blit_prog) {
        snprintf(err, (size_t)err_len, "UI shader: %s", log);
        return -1;
    }
    u_batch_size = glGetUniformLocation(batch_prog, "size");
    u_blit_rect = glGetUniformLocation(blit_prog, "rect");
    u_blit_flip = glGetUniformLocation(blit_prog, "flip");

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(vertex) * MAX_QUADS * 6), NULL, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(vertex), (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(vertex), (void *)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(vertex), (void *)(4 * sizeof(float)));
    glBindVertexArray(0);
    return 0;
}

/* Textured quads drawn between runs of batched geometry. Everything is
 * replayed in order by tv_draw_end(), after ONE vertex upload per frame:
 * updating a vertex buffer that a queued draw still uses makes the Panfrost
 * driver wait for the GPU (measured: 8 ms per frame on the RG35XX Plus). */
#define MAX_CMDS 64
typedef struct {
    int first_vert; /* batched vertices before this command are drawn first */
    GLuint tex;
    float rect[4];
    float flip;
} tex_cmd;
static tex_cmd cmds[MAX_CMDS];
static int n_cmds;

static void draw_range(int first, int count)
{
    if (count <= 0) {
        return;
    }
    glEnable(GL_BLEND);
    glUseProgram(batch_prog);
    glUniform2f(u_batch_size, (float)view_w, (float)view_h);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas_tex);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, first, count);
}

static void flush(void)
{
    if (n_verts > 0) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        /* Re-specifying the store orphans the old one, so the driver never has to wait for the GPU. */
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(vertex) * (size_t)n_verts), verts, GL_STREAM_DRAW);
    }
    int done = 0;
    for (int i = 0; i < n_cmds; i++) {
        draw_range(done, cmds[i].first_vert - done);
        done = cmds[i].first_vert;
        glDisable(GL_BLEND);
        glUseProgram(blit_prog);
        glUniform4fv(u_blit_rect, 1, cmds[i].rect);
        glUniform1f(u_blit_flip, cmds[i].flip);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, cmds[i].tex);
        tv_gl_quad_draw();
    }
    draw_range(done, n_verts - done);
    n_verts = 0;
    n_cmds = 0;
}

static void quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t rgba)
{
    if (n_verts + 6 > MAX_QUADS * 6) {
        return; /* batch full: drop the quad rather than stall on a mid-frame flush */
    }
    uint8_t r = (uint8_t)(rgba >> 24), g = (uint8_t)(rgba >> 16), b = (uint8_t)(rgba >> 8), a = (uint8_t)rgba;
    vertex q[6] = {{x0, y0, u0, v0, r, g, b, a}, {x1, y0, u1, v0, r, g, b, a}, {x0, y1, u0, v1, r, g, b, a},
                   {x1, y0, u1, v0, r, g, b, a}, {x1, y1, u1, v1, r, g, b, a}, {x0, y1, u0, v1, r, g, b, a}};
    memcpy(verts + n_verts, q, sizeof q);
    n_verts += 6;
}

void tv_draw_begin(int width, int height)
{
    view_w = width;
    view_h = height;
    n_verts = 0;
    n_cmds = 0;
    glViewport(0, 0, width, height);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void tv_draw_rect(float x, float y, float w, float h, uint32_t rgba)
{
    const float c = 0.5f / ATLAS_W; /* centre of the white block */
    quad(x, y, x + w, y + h, c, c, c, c, rgba);
}

void tv_draw_frame(float x, float y, float w, float h, float t, uint32_t rgba)
{
    tv_draw_rect(x, y, w, t, rgba);
    tv_draw_rect(x, y + h - t, w, t, rgba);
    tv_draw_rect(x, y + t, t, h - 2 * t, rgba);
    tv_draw_rect(x + w - t, y + t, t, h - 2 * t, rgba);
}

float tv_draw_text(tv_font font, float x, float y, const char *utf8, uint32_t rgba)
{
    const font_data *fd = &fonts[font];
    float base = y + fd->ascent;
    while (*utf8) {
        const glyph *g = &fd->g[glyph_index(utf8_next(&utf8))];
        if (!g->present) {
            g = &fd->g['?' - BASE_FIRST];
        }
        if (g->w > 0) {
            float gx = x + g->bx, gy = base - g->by;
            quad(gx, gy, gx + g->w, gy + g->h, g->u0, g->v0, g->u1, g->v1, rgba);
        }
        x += g->advance;
    }
    return x;
}

float tv_draw_text_width(tv_font font, const char *utf8)
{
    const font_data *fd = &fonts[font];
    float w = 0;
    while (*utf8) {
        const glyph *g = &fd->g[glyph_index(utf8_next(&utf8))];
        if (!g->present) {
            g = &fd->g['?' - BASE_FIRST];
        }
        w += g->advance;
    }
    return w;
}

float tv_draw_line_height(tv_font font)
{
    return fonts[font].line_height;
}

void tv_draw_texture(GLuint tex, float x, float y, float w, float h, int flip_y)
{
    if (n_cmds >= MAX_CMDS) {
        return;
    }
    tex_cmd *c = &cmds[n_cmds++];
    c->first_vert = n_verts;
    c->tex = tex;
    c->rect[0] = x / (float)view_w * 2.0f - 1.0f;
    c->rect[1] = 1.0f - (y + h) / (float)view_h * 2.0f;
    c->rect[2] = (x + w) / (float)view_w * 2.0f - 1.0f;
    c->rect[3] = 1.0f - y / (float)view_h * 2.0f;
    c->flip = flip_y ? 1.0f : 0.0f;
}

void tv_draw_end(void)
{
    flush();
    glDisable(GL_BLEND);
}
