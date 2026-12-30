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
                                     spec128kbArabic, specPlus2kb,
                                     specPlus2kbSpanish, specPlus3kb or
                                     specPlus3kbSpanish:
                                     scans/<its photo>
                                     -> png/NAME.png; specPlus2kbArabic:
                                     png/specPlus2kb.png -> png/NAME.png;
                                     specPlus3kbArabic: png/specPlus3kb.png
                                     -> png/NAME.png)

specPlus2kb is the Spectrum +2 (scans/SpectrumPlus2.jpg, 2201x911), with 40
photo px of the case beside the key block, and retouched by hand since.
specPlus2kbSpanish is the Spanish +2 (scans/SpectrumPlus2_Spanish.jpg,
1871x739): its case below the keys is shallow, so the cut was made with the
keys lower ('lower'); after the hand retouch its top was trimmed and the
bottom extended with the case's own grain, for the English +2's border.
Both were then evened out left to right (the photos' light fell off to the
right): each pixel scaled by the left part's level over the light field
(the dark parts, smoothed).  specPlus2kbArabic is the English +2 with the
Arabic legends drawn on it (see PLUS2_ARABIC below).
specPlus3kb is the Spectrum +3 (scans/SpectrumPlus3.jpg, 1648x698, taken
from above: the block narrower at the bottom), with the +2's border; then
its tint matched to the +2's grey (the rows below the keys one by one, the
red background tinged them), its last rows (the case's edge) replaced by the
case's own grain, and retouched by hand.
specPlus3kbSpanish is the Spanish +3 (scans/SpectrumPlus3_Spanish.jpg,
1896x792), the same way; then its tint matched to the +3's and its light
evened (it fell off to the left) on the case and keys only, the print kept
white; the dust specks removed, and the dark space between the key faces
cleaned (no pixel there brighter than its neighbourhood's median).
specPlus3kbArabic is the English +3 with the Arabic legends drawn on it in
yellow (see PLUS3_ARABIC below).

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
    'specPlus3kb': dict(scan='SpectrumPlus3.jpg',
                        top=(272.3, -0.00564), bottom=(610.3, -0.00363),
                        left=(200.2, 0.03343), right=(1146.1, -0.02117),
                        margin=30.3,    # the +2's border: 60 px at the sides
                        lower=-1.5),  # and 92 above the keys
    'specPlus3kbSpanish': dict(scan='SpectrumPlus3_Spanish.jpg',
                               top=(300.3, -0.00149), bottom=(704.6, -0.00353),
                               left=(223.6, 0.0008), right=(1307.9, -0.02404),
                               margin=34.8,   # the +2's border: 60 px at the sides
                               lower=2.3),    # and 92 above the keys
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
# The Arabic +2: the English +2 map (png/specPlus2kb.png, retouched) with
# the cream Arabic legends drawn on it in Noto Naskh Arabic Bold, each fitted
# to the box (x0, y0, x1, y1 on the map) it has on the photo of a real Arabic
# +2 (scans/SpectrumPlus2_Arabic.jpg: printed beside the English legends, too
# small and soft to cut out).  The letters on 6, 0, I and P and the digits on
# 6-0 are not readable there: the Arabic 128's letters, the digits as on 1-5.
PLUS2_ARABIC_FONT = '/usr/share/fonts/TTF/NotoNaskhArabic-Bold.ttf'
PLUS2_ARABIC_LATIN = '/usr/share/fonts/TTF/DejaVuSans-Bold.ttf'   # the < and > on R and T
PLUS2_ARABIC_INK = (232.0, 232.0, 196.0)
PLUS2_ARABIC = [('ظ', 404.0, 120.7, 425.0, 143.5), ('١', 412.0, 165.3, 418.0, 183.1),
                ('ط', 546.0, 118.7, 567.0, 140.5), ('٢', 554.0, 164.3, 565.0, 181.1),
                ('٣', 693.0, 166.2, 710.0, 185.1), ('٤', 833.0, 160.3, 847.0, 182.1),
                ('ذ', 975.0, 117.7, 987.0, 140.5), ('٥', 975.0, 166.2, 986.0, 183.1),
                ('ض', 464.0, 303.9, 497.0, 327.6), ('ص', 606.0, 304.9, 638.0, 327.6),
                ('ث', 754.0, 303.9, 779.0, 326.6), ('ق', 899.0, 297.9, 919.0, 326.6),
                ('>', 892.0, 293.0, 903.0, 306.8), ('ف', 1032.0, 296.9, 1058.0, 324.6),
                ('<', 1050.0, 262.3, 1060.0, 277.1), ('غ', 1176.0, 289.0, 1193.0, 325.6),
                ('ع', 1315.0, 292.0, 1332.0, 322.7), ('خ', 1590.0, 294.0, 1608.0, 325.6),
                ('ش', 499.0, 436.5, 528.0, 469.2), ('س', 641.0, 443.4, 668.0, 464.2),
                ('ى', 787.0, 438.5, 808.0, 461.3), ('ب', 924.0, 444.4, 949.0, 466.2),
                ('ل', 1068.0, 425.6, 1085.0, 457.3), ('ا', 1223.0, 434.5, 1229.0, 455.3),
                ('ت', 1341.0, 435.5, 1366.0, 454.3), ('ن', 1486.0, 433.6, 1503.0, 457.3),
                ('م', 1631.0, 430.6, 1644.0, 455.3), ('ج', 577.0, 576.1, 595.0, 601.9),
                ('ئ', 716.0, 581.1, 738.0, 604.8), ('ء', 720.0, 534.5, 736.0, 551.4),
                ('ك', 849.0, 577.1, 875.0, 602.8), ('؟', 861.0, 531.6, 873.0, 555.3),
                ('ر', 1003.0, 580.1, 1016.0, 599.9), ('ة', 1144.0, 574.1, 1154.0, 596.9),
                ('لا', 1141.0, 531.6, 1157.0, 556.3), ('و', 1281.0, 577.1, 1292.0, 600.9),
                ('ز', 1424.0, 580.1, 1436.0, 597.9), ('.', 1565.0, 585.0, 1571.0, 593.9),
                ('د', 1114.0, 124.7, 1127.0, 140.5), ('ؤ', 1669.0, 117.7, 1686.0, 145.5),
                ('ه', 1451.0, 299.9, 1470.0, 320.7), ('ح', 1732.0, 300.9, 1753.0, 326.6),
                ('٦', 1114.0, 165.3, 1127.0, 182.1), ('٧', 1254.0, 165.3, 1268.0, 182.1),
                ('٨', 1394.0, 165.3, 1408.0, 182.1), ('٩', 1533.0, 165.3, 1545.0, 182.1),
                ('٠', 1675.0, 171.2, 1681.0, 177.1), ('؛', 271.0, 718.7, 279.0, 735.5),
                ('،', 1738.0, 731.5, 1744.0, 741.4)]
# The Arabic +3: the English +3 map (png/specPlus3kb.png) with the same
# legends, in yellow: the real Arabic +3 has them on clear stickers over the
# keys, yellow print (a photo of one, with too much reflection to cut out,
# shows the same legends, and also ) on 8 and ( on 9).  Each box is
# PLUS2_ARABIC's moved with its key (the keys' print matched between the
# two maps).
PLUS3_ARABIC_INK = (212.0, 198.0, 98.0)
PLUS3_ARABIC = [('ظ', 406.0, 131.7, 427.0, 154.5), ('١', 414.0, 176.3, 420.0, 194.1),
                ('ط', 548.0, 129.7, 569.0, 151.5), ('٢', 556.0, 174.3, 567.0, 191.1),
                ('٣', 696.0, 176.2, 713.0, 195.1), ('٤', 836.0, 170.3, 850.0, 192.1),
                ('ذ', 977.0, 127.7, 989.0, 150.5), ('٥', 977.0, 176.2, 988.0, 193.1),
                ('ض', 467.0, 313.9, 500.0, 337.6), ('ص', 609.0, 314.9, 641.0, 337.6),
                ('ث', 757.0, 313.9, 782.0, 336.6), ('ق', 902.0, 306.9, 922.0, 335.6),
                ('>', 895.0, 302.0, 906.0, 315.8), ('ف', 1035.0, 306.9, 1061.0, 334.6),
                ('<', 1053.0, 272.3, 1063.0, 287.1), ('غ', 1179.0, 298.0, 1196.0, 334.6),
                ('ع', 1319.0, 301.0, 1336.0, 331.7), ('خ', 1595.0, 304.0, 1613.0, 335.6),
                ('ش', 502.0, 445.5, 531.0, 478.2), ('س', 644.0, 451.4, 671.0, 472.2),
                ('ى', 790.0, 446.5, 811.0, 469.3), ('ب', 927.0, 452.4, 952.0, 474.2),
                ('ل', 1072.0, 433.6, 1089.0, 465.3), ('ا', 1227.0, 442.5, 1233.0, 463.3),
                ('ت', 1346.0, 442.5, 1371.0, 461.3), ('ن', 1490.0, 440.6, 1507.0, 464.3),
                ('م', 1635.0, 438.6, 1648.0, 463.3), ('ج', 579.0, 583.1, 597.0, 608.9),
                ('ئ', 720.0, 588.1, 742.0, 611.8), ('ء', 724.0, 541.5, 740.0, 558.4),
                ('ك', 853.0, 584.1, 879.0, 609.8), ('؟', 865.0, 538.6, 877.0, 562.3),
                ('ر', 1007.0, 586.1, 1020.0, 605.9), ('ة', 1148.0, 581.1, 1158.0, 603.9),
                ('لا', 1145.0, 538.6, 1161.0, 563.3), ('و', 1284.0, 584.1, 1295.0, 607.9),
                ('ز', 1428.0, 589.1, 1440.0, 606.9), ('.', 1569.0, 590.0, 1575.0, 598.9),
                ('د', 1118.0, 135.7, 1131.0, 151.5), ('ؤ', 1674.0, 129.7, 1691.0, 157.5),
                ('ه', 1455.0, 308.9, 1474.0, 329.7), ('ح', 1736.0, 310.9, 1757.0, 336.6),
                ('٦', 1118.0, 175.3, 1131.0, 192.1), ('٧', 1257.0, 175.3, 1271.0, 192.1),
                ('٨', 1398.0, 175.3, 1412.0, 192.1), ('٩', 1536.0, 175.3, 1548.0, 192.1),
                ('٠', 1680.0, 183.2, 1686.0, 189.1), ('؛', 274.0, 722.7, 282.0, 739.5),
                ('،', 1743.0, 734.5, 1749.0, 744.4), (')', 1396.0, 131.0, 1404.0, 151.0),
                ('(', 1535.0, 131.0, 1543.0, 151.0)]
NAME = sys.argv[1] if len(sys.argv) > 1 else 'spec128kb'
P = PHOTOS['spec128kb' if NAME in ('spec128kbArabic', 'specPlus2kbArabic', 'specPlus3kbArabic') else NAME]
SRC = sys.argv[2] if len(sys.argv) > 2 else (
    os.path.join(HERE, 'png', 'specPlus2kb.png') if NAME == 'specPlus2kbArabic' else
    os.path.join(HERE, 'png', 'specPlus3kb.png') if NAME == 'specPlus3kbArabic' else
    os.path.join(HERE, 'scans', P['scan']))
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


def plus2_arabic(img, table=None, ink=PLUS2_ARABIC_INK):
    """Draw the cream Arabic legends on the English +2 map, each rendered
    large (the letters with an outline, for the print's weight), fitted to
    its box and scaled down."""
    out = np.asarray(img.convert('RGB')).astype(float)
    ink = np.array(ink)
    for ch, x0, y0, x1, y1 in table or PLUS2_ARABIC:
        size = 400
        tmp = Image.new('L', (size * 3, size * 3), 0)
        d = ImageDraw.Draw(tmp)
        if ch == '.':
            d.ellipse((size, size, size + 110, size + 110), fill=255)
        elif ch in '<>()':
            d.text((size, size), ch, font=ImageFont.truetype(PLUS2_ARABIC_LATIN, size), fill=255)
        else:
            d.text((size, size), ch, font=ImageFont.truetype(PLUS2_ARABIC_FONT, size), fill=255,
                   direction='rtl', language='ar', stroke_width=9, stroke_fill=255)
        g = tmp.crop(tmp.getbbox())
        bw, bh = x1 - x0, y1 - y0
        s = min(bw / g.width, bh / g.height)
        w, h = max(1, round(g.width * s)), max(1, round(g.height * s))
        a = np.asarray(g.resize((w, h), Image.LANCZOS)).astype(float)[..., None] / 255
        x, y = round(x0 + (bw - w) / 2), round(y0 + (bh - h) / 2)
        out[y:y + h, x:x + w] = out[y:y + h, x:x + w] * (1 - a) + ink * a
    return Image.fromarray((out + 0.5).clip(0, 255).astype(np.uint8))


def main():
    if NAME in ('specPlus2kbArabic', 'specPlus3kbArabic'):
        img = (plus2_arabic(Image.open(SRC)) if NAME == 'specPlus2kbArabic' else
               plus2_arabic(Image.open(SRC), PLUS3_ARABIC, PLUS3_ARABIC_INK))
        img.save(DST)
        print('%s: %dx%d' % (DST, img.width, img.height))
        return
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
