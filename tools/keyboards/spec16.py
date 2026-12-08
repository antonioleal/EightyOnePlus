#!/usr/bin/env python3
"""spec16.py - ZXSpectrum.png -> ZXSpectrum_16k.png: the corrected 48K photo
with light grey keys, for the 16K Spectrum.  Upstream's two pictures differ
only there: its 48K keys are blue-grey (87,128,140), its 16K keys light grey
(186,170,173), as on the first Spectrums.  Each key's own colour becomes
the 16K's, at the photo's brightness there (shading and grain kept); its
white and red legends and everything round the keys stay as they are.

Usage: tools/keyboards/spec16.py
(then tools/keyboards/kbtrace.py spec16kb)

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation; either version 2 of the License, or (at your option)
any later version.
"""
import os
import sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kbtrace as K

src = os.path.join(HERE, "scans", "ZXSpectrum.png")
dst = os.path.join(HERE, "scans", "ZXSpectrum_16k.png")

img = Image.open(src).convert("RGBA")
alpha = np.asarray(img)[..., 3].copy()
p = np.asarray(img.convert("RGB")).astype(float)

# the 40 keys, as nordic.py finds them
near = np.abs(p - np.array([75, 100, 118])).sum(axis=2) < 70
keys = [c for c in K.components(near) if c["n"] > 1500 and 30 <= c["y1"] - c["y0"] <= 200]
assert len(keys) == 40, len(keys)

inkey = np.zeros(near.shape, bool)
for k in keys:
    inkey[max(k["y0"] - 8, 0):k["y1"] + 9, max(k["x0"] - 8, 0):k["x1"] + 9] = True
key = np.median(p[near & inkey], axis=0)                 # the photo's key colour
up48 = np.array([87, 128, 140.]); up16 = np.array([186, 170, 173.])
# the 16K's light grey at the photo's brightness; upstream's slight pink
# halved, so the photo's blue cast doesn't turn it mauve
tint = up16 / up16.mean()
grey = (1 + (tint - 1) * 0.5) * up16.mean() * key.mean() / up48.mean()
print("key", key.round(), "->", grey.round())

# how much each pixel is key colour (by its colour at its own brightness):
# 1 on the rubber, 0 on white or red print and on the black case
lum = p.mean(axis=2, keepdims=True); klum = key.mean()
along = key * lum / klum
dist = np.abs(p - along).sum(axis=2)
w = np.clip(1 - (dist - 25) / 50, 0, 1) * np.clip((lum[..., 0] - 12) / 20, 0, 1) * inkey
new = p * (1 - w[..., None]) + (grey * lum / klum) * w[..., None]
out = np.dstack([np.clip(new, 0, 255).round().astype(np.uint8), alpha])
Image.fromarray(out, "RGBA").save(dst, optimize=True)
print("recoloured", int((w > 0.5).sum()), "pixels ->", dst)
