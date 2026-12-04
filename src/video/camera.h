/* camera.h - live video inputs (USB cameras through V4L2).
 *
 * A camera is used like a clip: a slot of kind "clip" whose name is "cam:N"
 * stands for the capture device /dev/videoN. The clip player (clip.h) opens it
 * as a live source: no looping, no read-ahead, always the newest picture.
 *
 * The handheld's kernel needs the USB video driver for any camera to appear:
 * tools/device/build-uvc-module.sh.
 */
#ifndef TV_CAMERA_H
#define TV_CAMERA_H

#include <stddef.h>

#define TV_CAMERA_PREFIX "cam:"
#define TV_CAMERA_MAX 4

typedef struct {
    int number;     /* N of /dev/videoN */
    char name[16];  /* slot name, "cam:N" */
    char label[64]; /* what the device calls itself, e.g. "HD Pro Webcam C920" */
} tv_camera;

/* 1 if `slot_name` names a camera ("cam:" followed by a number 0..63). */
int tv_camera_is_name(const char *slot_name);

/* Writes the device path of camera slot `slot_name` to `path`. Returns 0, or
 * -1 if it is not a camera name. */
int tv_camera_device(const char *slot_name, char *path, size_t cap);

/* 1 if `path` is a video capture device node (what tv_camera_device writes). */
int tv_camera_is_device(const char *path);

/* Lists the capture devices present right now (at most `max`). A USB camera
 * registers two nodes, picture and metadata; only the picture one is listed.
 * Returns how many were found. Cheap enough to call when a list is opened. */
int tv_camera_list(tv_camera *out, int max);

#endif
