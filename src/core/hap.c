/* hap.c - see hap.h. */
#include "hap.h"

#include "snappy.h"

#include <string.h>

/* Second-stage compressors (high nibble of the section type). */
#define COMP_NONE 0xA
#define COMP_SNAPPY 0xB
#define COMP_COMPLEX 0xC

/* Sections inside a "complex" frame. */
#define SEC_DECODE_INSTRUCTIONS 0x01
#define SEC_CHUNK_COMPRESSORS 0x02
#define SEC_CHUNK_SIZES 0x03
#define SEC_CHUNK_OFFSETS 0x04

#define MAX_CHUNKS 64

static uint32_t rd24(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
}

static uint32_t rd32(const uint8_t *p)
{
    return rd24(p) | ((uint32_t)p[3] << 24);
}

/* Reads a section header (4 or 8 bytes). Returns the header size, or 0 if the
 * section does not fit in the remaining input. */
static size_t section_header(const uint8_t *src, size_t src_len, size_t *body_len, uint8_t *type)
{
    if (src_len < 4) {
        return 0;
    }
    size_t hdr = 4;
    size_t len = rd24(src);
    *type = src[3];
    if (len == 0) {
        if (src_len < 8) {
            return 0;
        }
        len = rd32(src + 4);
        hdr = 8;
    }
    if (len > src_len - hdr) {
        return 0;
    }
    *body_len = len;
    return hdr;
}

static tv_hap_tex tex_from_type(uint8_t type)
{
    switch (type & 0x0F) {
    case 0xB:
        return TV_HAP_TEX_DXT1;
    case 0xE:
        return TV_HAP_TEX_DXT5;
    case 0xF:
        return TV_HAP_TEX_YCOCG_DXT5;
    default:
        return TV_HAP_TEX_NONE;
    }
}

size_t tv_hap_texture_size(tv_hap_tex tex, int width, int height)
{
    if (tex == TV_HAP_TEX_NONE || width <= 0 || height <= 0) {
        return 0;
    }
    size_t blocks = (size_t)((width + 3) / 4) * (size_t)((height + 3) / 4);
    return blocks * (tex == TV_HAP_TEX_DXT1 ? 8u : 16u);
}

static int unpack_complex(const uint8_t *body, size_t body_len, uint8_t *dst, size_t dst_cap, size_t *out_len)
{
    size_t ins_len;
    uint8_t ins_type;
    size_t hdr = section_header(body, body_len, &ins_len, &ins_type);
    if (hdr == 0 || ins_type != SEC_DECODE_INSTRUCTIONS) {
        return TV_HAP_ERR_CORRUPT;
    }
    const uint8_t *ins = body + hdr;
    const uint8_t *data = ins + ins_len;
    size_t data_len = body_len - hdr - ins_len;

    const uint8_t *compressors = NULL;
    const uint8_t *sizes = NULL;
    const uint8_t *offsets = NULL;
    size_t n_comp = 0, n_sizes = 0, n_offsets = 0;

    size_t pos = 0;
    while (pos < ins_len) {
        size_t len;
        uint8_t type;
        size_t h = section_header(ins + pos, ins_len - pos, &len, &type);
        if (h == 0) {
            return TV_HAP_ERR_CORRUPT;
        }
        const uint8_t *p = ins + pos + h;
        if (type == SEC_CHUNK_COMPRESSORS) {
            compressors = p;
            n_comp = len;
        } else if (type == SEC_CHUNK_SIZES) {
            sizes = p;
            n_sizes = len / 4;
        } else if (type == SEC_CHUNK_OFFSETS) {
            offsets = p;
            n_offsets = len / 4;
        }
        pos += h + len;
    }
    if (!compressors || !sizes || n_comp == 0 || n_comp != n_sizes || n_comp > MAX_CHUNKS ||
        (offsets && n_offsets != n_comp)) {
        return TV_HAP_ERR_CORRUPT;
    }

    size_t in_pos = 0;
    size_t out_pos = 0;
    for (size_t i = 0; i < n_comp; i++) {
        size_t csize = rd32(sizes + 4 * i);
        size_t coff = offsets ? rd32(offsets + 4 * i) : in_pos;
        if (coff > data_len || csize > data_len - coff) {
            return TV_HAP_ERR_CORRUPT;
        }
        const uint8_t *chunk = data + coff;
        if (compressors[i] == 0x0A) { /* stored */
            if (csize > dst_cap - out_pos) {
                return TV_HAP_ERR_TOO_SMALL;
            }
            memcpy(dst + out_pos, chunk, csize);
            out_pos += csize;
        } else if (compressors[i] == 0x0B) { /* snappy */
            long n = tv_snappy_decompress(chunk, csize, dst + out_pos, dst_cap - out_pos);
            if (n < 0) {
                size_t want;
                if (tv_snappy_uncompressed_length(chunk, csize, &want) == 0 && want > dst_cap - out_pos) {
                    return TV_HAP_ERR_TOO_SMALL;
                }
                return TV_HAP_ERR_CORRUPT;
            }
            out_pos += (size_t)n;
        } else {
            return TV_HAP_ERR_UNSUPPORTED;
        }
        in_pos = coff + csize;
    }
    *out_len = out_pos;
    return TV_HAP_OK;
}

int tv_hap_unpack(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, tv_hap_tex *out_tex,
                  size_t *out_len)
{
    size_t body_len;
    uint8_t type;
    *out_tex = TV_HAP_TEX_NONE;
    *out_len = 0;
    size_t hdr = section_header(src, src_len, &body_len, &type);
    if (hdr == 0) {
        return TV_HAP_ERR_CORRUPT;
    }
    tv_hap_tex tex = tex_from_type(type);
    if (tex == TV_HAP_TEX_NONE) {
        return TV_HAP_ERR_UNSUPPORTED; /* multi-image (0x0D), BC7, alpha-only, HDR */
    }
    const uint8_t *body = src + hdr;
    int rc;
    switch (type >> 4) {
    case COMP_NONE:
        if (body_len > dst_cap) {
            return TV_HAP_ERR_TOO_SMALL;
        }
        memcpy(dst, body, body_len);
        *out_len = body_len;
        rc = TV_HAP_OK;
        break;
    case COMP_SNAPPY: {
        size_t want;
        if (tv_snappy_uncompressed_length(body, body_len, &want) != 0) {
            return TV_HAP_ERR_CORRUPT;
        }
        if (want > dst_cap) {
            return TV_HAP_ERR_TOO_SMALL;
        }
        long n = tv_snappy_decompress(body, body_len, dst, dst_cap);
        if (n < 0) {
            return TV_HAP_ERR_CORRUPT;
        }
        *out_len = (size_t)n;
        rc = TV_HAP_OK;
        break;
    }
    case COMP_COMPLEX:
        rc = unpack_complex(body, body_len, dst, dst_cap, out_len);
        break;
    default:
        return TV_HAP_ERR_UNSUPPORTED;
    }
    if (rc == TV_HAP_OK) {
        *out_tex = tex;
    }
    return rc;
}
