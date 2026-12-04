/* Tests for core/hap.c: frame unwrapping for every supported layout, and
 * rejection of unsupported and corrupt frames. Frames are built by hand from
 * the HAP specification. */
#include "core/hap.h"
#include "t.h"

#include <string.h>

/* Appends a section header; returns the new length. */
static size_t put_header(uint8_t *buf, size_t pos, uint32_t len, uint8_t type)
{
    buf[pos++] = (uint8_t)len;
    buf[pos++] = (uint8_t)(len >> 8);
    buf[pos++] = (uint8_t)(len >> 16);
    buf[pos++] = type;
    return pos;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

int main(void)
{
    uint8_t frame[256], out[64];
    tv_hap_tex tex;
    size_t len, n;

    CHECK(tv_hap_texture_size(TV_HAP_TEX_DXT1, 8, 4) == 16);
    CHECK(tv_hap_texture_size(TV_HAP_TEX_DXT5, 8, 4) == 32);
    CHECK(tv_hap_texture_size(TV_HAP_TEX_DXT1, 9, 5) == 3 * 2 * 8); /* rounds up to blocks */
    CHECK(tv_hap_texture_size(TV_HAP_TEX_DXT1, 960, 540) == 259200);
    CHECK(tv_hap_texture_size(TV_HAP_TEX_NONE, 8, 8) == 0);
    CHECK(tv_hap_texture_size(TV_HAP_TEX_DXT1, 0, 8) == 0);

    /* uncompressed DXT1, 16 bytes */
    n = put_header(frame, 0, 16, 0xAB);
    for (int i = 0; i < 16; i++) {
        frame[n++] = (uint8_t)(i + 1);
    }
    CHECK(tv_hap_unpack(frame, n, out, sizeof out, &tex, &len) == TV_HAP_OK);
    CHECK(tex == TV_HAP_TEX_DXT1 && len == 16 && out[0] == 1 && out[15] == 16);
    CHECK(tv_hap_unpack(frame, n, out, 8, &tex, &len) == TV_HAP_ERR_TOO_SMALL);
    CHECK(tv_hap_unpack(frame, n - 1, out, sizeof out, &tex, &len) == TV_HAP_ERR_CORRUPT);

    /* same with the 8-byte header form (3-byte length = 0) */
    n = put_header(frame, 0, 0, 0xAE);
    put32(frame + n, 16);
    n += 4;
    memset(frame + n, 7, 16);
    n += 16;
    CHECK(tv_hap_unpack(frame, n, out, sizeof out, &tex, &len) == TV_HAP_OK);
    CHECK(tex == TV_HAP_TEX_DXT5 && len == 16 && out[5] == 7);

    /* snappy-compressed YCoCg: 16 bytes "abababab abababab" */
    const uint8_t sn[] = {0x10, 0x04, 'a', 'b', (10 << 2) | 2, 0x02, 0x00, (2 << 2) | 2, 0x02, 0x00};
    n = put_header(frame, 0, sizeof sn, 0xBF);
    memcpy(frame + n, sn, sizeof sn);
    n += sizeof sn;
    CHECK(tv_hap_unpack(frame, n, out, sizeof out, &tex, &len) == TV_HAP_OK);
    CHECK(tex == TV_HAP_TEX_YCOCG_DXT5 && len == 16 && memcmp(out, "abababababababab", 16) == 0);
    CHECK(tv_hap_unpack(frame, n, out, 15, &tex, &len) == TV_HAP_ERR_TOO_SMALL);

    /* complex frame: two chunks, first stored (8 bytes), second snappy (8 bytes) */
    const uint8_t chunk2[] = {0x08, 0x04, 'x', 'y', 0x09, 0x02};
    uint8_t ins[64];
    size_t in = 0;
    in = put_header(ins, in, 2, 0x02); /* chunk compressors */
    ins[in++] = 0x0A;
    ins[in++] = 0x0B;
    in = put_header(ins, in, 8, 0x03); /* chunk sizes */
    put32(ins + in, 8);
    put32(ins + in + 4, sizeof chunk2);
    in += 8;
    uint8_t body[128];
    size_t bn = put_header(body, 0, (uint32_t)in, 0x01);
    memcpy(body + bn, ins, in);
    bn += in;
    memcpy(body + bn, "12345678", 8);
    bn += 8;
    memcpy(body + bn, chunk2, sizeof chunk2);
    bn += sizeof chunk2;
    n = put_header(frame, 0, (uint32_t)bn, 0xCB);
    memcpy(frame + n, body, bn);
    n += bn;
    CHECK(tv_hap_unpack(frame, n, out, sizeof out, &tex, &len) == TV_HAP_OK);
    CHECK(tex == TV_HAP_TEX_DXT1 && len == 16 && memcmp(out, "12345678xyxyxyxy", 16) == 0);
    CHECK(tv_hap_unpack(frame, n, out, 12, &tex, &len) == TV_HAP_ERR_TOO_SMALL);
    /* chunk size pointing past the data */
    frame[n - sizeof chunk2 - 8 - 4] = 0xFF; /* low byte of second chunk size */
    CHECK(tv_hap_unpack(frame, n, out, sizeof out, &tex, &len) == TV_HAP_ERR_CORRUPT);

    /* unsupported: multi-image frame (Hap Q Alpha), BC7 */
    n = put_header(frame, 0, 4, 0x0D);
    n += 4;
    CHECK(tv_hap_unpack(frame, n, out, sizeof out, &tex, &len) == TV_HAP_ERR_UNSUPPORTED);
    n = put_header(frame, 0, 4, 0xAC);
    n += 4;
    CHECK(tv_hap_unpack(frame, n, out, sizeof out, &tex, &len) == TV_HAP_ERR_UNSUPPORTED);

    /* garbage and empty input */
    CHECK(tv_hap_unpack(frame, 0, out, sizeof out, &tex, &len) == TV_HAP_ERR_CORRUPT);
    CHECK(tv_hap_unpack(frame, 3, out, sizeof out, &tex, &len) == TV_HAP_ERR_CORRUPT);
    const uint8_t bad_snappy[] = {0x02, 0x00, 0x00, 0xBB, 0x80, 0x80};
    CHECK(tv_hap_unpack(bad_snappy, sizeof bad_snappy, out, sizeof out, &tex, &len) == TV_HAP_ERR_CORRUPT);

    T_DONE();
}
