# OSC in TurVJ

TurVJ listens on one UDP port for Open Sound Control messages and carries them
out through the same control vocabulary as the panel, MIDI and the web
interface. From a laptop running TouchDesigner or Max/MSP, from a lighting
desk, from a phone, or from a shell: anything that can send a UDP packet to
the handheld can drive it.

```
turvj --osc 9000     listen on UDP port 9000 (the default)
turvj --no-osc       start without OSC input
```

If the port is taken or cannot be opened, TurVJ says so on stderr and runs
without OSC input; everything else keeps working. Messages are read at most 64
packets per frame, so a burst never starves the picture.

## Every control has an address

The addresses are not a separate table to keep in step with the app: every
control gets its address automatically when it is declared, generated from
what the control already is - its kind and its indices (`src/core/osc_map.c`).
`tv_osc_declare_all()` declares the whole vocabulary at start, so from the
moment TurVJ runs every control can be reached over the wire.

L = layer 0..3, C = column 0..31, F = effect slot, P = parameter 0..7:

| Address | What it does | Numbers |
|---|---|---|
| `/layer/L/slot/C` | trigger that clip or generator | none (press) |
| `/column/C` | trigger a whole column | none (press) |
| `/layer/L/clear` | stop the layer | none (press) |
| `/layer/L/bypass` | mute the layer | any number above 0 flips once |
| `/layer/L/fx/F` | effect F of the layer on/off | any number above 0 flips once |
| `/master/fx/F` | master effect F on/off | any number above 0 flips once |
| `/layer/L/blend/next` | blend mode one step forward | none (press) |
| `/layer/L/blend/prev` | blend mode one step back | none (press) |
| `/layer/L/xition/next` | transition kind one step forward | none (press) |
| `/layer/L/xition/prev` | transition kind one step back | none (press) |
| `/layer/L/side/a` | crossfader side A | any number above 0 flips once |
| `/layer/L/side/b` | crossfader side B | any number above 0 flips once |
| `/layer/L/select` | select the layer for the parameter controls | none (press) |
| `/layer/L/slicelayer` | the beat slicer covers the layer or not | any number above 0 flips once |
| `/layer/L/opacity` | opacity | 0..1 |
| `/layer/L/transition` | transition time | 0..1 maps to 0..5 s |
| `/master/opacity` | master level | 0..1 |
| `/master/crossfade` | crossfader | 0 = side A .. 1 = side B |
| `/param/P` | parameter P of the selected layer's focus | 0..1 |
| `/slice/N` | hold the beat slicer at note N | none (press); N is 1, 2, 4 .. 32 |
| `/blackout` | blackout | any number above 0 flips once |
| `/freeze` | freeze | any number above 0 flips once |
| `/tap` | tap tempo | none (press) |
| `/accent` | shaders follow the beat or ignore it | any number above 0 flips once |
| `/bpmreset` | tempo back to 120 BPM | none (press) |

A message with no numbers presses a button. Toggles take any number above 0 as
"on" and apply their flip once per message, so sending the same toggle twice
turns it off and on again. Continuous controls clamp to 0..1. Addresses are
matched exactly, case sensitively; unknown addresses are ignored.

## Sending

Binary OSC packets only - plain messages and bundles (bundles are unwrapped in
order, nested ones too). Argument types `i`, `f` and `d` all become the one
number a control takes; `T`/`F` become 1/0; strings and blobs are skipped.
From a shell, with any OSC sender:

```
sendosc localhost 9000 /layer/0/opacity 0.5
sendosc localhost 9000 /blackout
sendosc localhost 9000 /master/crossfade 0.7
```

A bundle of the three arrives and is carried out in order, within one frame.

## What was and was not tested

The address generation, the decoder (messages, bundles, nested bundles, every
argument type, damaged packets) and applying are unit-tested:
`tests/test_osc_map.c`, 85 checks, part of `make test`. The UDP side
(`src/app/osc.c`) is thin - open a socket, declare the vocabulary, read
packets per frame - but has not been run against a real sender on the device
yet.
