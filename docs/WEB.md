# Web interface

While TurVJ runs it serves a web page on port **8090** of the handheld
(`http://<ip-of-handheld>:8090/`). The page controls everything the panel can
and is where shows are programmed. Any browser on the same network works; no
internet connection is needed (the page loads nothing from outside).


**Address.** `http://<address of the handheld>:8090/`. After running
`sh tools/device/install-name.sh` once on the device it is also
`http://turvj.local/` (no port), on computers and phones that resolve mDNS
names; the name follows the handheld when its IP address changes.

## Access

The page itself is public on the local network; every call that reads or
changes state needs the **PIN** shown in the header of the handheld's
panel (a new one each start). The browser asks once and remembers it. After 10
wrong PINs from one address the server refuses that address for 30 seconds,
and after 30 wrong PINs within a minute from all addresses together it serves
only browsers that have already entered the right PIN, until the minute is over.

This keeps other people on the same Wi-Fi from fiddling with the show; it is
not strong security (6 digits, plain HTTP). Do not expose the port to the
internet.

**Your own PIN.** By default TurVJ makes a new random 6-digit PIN on every
start. To keep one PIN, put it (4 to 8 digits, nothing else) in the file
`~/TurVJ/web.pin` on the handheld:

```sh
echo 123456 > ~/TurVJ/web.pin && chmod 600 ~/TurVJ/web.pin
```

It is used from the next start. A short PIN that never changes is easier to
guess over time than a fresh 6-digit one. To make up for it the total limit on
wrong PINs is tighter for short PINs: 3 a minute for 4 digits, 6 for 5 digits
(30 from 6 digits up). Delete the file to go back to random PINs.

## Shows: the cue list

A show is a list of cues. A cue says, for each layer, what to do when the cue
starts - trigger a column, stop the layer, or leave it alone - and how long the
cue lasts, in seconds or in beats of the current tempo. "Play" starts at the
first cue (or the selected one) and moves on automatically; at the end it loops
or stops. "Go" jumps to a cue by hand. The list is saved with the composition.
Named shows (saving, loading and deleting a composition with its cue list) are
handled on the panel only, with Menu+A; the web interface has no commands for
them yet.

## API (for the page; plain HTTP, no TLS)

All `/api/` and `/thumb` requests carry the header `X-Pin: <PIN>`. Wrong or missing PIN:
`403`. Unknown path: `404`. Malformed command: `400` with a text reason.

### `GET /api/state`

The whole live state, cheap enough to poll 4-5 times a second:

```json
{
  "bpm": 120.0, "beat": 34.52, "master": 1.0, "crossfade": 0.5,
  "blackout": 0, "freeze": 0, "accent": 1, "slice": 0, "slicelayers": 15, "fps": 60.0, "selected": 0, "librev": 3, "columns": 8,
  "output": "HDMI 1280x720",
  "masterfx": [ {"name": "vignette.frag", "on": 1, "p": [-1,-1,-1,-1,-1,-1,-1,-1]},
                {"name": "", "on": 0, "p": [-1,-1,-1,-1,-1,-1,-1,-1]} ],
  "layers": [
    { "opacity": 1.0, "blend": 0, "side": 0, "transition": 0.5, "xition": "fade", "bypass": 0,
      "active": 2, "error": "",
      "fx": [ {"name": "", "on": 0, "p": [...8]}, {"name": "", "on": 0, "p": [...8]} ],
      "slots": [ {"kind": 1, "name": "clip.mov", "p": [...8]}, ... one per column ] },
    ... 4 layers, index 0 = bottom layer (V1)
  ],
  "cues": { "running": 0, "index": -1, "loop": 1, "elapsed": 0.0,
            "list": [ {"name": "Intro", "dur": 8.0, "unit": "b", "cols": [0,-1,-1,-2]}, ... ] }
}
```

- A slot with a text (text generators only) also has `"text": "..."`.
- `kind`: 0 empty, 1 clip, 2 generator. `side`: 0 none, 1 A, 2 B. `blend`:
  index into `blends` of the library.
- `p`: the 8 stored parameter values, each 0..1 (normalised) or -1 = "the
  shader's default".
- `cols` of a cue, one per layer (index 0 = V1): column (0-based) to trigger, -1 =
  leave the layer alone, -2 = stop the layer. `unit`: `"s"` seconds, `"b"`
  beats. `index`: the cue on air, -1 if none. `elapsed`: seconds since it started.
