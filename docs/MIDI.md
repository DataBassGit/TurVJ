# MIDI in TurVJ

TurVJ listens on the ALSA sequencer. Any hardware MIDI input that appears there
is connected automatically, at start and while TurVJ runs: a USB controller on
the handheld's OTG port, or a Bluetooth LE controller paired with the system.
The header of the panel shows the name of the connected controller.

**Use a powered USB hub.** A bus-powered controller such as the Akai APC mini
needs a hub with its own power supply between it and the handheld. Straight
from the handheld's port it is not reliable: the port does not supply enough
power, and the device fails to start or drops out.

## Akai APC mini (mk1): the built-in preset

```
          col 1 ................ col 8          round buttons
row 8  [ clip slots of layer 4          ]   (82) stop layer 4
row 7  [ clip slots of layer 3          ]   (83) stop layer 3
row 6  [ clip slots of layer 2          ]   (84) stop layer 2
row 5  [ clip slots of layer 1          ]   (85) stop layer 1
row 4  [ functions of layer 4           ]   (86) tap tempo
row 3  [ functions of layer 3           ]   (87) freeze
row 2  [ functions of layer 2           ]   (88) blackout
row 1  [ functions of layer 1           ]   (89) master effect 1 on/off
       [ trigger column 1 ........... 8 ]   [shift]
faders   1-4 opacity of layers 1-4   5-8 parameters 1-4   9 master
shift +  1-4 transition time         5-8 parameters 5-8   9 crossfader
```

Function rows, by column: 1 bypass the layer, 2 effect 1 on/off, 3 effect 2
on/off, 4 blend mode back, 5 blend mode forward, 6 crossfader side A, 7 side B,
8 select this layer for the parameter faders.

The grid can be wider than eight columns (8 to 32), but the controller has eight
pad columns. Its pads and its column buttons stand for the eight columns the
panel shows at that moment: when the panel's view scrolls sideways with the
cursor, the pads follow it, and the LEDs show those columns. MIDI learn stores
the column relative to that window (the first column on screen is 0), so a
learned pad keeps meaning "the n-th column on screen".

The parameter faders address the selected layer: its generator if one is
playing, otherwise its first effect. Moving the cursor on the panel to a layer
selects that layer too.

LEDs: clip pads are yellow when loaded, green when playing, blinking green
while fading out. Bypass is red, an effect is green when on and yellow when
assigned but off, the selected layer's last pad is green. Round buttons light
for playing layers, freeze and master effect; blackout blinks; tap flashes with
the tempo.

The APC mini **mk2** sends the same notes and controllers, so it controls
TurVJ, but its LEDs use a different protocol and stay dark.

## MIDI learn

Put the cursor on what you want to control (a slot, a layer's opacity, the
master, an effect cell, a column, or a parameter in the parameter editor),
press **Menu+Y**, then move the fader or press the pad. The binding replaces
whatever that fader or pad did before and is saved to `~/TurVJ/midi.map`.
Delete that file to return to the APC mini preset.

A note key of the beat slicer (1/1 .. 1/32) learned to a pad works like the key
on the panel: the slicer is on while the pad is held (`slice <step>`). With two
pads held, letting go of the first leaves the second in force. Its layer
toggles (`slicelayer <layer>`) are ordinary buttons.

The file is text, one binding per line:

```
bind note|cc <channel 0-15> <number> <shift 0|1> <action> <a> <b>
```

Actions and their two numbers are listed in `src/core/control.h`.

## What was and was not tested

Tested on the handheld (2026-12-02) with a simulated controller: a program that
registers on the sequencer as "APC MINI", presses pads, moves faders and
records what TurVJ sends back. Triggering, faders, shift, connect/disconnect
and the LED colours matched.

Tested with the real APC mini mk1 (2026-12-02): connected to the handheld's
USB-C port through a plain USB-C to USB-A adapter, on battery, no hub. The
system lists it as "APC MINI", TurVJ connects to it by itself in both
directions, and the owner confirmed that it works. The first three attempts to
plug it in failed at USB level (the kernel could not read the device); pulling
the adapter out and putting it back fixed it, so a failed start is worth one
more try before suspecting anything else.

That single run without a hub is not something to rely on: in later use the
APC mini worked only through a powered hub (see the note at the top).

Not tested: charging the handheld while a USB controller is connected (there
is only one USB-C port; a USB-C dock with HDMI and Ethernet was not recognised
by the port at all), and Bluetooth
LE MIDI pairing (the installed BlueZ 5.82 has BLE-MIDI support compiled in).
