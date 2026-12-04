/* snappy.h - Snappy block decompressor (raw format, no framing).
 *
 * HAP stores each texture chunk Snappy-compressed. This is a from-scratch
 * decoder of the public Snappy format description; it decodes only, checks every
 * bound, and never reads or writes outside the buffers it is given.
 *
 * Pure C, no dependencies: unit-tested on any host (tests/test_snappy.c).
 */
#ifndef TV_SNAPPY_H
#define TV_SNAPPY_H

#include <stddef.h>
#include <stdint.h>

/* Reads the uncompressed length stored at the start of a Snappy block.
 * Returns 0 on success and stores the length in *out_len; -1 if the varint
 * header is truncated or longer than 32 bits. */
int tv_snappy_uncompressed_length(const uint8_t *src, size_t src_len, size_t *out_len);

/* Decompresses one Snappy block of src_len bytes into dst.
 * dst_cap must be at least the uncompressed length (see above).
 * Returns the number of bytes written, or -1 if the input is corrupt or does
 * not fit. On failure dst may hold partial data. */
long tv_snappy_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap);

#endif