- `columns`: how many columns the grid has (8..32); every layer's `slots` has that many entries.
- `accent`: 1 = beat accents on, 0 = off (shaders then ignore the tempo).
- `librev` changes when shaders were added or changed: fetch the library again.

### `GET /api/library`

```json
{
  "blends": ["Alpha", "Add", ...],
  "clips": ["a.mov", "b.mov"],
  "sources": [ {"file": "plazma.frag", "name": "Plazma",
                "params": [ {"label": "Rychlost", "min": 0, "max": 3, "def": 1}, ... ]} ],
  "effects": [ ...same shape as sources... ]
}
```

A parameter's real value is `min + (max - min) * p`; a stored `-1` shows as `def`.
A source that shows the slot's text has `"text": 1` after its name: the page
then offers a text field above its parameters.

### `GET /thumb?name=<url-encoded clip file name>`

The clip's thumbnail: the `.jpg` the converter wrote next to the clip, or, if
there is none, the clip's first frame as a 160x90 BMP. `404` if the clip cannot
be read. Needs the `X-Pin` header like the API, so the page fetches thumbnails
with `fetch()` and shows them through `blob:` URLs; the PIN never goes in a URL.

### `GET /thumb?name=<shader file name>&kind=source|effect`

The picture of a generator (default parameters) or of an effect (applied to a
fixed test picture), 160x90 BMP, rendered by TurVJ itself shortly after start
and again when the shader file changes. `404` until it has been rendered.
Needs the `X-Pin` header.

### `POST /api/cmd`

Body: one or more commands, one per line, plain text. Answer: `200 ok` if
every line was understood, else `400` and the first bad line.

```
ctl <action> <a> <b> <value>
xition <layer> <kind>   fade wipe wipev diagonal iris clock blinds checker dissolve blocks glitch dip
slot <layer> <column> clip|source|empty <file name>
text <layer> <column> <the text; | = new line; nothing = the default>
fx <layer, or -1 for master> <index 0|1> <file name, or none>
param slot|fx|mfx <layer> <index> <parameter 0..7> <value 0..1, or -1 = default>
cue add <dur> s|b <c0> <c1> <c2> <c3> <name>
cue set <i> <dur> s|b <c0> <c1> <c2> <c3> <name>
cue del <i>
cue move <from> <to>
cue go <i>          start cue i now (the list keeps running if it was)
cue play            start the list from the top
cue stop            stop advancing (what is on air stays)
cue next / cue prev
cue loop 0|1
tap
save
columns add        one more column at the right end (at most 32)
columns remove     drop the last column; refused while it holds anything, or at 8
```

`ctl` actions (the same vocabulary as the pad and MIDI, `src/core/control.h`):
buttons act when `value` > 0 - `trigger <layer> <column>`, `column <column> 0`,
`clear <layer> 0`, `bypass <layer> 0`, `fx <layer|-1> <index>` (toggle),
`blend <layer> <+1|-1>`, `xition <layer> <+1|-1>` (next / previous kind of
transition), `side <layer> <1|2>`, `select <layer> 0`,
`blackout 0 0`, `freeze 0 0`, `tap 0 0`, `accent 0 0` (beat accents on/off),
`bpmreset 0 0` (tempo back to 120), `slicelayer <layer> 0` (toggle: does the
beat slicer cover that layer; bit `layer` of `slicelayers` in the state); one is
held - `slice <step> 0` with `value` > 0 starts repeating a slice as long as the
note of step 0..5 (1/1 .. 1/32) and with `value` 0 ends it, if that note is
still the one in force (`slice` in the state is its divisor, 0 = off; a page
must send the 0 when the finger lifts, or the slicer stays on until a note key
is pressed and let go on the panel); continuous ones take `value` 0..1 -
`opacity <layer> 0`, `master 0 0`, `crossfade 0 0`, `transition <layer> 0`
(0..1 = 0..5 s), `param <index> 0` (parameter of the selected layer).

`param`: for `slot`, `<layer> <index>` are layer and column; for `fx`, layer and
effect index; for `mfx`, layer is ignored and index is the master effect.

`text` needs a filled slot; putting other content into the slot clears it.
At most 95 bytes are kept.

Layers, columns, indices are 0-based. File names may contain spaces: they are
the rest of the line.
