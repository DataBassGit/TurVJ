# Quick start

Five minutes, with the demo show that comes with the image. Plug in HDMI, tap
the **TurVJ** icon. The handheld's screen is the control panel; the picture
goes to HDMI.

## The panel

Top left is a preview of the output, next to it the master level, the
crossfader, the tempo and the beat slicer. Below are the four layers, **V4** at
the top, **V1** at the bottom, each with a strip (opacity, blend mode,
transition, two effect cells) and a row of slots. The row under the layers
triggers whole columns. The bottom line always says what the buttons do where
the cursor is.

## Play something

1. Move the cursor with the **D-pad** to a slot with a picture and press **A**.
   It plays on that layer.
2. Go to another slot on the same layer and press **A**: the layer fades from
   one clip to the other.
3. Start a clip on a second layer. Put the cursor on that layer's strip and
   press **L2 / R2** to go through the blend modes, **L1 / R1** on the
   opacity to mix it.
4. Move down to the column row and press **A** on a number: the whole column
   starts at once, and layers that have nothing in that column fade out.
5. **B** on a slot stops the layer. **Menu + B** stops everything.

## Effects and generators

- The two small cells on a layer's strip are its effects. **X** on a cell
  picks an effect, **A** switches it on and off, **Y** opens its parameters.
- In the parameter list, up/down choose, left/right change, **A** puts a value
  back, **B** leaves.
- **X** on an empty slot opens the content browser: clips, cameras and
  generators. Generators are pictures made by a shader; they have parameters
  too (**Y**).

## Tempo

**Menu + X**, tapped in time, sets the tempo. Many generators and effects
move with it. The beat slicer is the row 1/1 .. 1/32 next to the preview: hold
**A** on a note and the picture repeats a slice of that length until you let
go.

## Fit the picture to the wall

**Menu + A** opens the menu:

- **Output resolution**: pick the video mode for this monitor or projector.
- **Output mapping**: the corner pin. **L1 / R1** choose a corner, the D-pad
  moves it, **B** saves.
- **Output crop and mask**: cut the edges of the picture away, or black out
  what falls beside the screen.

All three are remembered for next time.

## Save your show

**Menu + A**, then **Save as new show…**: type a name on the on-screen keyboard, **Y**
saves. What you are working on is also saved by itself all the time, so a flat
battery loses nothing.

## The web remote

Connect the handheld to Wi-Fi (Handtop's network icon). Open
`http://<ip-of-handheld>:8090/` on a phone or laptop in the same network and
type the PIN shown in the header of the panel. The page does everything the
panel does and adds cue lists that play a show by themselves.

## A MIDI controller

Plug it into the USB-C port through a **powered USB hub** (the port alone does
not supply enough power; the same goes for a webcam). An Akai APC mini (mk1)
works at once: pads are the slots, faders the layers. For anything else put the cursor
on a control, press **Menu + Y** and move the knob or press the key you want
for it.

## Buttons that work everywhere

| | |
|---|---|
| Start | blackout on / off |
| Select | freeze on / off |
| Menu + X | tap tempo |
| Menu + A | shows, output settings |
| Menu + B | stop all layers |
| Menu + Start | quit |

The complete list is in the [README](../README.md#controls).
