# Changelog

All notable changes to TurVJ. Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Versions follow [Semantic Versioning](https://semver.org/); 0.x means the
interfaces and file formats may still change.

## [Unreleased]

### Changed
- The top of the panel is laid out anew to make room for the beat slicer: the
  master level, the crossfader and the master effects are a little lower in
  height, BLACKOUT / FREEZE and the show's name share the line of the slicer's
  layer toggles, and the MIDI device and the count of broken shaders share one
  line with the messages. The hint "Start = blackout Select = freeze" left the
  panel (it is in the footer of the slicer's layer toggles and in the README).
- The cursor has two more rows between the master row and the layers (the
  slicer's layer toggles and its note keys). Going up from a slot now lands on
  the note key above it instead of on the second master effect.
- Triggering a column now stops the layers that have nothing in that column,
  so nothing of another column stays on air. It used to leave them playing.
- "Mapping: square tunnel" smooths its edges in the shader.

### Fixed
- A clip or generator started on a layer that showed nothing cut in at once
  when the layer's transition was a fade or a dip (so did a whole column
  started while nothing played). It now fades in over the transition time;
  the other kinds already came in through their mask.
- Plugging in a monitor (or changing to another one) while TurVJ ran could
  leave the handheld showing the desktop, with TurVJ still running but out of
  reach: the system switches the HDMI output off for a few seconds when a
  monitor appears, and the compositor then minimized TurVJ's panel window for
  good. TurVJ now opens a new panel window when the show output goes away and
  a moment after any display came or went.
- The forced output mode was one for all monitors, so the mode chosen for one
  monitor was pushed onto every other one as well (1280x720 chosen for a small
  monitor also onto a monitor behind an HDMI switcher, right after the system
  had set that monitor's own mode). The mode is now kept per monitor:
  `~/TurVJ/output.mode` has one line per monitor, and choosing a mode in
  "Output resolution" changes only the connected monitor's line. A file of an
  older version (one line, no monitor name) still applies to every monitor
  that has no line of its own.
- Most slots had no picture once a show had many clips: the panel kept the
  first 64 clip thumbnails it loaded for good and loaded no more. It now keeps
  256 and lets go of the one not used for the longest.
- A clip in a folder showed only the start of its path ("video/n") under its
  slot in the grid. It now shows the file's name, without the name prefix the
  browser groups such clips by ("apollo11_1.mov").
- Forcing an output mode larger than 1920x1080 (3840x2160) made the show
  output cover the place of the panel in the desktop's layout: the outputs
  overlapped, the panel's picture appeared inside the show picture and the UI
  broke. TurVJ now moves the panel to below the show picture in the same
  wlr-randr call that sets the mode, and checks the placement at every start.

- A forced output mode was refused on displays with a long name (64 characters
  and more): the connector name was cut off.

### Added
- Crop and mask of the output: "Output crop and mask" in the Menu+A menu.
  Per edge, the crop cuts part of the finished picture away and stretches the
  rest over the output, the mask blacks part of the output out. Set like the
  corner pin (L1/R1 edge, D-pad moves it, Y step, A edge back, X twice all
  back, B saves), applied before the pin, kept in `~/TurVJ/output.frame`. No
  extra rendering pass.
- Beat slicer, a master effect played like a piano: six note keys (1/1, 1/2,
  1/4, 1/8, 1/16, 1/32) right of the preview. While a key is held (A on
  the panel, a learned MIDI pad, a finger on the web page) the picture repeats
  a slice as long as that note at the current tempo; letting go ends it. Four
  toggles above the keys (V1..V4) choose the layers it covers; they are saved
  with the show (`slicelayers`). How it works: the first pass of the slice
  plays live while the pictures each clip shows are copied as they came from
  the decoder (for HAP the compressed texture, about 115 kB at 640x360), later
  passes upload those copies again - no seeking, no extra decoding, any codec
  and cameras included. Generators have their time wound back instead. The
  content keeps running underneath, so on release every layer is where it
  would have been without the slicer. A shorter note pressed while one is held
  takes over the same slice (its first part); a longer one starts a new slice.
  On the panel, left / right while A is held moves the held note to the next
  key, so the speed can be played without letting go.
  Limits: at most 48 MB of pictures per clip (a slice that needs more holds
  its last kept picture until it wraps); a slice shorter than the time between
  two pictures of the clip (1/32 at 240 BPM is 31 ms) holds one picture;
  effects, the beat given to shaders and generators that read the last frame
  (feedback) run on. If whatever held a key goes away without letting go (a
  closed web page, an unplugged pad), pressing and letting go of any note key
  on the panel ends the slicer; unplugging a MIDI device ends it too. New controls `slice <step>` (held) and
  `slicelayer <layer>`; the state has `slice` and `slicelayers`.
- `--press` knows `A` (let go of A) and `.` (wait), for testing held keys.
- The content list is a tree of folders: folders one level down in the clip
  folder (a clip there is named `folder/file.mov`), and inside a folder with
  more clips than fit on a page, groups by the start of the clips' names up to
  the first `_`; cameras, generators (Retro, Mapping, the rest) and effects.
  A opens a folder, B goes back, X closes. The web interface and the remote
  protocol accept clips one folder deep.
- `--press KEYS` presses pad buttons from the command line (tests of the UI).
- Resolume DXV 3 clips (normal quality, with or without alpha) are decoded by
  the GPU like HAP: `src/core/dxv.c` only undoes the packing. On the device
  three 1920x1080 DXV layers went from 30 to 43 fps and from 3.0 to 2.8 cores,
  three 960x540 layers from 32 to 45 fps and from 3.0 cores to 1.0.
  `TURVJ_DXV_CPU=1` forces the old software path.
- The video mode of the show output can be forced: "Output resolution" in the
  Menu+A menu lists the display's modes; the chosen one is kept in
  `~/TurVJ/output.mode` and set again at every start and hotplug (through
  `wlr-randr`).
- The parameter editor shows an X/Y pair of parameters (the centres) as one
  row; A on it lets the D-pad move the point over the picture.
- Transitions other than the crossfade, per layer: wipe sideways, wipe down,
  diagonal, iris, clock, blinds, checkerboard, dissolve, blocks, glitch, dip
  through black. X on the layer's transition time on the panel, a select on the
  web page, `xition <layer> <kind>` in the web API and in the composition file,
  `xition` as a control for MIDI learn. They also shape a layer being stopped.
- Effects: "Retro: VHS", "Retro: dither" (Bayer and noise dither), "Retro:
  halftone" (halftone dots, hatching), "Retro: ASCII", "Retro: LCD", "Retro: LED
  panel", "Retro: interlace", "Retro: vector monitor", "Retro: TV off", "Retro:
  datamosh", "Retro: floor", "Retro: console palettes", "Lens", "Beat zoom",
  "Radial aberration", "Heat haze", "Shape mosaic", "Comic", "Edge scan",
  "Stutter", "Solarize".
- Generators for projection mapping: cube, rotating plates, isometric cubes,
  masks, polygon tunnel, building scan, sweep, triangles, Truchet tiles,
  polygons, grid, stairs. More generators: XOR pattern, digital rain, TV
  static, seven-segment counter, equalizer bars, op art, globe, line stack,
  glitch blocks.
- Centre X / Y parameters (up to three quarters of the frame off-centre, so the
  centre can leave the picture) on rays, spiral, tunnel, rings, moire, curve,
  checker, gradient, feedback tunnel, the mapping tunnel, masks, cube and
  plates, and on the effects kaleidoscope, zoom/rotate, feedback, vignette,
  lens, beat zoom, radial aberration; the mirror got a Y axis position.
- Blend modes Luma key (the layer's dark parts are transparent) and Chroma
  key (its green parts are, with spill removal). Both cover like Alpha and cost
  one extra pass. Fixed thresholds, no parameters.
- Text generator `text.frag` ("Text (captions)"): the slot's text, typed in the
  web interface (`|` = new line), with ten animation presets (still, ticker,
  typewriter, jump on the beat, wave, slide in, blink on the beat, fly-through,
  torn signal, neon), size, height, colour and outline. Transparent around the
  letters. Shader files can make their own with `// @text`.
- A keyboard on the panel for that text (X in the parameter editor of a text
  generator, and right after one is put into a slot), with Czech letters. The
  text changes on the output while it is typed.
- `// @prepare` in a shader file: a `prepare()` that runs once per frame
  instead of once per pixel (docs/SHADERS.md).
- Generators: "Retro: full-screen blocks" (the falling blocks over the whole
  frame, as a source of its own), "Retro: paddle duel", "Retro: snake", "Retro:
  city defense", "Retro: road crossing", "Retro: duel".
- "Retro: platformer" has a hero who runs and jumps the gaps, walking critters
  and gems (parameter Characters; 0 gives the old empty world).
- Milestone 1, the vertical slice: one looping clip, shown in a preview on the
  panel and fullscreen on an external display when one is connected.
- HAP playback decoded by the GPU (Hap, Hap Alpha, Hap Q); own Snappy decoder
  and HAP frame parser with unit tests.
- Software playback of any other format FFmpeg decodes, uploaded as YUV 4:2:0.
- Panel UI: clip list, output preview, clip facts, FPS / CPU / GPU frame time,
  Czech texts.
- Pad control with D-pad auto-repeat; blackout (B) and freeze (Y); Menu+Start
  quits. Keyboard equivalents for development.
- HDMI hotplug handling (show window created/destroyed while running).
- Options `--clips`, `--res`, `--windowed`, `--play`, `--frames`, `--dump`,
  `--profile`, `--novsync`.
- Launcher through `gamepad-direct` and a desktop icon (`make install`).
- `make check`: warning-free build, unit tests, cppcheck, clang-format. A GitHub
  Actions workflow running it is prepared in `ci/` but not active yet (the push
  token lacks the `workflow` scope).
- Design document with the measurements the decisions rest on.

- Milestone 2, the composition engine: 4 layers x 8 columns, per-layer opacity,
  8 blend modes (alpha, add, screen, multiply, subtract, lighten, darken,
  difference), crossfade on trigger with a per-layer transition time, A/B
  crossfader, 2 effects per layer and 2 on the master, blackout, freeze.
- Shaders as files with declared parameters (`docs/SHADERS.md`), loaded from
  `shaders/` and `~/TurVJ/shaders`, hot-reloaded about once a second; a file
  that stops compiling keeps its last working version.
- 13 generators and 20 effects; all compile on the device (measured costs in
  `docs/DESIGN.md`).
- Tap tempo (X) and a beat clock for shaders (`u_beat`).
- Composition files (`--comp`, format in `src/core/comp_io.h`), `--trigger`;
  `examples/demo.turvj`.
- Windows clip converter with thumbnails (`tools/convert`).
- `tools/shader-bench.sh`: frame time and a picture of every shader, on the
  device.
- Shaders may declare up to 8 parameters; `prev()` gives shaders the previous
  frame of the composition (video feedback).
- Virtual analog video synth: the `vsynth` generator (two oscillators, cross
  modulation, wave shaper, colorizer, feedback) and three synth modules as
  effects (`vs_feedback`, `vs_colorizer`, `vs_wobble`).
- 10 more generators: hexgrid, voronoi, spiral, waveform, metaballs, flowfield,
  gridwarp, particles, moire, feedbacktunnel (24 generators, 23 effects in all).
- Clips are read from `/mnt/games/TurVJ/clips` (a folder of TurVJ's own on the
  games card), falling back to `~/TurVJ/clips`.
- With a show output the panel is redrawn every 3rd frame (`--ui-every`),
  which gives its GPU time to the show.
- `control` module: every performer action as data (the common path for the
  pad, MIDI and MIDI learn).
- **Grid UI modelled on Resolume Arena** (milestone 3): layers x slots grid with
  clip thumbnails, layer strips (opacity, blend, two effects, transition),
  master level / crossfader / master effects, column triggers, a content
  browser, and a parameter editor for the generator or effect under the
  cursor (live control of every shader parameter from the pad).
- Composition autosave to `~/TurVJ/session.turvj` (every 5 s when changed, and
  on exit; written atomically), loaded at start; Menu+A saves at once. A first
  start without a session fills the grid with the clips and generators found.
- Panic buttons in every screen: Start = blackout, Select = freeze. Menu+B
  stops all layers.
- L1/R1/L2/R2 auto-repeat while held.
- **Web interface** on port 8090 (`docs/WEB.md`): the whole grid, layer strips,
  effects, parameters, master, blackout/freeze/tap from any browser on the
  network, guarded by a PIN shown on the panel; clip thumbnails; text
  commands and JSON state for scripting.
- **Programmed shows**: a cue list (per layer: trigger a column, stop, or
  leave; duration in seconds or beats; loop) that plays itself, edited in the
  web page and saved with the composition.
- Retro-game style shaders (`retro_*`): 10 generators and 3 effects in the
  look of 8/16-bit games and computers - original motifs, no copies of
  particular games.
- **MIDI** (milestone 4): input through the ALSA sequencer with automatic
  connection of controllers (also ones plugged in later), a built-in preset
  for the Akai APC mini mk1 with LED feedback, MIDI learn (Menu+Y) saved to
  `~/TurVJ/midi.map`. See `docs/MIDI.md`.
- Verified on a real HDMI monitor (1280x720): show fullscreen at 60 fps with
  the UI on the panel.

- Thumbnails of generators and effects, rendered by TurVJ itself (a generator
  with its default parameters, an effect on a fixed test picture) and renewed
  when the shader file changes: in the grid and the content browser on the
  panel, and in the grid and pickers of the web page (`/thumb?...&kind=`).
- Nine more retro shaders that play themselves, all with original characters:
  `retro_racer` (road race), `retro_flyer` (biplane and enemies),
  `retro_rocks` (vector space rocks), `retro_chase` (maze chase),
  `retro_bricks` (paddle and bricks), `retro_swarm` (formation shooter),
  `retro_quest` (top-down village with NPCs), `retro_blocks` (falling blocks:
  classic well with score and next piece, or fullscreen without any UI) and the
  effect `retro_blockfall` (video rebuilt from falling blocks). 69 shaders.
- `tools/soak.sh`, the endurance test; its 30-minute result is in
  `docs/DESIGN.md` 2.8: memory and temperature stable, no faults.

- `tools/device/install-name.sh`: the address `http://turvj.local/` for the web
  interface (mDNS name through avahi, nginx redirect from port 80 to 8090).

- Beat accents can be switched off for the whole show (shaders then ignore the
  tempo) and the tempo reset to 120 BPM: Menu alone and Menu+Select on the pad,
  buttons on the web page, `accent` / `bpmreset` for MIDI maps and the web API.
- A PIN of your own for the web interface, the same on every start:
  `~/TurVJ/web.pin` (docs/WEB.md).

- Live camera input: a USB camera as a slot ("Cameras" in the content browser
  and on the web page), 640x480 uncompressed, with effects and layering like a
  clip. Needs the USB video driver, which the handheld's kernel lacks:
  `tools/device/build-uvc-module.sh` builds and installs it without replacing
  the kernel. Verified with a Logitech C920. See docs/CAMERA.md.

- The grid is 8 to 32 columns wide (it starts with 8). A "+" cell after the last
  column in the column row adds one (A), B on the column row removes the last
  column if it is empty. The panel shows eight columns and scrolls with the
  cursor. The composition file has a `columns N` line; web commands
  `columns add` / `columns remove` and a "columns" field in the state. The MIDI
  controller's 8 pad columns and column buttons stand for the eight columns the
  panel shows; MIDI learn stores the column relative to that window.
- Shows: named compositions with their cue list in `~/TurVJ/shows/<name>.turvj`.
  Menu+A opens the Shows menu: save, save as (on-screen keyboard), new empty
  show, load (a second press of A) and delete (X twice). The autosaved session
  stays the working copy and remembers the show's name, which is displayed in the
  top area. No web interface for shows yet.
- Crossfader sides from the pad: X on a layer's opacity cell cycles none, A, B;
  the layer shows A / B next to its percentage in the crossfader's colour.
- Preview of a generator: while the parameters or the text of a generator that
  is not on air are edited, the top-left preview shows it (192x108, framed and
  labelled PREVIEW) instead of the output.
- Triggering a column that is empty in every layer fades all layers out to black
  (the pause between songs).
- Corner pin of the projector output: "Output mapping" in the Menu+A menu.
  L1/R1 choose a corner, the D-pad moves it (Y switches fine and coarse steps),
  A puts the corner back, X twice puts all of them back, B saves and leaves.
  While it is being set the output shows a grid with the corner marked. It is
  kept in `~/TurVJ/output.warp`, apart from shows, because it belongs to the
  place and the projector. One quad for the whole output; it costs no extra
  pass.
- A session file that cannot be read is kept as `session.turvj.bad` instead of
  being overwritten by the next autosave.
- A pad that is unplugged and plugged in again is taken up again.

### Changed
- Menu+A opens the Shows menu instead of saving the session at once (the session
  is autosaved anyway; "save" in the menu writes the current show).
- Desktop icon of its own (`tools/device/turvj-icon.png`, drawn by
  `tools/device/make-icon.py`) instead of the theme's generic display.
- Web page: the column triggers sit exactly under their columns.
- Web page, wide screens: a layer's controls sit in one line above its slots,
  so the slots span the full width and their thumbnails are 16:9 with no empty
  space beside them.
- Up to 8 different generator scales at once (was 4).

### Known problems
- With two heavy generators layered over a clip the show drops to about 35 fps
  (the GPU is already at its top clock). One clip plus one generator holds 60.
- MIDI: charging the handheld while a USB controller is attached and Bluetooth
  LE MIDI have not been tried. The handheld has one USB-C port; a USB-C dock
  with HDMI and Ethernet was not recognised on it at all.
- Battery life is only an estimate from a 30-minute run (about one hour under
  a heavy load with HDMI). Without an HDMI monitor, on battery, the system's
  auto-sleep is not blocked by TurVJ. Clip
  thumbnails are loaded when a slot is first drawn, which stalls the picture
  for a moment per clip at start-up.
- The effect `retro_blockfall` costs about 16 ms on its own at 960x540: use it
  on a single layer.

### Fixed
- A camera's "decode error" caused by one damaged first frame no longer sticks:
  it goes away with the first good frame.
- Web interface unreachable now and then: the launcher switches Wi-Fi power
  save off while TurVJ runs and back on after. With it on, the handheld's
  Wi-Fi chip stalls while the link still looks connected.
- **Crash when switching clips and hang with software-decoded 960x540 clips.**
  Cause: a fault in Mesa 25.0.7 / Panfrost with tiled textures, reproduced
  outside TurVJ (GPU page faults, 500 ms stalls, a segfault inside the driver
  after textures are deleted). TurVJ now runs the driver with linear textures
  (`PAN_MESA_DEBUG=linear`), which measured the same speed. See DESIGN 2.6.
- The launcher no longer switches the GPU frequency governor: doing so caused
  kernel warnings in `panfrost_devfreq_target` and the handheld later froze.
- A clip whose frames change size inside the file could overflow a buffer on
  the software path; such frames are now skipped.
- UI drawing stalled 8 ms per frame waiting for the GPU (vertex buffer updated
  mid-frame). Geometry is now uploaded once per frame.

### Not verified yet
- The built-in pad's buttons in the new build (the user ran the first build
  through `gamepad-direct`; button paths were tested with a virtual keyboard).
- HDMI hotplug while running; HDMI modes other than 1280x720.
