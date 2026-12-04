/* dxv.c - see dxv.h.
 *
 * The packing works on 32-bit words of the texture. A stream of 2-bit codes
 * (sixteen of them in each 32-bit word of the input) says for every word, or
 * pair of words, whether it is new (taken from the input) or a repeat of a
 * word written earlier, at one of three kinds of distance. A DXT block is two
 * words (DXT1) or four (DXT5), so "the same place one block back" is the
 * cheapest repeat.
 */
#include "dxv.h"

#include <string.h>

#define HEADER_LEN 12

/* The input, read front to back. Reading past the end gives zeros and sets
 * `bad`; the callers check it once per step instead of before every byte. */
typedef struct {
    const uint8_t *p;
    size_t n, i;
    int bad;
} reader;

static unsigned get8(reader *r)
{
    if (r->i >= r->n) {
        r->bad = 1;
        return 0;
    }
    return r->p[r->i++];
}

static unsigned get16(reader *r)
{
    unsigned lo = get8(r);
    return lo | get8(r) << 8;
}

static uint32_t get32(reader *r)
{
    uint32_t lo = get16(r);
    return lo | (uint32_t)get16(r) << 16;
}

/* The 2-bit codes: sixteen per 32-bit input word, lowest bits first. */
typedef struct {
    uint32_t value;
    int left;
} codes;

static unsigned next_code(reader *r, codes *c)
{
    if (c->left == 0) {
        c->value = get32(r);
        c->left = 16;
    }
    unsigned code = c->value & 3u;
    c->value >>= 2;
    c->left--;
    return code;
}

/* The output: `pos` words written out of `n`. */
typedef struct {
    uint8_t *p;
    size_t n, pos;
} writer;

/* One new word from the input. The caller has made sure there is room. */
static void put_new(writer *w, reader *r)
{
    uint8_t *d = w->p + 4 * w->pos;
    if (r->n - r->i < 4) {
        r->bad = 1;
        r->i = r->n;
        memset(d, 0, 4);
    } else {
        memcpy(d, r->p + r->i, 4);
        r->i += 4;
    }
    w->pos++;
}

/* Repeats the word `back` words before the write position. The caller has
 * made sure that 1 <= back <= pos and that there is room. */
static void put_repeat(writer *w, size_t back)
{
    memcpy(w->p + 4 * w->pos, w->p + 4 * (w->pos - back), 4);
    w->pos++;
}

/* Reads a code and, for a repeat, the distance that goes with it:
 *   0  a new word
 *   1  one block back
 *   2  (next byte + 2) blocks back
 *   3  (next 16 bits + 0x102) blocks back
 * `block` is the number of words in a block. Returns the code, or -1 if the
 * distance reaches before the start of the texture or the input ran out. */
static int read_step(reader *r, codes *c, const writer *w, size_t block, size_t *back)
{
    unsigned code = next_code(r, c);
    switch (code) {
    case 1:
        *back = block;
        break;
    case 2:
        *back = ((size_t)get8(r) + 2) * block;
        break;
    case 3:
        *back = ((size_t)get16(r) + 0x102) * block;
        break;
    default:
        *back = 0;
        break;
    }
    if (r->bad || *back > w->pos) {
        return -1;
    }
    return (int)code;
}

/* Two words: either both repeated from one distance, or each one on its own
 * (new or repeated). This is a whole DXT1 block, or the colour half of a DXT5
 * block. Needs room for two words. Returns 0, or -1 on corrupt input. */
static int two_words(reader *r, codes *c, writer *w, size_t block)
{
    size_t back;
    int code = read_step(r, c, w, block, &back);
    if (code < 0) {
        return -1;
    }
    if (code) {
        put_repeat(w, back);
        put_repeat(w, back);
        return 0;
    }
    for (int k = 0; k < 2; k++) {
        code = read_step(r, c, w, block, &back);
        if (code < 0) {
            return -1;
        }
        if (code) {
            put_repeat(w, back);
        } else {
            put_new(w, r);
        }
    }
    return r->bad ? -1 : 0;
}

static int unpack_dxt1(reader *r, writer *w)
{
    codes c = {0, 0};
    if (w->n < 2) {
        return -1;
    }
    put_new(w, r);
    put_new(w, r);
    while (w->pos + 2 <= w->n) {
        if (two_words(r, &c, w, 2) < 0) {
            return -1;
        }
    }
    return r->bad ? -1 : 0;
}

/* A count that does not fit its first byte goes on in 16-bit pieces; a piece
 * of 0xFFFF means another one follows. */
static size_t read_more(reader *r, size_t count)
{
    unsigned piece;
    do {
        piece = get16(r);
        count += piece;
    } while (piece == 0xFFFF && !r->bad);
    return count;
}

