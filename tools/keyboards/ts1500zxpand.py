#!/usr/bin/env python3
"""ts1500zxpand.py - png/ts1500kb.png -> png/ts1500zxpandkb.png: my hand-made
TS1500 keyboard with the ZXpand's legends, as upstream's ZXpand picture
has them: ZXPAND over LPRINT on S and CONFIG over LLIST on G (both words
smaller, stacked, in Liberation Sans Bold: the picture's Arial), and
CAT/COPY above Z (Liberation Sans).  The old words are filled in from
the keycap or plate around them.  Positions are those of ts1500kb.png as
of 2026-12-07 (1559x688): check them again if it is edited.

Usage: tools/keyboards/ts1500zxpand.py
(writes tools/keyboards/png/ts1500zxpandkb.png and
port/resources/keyboards/ts1500zxpandkb.png)

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation; either version 2 of the License, or (at your option)
any later version.
"""
import os
import subprocess
import numpy as np
from PIL import Image, ImageFont, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(HERE, "png", "ts1500kb.png")
outputs = [os.path.join(HERE, "png", "ts1500zxpandkb.png"),
           os.path.join(HERE, "..", "..", "port", "resources", "keyboards", "ts1500zxpandkb.png")]
im = np.array(Image.open(src).convert('RGB')).astype(float)
rng = np.random.default_rng(1500)     # the keycap grain: the same every time


def font_file(pattern):
    """The file of a font (fontconfig's best match)."""
    return subprocess.check_output(["fc-match", "-f", "%{file}", pattern], text=True)


BOLD = font_file("Liberation Sans:bold")
REG = font_file("Liberation Sans")

def fill_keycap(x0, x1, y0, y1, left_at, right_at):
    """Rows y0..y1, x0..x1 (inclusive) blended between the clean keycap in
    columns left_at and right_at (3-pixel averages), with its grain."""
    for y in range(y0, y1 + 1):
        left = im[y, left_at:left_at + 3].mean(0)
        right = im[y, right_at:right_at + 3].mean(0)
        for x in range(x0, x1 + 1):
            t = (x - x0 + 1) / (x1 - x0 + 2)
            im[y, x] = left * (1 - t) + right * t + rng.normal(0, 1.5)

def fill_plate(x0, x1, y0, y1, src, width):
    """Rows y0..y1, x0..x1: the clean plate in the same rows from x src
    (width pixels of it), repeated."""
    for x in range(x0, x1 + 1):
        im[y0:y1 + 1, x] = im[y0:y1 + 1, src + (x - x0) % width]

def font_for(path, text, cap):
    """The smallest size of the font at path whose text is cap pixels tall."""
    for size in range(6, 60):
        f = ImageFont.truetype(path, size)
        b = f.getbbox(text)
        if b[3] - b[1] >= cap:
            return f
    raise SystemExit('no size')

def draw(text, path, cap, x, top, ink, centre=False):
    """Text with capitals 'cap' pixels high, its top at 'top'; left edge x
    (or centred on x)."""
    f = font_for(path, text, cap)
    b = f.getbbox(text)
    w, h = b[2] - b[0], b[3] - b[1]
    mask = Image.new('L', (w + 4, h + 4), 0)
    ImageDraw.Draw(mask).text((2 - b[0], 2 - b[1]), text, font=f, fill=255)
    a = np.array(mask).astype(float)[..., None] / 255
    left = int(round(x - w / 2)) if centre else x
    y, xx = top - 2, left - 2
    region = im[y:y + a.shape[0], xx:xx + a.shape[1]]
    im[y:y + a.shape[0], xx:xx + a.shape[1]] = region * (1 - a) + np.array(ink) * a
    return left, left + w - 1

KEY_INK = (12, 12, 9)
PLATE_INK = (22, 23, 26)

# S: ZXPAND over LPRINT; G: CONFIG over LLIST (both smaller, stacked).
fill_keycap(283, 343, 420, 438, 280, 280)     # its square starts at 345
print('S', draw('ZXPAND', BOLD, 10, 286, 418, KEY_INK), draw('LPRINT', BOLD, 10, 286, 431, KEY_INK))
fill_keycap(721, 771, 420, 438, 716, 773)     # LLIST: 724..767
print('G', draw('CONFIG', BOLD, 10, 724, 418, KEY_INK), draw('LLIST', BOLD, 10, 724, 431, KEY_INK))

# Z: CAT/COPY above the tile, centred where COPY was.
fill_plate(224, 288, 492, 511, 190, 32)     # the tile left of COPY
print('Z', draw('CAT/COPY', REG, 14, 255.5, 495, PLATE_INK, centre=True))

out = np.clip(im.round(), 0, 255).astype(np.uint8)
picture = Image.frombytes('RGB', (out.shape[1], out.shape[0]), out.tobytes())    # plain RGB
for path in outputs:
    picture.save(path, optimize=True)
