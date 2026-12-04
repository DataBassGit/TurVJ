/* thumb.h - one small still picture of a clip, for the grid on the panel.
 *
 * Decodes the first frame of an image or video file with FFmpeg and scales it
 * to exactly width x height RGBA (stretched; clips and their thumbnails are
 * 16:9). HAP is decoded on the CPU here, which is fine for a single frame.
 * Blocking: tens of milliseconds from the SD card. The UI calls it when a slot
 * is first shown, not during playback of that slot.
 */
#ifndef TV_THUMB_H
#define TV_THUMB_H

#include <stdint.h>

/* rgba must hold width*height*4 bytes. Returns 0 on success, -1 if the file
 * cannot be opened or decoded (rgba is then untouched). */
int tv_thumb_load(const char *path, int width, int height, uint8_t *rgba);

#endif