/* DXT5: each block is two words of alpha, then two words of colour. The alpha
 * half has its own codes (taken from the same code stream):
 *   0  repeat N whole blocks from one block back
 *   1  repeat the alpha from one block back, here and in the next N blocks
 *   2  repeat the alpha from a 16-bit distance
 *   3  new alpha
 * and the colour half is packed like a DXT1 block. */
static int unpack_dxt5(reader *r, writer *w)
{
    codes c = {0, 0};
    size_t run = 0;
    if (w->n < 4) {
        return -1;
    }
    for (int i = 0; i < 4; i++) {
        put_new(w, r);
    }
    while (w->pos + 4 <= w->n) {
        if (run) {
            run--;
            put_repeat(w, 4);
            put_repeat(w, 4);
        } else {
            if (r->i >= r->n) {
                return -1;
            }
            size_t back;
            switch (next_code(r, &c)) {
            case 0: {
                size_t blocks = (size_t)get8(r) + 1;
                if (blocks == 256) {
                    blocks = read_more(r, blocks);
                }
                if (r->bad) {
                    return -1;
                }
                for (; blocks && w->pos + 4 <= w->n; blocks--) {
                    for (int i = 0; i < 4; i++) {
                        put_repeat(w, 4);
                    }
                }
                continue; /* these blocks are complete: no colour half follows */
            }
            case 1:
                run = get8(r);
                if (run == 255) {
                    run = read_more(r, run);
                }
                put_repeat(w, 4);
                put_repeat(w, 4);
                break;
            case 2:
                back = 8 + 4 * (size_t)get16(r);
                if (r->bad || back > w->pos) {
                    return -1;
                }
                put_repeat(w, back);
                put_repeat(w, back);
                break;
            default:
                put_new(w, r);
                put_new(w, r);
                break;
            }
            if (r->bad) {
                return -1;
            }
        }
        if (two_words(r, &c, w, 4) < 0) {
            return -1;
        }
    }
    return r->bad ? -1 : 0;
}

size_t tv_dxv_texture_size(tv_dxv_tex tex, int width, int height)
{
    if (tex == TV_DXV_TEX_NONE || width < 1 || height < 1) {
        return 0;
    }
    size_t blocks = (((size_t)width + 3) / 4) * (((size_t)height + 3) / 4);
    return blocks * (tex == TV_DXV_TEX_DXT1 ? 8 : 16);
}

/* The 12-byte header: four characters naming the texture (stored back to
 * front), version, version, "stored unpacked" flag, one unknown byte, and the
 * length of what follows. DXV 2 frames have no such name: their first word is
 * a length and flags, and never spells one. */
tv_dxv_tex tv_dxv_probe(const uint8_t *src, size_t src_len)
{
    if (!src || src_len < HEADER_LEN) {
        return TV_DXV_TEX_NONE;
    }
    if (!memcmp(src, "1TXD", 4)) {
        return TV_DXV_TEX_DXT1;
    }
    if (!memcmp(src, "5TXD", 4)) {
        return TV_DXV_TEX_DXT5;
    }
    return TV_DXV_TEX_NONE;
}

int tv_dxv_unpack(const uint8_t *src, size_t src_len, int width, int height, uint8_t *dst, size_t dst_cap,
                  tv_dxv_tex *out_tex, size_t *out_len)
{
    *out_tex = TV_DXV_TEX_NONE;
    *out_len = 0;
    if (!src || src_len < HEADER_LEN) {
        return TV_DXV_ERR_CORRUPT;
    }
    tv_dxv_tex tex = tv_dxv_probe(src, src_len);
    if (tex == TV_DXV_TEX_NONE) {
        return TV_DXV_ERR_UNSUPPORTED;
    }
    size_t size = tv_dxv_texture_size(tex, width, height);
    if (size == 0) {
        return TV_DXV_ERR_CORRUPT;
    }
    if (!dst || dst_cap < size) {
        return TV_DXV_ERR_TOO_SMALL;
    }
    int stored = src[6] != 0;
    uint32_t body = (uint32_t)src[8] | (uint32_t)src[9] << 8 | (uint32_t)src[10] << 16 | (uint32_t)src[11] << 24;
    if (body != src_len - HEADER_LEN) {
        return TV_DXV_ERR_CORRUPT;
    }
    reader r = {src + HEADER_LEN, src_len - HEADER_LEN, 0, 0};
    writer w = {dst, size / 4, 0};
    if (stored) {
        if (r.n < size) {
            return TV_DXV_ERR_CORRUPT;
        }
        memcpy(dst, r.p, size);
    } else if ((tex == TV_DXV_TEX_DXT1 ? unpack_dxt1(&r, &w) : unpack_dxt5(&r, &w)) < 0) {
        return TV_DXV_ERR_CORRUPT;
    }
    *out_tex = tex;
    *out_len = size;
    return TV_DXV_OK;
}
