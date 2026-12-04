/* snappy.c - see snappy.h. */
#include "snappy.h"

#include <string.h>

int tv_snappy_uncompressed_length(const uint8_t *src, size_t src_len, size_t *out_len)
{
    uint32_t value = 0;
    unsigned shift = 0;
    for (size_t i = 0; i < src_len && i < 5; i++) {
        uint8_t b = src[i];
        if (shift == 28 && (b & 0x70)) {
            return -1; /* would overflow 32 bits */
        }
        value |= (uint32_t)(b & 0x7f) << shift;
        if (!(b & 0x80)) {
            *out_len = value;
            return 0;
        }
        shift += 7;
    }
    return -1;
}

long tv_snappy_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap)
{
    size_t expect = 0;
    if (tv_snappy_uncompressed_length(src, src_len, &expect) != 0 || expect > dst_cap) {
        return -1;
    }
    size_t ip = 0;
    while (ip < src_len && (src[ip] & 0x80)) {
        ip++;
    }
    ip++; /* last varint byte */

    size_t op = 0;
    while (ip < src_len) {
        uint8_t tag = src[ip++];
        size_t len;
        size_t offset;
        switch (tag & 3) {
        case 0: { /* literal */
            len = (size_t)(tag >> 2) + 1;
            if (len > 60) {
                size_t nbytes = len - 60; /* 1..4 length bytes follow */
                if (ip + nbytes > src_len) {
                    return -1;
                }
                len = 0;
                for (size_t i = 0; i < nbytes; i++) {
                    len |= (size_t)src[ip + i] << (8 * i);
                }
                len += 1;
                ip += nbytes;
            }
            if (len > src_len - ip || len > expect - op) {
                return -1;
            }
            memcpy(dst + op, src + ip, len);
            ip += len;
            op += len;
            continue;
        }
        case 1: /* copy, 1-byte offset */
            if (ip >= src_len) {
                return -1;
            }
            len = (size_t)((tag >> 2) & 7) + 4;
            offset = ((size_t)(tag >> 5) << 8) | src[ip];
            ip += 1;
            break;
        case 2: /* copy, 2-byte offset */
            if (ip + 2 > src_len) {
                return -1;
            }
            len = (size_t)(tag >> 2) + 1;
            offset = (size_t)src[ip] | ((size_t)src[ip + 1] << 8);
            ip += 2;
            break;
        default: /* copy, 4-byte offset */
            if (ip + 4 > src_len) {
                return -1;
            }
            len = (size_t)(tag >> 2) + 1;
            offset = (size_t)src[ip] | ((size_t)src[ip + 1] << 8) | ((size_t)src[ip + 2] << 16) |
                     ((size_t)src[ip + 3] << 24);
            ip += 4;
            break;
        }
        if (offset == 0 || offset > op || len > expect - op) {
            return -1;
        }
        if (offset >= len) {
            memcpy(dst + op, dst + op - offset, len);
        } else {
            /* overlapping copy = run; must go byte by byte */
            for (size_t i = 0; i < len; i++) {
                dst[op + i] = dst[op + i - offset];
            }
        }
        op += len;
    }
    return op == expect ? (long)op : -1;
}
