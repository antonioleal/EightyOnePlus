#!/usr/bin/env python3
"""The ZX80's keys made clean (2026-12-12): on png/zx80kb.png (the photo of
the overlay card) every key is redrawn as a rounded rectangle (its four
edges found to a fraction of a pixel, corners radius R) filled with one
even blue, the photo's median key blue; the print on the key (white and
yellow: much red, which the blue lacks) is laid back on top, the graphics
squares as they are, specks of 1-4 pixels left out.  The background around
the keys gets its colour and a grain like its own.

    zx80keys.py [SRC [DST]]     (default: png/zx80kb.png in place)

Then copy it to port/resources/keyboards and run zx80zxpand.py."""
import os
import sys, numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'png', 'zx80kb.png')
dst = sys.argv[2] if len(sys.argv) > 2 else src
R = 8.5; SS = 4
a = np.asarray(Image.open(src).convert('RGB')).astype(float)
H, W, _ = a.shape
blue = (a[..., 2] > 150) & (a[..., 0] < 120) & (a[..., 2] - a[..., 0] > 80)
K = np.median(a[blue], axis=0)
bgm = (a.max(axis=2) < 100)
BG = np.median(a[bgm], axis=0)
print('key', K, 'background', BG)
def runs(v):
    # the (first, last) runs of true values in v
    xs = np.where(v)[0]; out = []; s = p = xs[0]
    for x in xs[1:]:
        if x != p + 1: out.append((s, p)); s = x
        p = x
    return out + [(s, p)]
B = a[..., 2]; mid = (K[2] + BG[2]) / 2
def edge(profile, i, step):
    """sub-pixel crossing of 'mid' going from index i outward by step"""
    j = i
    while profile[j + step] > mid: j += step
    v0, v1 = profile[j], profile[j + step]
    return j + step * (v0 - mid) / (v0 - v1)
rects = []
for y0, y1 in runs(blue.mean(axis=1) > 0.3):
    for x0, x1 in [k for k in runs(blue[y0:y1 + 1].mean(axis=0) > 0.5) if k[1] - k[0] > 60]:
        cy, cx = (y0 + y1) // 2, (x0 + x1) // 2
        # edges: median of crossings along rows / columns in the key's middle part
        ys = range(cy - 15, cy + 16); xs = range(x0 + 20, x1 - 19)
        L = np.median([edge(B[y], x0 + 10, -1) for y in ys]); Rr = np.median([edge(B[y], x1 - 10, 1) for y in ys])
        T = np.median([edge(B[:, x], y0 + 10, -1) for x in xs]); Bo = np.median([edge(B[:, x], y1 - 10, 1) for x in xs])
        rects.append((L + 0.5, T + 0.5, Rr + 0.5, Bo + 0.5))   # pixel-edge coordinates
print(len(rects), 'keys; widths', sorted(round(r[2] - r[0], 1) for r in rects)[::8], 'heights', sorted(round(r[3] - r[1], 1) for r in rects)[::8])
cov = np.zeros((H, W)); inner = np.zeros((H, W), bool)
for (l, t, r, b) in rects:
    X0, X1, Y0, Y1 = int(l) - 2, int(r) + 3, int(t) - 2, int(b) + 3
    yy, xx = np.mgrid[Y0 * SS:Y1 * SS, X0 * SS:X1 * SS]
    px = (xx + 0.5) / SS; py = (yy + 0.5) / SS
    dx = np.maximum(np.maximum(l + R - px, px - (r - R)), 0); dy = np.maximum(np.maximum(t + R - py, py - (b - R)), 0)
    inside = (px >= l) & (px <= r) & (py >= t) & (py <= b) & (dx * dx + dy * dy <= R * R)
    c = inside.reshape(Y1 - Y0, SS, X1 - X0, SS).mean(axis=(1, 3))
    cov[Y0:Y1, X0:X1] = np.maximum(cov[Y0:Y1, X0:X1], c)
    inner[int(t) + 3:int(b) - 2, int(l) + 3:int(r) - 2] = True
# background under and around the keys: its colour plus grain like its own
rng = np.random.default_rng(80)
sd = a[bgm & (a.max(axis=2) < 90)].std(axis=0)
ring = np.zeros((H, W), bool)
near = cov > 0
for _ in range(4):
    n = near.copy(); n[1:] |= near[:-1]; n[:-1] |= near[1:]; n[:, 1:] |= near[:, :-1]; n[:, :-1] |= near[:, 1:]; near = n
ring = near & ~(cov > 0.999)
base = a.copy()
base[ring] = BG + rng.normal(0, 1, (ring.sum(), 1)) * sd
c = cov[..., None]
out = base * (1 - c) + K * c
# lettering on the keys: pixels clearly unlike the blue, inside the key
d = np.sqrt(((a - K) ** 2).sum(axis=2))
al = np.clip((a[..., 0] - 95) / 90, 0, 1) * inner     # white and yellow print: much red; the key blue: little
sys.path.insert(0, HERE)
import kbtrace as KB
# specks: lettering pieces under 25 pixels with nothing else of the print within 6 px
pr = al > 0.3
SPECK = 10                                   # specks are 1-4 px; the smallest real print (dots of : ; . ,) 21+
for comp in KB.components(pr):
    if comp['n'] < SPECK:
        y0, y1, x0, x1 = comp['y0'], comp['y1'], comp['x0'], comp['x1']
        box = pr[max(y0 - 6, 0):y1 + 7, max(x0 - 6, 0):x1 + 7]
        if box.sum() <= comp['n']:
            al[max(y0 - 2, 0):y1 + 3, max(x0 - 2, 0):x1 + 3] = 0
# the graphics squares (with yellow in them): kept as they are
yel = (a[..., 0] > 170) & (a[..., 1] > 170) & (a[..., 2] < 150) & inner
for _ in range(2):
    g = yel.copy(); g[1:] |= yel[:-1]; g[:-1] |= yel[1:]; g[:, 1:] |= yel[:, :-1]; g[:, :-1] |= yel[:, 1:]; yel = g
for comp in KB.components(yel):
    if comp['n'] > 40:
        al[comp['y0'] - 3:comp['y1'] + 4, comp['x0'] - 3:comp['x1'] + 4] = 1
al = al[..., None]
out = out * (1 - al) + a * al
Image.fromarray(np.clip(out, 0, 255).round().astype(np.uint8)).save(dst, optimize=True)
print('wrote', dst)
