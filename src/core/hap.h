/* hap.h - HAP video frame parser (Vidvox HAP, public specification).
 *
 * A HAP frame is a GPU texture (S3TC / DXT blocks), optionally Snappy-compressed
 * in one or more chunks. TurVJ never decodes the texture on the CPU: this module
 * only unwraps the frame into raw DXT bytes, which the renderer hands to the GPU
 * with glCompressedTexSubImage2D. That is the "hardware decode" of TurVJ - the
 * Allwinner H700 kernel on the device has no video decoder driver, but the
 * Mali-G31 samples S3TC natively.
 *
 * Supported: Hap (DXT1), Hap Alpha (DXT5), Hap Q (YCoCg in DXT5; needs the
 * YCoCg shader). Not supported: Hap Q Alpha / multi-image frames, Hap R (BC7),
 * Hap Alpha-Only, Hap HDR - tv_hap_unpack() returns TV_HAP_ERR_UNSUPPORTED.
 *
 * Pure C, no dependencies: unit-tested on any host (tests/test_hap.c).
 */
#ifndef TV_HAP_H
#define TV_HAP_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    TV_HAP_TEX_NONE = 0,
    TV_HAP_TEX_DXT1,      /* "Hap1": RGB, 8 bytes per 4x4 block */
    TV_HAP_TEX_DXT5,      /* "Hap5": RGBA, 16 bytes per 4x4 block */
    TV_HAP_TEX_YCOCG_DXT5 /* "HapY": scaled YCoCg in DXT5, 16 bytes per block */
} tv_hap_tex;

enum {
    TV_HAP_OK = 0,
    TV_HAP_ERR_CORRUPT = -1,     /* truncated or inconsistent data */
    TV_HAP_ERR_UNSUPPORTED = -2, /* valid HAP, but a variant TurVJ cannot show */
    TV_HAP_ERR_TOO_SMALL = -3    /* dst_cap is smaller than the texture */
};

/* Size in bytes of one DXT texture of the given pixel size (rounded up to
 * whole 4x4 blocks). Returns 0 for TV_HAP_TEX_NONE. */
size_t tv_hap_texture_size(tv_hap_tex tex, int width, int height);

/* Unwraps one HAP frame (one packet from the container) into raw DXT bytes.
 *
 *   src, src_len  the packet
 *   dst, dst_cap  receives the texture; must hold tv_hap_texture_size()
 *   out_tex       texture format found in the frame
 *   out_len       bytes written to dst
 *
 * Returns TV_HAP_OK or one of the TV_HAP_ERR_* codes. Never writes past
 * dst_cap, whatever the input. */
int tv_hap_unpack(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, tv_hap_tex *out_tex,
                  size_t *out_len);

#endif
