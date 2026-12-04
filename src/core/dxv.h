/* dxv.h - Resolume DXV 3 frame unpacker.
 *
 * A DXV 3 frame is, like HAP, a GPU texture (S3TC / DXT blocks) behind a
 * lossless packing of its own. This module only undoes that packing; the
 * result goes to the GPU with glCompressedTexSubImage2D, exactly like a HAP
 * frame, so the clips made for Resolume play without being converted and
 * without the texture ever being decoded on the CPU.
 *
 * Supported: DXV 3 "normal quality", without alpha (DXT1) and with alpha
 * (DXT5; its colour is stored multiplied by alpha). Not supported here:
 * DXV 3 "high quality" (YCG6 / YG10: several planes with a different packing)
 * and the old DXV 2 frames. tv_dxv_probe() tells them apart, so the caller can
 * give those to the software decoder instead.
 *
 * The frame layout is not published by Resolume; it is implemented here after
 * the description in FFmpeg's libavcodec/dxv.c (V. Giovara, P. B. Mahol).
 *
 * Pure C, no dependencies: unit-tested on any host (tests/test_dxv.c).
 */
#ifndef TV_DXV_H
#define TV_DXV_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    TV_DXV_TEX_NONE = 0,
    TV_DXV_TEX_DXT1, /* RGB, 8 bytes per 4x4 block */
    TV_DXV_TEX_DXT5  /* RGBA with colour multiplied by alpha, 16 bytes per block */
} tv_dxv_tex;

enum {
    TV_DXV_OK = 0,
    TV_DXV_ERR_CORRUPT = -1,     /* truncated or inconsistent data */
    TV_DXV_ERR_UNSUPPORTED = -2, /* a DXV variant this module does not unpack */
    TV_DXV_ERR_TOO_SMALL = -3    /* dst_cap is smaller than the texture */
};

/* Size in bytes of the texture of a frame of the given pixel size (rounded up
 * to whole 4x4 blocks). Returns 0 for TV_DXV_TEX_NONE or a size below 1x1. */
size_t tv_dxv_texture_size(tv_dxv_tex tex, int width, int height);

/* Looks at the header of a frame. Returns the texture format, or
 * TV_DXV_TEX_NONE if this is not a frame tv_dxv_unpack() can handle. */
tv_dxv_tex tv_dxv_probe(const uint8_t *src, size_t src_len);

/* Unpacks one DXV 3 frame (one packet from the container) into raw DXT bytes.
 *
 *   src, src_len   the packet
 *   width, height  pixel size of the clip (the frame does not carry it)
 *   dst, dst_cap   receives the texture; must hold tv_dxv_texture_size()
 *   out_tex        texture format found in the frame
 *   out_len        bytes written to dst
 *
 * Returns TV_DXV_OK or one of the TV_DXV_ERR_* codes. Never reads past
 * src_len or writes past dst_cap, whatever the input. */
int tv_dxv_unpack(const uint8_t *src, size_t src_len, int width, int height, uint8_t *dst, size_t dst_cap,
                  tv_dxv_tex *out_tex, size_t *out_len);

#endif
