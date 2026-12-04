/* Tests for core/snappy.c: hand-built blocks covering every element type,
 * plus corrupt input that must be rejected without touching memory outside
 * the buffers. */
#include "core/snappy.h"
#include "t.h"

#include <string.h>

int main(void)
{
    uint8_t out[300];
    size_t len;

    /* literal only: "abc" */
    const uint8_t lit[] = {0x03, 0x08, 'a', 'b', 'c'};
    CHECK(tv_snappy_uncompressed_length(lit, sizeof lit, &len) == 0 && len == 3);
    CHECK(tv_snappy_decompress(lit, sizeof lit, out, sizeof out) == 3);
    CHECK(memcmp(out, "abc", 3) == 0);

    /* literal "ab" + overlapping 1-byte-offset copy (offset 2, length 6) */
    const uint8_t rle[] = {0x08, 0x04, 'a', 'b', 0x09, 0x02};
    CHECK(tv_snappy_decompress(rle, sizeof rle, out, sizeof out) == 8);
    CHECK(memcmp(out, "abababab", 8) == 0);

    /* 2-byte-offset copy: "abcd" + copy(offset 4, length 4) */
    const uint8_t c2[] = {0x08, 0x0C, 'a', 'b', 'c', 'd', (3 << 2) | 2, 0x04, 0x00};
    CHECK(tv_snappy_decompress(c2, sizeof c2, out, sizeof out) == 8);
    CHECK(memcmp(out, "abcdabcd", 8) == 0);

    /* 4-byte-offset copy */
    const uint8_t c4[] = {0x08, 0x0C, 'a', 'b', 'c', 'd', (3 << 2) | 3, 0x04, 0x00, 0x00, 0x00};
    CHECK(tv_snappy_decompress(c4, sizeof c4, out, sizeof out) == 8);
    CHECK(memcmp(out, "abcdabcd", 8) == 0);

    /* long literal: 100 bytes need a 1-byte length (tag 60<<2) and a 2-byte varint */
    uint8_t big[110] = {100, (60 << 2), 99};
    for (int i = 0; i < 100; i++) {
        big[3 + i] = (uint8_t)i;
    }
    CHECK(tv_snappy_decompress(big, 103, out, sizeof out) == 100);
    CHECK(out[0] == 0 && out[99] == 99);

    /* multi-byte varint length: 200 = 0xC8 0x01 */
    const uint8_t v2[] = {0xC8, 0x01};
    CHECK(tv_snappy_uncompressed_length(v2, sizeof v2, &len) == 0 && len == 200);

    /* --- corrupt input --- */
    const uint8_t trunc_varint[] = {0x80};
    CHECK(tv_snappy_uncompressed_length(trunc_varint, 1, &len) == -1);
    CHECK(tv_snappy_decompress(lit, 4, out, sizeof out) == -1); /* literal cut short */
    CHECK(tv_snappy_decompress(lit, sizeof lit, out, 2) == -1); /* dst too small */
    const uint8_t zero_off[] = {0x08, 0x04, 'a', 'b', 0x09, 0x00};
    CHECK(tv_snappy_decompress(zero_off, sizeof zero_off, out, sizeof out) == -1);
    const uint8_t far_off[] = {0x08, 0x04, 'a', 'b', 0x09, 0x03}; /* offset before start */
    CHECK(tv_snappy_decompress(far_off, sizeof far_off, out, sizeof out) == -1);
    const uint8_t overrun[] = {0x04, 0x04, 'a', 'b', 0x09, 0x02}; /* writes 8 > declared 4 */
    CHECK(tv_snappy_decompress(overrun, sizeof overrun, out, sizeof out) == -1);
    const uint8_t short_out[] = {0x05, 0x08, 'a', 'b', 'c'}; /* ends before declared 5 */
    CHECK(tv_snappy_decompress(short_out, sizeof short_out, out, sizeof out) == -1);
    const uint8_t cut_copy[] = {0x08, 0x04, 'a', 'b', 0x09}; /* copy without offset byte */
    CHECK(tv_snappy_decompress(cut_copy, sizeof cut_copy, out, sizeof out) == -1);
    CHECK(tv_snappy_decompress(lit, 0, out, sizeof out) == -1);

    T_DONE();
}
