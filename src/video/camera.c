/* camera.c - see camera.h. */
#include "camera.h"

#include <fcntl.h>
#include <linux/videodev2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define DEVICE_PREFIX "/dev/video"
#define MAX_NUMBER 63

/* The N of "cam:N", or -1. */
static int camera_number(const char *slot_name)
{
    size_t plen = strlen(TV_CAMERA_PREFIX);
    if (!slot_name || strncmp(slot_name, TV_CAMERA_PREFIX, plen) != 0) {
        return -1;
    }
    const char *digits = slot_name + plen;
    if (!digits[0] || strlen(digits) > 2 || strspn(digits, "0123456789") != strlen(digits)) {
        return -1;
    }
    int n = atoi(digits);
    return n <= MAX_NUMBER ? n : -1;
}

int tv_camera_is_name(const char *slot_name)
{
    return camera_number(slot_name) >= 0;
}

int tv_camera_device(const char *slot_name, char *path, size_t cap)
{
    int n = camera_number(slot_name);
    if (n < 0) {
        return -1;
    }
    snprintf(path, cap, DEVICE_PREFIX "%d", n);
    return 0;
}

int tv_camera_is_device(const char *path)
{
    return path && strncmp(path, DEVICE_PREFIX, strlen(DEVICE_PREFIX)) == 0;
}

int tv_camera_list(tv_camera *out, int max)
{
    int count = 0;
    for (int n = 0; n <= 15 && count < max; n++) {
        char path[32];
        snprintf(path, sizeof path, DEVICE_PREFIX "%d", n);
        int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            continue;
        }
        struct v4l2_capability cap;
        memset(&cap, 0, sizeof cap);
        if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0) {
            unsigned caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;
            /* Picture capture only: not the metadata node, and not a video
             * decoder (those are "memory to memory" devices). */
            if ((caps & V4L2_CAP_VIDEO_CAPTURE) && (caps & V4L2_CAP_STREAMING) &&
                !(caps & (V4L2_CAP_VIDEO_M2M | V4L2_CAP_VIDEO_M2M_MPLANE))) {
                tv_camera *c = &out[count++];
                c->number = n;
                snprintf(c->name, sizeof c->name, TV_CAMERA_PREFIX "%d", n);
                snprintf(c->label, sizeof c->label, "%.60s", (const char *)cap.card);
            }
        }
        close(fd);
    }
    return count;
}
