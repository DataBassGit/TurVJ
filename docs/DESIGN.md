# TurVJ - design

TurVJ is a real-time VJ application for the Anbernic RG35XX Plus: the show goes
to an external display over HDMI, the user interface is on the handheld's own
640x480 panel, and it is played with the built-in buttons and a MIDI controller.

This document records what was measured on the device, what was decided from
those measurements, and what is still open. Numbers without a date were measured
on 2026-12-02 on the user's unit.

## 1. The device, as measured

| Fact | Value | How it was found |
|---|---|---|
| System | Debian 13 (trixie) arm64, kernel 7.2.0 (ROCKNIX build), "handtop" desktop | `uname`, `/etc/os-release` |
| CPU | Allwinner H700, 4x Cortex-A53, 480-1416 MHz, governor `schedutil` | `/sys/devices/system/cpu` |
| RAM | 975 MB total, about 630 MB available with the desktop idle; 3 GB swap | `free -m` |
| GPU | Mali-G31, Mesa 25.0.7 Panfrost, OpenGL ES 3.1, GPU clock 420-432 MHz | `eglinfo`, `dmesg` |
| GPU texture formats | S3TC (DXT1/3/5), BPTC, RGTC, ETC2, ASTC LDR | extension list |
| GPU extras | `EXT_shader_framebuffer_fetch`, `EXT_buffer_storage`, float targets | extension list |
| Hardware video decode | **None.** The kernel is built with `CONFIG_VIDEO_SUNXI` off: no Cedrus driver, no `/dev/video*` | `/proc/config.gz`, `ls /dev/video*` |
| Displays | DRM card1: `DSI-1` 640x480 (60 and 120 Hz), `HDMI-A-1`; compositor labwc (wlroots) | `/sys/class/drm`, `wlr-randr` |
| SD read speed | games card (mmcblk1, exFAT) 23 MB/s; system card (mmcblk0) 20 MB/s, sequential, cold cache | `dd`, 200 MB |
| MIDI | ALSA sequencer present; PipeWire Midi-Bridge; BlueZ 5.82 with the BLE-MIDI profile compiled in | `aconnect -l`, `strings bluetoothd` |
| USB | one OTG controller (musb) plus EHCI/OHCI host | `/sys/bus/platform/drivers` |

