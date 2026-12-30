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

    spec128.py [NAME [SRC [DST]]]   (NAME spec128kb (default), spec128kbSpanish,
                                     spec128kbArabic or specPlus2kb:
                                     scans/<its photo> -> png/NAME.png)

specPlus2kb is the Spectrum +2 (scans/SpectrumPlus2.jpg, 2201x911), with 40
photo px of the case beside the key block, and retouched by hand since.
specPlus2kbSpanish is the Spanish +2 (scans/SpectrumPlus2_Spanish.jpg,
1871x739): its case below the keys is shallow, so the cut was made with the
keys lower ('lower'); after the hand retouch its top was trimmed and the
bottom extended with the case's own grain, for the English +2's border.

spec128kbArabic is the English map with the Arabic letters drawn on it
(see ARABIC below).

Then copy it to port/resources/keyboards.  The key blocks' edges below were
fitted on the photos (the black gap round the block, least squares; the
Spanish left edge, a thin line, from the panel's side)."""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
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
    'specPlus2kb': dict(scan='SpectrumPlus2.jpg',
                        top=(352.0, -0.00578), bottom=(815.7, -0.00800),
                        left=(137.7, 0.00059), right=(1377.5, 0.00870),
                        margin=40),     # more of the case round the key block
    'specPlus2kbSpanish': dict(scan='SpectrumPlus2_Spanish.jpg',
                               top=(274.7, 0.00440), bottom=(674.0, 0.00057),
                               left=(97.3, 0.01100), right=(1178.6, 0.00382),
                               margin=35,   # as the English +2's (a smaller photo)
                               lower=12),   # the case below the keys is shallow (see above)
}
# The Arabic 128: the English map with the red Arabic letters drawn on it.
# The photos of Arabic 128s (scans/Spectrum128_Arabic.jpg, and
# scans/SpectrumPlus_Arabic.jpg, a Spectrum+ with the same stickers, the
# letters clearer) have the letters on small bright stickers above the keys,
# too worn to cut out.  So the letters are drawn in a font, each where its
# sticker has it (found on the first photo, the letters checked on the
# second, then moved by hand where they crowded the print): the glyph's
# top-left corner on the map, in rows 1-0, Q-P, A-L, Z-M.
ARABIC_FONT = '/usr/share/fonts/TTF/NotoNaskhArabic-Regular.ttf'  # Noto Naskh Arabic
ARABIC_INK = (225.0, 45.0, 50.0)
ARABIC_SIZE = 36            # px (T's 31, to clear MERGE)
ARABIC = [('ظ', 412, 84), ('ط', 554, 84), ('ذ', 1002, 86), ('د', 1150, 88), ('ؤ', 1728, 87),
          ('ض', 474, 231), ('ص', 619, 230), ('ث', 770, 231), ('ق', 921, 230), ('ف', 1065, 230, 31),
          ('غ', 1211, 230), ('ع', 1357, 230), ('ه', 1508, 234), ('خ', 1644, 230), ('ح', 1788, 230),
          ('ش', 513, 375), ('س', 657, 384), ('ى', 810, 376), ('ب', 951, 376), ('ل', 1105, 375),
          ('ا', 1257, 375), ('ت', 1386, 377), ('ن', 1540, 375), ('م', 1684, 375),
          ('ج', 594, 521), ('ئ', 736, 521), ('ك', 886, 521), ('ر', 1033, 523), ('ة', 1185, 522),
          ('و', 1326, 523), ('ز', 1470, 521)]
NAME = sys.argv[1] if len(sys.argv) > 1 else 'spec128kb'
P = PHOTOS['spec128kb' if NAME == 'spec128kbArabic' else NAME]
SRC = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'scans', P['scan'])
DST = sys.argv[3] if len(sys.argv) > 3 else os.path.join(HERE, 'png', NAME + '.png')
TOP, BOTTOM, LEFT, RIGHT = P['top'], P['bottom'], P['left'], P['right']
MARGIN_X = P.get('margin', MARGIN_X)


def corner(h, v):
    """Where y = h0 + h1 x meets x = v0 + v1 y."""
    y = (h[0] + h[1] * v[0]) / (1 - h[1] * v[1])
    return (v[0] + v[1] * y, y)


def arabic(img):
    """Draw the red Arabic letters on the English map: each rendered at 4x
    with a light outline (the stickers' weight), then scaled down."""
    out = np.asarray(img).astype(float)
    ink = np.array(ARABIC_INK)
    for ch, x, y, *size in ARABIC:
        size = (size[0] if size else ARABIC_SIZE) * 4
        tmp = Image.new('L', (size * 3, size * 3), 0)
        ImageDraw.Draw(tmp).text((size, size), ch, font=ImageFont.truetype(ARABIC_FONT, size),
                                 fill=255, direction='rtl', language='ar',
                                 stroke_width=2, stroke_fill=255)
        glyph = tmp.crop(tmp.getbbox())
        glyph = glyph.resize((max(1, round(glyph.width / 4)), max(1, round(glyph.height / 4))),
                             Image.LANCZOS)
        a = np.asarray(glyph).astype(float)[..., None] / 255
        h, w = a.shape[:2]
        out[y:y + h, x:x + w] = out[y:y + h, x:x + w] * (1 - a) + ink * a
    return Image.fromarray((out + 0.5).clip(0, 255).astype(np.uint8))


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
    my = (oh - h) / 2 + P.get('lower', 0)    # 'lower': the keys lower in the map (more case above)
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
    if NAME == 'spec128kbArabic':
        img = arabic(img)
    img.save(DST)
    print('%s: %dx%d' % (DST, img.width, img.height))


if __name__ == '__main__':
    main()
