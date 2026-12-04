# Live camera input

A USB camera can be used like a clip: effects, blend modes, layering and the
crossfader all work on it.

## Using it

1. Connect the camera to the handheld's USB-C port **through a powered USB
   hub** (one with its own power supply). The port alone does not supply
   enough power for a webcam: without the hub the camera fails to start or
   drops out.
2. In the grid, open the content of a slot (X on the pad, or the slot picker on
   the web page): cameras that are present are listed after the clip files as
   "Camera: <name of the camera>".
3. Trigger the slot like any other.

In a saved show a camera slot is a clip named `cam:N`, which stands for the
device `/dev/videoN`. If the camera is not there when the slot is triggered, the
layer shows an error and the rest of the show carries on; if it is unplugged
while on air, its last picture stays.

## What it does

The camera is opened at 640x480, 30 fps, uncompressed (YUYV): that fits USB 2.0
(18 MB/s) and needs no decoding, only a colour conversion and one texture
upload per picture. A camera that does not offer this mode is opened with its
own default. There is no read-ahead: the newest picture is shown, older ones
are dropped. Opening the camera takes a moment and happens when the slot is
triggered, like opening a clip.

Measured on the device (Logitech C920, HDMI 1920x1080, 960x540 internal): camera
with the "edge glow" effect, about 40 fps; the limit there is the 1080p output
and the effect, not the camera.

## The kernel driver

The handheld's kernel (Handtop, which runs ROCKNIX's kernel 7.2.0 unchanged) has
no USB video driver: a camera shows up on USB but no `/dev/video` device
appears. `tools/device/build-uvc-module.sh install`, run once on the handheld,
builds and installs it as three modules (`uvcvideo`, `uvc`,
`videobuf2-vmalloc`) next to the kernel's own; the kernel itself is not
replaced. After that the driver loads by itself when a camera is plugged in.

The script follows Handtop's own recipe for extra modules (the exact ROCKNIX
kernel tree, ROCKNIX's configuration, the same GCC release) and refuses to
build unless the tree reproduces the running kernel's symbol versions: on
2026-12-02 all 1515 versions used by ROCKNIX's modules and all 338 exported by
the video, media, USB and input code the driver relies on were identical. It
needs about 3 GB in `~/kbuild` (can be deleted afterwards) and took a few
minutes after the downloads.

A new ROCKNIX kernel (a re-flashed, newer Handtop) needs the modules built
again for it; the script stops if the running kernel is not the one it knows.

## Not tested

More than one camera, cameras other than the C920, MJPEG modes (720p and up),
a camera together with a MIDI controller on a hub, and long runs.
