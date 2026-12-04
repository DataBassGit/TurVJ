/* Tests for core/dxv.c: unpacking of DXV 3 frames with DXT1 and DXT5 textures,
 * and rejection of unsupported and corrupt frames. Frames are built by hand. */
#include "core/dxv.h"
#include "t.h"

#include <string.h>

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* Writes the 12-byte header in front of a body of `body` bytes; returns the frame length. */
static size_t header(uint8_t *f, const char *name, int stored, size_t body)
{
    memcpy(f, name, 4);
    f[4] = 4; /* version 3.x */
    f[5] = 0;
    f[6] = (uint8_t)stored;
    f[7] = 0;
    put32(f + 8, (uint32_t)body);
    return 12 + body;
}

/* A word whose four bytes are k, k+1, k+2, k+3. */
static void word(uint8_t *p, int k)
{
    for (int i = 0; i < 4; i++) {
        p[i] = (uint8_t)(k + i);
    }
}

static int is_word(const uint8_t *p, int k)
{
    return p[0] == k && p[1] == k + 1 && p[2] == k + 2 && p[3] == k + 3;
}

int main(void)
{
    uint8_t f[512], out[512];
    tv_dxv_tex tex;
    size_t len, n, b;

    CHECK(tv_dxv_texture_size(TV_DXV_TEX_DXT1, 8, 4) == 16);
    CHECK(tv_dxv_texture_size(TV_DXV_TEX_DXT5, 8, 4) == 32);
    CHECK(tv_dxv_texture_size(TV_DXV_TEX_DXT1, 9, 5) == 3 * 2 * 8);
    CHECK(tv_dxv_texture_size(TV_DXV_TEX_DXT1, 1920, 1080) == 1036800);
    CHECK(tv_dxv_texture_size(TV_DXV_TEX_NONE, 8, 8) == 0);
    CHECK(tv_dxv_texture_size(TV_DXV_TEX_DXT1, 0, 8) == 0);

    /* stored (not packed) DXT1, 8x4 = 16 bytes */
    for (int i = 0; i < 16; i++) {
        f[12 + i] = (uint8_t)(i + 1);
    }
    n = header(f, "1TXD", 1, 16);
    CHECK(tv_dxv_probe(f, n) == TV_DXV_TEX_DXT1);
    CHECK(tv_dxv_unpack(f, n, 8, 4, out, sizeof out, &tex, &len) == TV_DXV_OK);
    CHECK(tex == TV_DXV_TEX_DXT1 && len == 16 && out[0] == 1 && out[15] == 16);
    CHECK(tv_dxv_unpack(f, n, 8, 4, out, 15, &tex, &len) == TV_DXV_ERR_TOO_SMALL);
    CHECK(tv_dxv_unpack(f, n - 1, 8, 4, out, sizeof out, &tex, &len) == TV_DXV_ERR_CORRUPT); /* length field lies */
    CHECK(tv_dxv_unpack(f, n, 16, 4, out, sizeof out, &tex, &len) == TV_DXV_ERR_CORRUPT);    /* too little data */
    CHECK(tv_dxv_unpack(f, 11, 8, 4, out, sizeof out, &tex, &len) == TV_DXV_ERR_CORRUPT);

    /* other variants are for the software decoder */
    n = header(f, "6GCY", 0, 16);
    CHECK(tv_dxv_probe(f, n) == TV_DXV_TEX_NONE);
    CHECK(tv_dxv_unpack(f, n, 8, 4, out, sizeof out, &tex, &len) == TV_DXV_ERR_UNSUPPORTED);
    n = header(f, "01GY", 0, 16);
    CHECK(tv_dxv_probe(f, n) == TV_DXV_TEX_NONE);
    put32(f, 0x21000010); /* a DXV 2 frame: length and flags, no name */
    CHECK(tv_dxv_probe(f, 28) == TV_DXV_TEX_NONE);
    CHECK(tv_dxv_probe(f, 4) == TV_DXV_TEX_NONE);

    /* Packed DXT1, 16x8 = 8 blocks = 16 words. Words 0,1 come first, unpacked.
     * Codes, lowest bits first:
     *   block 1: 1          both words from one block back         -> A B
     *   block 2: 0, 0, 1    new word C, then word 3 repeated       -> C B
     *   block 3: 2 (byte 0) both words from 2 blocks back          -> A B
     *   block 4: 0, 0, 0    two new words                          -> D E
     *   block 5: 0, 2 (byte 1), 0   word from 3 blocks back, new F -> C F
     *   block 6: 1                                                 -> C F
     *   block 7: 1                                                 -> C F */
    b = 12;
    word(f + b, 10);     /* A */
    word(f + b + 4, 20); /* B */
    b += 8;
    {
        const int codes[] = {1, 0, 0, 1, 2, 0, 0, 0, 0, 2, 0, 1, 1};
        uint32_t v = 0;
        for (int i = 0; i < (int)(sizeof codes / sizeof codes[0]); i++) {
            v |= (uint32_t)codes[i] << (2 * i);
        }
        put32(f + b, v);
        b += 4;
    }
    word(f + b, 30); /* C */
    b += 4;
    f[b++] = 0;          /* block 3: (0 + 2) blocks back */
    word(f + b, 40);     /* D */
    word(f + b + 4, 50); /* E */
    b += 8;
    f[b++] = 1;      /* block 5, first word: (1 + 2) blocks back */
    word(f + b, 60); /* F */
    b += 4;
    n = header(f, "1TXD", 0, b - 12);
    memset(out, 0xEE, sizeof out);
    CHECK(tv_dxv_unpack(f, n, 16, 8, out, 64, &tex, &len) == TV_DXV_OK);
    CHECK(tex == TV_DXV_TEX_DXT1 && len == 64);
    {
        const int want[16] = {10, 20, 10, 20, 30, 20, 10, 20, 40, 50, 30, 60, 30, 60, 30, 60};
        int ok = 1;
        for (int i = 0; i < 16; i++) {
            ok = ok && is_word(out + 4 * i, want[i]);
        }
        CHECK(ok);
    }
    CHECK(out[64] == 0xEE); /* nothing written past the texture */
    /* every truncation is refused, none reads or writes out of bounds */
    {
        int refused = 1;
        for (size_t cut = 12; cut < n; cut++) {
            header(f, "1TXD", 0, cut - 12);
            refused = refused && tv_dxv_unpack(f, cut, 16, 8, out, 64, &tex, &len) == TV_DXV_ERR_CORRUPT;
        }
        CHECK(refused);
        header(f, "1TXD", 0, n - 12);
    }
    /* a repeat from before the start of the texture: 2 words, then code 3 (0x102 blocks back) */
    put32(f + 20, 3);
    f[24] = 0;
    f[25] = 0;
    n = header(f, "1TXD", 0, 14);
    CHECK(tv_dxv_unpack(f, n, 16, 8, out, 64, &tex, &len) == TV_DXV_ERR_CORRUPT);

    /* Packed DXT5, 24x4 = 6 blocks = 24 words. Block 0 (words a0 a1 c0 c1)
     * comes first, unpacked. Codes:
     *   block 1: alpha 3 (new P Q), colour 1 (one block back)       -> P Q c0 c1
     *   block 2: alpha 1 with run 1, colour 0,0,1 (new R, repeat)   -> P Q R c1
     *   block 3: alpha from the run, colour 1                       -> P Q R c1
     *   block 4: alpha 2 (distance 8 + 4*1 = 12 words), colour 1    -> P Q R c1
     *   block 5: alpha 0, count byte 0 = one whole block repeated   -> P Q R c1 */
    b = 12;
    word(f + b, 1);
    word(f + b + 4, 5);
    word(f + b + 8, 9);
    word(f + b + 12, 13);
    b += 16;
    {
        const int codes[] = {3, 1, 1, 0, 0, 1, 1, 2, 1, 0};
        uint32_t v = 0;
        for (int i = 0; i < (int)(sizeof codes / sizeof codes[0]); i++) {
            v |= (uint32_t)codes[i] << (2 * i);
        }
        put32(f + b, v);
        b += 4;
    }
    word(f + b, 70);     /* P */
    word(f + b + 4, 80); /* Q */
    b += 8;
    f[b++] = 1;      /* run */
    word(f + b, 90); /* R */
    b += 4;
    f[b++] = 1; /* block 4: 16-bit distance */
    f[b++] = 0;
    f[b++] = 0; /* block 5: count - 1 */
    n = header(f, "5TXD", 0, b - 12);
    memset(out, 0xEE, sizeof out);
    CHECK(tv_dxv_probe(f, n) == TV_DXV_TEX_DXT5);
    CHECK(tv_dxv_unpack(f, n, 24, 4, out, 96, &tex, &len) == TV_DXV_OK);
    CHECK(tex == TV_DXV_TEX_DXT5 && len == 96);
    {
        const int want[24] = {1,  5,  9,  13, 70, 80, 9,  13, 70, 80, 90, 13,
                              70, 80, 90, 13, 70, 80, 90, 13, 70, 80, 90, 13};
        int ok = 1;
        for (int i = 0; i < 24; i++) {
            ok = ok && is_word(out + 4 * i, want[i]);
        }
        CHECK(ok);
    }
    CHECK(out[96] == 0xEE);
    {
        int refused = 1;
        for (size_t cut = 12; cut < n; cut++) {
            header(f, "5TXD", 0, cut - 12);
            refused = refused && tv_dxv_unpack(f, cut, 24, 4, out, 96, &tex, &len) == TV_DXV_ERR_CORRUPT;
        }
        CHECK(refused);
    }

    /* a long count that never ends must not hang or overrun: code 0, count 256 + 0xFFFF pieces to the end */
    b = 12 + 16;
    put32(f + b, 0);
    b += 4;
    f[b++] = 255;
    memset(f + b, 0xFF, 64);
    b += 64;
    n = header(f, "5TXD", 0, b - 12);
    CHECK(tv_dxv_unpack(f, n, 24, 4, out, 96, &tex, &len) == TV_DXV_ERR_CORRUPT);

    /* garbage of every length is refused or unpacked, never out of bounds */
    {
        uint32_t s = 12345;
        int sane = 1;
        for (int round = 0; round < 2000; round++) {
            size_t body = round % 200;
            for (size_t i = 0; i < body; i++) {
                s = s * 1664525u + 1013904223u;
                f[12 + i] = (uint8_t)(s >> 24);
            }
            n = header(f, round & 1 ? "5TXD" : "1TXD", 0, body);
            memset(out, 0xEE, sizeof out);
            int rc = tv_dxv_unpack(f, n, 24, 8, out, 192, &tex, &len);
            sane = sane && (rc == TV_DXV_OK || rc == TV_DXV_ERR_CORRUPT) && out[192] == 0xEE;
        }
        CHECK(sane);
    }

    T_DONE();
}