Not verified yet (needs the user's hardware): HDMI output with a real display,
charging while a USB device is attached, BLE-MIDI pairing. (Verified since: a
real HDMI display, and a USB MIDI controller on the port: `docs/MIDI.md`.)

### 1.1 GPU cost of one full-frame pass

Off-screen target, one pass, `glFinish` after each, 30 passes averaged.

| Shader | 1280x720 | 960x540 | 640x360 |
|---|---|---|---|
| copy a texture | 2.3 ms | 1.3 ms | 0.7 ms |
| YUV 4:2:0 to RGB (3 textures) | 2.9 ms | 1.6 ms | 1.0 ms |
| blend via framebuffer fetch (screen) | 3.5 ms | 2.0 ms | 1.1 ms |
| 9-tap blur, one direction | 7.2 ms | 4.0 ms | 1.9 ms |
| plasma (4 sin + palette) | 14.2 ms | 8.2 ms | 3.8 ms |
| 3-octave value noise with `sin` hash | 54.5 ms | 30.7 ms | 14.0 ms |

What follows from it:

- A frame at 60 fps is 16.7 ms, at 30 fps 33.3 ms. Sampling and blending video is
  cheap; **per-pixel maths is what is expensive**. A generator that looks trivial
  on a desktop GPU (noise with a `sin` hash) takes three frames at 720p.
- Generators and heavy effects must render at a lower resolution than the
  composition (their own target, scaled up when composited) and must avoid
  `sin`-hash noise (use a small noise texture instead).
- The default internal resolution is 960x540. 1280x720 is available but leaves
  room for about half as many effects.

### 1.2 Texture upload cost (upload + one draw)

| Frame | 1280x720 | 960x540 | 640x360 |
|---|---|---|---|
| DXT1 (compressed, as stored in HAP) | 2.0 ms | 1.8 ms | 1.3 ms |
| YUV 4:2:0 as three R8 textures | 3.8 ms | not valid (one run gave 209 ms, a one-off stall; to be re-measured) | 2.0 ms |
| RGBA8 | 9.3 ms | 5.6 ms | 3.0 ms |

RGBA upload is the slow one, so software-decoded video is uploaded as YUV planes
and converted in the fragment shader, never as RGBA.

### 1.3 CPU cost of decoding one frame (FFmpeg 7.1, one core)

12-second clips, noisy fractal content (close to a worst case for the codecs).

| Codec | 1280x720 | 960x540 | 640x360 | Size at 720p |
|---|---|---|---|---|
| MPEG-4 part 2, q4, GOP 15 | 9.2 ms | 5.6 ms | 2.7 ms | 2.0 MB/s |
| MPEG-2, q4, GOP 15 | 9.3 ms | 5.6 ms | 2.9 ms | 2.2 MB/s |
| MJPEG, q4 (intra only) | 11.5 ms | 6.8 ms | 3.3 ms | 2.9 MB/s |
| H.264 intra only, crf 20 | 19.0 ms | 11.4 ms | 5.7 ms | 2.4 MB/s |
| H.264, crf 20, GOP 30 | 22.7 ms | 13.6 ms | 6.6 ms | 1.2 MB/s |
| HAP (DXT1 + Snappy), TurVJ's GPU path | not measured separately; see 2.1 | | | 13.4 MB/s |

HAP file sizes for the same content: 7.5 MB/s at 960x540, 3.4 MB/s at 640x360.
These are upper bounds (noise does not compress); real footage is smaller.

## 2. Decisions

### 2.1 Clip format: HAP on the GPU, anything else through FFmpeg

There is no hardware video decoder to use, so "maximum hardware acceleration"
means: **let the GPU decode the texture.** A HAP frame is a block-compressed
texture (S3TC), which the Mali-G31 samples natively. TurVJ unwraps the frame
(Snappy, on the clip's own thread) and hands the blocks to the GPU; there is no CPU pixel
decoding at all. Playback of one HAP clip plus the whole UI costs 3.4 ms per
frame on the device (293 fps unthrottled).

The price is file size, and the SD card reads only about 20 MB/s:

| Resolution | HAP worst case | Layers that fit in 20 MB/s, streaming cold |
|---|---|---|
| 1280x720 | 13.4 MB/s | 1 |
| 960x540 | 7.5 MB/s | 2 |
| 640x360 | 3.4 MB/s | 5 |

Two things soften this. Real clips are smaller than the worst case, and short
loops end up in the Linux page cache after their first pass, after which they
are read from RAM. With about 600 MB of RAM available, the budget is roughly
**400 MB of loops in memory**: e.g. 50 seconds of 960x540 HAP in total across
the clips that are currently in use. Longer or larger clips stream from the
card. TurVJ does not preload clips itself; it relies on the page cache, which
gives the same effect without a second copy in memory. (To be confirmed in the
soak test: that the cache holds under memory pressure from the desktop.)

Recommended delivery format: **HAP, 960x540** for normal clips, 640x360 for
clips that will be layered three deep, 1280x720 for a single hero clip.

Everything else FFmpeg can decode (MJPEG, MPEG-4, H.264, ProRes, DXV ...) plays
through a software path on a decode thread and is uploaded as YUV. This is the
fallback for files the user did not convert. It works, but a 720p H.264 clip
takes 23 ms of one core per frame; three of them will not hold 30 fps.

#### Why not a custom codec

The user offered a custom codec. It was considered seriously and not chosen for
the first version, for these reasons:

- The obvious custom format (block-compressed frames + LZ4 + a frame index) is
  HAP with a different wrapper. LZ4 against Snappy changes size and speed by a
  few percent. It would cost a custom encoder and lose compatibility with every
  existing tool.
- What would really help on this device is a *smaller* GPU-ready stream, because
  the SD card is the bottleneck. That needs a rate-distortion-optimised block
  encoder (choose blocks so that they compress well, as Crunch/Basis do) or ASTC
  at 2-3.6 bits per pixel. Both are substantial encoder projects.
- So the decision is: ship HAP now, measure real bitrates with the user's
  footage, and only if the card turns out to be the limit in practice build the
  smaller format (working name TVC). The clip interface (`src/video/clip.h`) is
  format-neutral, so that would be a new frame source, not a redesign.

### 2.2 Rendering stack: SDL2 + OpenGL ES 3.0 as a client of labwc

TurVJ is an ordinary Wayland client. It opens a fullscreen window on the panel
and, while a display is connected, a second fullscreen window on HDMI. Both use
one GL context; the composition is rendered once into an off-screen target and
drawn into both.

The alternative is to stop the compositor and drive DRM/KMS directly. Reasons it
was not chosen:

- Measured overhead of going through labwc is small: presenting the UI window
  costs 2-3 ms of wall time per frame unthrottled (`ui-swap` in `--profile`),
  against a 16.7 ms frame. (wlroots can scan a fullscreen opaque client out
  directly; whether it does here was not checked.)
- Stopping the compositor means taking the whole desktop session down and
  bringing it back, on a device whose input, volume keys, power menu, HDMI mode
  picker and sleep handling all live in that session. A crash would leave the
  handheld without a usable screen. That is the wrong risk for a show tool.
- The handtop desktop already manages HDMI modes per monitor
  (`rg35xxh-display`); TurVJ inherits that instead of reimplementing mode
  setting.

Open: this comparison has no KMS-direct measurement, because that requires
stopping the user's session. If HDMI tests show dropped frames that the
compositor causes, measure it then.

Known interaction to settle on real hardware: on HDMI connect, handtop opens a
layout picker (monitor / extend / mirror). TurVJ needs **extend**; "monitor"
turns the panel off and "mirror" forces 640x480.

Behaviour:

- No HDMI: only the panel window exists; the show is visible in the preview.
- HDMI plugged in or removed while running: the show window is created or
  destroyed (`src/app/outputs.c`); the composition keeps rendering throughout.
- Frame pacing: exactly one window waits for vertical sync - the show window if
  there is one, otherwise the panel.
- Internal render size is independent of the HDMI mode (`--res`, default
  960x540) and is scaled to the display, letterboxed.

### 2.3 Language and build: C11, built on the device

- C11 with SDL2, OpenGL ES 3, FFmpeg's libavformat/libavcodec (and libavdevice for
  the camera), FreeType and
  (for MIDI) the ALSA sequencer: all packaged in Debian, all with C APIs.
- The device compiles the whole program in well under a minute, so there is no
  cross-compiler. `tools/deploy.sh` copies the tree over SSH and runs `make`
  there. Rust was the other candidate; a from-scratch build of the equivalent
  crates on a 1 GB Cortex-A53 takes far longer per iteration, and
  cross-compiling it from Windows against Debian's SDL/FFmpeg needs a sysroot.
- `src/core/` is pure C without any library dependency and holds everything that
  can be tested without a GPU. It is what the unit tests and CI exercise.

### 2.4 Performance rules learned on this GPU

- Never update a vertex buffer that an earlier draw of the same frame still
  uses: the Panfrost driver waits for the GPU. The first UI version flushed its
  batch mid-frame and lost 8 ms per frame to it. All 2D geometry is now uploaded
  once per frame into orphaned storage (`src/gfx/draw.c`).
- Clear a target instead of drawing a background over it (tile-based GPU: a
  cleared tile needs no reload).
- `glFinish` only for measurement, every 30th frame.

### 2.5 Render passes are the budget

Measured with `tools/shader-bench.sh` (960x540, whole frame with the panel UI,
vsync off, GPU governor `simple_ondemand`; baseline with one HAP clip 4.6 ms):

| Layer content | First version | After cutting passes |
|---|---|---|
| HAP clip + `invert` | 10.2 ms | 4.9 ms |
| HAP clip + `color` | 10.6 ms | 5.9 ms |
| HAP clip + `mirror` / `tile` / `pixelate` | 10.4 ms | 6.1-6.5 ms |
| HAP clip + `blur` (9 reads) | 16.3 ms | 9.9 ms |
| HAP clip + `kaleido` / `wave` / `rgbshift` / `glitch` | 8.6-16.5 ms | 10.6-10.8 ms |
| generators at `@scale 0.5` or lower | 4.3-6.9 ms | same |
| `checker` (full size) | 10.3 ms | 10.7 ms |

The first version rendered clip -> target -> effect -> target -> composite.
Now an effect samples a HAP texture directly, and the last shader of a layer
blends straight into the composition (`src/gfx/engine.c`), so a HAP clip with
one effect is a single pass, like a bare clip. Software-decoded clips still
need one conversion pass first: one more reason to convert clips to HAP.

Caveat on these numbers: with vsync off the GPU governor changes the clock
(420-648 MHz) under the measurement, so values a millisecond or two apart are
not a ranking. The launcher sets the governor to `performance` for shows; the
comparison of both governors on a layered composition is still to be measured.

### 2.6 A driver fault and its workaround (2026-12-02)

Symptoms seen in TurVJ: a segfault inside the GL driver when switching clips, a
hang or 3 fps with software-decoded 960x540 clips, `Unhandled Page fault in AS0`
and `gpu sched timeout` from panfrost in the kernel log, and once a frozen
handheld.

It is not TurVJ: a 100-line program that only creates single-channel textures
of a few sizes, uploads to them and draws shows the same. Alone, every size
works. Once other textures exist, uploads to some sizes (480x270, 480x288,
464x270 ..., i.e. the chroma planes of 960x540 video) take 225-300 ms per frame
with GPU faults, and after deleting textures the next upload segfaults in the
driver. Turning the driver's buffer cache off (`PAN_MESA_DEBUG=nocache`) does
not help; forcing linear texture layout (`PAN_MESA_DEBUG=linear`) removes every
symptom:

| Sequence of 8 texture sizes | default (tiled) | `linear` |
|---|---|---|
| upload + draw, textures kept | 1 ms, then 240-300 ms from the 3rd texture on | 1.0-1.5 ms throughout |
| same, textures deleted between | segfault, or 225-280 ms from the 5th on | 1.0-1.5 ms throughout |

Cost of the workaround, whole application with the HDMI monitor attached,
vsync off: three-layer demo 49.0 fps tiled vs 49.1 fps linear; HAP clip + blur
72.7 vs 74.2 fps. So TurVJ sets `PAN_MESA_DEBUG=linear` for itself at start
(`src/main.c`). Where exactly the fault is (Mesa's tiling code or the kernel
driver) was not investigated further.

Related: writing `performance` to the GPU's devfreq governor produced kernel
warnings in `panfrost_devfreq_target`; the launcher leaves the governor alone.

### 2.7 With a real HDMI display (1280x720, 2026-12-02)

| Composition (960x540 internal) | Frame time, vsync off |
|---|---|
| one HAP clip, panel redrawn every frame | 7.4 ms |
| one HAP clip, panel redrawn every 3rd frame | 5.9 ms |
| same at 1280x720 internal | 8.6 ms |
| demo: HAP clip + generator (add) + generator (difference) + master effect | 17.7 ms, about 51 fps with vsync |

A second output roughly doubles the cost of a simple frame compared with the
panel alone, and three layers with a master effect no longer hold 60 fps. The
show stays fluid at 50 fps, but this is the area to optimise next (merging the
master effect with the present pass, a cheaper Difference path).

### 2.8 Soak test: 30 minutes (2026-12-02)

`tools/soak.sh` runs the installed build for 30 minutes on a copy of the saved
show and drives it through the web API: every 10 s the next clip on layer 1
(HAP, H.264, MJPEG, a generator) and the next generator on layer 2, layer 3
coming and going, a layer effect toggling. HDMI 1280x720 attached, 960x540
internal, device on its charger. Sampled every 30 s (60 samples):

| | Start | During the run | End |
|---|---|---|---|
| Memory of the process (RSS) | 120 MB | 125 to 129 MB, following the content | 126 MB |
| Free memory of the system | 554 MB | 533 to 548 MB | 540 MB |
| Swap used | 0 | 0 | 0 |
| Temperature GPU / CPU / DDR | 52 / 52 / 52 C | level after about 8 minutes | 58 / 58 / 57 C, peak 60 C |
| Open files / threads | 15 / 6 | 15 to 17 / 4 to 7 | 15 / 6 |
| GPU faults in the kernel log | 0 | 0 | 0 |

No crash, no hang, no growth of memory, files or threads over about 180 content
switches; nothing in the kernel log. Frame rate over the run (1784 one-second
readings): 60 fps with one or two light layers, median 42, mean 43, worst
second 20.5 with three layers of which two are heavy generators. That is the
known cost of stacked generators (2.7), not a drift: the last minutes show the
same figures as the first.

**On battery (second run, same script, charger unplugged):** the gauge went
from 99 % to 49 % in 30 minutes (4.01 V to 3.87 V), which reads as roughly one
hour of show with an HDMI monitor and this deliberately heavy load. Treat it as
an order of magnitude: the gauge is not linear (6 % in the first 8 minutes, then
15 % within 2.5 minutes at an almost unchanged voltage). A run to empty would
give the real figure. Nothing else was using the battery: the CPU was 79 % idle
(TurVJ 35 % of one core, the compositor 18 %); the consumers are the GPU at its
top clock, the HDMI output, the backlight and Wi-Fi. Memory in this run: 134 MB
at start, level at 149 MB after five minutes (higher than the first run because
of the shader thumbnails and nine more shaders), 0 GPU faults, 57 to 59 C.

Auto-sleep: the system's idle script (`rg35xxh-autosleep`) does not sleep while
an HDMI monitor is connected, so the show is safe in the intended setup. Without
a monitor, on battery, the handheld would sleep after 10 minutes without a
button press even with TurVJ running (TurVJ does not block idle itself yet).

Seen during this session, not caused by TurVJ: the built-in panel went black
(backlight on) when the HDMI monitor was plugged in, before TurVJ was started,
while the compositor and the kernel kept sending a picture to it. Turning the
output off and on (`wlr-randr --output DSI-1 --off`, then `--on`) made the
panel driver initialise the panel again.

## 3. Structure

```
src/core/      logic with no OpenGL (unit-tested):
               snappy, hap        HAP frame unwrapping
               deck               the composition: grid (8 to 32 columns), layers, mix rules
               comp_io            composition <-> text
               shader_meta        shader file header, final GLSL source
               tempo              tap tempo, beat clock
               control            performer actions as data (pad, MIDI)
               padmap             buttons, D-pad repeat
               nav                cursor movement on the panel
               midi_map           MIDI bindings, learn, APC mini mk1 preset + LEDs
               cues               programmed show: cue list and its clock
               remote             web commands -> actions, state -> JSON
src/video/     clip.c: demux + decode thread per clip, GPU and software paths
               (a live camera is a clip too, through libavdevice, see CAMERA.md);
               camera.c: finding and naming cameras; thumb.c: still picture
               of a clip for the grid
src/gfx/       gl.c helpers; vidtex.c video textures + colour conversion;
               shaderlib.c shader files -> programs, hot reload;
               engine.c renders the deck (and the preview of one generator);
               draw.c 2D batch + text; textgen.c text for the text generator
src/app/       outputs.c panel and show windows, hotplug; ui.c the panel UI;
               app.c notices, autosave/load, named shows; midi.c ALSA sequencer;
               web.c HTTP server thread (page, JSON, commands)
src/main.c     start-up, the frame loop, shutdown
shaders/       built-in generators and effects
tests/         one program per group of core modules
tools/         deploy.sh, shader-bench.sh, device launcher, Windows converter
examples/      demo composition
docs/          this file, SHADERS.md, WEB.md, MIDI.md, CAMERA.md
```

## 4. Milestones

1. **Vertical slice (done):** one clip looping, shown in the panel preview and
   on HDMI if present, pad control, blackout and freeze, FPS and frame-time
   read-out. Verified on the device's panel and with two virtual outputs; not
   yet with a real HDMI display or by a person pressing the buttons.
2. **Composition engine (done):** layers x columns grid, opacity, blend modes,
   crossfade, shader effects and generators loaded from files with declared
   parameters and hot reload, fallback when a shader fails. The hang with a
   software-decoded clip + effect was a driver fault, worked around (2.6).
3. **Grid UI (done):** layout modelled on Resolume Arena, content browser,
   parameter editor, autosave/load, panic buttons. Tested on the device with
   simulated button presses; the real pad still needs the user's hands.
4. **MIDI (done, works with the real APC mini mk1):** ALSA sequencer, automatic
   connection, MIDI learn, APC mini mk1 preset with LEDs (`docs/MIDI.md`).
5. Windows converter with thumbnails; tap tempo (done). Added on request:
   web interface with show programming, video synth, retro shaders.
6. **30-minute soak test (done, 2.8):** on the charger and on battery; memory
   and temperature stable, no faults; roughly one hour on battery under load.

## 5. Open questions for the user

Answered 2026-12-02: the APC mini is a mk1; clips live in a new folder on the
games card (`/mnt/games/TurVJ/clips`).

- Which earlier video synth did the user mean ("we already made a great one
together")? Not found in earlier sessions or project folders; `vsynth` was
written from scratch.
