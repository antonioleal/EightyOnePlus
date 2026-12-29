#!/usr/bin/env python3
"""The Spectrum 128's keyboard maps (2026-12-29), from photos of the real
computers: spec128kb from scans/Spectrum128.jpg (2103x970, the clearer of
two), spec128kbSpanish from scans/Spectrum128_Spanish.jpg (2149x968, the
Spanish 128).  For each, the key block's four edges fitted (the English
photo was slightly keystoned: the top edge leaned 0.23 degrees and the
block was 4 px narrower at the bottom; the Spanish one's left edge leans
0.5 degrees),
straightened by one perspective correction, 1983 px wide, cut to
the keyboard map's 2.265 ratio (the key block, a thin strip of the case at
the sides, the panel above and below), then made darker by a tone curve
(the median grey down to 35, the white print kept).

    spec128.py [NAME [SRC [DST]]]   (NAME spec128kb (default) or spec128kbSpanish:
                                     scans/<its photo> -> png/NAME.png)

Then copy it to port/resources/keyboards.  The key blocks' edges below were
fitted on the photos (the black gap round the block, least squares; the
Spanish left edge, a thin line, from the panel's side)."""
import math, os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
WIDTH, HEIGHT = 1983, 876   # every map this size (the English one at 1.3 times the photo)
MARGIN_X = 10           # photo px of case beside the key block
RATIO = 2.265           # the keyboard map's box (505x223)
MEDIAN = 35             # the darker picture's median grey

# Each photo and its key block's edges (photo px): y = a + b x (top,
# bottom), x = a + b y (left, right).
PHOTOS = {
    'spec128kb': dict(scan='Spectrum128.jpg', scale=1.3,
                      top=(284.8, 0.00408), bottom=(850.3, 0.00010),
                      left=(124.2, 0.00225), right=(1633.9, -0.00513)),
    'spec128kbSpanish': dict(scan='Spectrum128_Spanish.jpg',
                             top=(280.3, -0.00004), bottom=(874.2, -0.00098),
                             left=(97.3, -0.00861), right=(1672.4, 0.00012)),
}
NAME = sys.argv[1] if len(sys.argv) > 1 else 'spec128kb'
P = PHOTOS[NAME]
SRC = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'scans', P['scan'])
DST = sys.argv[3] if len(sys.argv) > 3 else os.path.join(HERE, 'png', NAME + '.png')
TOP, BOTTOM, LEFT, RIGHT = P['top'], P['bottom'], P['left'], P['right']


def corner(h, v):
    """Where y = h0 + h1 x meets x = v0 + v1 y."""
    y = (h[0] + h[1] * v[0]) / (1 - h[1] * v[1])
    return (v[0] + v[1] * y, y)


def main():
    src = Image.open(SRC).convert('RGB')
    tl, tr = corner(TOP, LEFT), corner(TOP, RIGHT)
    bl, br = corner(BOTTOM, LEFT), corner(BOTTOM, RIGHT)
    w = ((tr[0] - tl[0]) + (br[0] - bl[0])) / 2
    h = ((bl[1] - tl[1]) + (br[1] - tr[1])) / 2
    ow = w + 2 * MARGIN_X
    oh = ow / RATIO
    SCALE = P.get('scale')
    if SCALE is None:                   # the others made the English map's size
        SCALE = WIDTH / ow
        oh = HEIGHT / SCALE
    my = (oh - h) / 2
    # Output pixel -> photo pixel: the homography taking the block's place
    # in the output to its corners in the photo.
    dst = [(MARGIN_X, my), (MARGIN_X + w, my), (MARGIN_X, my + h), (MARGIN_X + w, my + h)]
    a, b = [], []
    for (u, v), (x, y) in zip(dst, [tl, tr, bl, br]):
        u, v = u * SCALE, v * SCALE
        a.append([u, v, 1, 0, 0, 0, -u * x, -v * x]); b.append(x)
        a.append([0, 0, 0, u, v, 1, -u * y, -v * y]); b.append(y)
    c = np.linalg.solve(np.array(a), np.array(b))
    img = src.transform((round(ow * SCALE), round(oh * SCALE)), Image.PERSPECTIVE,
                        tuple(c), Image.BICUBIC)
    lum = np.asarray(img.convert('L'))
    g = math.log(MEDIAN / 255) / math.log(np.median(lum) / 255)
    img = Image.fromarray(((np.asarray(img) / 255.0) ** g * 255 + 0.5).clip(0, 255).astype(np.uint8))
    img.save(DST)
    print('%s: %dx%d' % (DST, img.width, img.height))


if __name__ == '__main__':
    main()
