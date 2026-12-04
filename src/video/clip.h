/* clip.h - one playing video clip: demux + decode on its own thread.
 *
 * Two decode paths behind one interface:
 *
 *  - GPU path (HAP, and Resolume DXV 3 in normal quality): the thread only
 *    unwraps the packet into raw DXT bytes (core/hap.c, core/dxv.c); the GPU
 *    decodes the texture while sampling it. Measured on the RG35XX Plus this
 *    costs roughly 1 ms of CPU per frame at 960x540 for HAP. DXV 3 in high
 *    quality and DXV 2 take the software path.
 *  - Software path (anything else FFmpeg decodes: MJPEG, MPEG-4, H.264 ...):
 *    libavcodec decodes to YUV 4:2:0 planes, which the renderer uploads as three
 *    R8 textures and converts to RGB in the fragment shader. Measured single-core
 *    cost per 1280x720 frame on the device: MPEG-2/MPEG-4 ~9 ms, MJPEG ~11.5 ms,
 *    H.264 ~23 ms.
 *
 * Threading model: tv_clip_open() starts one thread per clip. It keeps a small
 * queue of decoded frames ahead of the playhead and sleeps when the queue is
 * full. The render thread calls tv_clip_frame() once per rendered frame; the
 * call never blocks on decoding or disk I/O. If decoding falls behind, the
 * previous frame simply stays on screen (the output never goes blank because of
 * a slow clip).
 *
 * The clip loops forever. Positions passed in are "seconds since the clip was
 * triggered" on a monotonic clock owned by the caller.
 *
 * Live inputs: a path that is a capture device (/dev/videoN, see camera.h) is
 * opened as a camera, 640x480 uncompressed at 30 fps if the camera offers it
 * (no decoding, 18 MB/s over USB). A live clip has no read-ahead: only the
 * newest pictures are kept and tv_clip_frame() always returns the newest one,
 * whatever position is asked for. If the camera goes away, the last picture
 * stays and the error text says so.
 */
#ifndef TV_CLIP_H
#define TV_CLIP_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    TV_FRAME_NONE = 0,
    TV_FRAME_DXT1,        /* data = DXT1 blocks */
    TV_FRAME_DXT5,        /* data = DXT5 blocks (RGBA) */
    TV_FRAME_DXT5_PREMUL, /* data = DXT5 blocks, colour multiplied by alpha (DXV with alpha) */
    TV_FRAME_YCOCG_DXT5,  /* data = DXT5 blocks holding scaled YCoCg (Hap Q) */
    TV_FRAME_YUV420       /* data = Y plane, then U, then V, no padding */
} tv_frame_fmt;

typedef struct {
    tv_frame_fmt fmt;
    int width, height; /* pixels of the full frame (luma) */
    int full_range;    /* YUV only: 1 = 0..255 (JPEG), 0 = 16..235 (video) */
    int bt709;         /* YUV only: 1 = BT.709 matrix, 0 = BT.601 */
    uint8_t *data;
    size_t size;
    double time; /* seconds since trigger at which this frame is due */
} tv_frame;

typedef struct {
    int width, height;
    double fps;      /* nominal, from the container; 0 if unknown */
    double duration; /* seconds, from the container; 0 if unknown */
    int gpu_decoded; /* 1 = GPU path (HAP, DXV 3), 0 = software path */
    int live;        /* 1 = a camera */
    char codec[32];  /* FFmpeg codec name, e.g. "hap", "mjpeg" */
} tv_clip_info;

typedef struct tv_clip tv_clip;

/* Opens a file and starts its decode thread. Returns NULL on failure and
 * writes a human-readable reason to err (always NUL-terminated). */
tv_clip *tv_clip_open(const char *path, char *err, size_t err_len);

/* Stops the thread and frees everything. Any tv_frame obtained from this clip
 * is invalid afterwards. NULL is allowed. */
void tv_clip_close(tv_clip *clip);

/* Static facts about the clip. The pointer is valid until tv_clip_close(). */
const tv_clip_info *tv_clip_get_info(const tv_clip *clip);

/* Returns the newest frame that is due at `seconds_since_trigger`, or NULL if
 * there is no newer frame than the one returned last time (keep showing the
 * old texture). The returned frame stays valid until the next call of
 * tv_clip_frame() or tv_clip_close() on this clip. Never blocks on decoding. */
const tv_frame *tv_clip_frame(tv_clip *clip, double seconds_since_trigger);

/* Counters for the UI and tests: frames decoded, frames skipped because the
 * decoder was late, and the last error text ("" if none). */
void tv_clip_stats(tv_clip *clip, long *decoded, long *dropped, char *err, size_t err_len);

#endif
