/* textgen.c - see textgen.h. */
#include "textgen.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FONT_PX 150    /* nominal size; reduced for long texts */
#define MAX_WIDTH 2048 /* widest texture: longer texts get a smaller size */
#define MARGIN 12
#define MAX_CHARS 128

static FT_Library g_ft;
static FT_Face g_face;

int tv_textgen_init(const char *font_path, char *err, int err_len)
{
    if (g_face) {
        return 0;
    }
    if (FT_Init_FreeType(&g_ft)) {
        snprintf(err, (size_t)err_len, "text generator: FreeType does not start");
        return -1;
    }
    if (FT_New_Face(g_ft, font_path, 0, &g_face)) {
        snprintf(err, (size_t)err_len, "text generator: cannot load font %s", font_path);
        g_face = NULL;
        return -1;
    }
    return 0;
}

/* Decodes one UTF-8 character; returns the bytes used (at least 1). */
static int utf8_next(const unsigned char *s, uint32_t *cp)
{
    if (s[0] < 0x80) {
        *cp = s[0];
        return 1;
    }
    if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        *cp = ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        return 2;
    }
    if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *cp = ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        return 3;
    }
    if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
        *cp = '?';
        return 4;
    }
    *cp = '?';
    return 1;
}

typedef struct {
    uint32_t cp[MAX_CHARS];
    int n;
    int width; /* advance sum in pixels at the current size */
} line;

static int split_lines(const char *utf8, line *lines)
{
    int n = 1;
    memset(lines, 0, sizeof(line) * TV_TEXTGEN_LINES);
    for (const unsigned char *p = (const unsigned char *)utf8; *p;) {
        uint32_t cp;
        p += utf8_next(p, &cp);
        if (cp == '|' && n < TV_TEXTGEN_LINES) {
            n++;
        } else if (cp >= 0x20 && lines[n - 1].n < MAX_CHARS) {
            lines[n - 1].cp[lines[n - 1].n++] = cp;
        }
    }
    return n;
}

static int measure(line *lines, int n, int px)
{
    int widest = 0;
    FT_Set_Pixel_Sizes(g_face, 0, (FT_UInt)px);
    for (int i = 0; i < n; i++) {
        long w = 0;
        for (int k = 0; k < lines[i].n; k++) {
            FT_UInt gi = FT_Get_Char_Index(g_face, lines[i].cp[k]);
            if (gi && !FT_Load_Glyph(g_face, gi, FT_LOAD_DEFAULT)) {
                w += g_face->glyph->advance.x >> 6;
            }
        }
        lines[i].width = (int)w;
        if (lines[i].width > widest) {
            widest = lines[i].width;
        }
    }
    return widest;
}

int tv_textgen_render(tv_textgen *t, const char *utf8)
{
    static line lines[TV_TEXTGEN_LINES];
    if (!g_face) {
        return -1;
    }
    int n = split_lines(utf8 ? utf8 : "", lines);
    int px = FONT_PX;
    int widest = measure(lines, n, px);
    if (widest > MAX_WIDTH - 2 * MARGIN) {
        px = (int)((long)px * (MAX_WIDTH - 2 * MARGIN) / widest);
        if (px < 16) {
            px = 16;
        }
        widest = measure(lines, n, px);
    }
    int ascent = (int)(g_face->size->metrics.ascender >> 6);
    int line_h = (int)(g_face->size->metrics.height >> 6);
    int w = widest + 2 * MARGIN, h = n * line_h + 2 * MARGIN;
    if (w < 16) {
        w = 16;
    }
    if (w > MAX_WIDTH) {
        w = MAX_WIDTH;
    }
    uint8_t *px_buf = calloc((size_t)w, (size_t)h);
    if (!px_buf) {
        return -1;
    }
    int chars = 0;
    for (int i = 0; i < n; i++) {
        int pen = (w - lines[i].width) / 2;
        int base = MARGIN + i * line_h + ascent;
        if (lines[i].n > chars) {
            chars = lines[i].n;
        }
        for (int k = 0; k < lines[i].n; k++) {
            FT_UInt gi = FT_Get_Char_Index(g_face, lines[i].cp[k]);
            if (!gi || FT_Load_Glyph(g_face, gi, FT_LOAD_RENDER)) {
                continue;
            }
            const FT_GlyphSlot g = g_face->glyph;
            for (int y = 0; y < (int)g->bitmap.rows; y++) {
                int dy = base - g->bitmap_top + y;
                if (dy < 0 || dy >= h) {
                    continue;
                }
                for (int x = 0; x < (int)g->bitmap.width; x++) {
                    int dx = pen + g->bitmap_left + x;
                    if (dx < 0 || dx >= w) {
                        continue;
                    }
                    uint8_t v = g->bitmap.buffer[y * g->bitmap.pitch + x];
                    uint8_t *d = &px_buf[(size_t)dy * (size_t)w + (size_t)dx];
                    if (v > *d) {
                        *d = v;
                    }
                }
            }
            pen += (int)(g->advance.x >> 6);
        }
    }
    if (!t->tex) {
        glGenTextures(1, &t->tex);
    }
    glBindTexture(GL_TEXTURE_2D, t->tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, px_buf);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    free(px_buf);
    t->width = w;
    t->height = h;
    t->lines = n;
    t->chars = chars;
    return 0;
}

void tv_textgen_free(tv_textgen *t)
{
    if (t->tex) {
        glDeleteTextures(1, &t->tex);
    }
    memset(t, 0, sizeof *t);
}
