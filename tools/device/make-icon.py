#!/usr/bin/env python3
"""Draws TurVJ's desktop icon: tools/device/turvj-icon.png (256x256).

A pixel skull in terminal green on black, with a torn, colour-split signal:
magenta and cyan ghosts behind it, two rows knocked sideways, scanlines.
Run: python3 make-icon.py   Needs Pillow."""
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

S = 4          # supersampling
N = 256 * S    # working size

SKULL = [
    "....XXXXXXXX....",
    "..XXXXXXXXXXXX..",
    ".XXXXXXXXXXXXXX.",
    "XXXXXXXXXXXXXXXX",
    "XXXXXXXXXXXXXXXX",
    "XX.....XX.....XX",
    "XX.....XX.....XX",
    "XX..oo.XX.oo..XX",
    "XXX...XXXX...XXX",
    "XXXXXXX..XXXXXXX",
    ".XXXXX....XXXXX.",
    "...XXXXXXXXXX...",
    "...X.X.XX.X.X...",
    "...X.X.XX.X.X...",
    "....XXXXXXXX....",
]
TORN = {2: 2, 10: -2, 13: 1}   # row -> sideways shift in cells
CELL = 12 * S
X0 = (N - 16 * CELL) // 2
Y0 = (N - len(SKULL) * CELL) // 2 + 2 * S


def skull(colour, dx=0, dy=0, eyes=None, torn=True):
    layer = Image.new("RGB", (N, N), 0)
    d = ImageDraw.Draw(layer)
    for r, row in enumerate(SKULL):
        shift = TORN.get(r, 0) * CELL // 2 if torn else 0
        for c, ch in enumerate(row):
            fill = colour if ch == "X" else eyes if ch == "o" else None
            if fill:
                x, y = X0 + c * CELL + shift + dx, Y0 + r * CELL + dy
                d.rectangle([x, y, x + CELL - 1, y + CELL - 1], fill=fill)
    return layer


def rounded_mask(inset, radius):
    m = Image.new("L", (N, N), 0)
    ImageDraw.Draw(m).rounded_rectangle([inset, inset, N - 1 - inset, N - 1 - inset], radius, fill=255)
    return m


# background: black with a green cast and scanlines
img = Image.new("RGB", (N, N), (4, 12, 8))
d = ImageDraw.Draw(img)
for y in range(0, N, 6 * S):
    d.rectangle([0, y, N, y + 2 * S], fill=(8, 26, 16))

# colour-split ghosts, then the skull itself with its glow
ghosts = ImageChops.add(skull((255, 0, 110), dx=-7 * S, dy=-2 * S), skull((0, 170, 255), dx=7 * S, dy=2 * S))
img = ImageChops.add(img, ghosts)
main = skull((40, 235, 105), eyes=(255, 40, 60))
lines = Image.new("RGB", (N, N), (255, 255, 255))
ld = ImageDraw.Draw(lines)
for y in range(0, N, 6 * S):
    ld.rectangle([0, y, N, y + 2 * S], fill=(150, 170, 150))
main = ImageChops.multiply(main, lines)
img.paste(main, (0, 0), main.convert("L").point(lambda v: 255 if v else 0))
img = ImageChops.add(img, main.filter(ImageFilter.GaussianBlur(8 * S)).point(lambda v: v * 3 // 10))

# frame
frame = Image.new("RGB", (N, N), 0)
ImageDraw.Draw(frame).rounded_rectangle([10 * S, 10 * S, N - 1 - 10 * S, N - 1 - 10 * S], 40 * S,
                                        outline=(40, 220, 100), width=4 * S)
img = ImageChops.add(img, frame)
img = ImageChops.add(img, frame.filter(ImageFilter.GaussianBlur(5 * S)))

out = img.convert("RGBA")
out.putalpha(rounded_mask(8 * S, 42 * S))
out = out.resize((256, 256), Image.LANCZOS)
dst = os.path.join(os.path.dirname(os.path.abspath(__file__)), "turvj-icon.png")
out.save(dst)
print(dst)
