#!/usr/bin/env python3
"""kbtrace.py - a keyboard map picture traced from a scan of the real keyboard.

Usage: tools/keyboards/kbtrace.py NAME [--scan-colours] [--force]

NAME is the picture's name in src/Keyboard_.dfm (zx81kb, ts1000kb ...).
Reads the scan LAYOUTS names for it (in tools/keyboards/scans; one
scan can make several pictures) and traces it as an SVG (a temporary
file), drawn as port/resources/keyboards/NAME.png (rsvg-convert), which the program then shows instead of upstream's
505x223 bitmap (see PORTING.md, "Keyboard map"), with a copy to edit by
hand in tools/keyboards/png.  A "photo" style picture is the PNG only.

- Keys: clean rounded rectangles where the scan's keys are (no texture).
- Lettering: every legend traced from the scan with potrace (black ink on
  the keys, red ink, the light words on the membrane), so the shapes are
  the printed ones.  Faint printing is cut per word and per key.
- Graphics blocks (ZX81 family): the scan's fine checker print traces
  badly, so each block is upstream's exact pattern, scaled into the box the
  scan shows.
- Background flat, cropped to the keys and their words (no membrane edge),
  with margins above and below giving the picture upstream's 505x223 shape,
  so it is not squeezed sideways.
- Colours: upstream's (black, white, red), or with --scan-colours the
  scan's own, measured from it.

Needs Python 3 with numpy and Pillow, potrace and rsvg-convert; only to
make the pictures, which are kept in git: the build needs none of this.

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation; either version 2 of the License, or (at your option)
any later version.
"""
import io
import os
import re
import shutil
import subprocess
import sys
import tempfile
from collections import deque

import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

# Per picture: the scan it is traced from (a file in tools/keyboards/scans),
# its key count (a check on the scan) and, in reading order, the keys that
# carry a graphics block.  Add an entry for a new keyboard.
#
# 'relabel' changes legends where the picture's machine differs from the
# scanned keyboard.  Each entry:
#   at     the legend to replace: ("key", key, "red" | "black") or
#          ("word", word, "words") for a word on the membrane
#   like   the legend whose height and stroke weight the new one takes
#          (same forms; measured on the scan before any change)
#   place  "row": centred where 'like' sits in its row (a neighbour's)
#          "below": centred between 'like' and the bottom of the key
#          "top": from the top of the legend replaced
#   align  "centre" (default), "left" or "right", on the legend replaced,
#          or ("over", key): centred over that key
#   lines  dict(text=...): set from the scan's letters ('glyphs')
#          dict(old=True): the replaced legend itself, as printed
#          either with size= (part of like's height, default 1)
#   gap    between lines, a part of like's height (default 0.5)
# 'lift': the top row of keys (with their legends and blocks) moved up by
# that many scan pixels, making room for words under it ('add').
# 'add' sets new words on the membrane where the scan has none, from its
# letters: dict(under=key, like=("word", word, "words"), text=...) puts
# 'text' as high and as bold as 'like', left-aligned with the key as the
# membrane's words are, as far below it as the membrane's words below
# their keys.
# 'glyphs': letter -> where on the scan it is printed: ("word", word,
# letter) on the membrane (words numbered as --list-words shows), ("key",
# key) its big character, ("red", key) its red legend.  So new legends
# match the print without a font.
ZX81 = dict(
    scan="zx81kb.png", keys=40,
    sharpen=2, corners=0.8,             # crisper white words and red legends
    graphic_keys=set(range(0, 8)) | set(range(10, 16)) | set(range(20, 26)),
    # The scan is of a later ZX81 membrane (DELETE, ENTER); the ZX81 has
    # RUBOUT and NEW LINE.
    relabel=[dict(at=("key", 9, "red"), like=("key", 8, "red"), place="row",            # as GRAPHICS
                  lines=[dict(text="RUBOUT")]),
             dict(at=("key", 29, "black"), like=("key", 29, "red"), place="below",      # as FUNCTION
                  lines=[dict(text="NEW"), dict(text="LINE")])],
    glyphs={"R": ("word", 3, 0), "U": ("word", 3, 1),                   # RUN
            "O": ("word", 8, 1),                                        # POKE
            "T": ("word", 19, 0),                                       # TAB
            "N": ("word", 20, 0), "E": ("word", 20, 1), "W": ("word", 20, 2),   # NEW
            "L": ("word", 27, 0), "I": ("word", 27, 1),                 # LIST
            "B": ("word", 37, 1),                                       # ABS
            "P": ("word", 0, 0),                                        # PLOT
            "C": ("word", 11, 0),                                       # COS
            "A": ("word", 21, 1),                                       # SAVE
            "D": ("word", 22, 0),                                       # DIM
            "F": ("word", 23, 0),                                       # FOR
            "G": ("word", 24, 0),                                       # GOTO
            "Y": ("word", 30, 3),                                       # COPY
            "X": ("word", 47, 1),                                       # EXP
            "Z": ("key", 31),                                           # the Z key (no Z in the words)
            "/": ("red", 34)})                                          # the V key's
# The ZXpand's legends on a ZX81-family keyboard (upstream's pictures):
# S ZXPAND over LPRINT, G CONFIG over LLIST, CAT/COPY above Z.
ZXPAND = [
    dict(at=("key", 21, "red"), like=("key", 21, "red"), place="top", align="right", gap=0.25,
         lines=[dict(text="ZXPAND"), dict(old=True, size=0.6)]),
    dict(at=("key", 24, "red"), like=("key", 24, "red"), place="top", align="right", gap=0.25,
         lines=[dict(text="CONFIG"), dict(old=True, size=0.6)]),
    dict(at=("word", 30, "words"), like=("word", 30, "words"), place="top", align=("over", 31),
         lines=[dict(text="CAT/COPY")])]

LAYOUTS = {
    # The ZX81's four (and the ZX97's): retouched by hand after tracing, the
    # stray hook on the >= of Y's (2026-12-07): --force to trace them again.
    "zx81kb": dict(ZX81, retouched=True),
    "zx81zxpandkb": dict(ZX81, relabel=ZX81["relabel"] + ZXPAND, retouched=True),
    # The Timex Sinclair 1000: the ZX81's keyboard with DELETE and ENTER,
    # as the scanned (later) membrane has them: no RUBOUT / NEW LINE relabels.
    "ts1000kb": dict(ZX81, relabel=[], retouched=True),
    "ts1000zxpandkb": dict(ZX81, relabel=ZXPAND, retouched=True),
    # The ZX97 Lite: the ZX81's keyboard (RUBOUT, NEW LINE) with its words
    # under the number keys, as upstream's picture: DIR, HLOAD, HSAVE and
    # the function keys F4 to F0, the number row moved up to make room.
    # Retouched by hand after tracing (tools/keyboards/png/zx97kb.png: the
    # words' base lines, HLOAD and HSAVE, the keyboard centred up and down):
    # kbtrace.py zx97kb --force to trace it again.
    "zx97kb": dict(ZX81, lift=12, retouched=True,
                   add=[dict(under=i, like=("word", 10, "words"), text=t) for i, t in
                        enumerate(["DIR", "HLOAD", "HSAVE", "F4", "F5", "F6", "F7", "F8", "F9", "F0"])],
                   glyphs=dict(ZX81["glyphs"], **{
                       "H": ("word", 16, 1),                    # CHR$
                       "V": ("word", 41, 0),                    # VAL
                       "S": ("word", 10, 0),                    # SIN
                       **{str((i + 1) % 10): ("key", i) for i in range(10)}})),  # the number keys
    # The Timex Sinclair 1500: dark keycaps with white legends in light
    # tiles, their words above and below, on a grey plate (style "tiles").
    # The layout (tiles, keycaps) comes from a flat scan; the keycaps'
    # characters and legends from a sharper photo ('legends'), each key's
    # placed on our keycap at one scale, so they keep their proportions;
    # its black print traces wobbly at this size: upstream's pixel font.
    # Since 2026-12-07 replaced by a picture I made by hand (keycaps on
    # the brushed plate, which fills the 505x223 box): not traced again.
    "ts1500kb": dict(scan="ts1500kb.jpg", style="tiles", keys=40, graphic_keys=ZX81["graphic_keys"],
                     legends="actual-TS1500.png", legends_tile_level=190, pixel_black=True,
                     retouched=True),
    # The TS1500 with a ZXpand: since 2026-12-07 made by ts1500zxpand.py
    # from the hand-made ts1500kb.png (ZXPAND over LPRINT, CONFIG over
    # LLIST, CAT/COPY above Z): not traced again.  Traced, it was the same
    # tiles as the TS1500's, its black print upstream's ZXpand picture's.
    "ts1500zxpandkb": dict(scan="ts1500kb.jpg", style="tiles", keys=40, graphic_keys=ZX81["graphic_keys"],
                           legends="actual-TS1500.png", legends_tile_level=190, pixel_black=True,
                           pixel_black_base="ts1500kb", retouched=True),
    # The Jupiter Ace: dark keycaps straight on a light case, white legends,
    # black labels under the top row (style "keys"), from a sharp, evenly lit
    # photo of the keyboard, as much as possible as it shows it.
    # The ZX Spectrum (48K): grey-blue rubber keys with white and red
    # legends on a black case, labels above and below the keys in many
    # colours, the rainbow (style "palette": every pixel taken as the
    # nearest of these colours, each traced, all as the photo shows them).
    # The ZX Spectrum 48K: the photo itself, cropped and corrected by hand
    # (Q <= and E >=, no stray dash on K, the graphics blocks redrawn), as
    # a picture (style "photo").  The palette style below traced the same
    # photo before; kept for the other Spectrums.
    "spec48kb": dict(scan="ZXSpectrum.png", style="photo"),
    # The 48K with the Nordic ROM: the same photo with the Nordic letters
    # added after the red keywords under Y, U, S, D, F, G (red Danish and
    # Norwegian, white Swedish and Finnish), as upstream's Nordic picture
    # has them: ZXSpectrum_nordic.png, made by tools/keyboards/nordic.py.
    "spec48kbNordic": dict(scan="ZXSpectrum_nordic.png", style="photo"),
    # The 16K: the same photo with light grey keys, the only difference
    # between upstream's 48K and 16K pictures (the first Spectrums' keys):
    # ZXSpectrum_16k.png, made by tools/keyboards/spec16.py.
    "spec16kb": dict(scan="ZXSpectrum_16k.png", style="photo"),
    "spec48kb_traced": dict(scan="ZXSpectrum.png", style="palette", keys=40, key=(75, 100, 118),
                     clean_keys=True,
                     # the photo's misprints fixed: Q <- and E >- are <= and
                     # >= (the "=" from L), K has a stray dash, and the
                     # graphics blocks are drawn (key colour quadrants)
                     fix_dash=([10, 12], 28), erase_mark=[27],
                     quadrant_blocks={0: "TR", 1: "TL", 2: "TL TR", 3: "BR", 4: "TR BR",
                                      5: "TL BR", 6: "TL TR BR", 7: ""},
                     palette=[("case", (22, 23, 22)), ("key", (75, 100, 118)), ("white", (235, 235, 235)),
                              ("red", (220, 50, 50)), ("green", (60, 200, 60)), ("yellow", (230, 220, 40)),
                              ("cyan", (40, 170, 230)), ("magenta", (220, 60, 200)), ("blue", (40, 90, 220))]),
    # The Jupiter Ace: the photo itself, levelled (style "photo").  The
    # "keys" style below traced it before.
    "acekb": dict(scan="Jupiter_ACE.png", style="photo", level=True),
    # The R470: a picture I made by hand (since 2026-12-07), with the ZX81's
    # grey blocks chequered and margins to fill the 505x223 box.  Never traced:
    # its entry only keeps this script (and bmp2png.py --all) off it.
    "r470kb": dict(retouched=True),
    # The TS2068 (and TC2068): a picture I made by hand (2026-12-08), levelled,
    # with the Spectrum's symbols where it differed (! @ <= ; : , and \ under
    # D) and the case extended to the 505x223 box.  Never traced.
    "ts2068kb": dict(retouched=True),
    # The TC2068 with the TimeWord cartridge (2026-12-08): the TimeWord V1.2
    # overlay card, black, made from ts2068kb.png: its keys, the card's
    # words.  png/tc2068kbTimeWord_black.png, _silver.png and _gold.png are
    # the masters of the cards TimeWord came on; the one installed is copied
    # to png/tc2068kbTimeWord.png (and resources).  Never traced.
    "tc2068kbTimeWord": dict(retouched=True),
    # The TC2048 (2026-12-10): the keyboard cut from a photo of the whole
    # computer (scans/TC2048.png), its perspective corrected and cropped to
    # the 505x223 box's proportions, the photo's reflections taken off (the
    # black plate made even), then retouched by hand.  Never traced.
    "tc2048kb": dict(retouched=True),
    # The ZX80 (2026-12-12): a photo of a ZX80 4K overlay card on a table
    # (scans/ZX80_4K_overlay.jpg): the card's perspective corrected (its
    # edges fitted, its real proportions worked out from the four corners),
    # the reflection on it taken off, the keys and print sharpened, the
    # black made one colour, extended above and below to the 505x223 box's
    # proportions, then retouched by hand; its keys then made clean by
    # zx80keys.py (one even blue, straight edges).  Never traced.
    "zx80kb": dict(retouched=True),
    # The ZX80 with a ZXpand: made by zx80zxpand.py from png/zx80kb.png
    # (DELETE above P, CONFIG above L, CAT above Z, from the card's own
    # letters).  Never traced.
    "zx80zxpandkb": dict(retouched=True),
    # The TK85: rebuilt by tk85keys.py from a photo of the real keyboard
    # (scans/TK85_kbd.png): clean keys, the photo's print enlarged, the
    # graphics drawn.  Never traced.
    "tk85kb": dict(retouched=True),
    # The Lambda 8300: a photo of the real computer (scans/Lambda8300.png)
    # straightened, cut and cleaned by lambda8300.py, then retouched by
    # hand (key rims, specks).  Never traced.
    "lambdakb": dict(retouched=True),
    # The Spectrum 128: a photo of the real computer (scans/Spectrum128.jpg)
    # straightened, cut and darkened by spec128.py.  Never traced.
    "spec128kb": dict(retouched=True),
    # The Spanish Spectrum 128: the same, from scans/Spectrum128_Spanish.jpg.
    "spec128kbSpanish": dict(retouched=True),
    # The Arabic Spectrum 128: the English map with the Arabic letters
    # drawn on it by spec128.py.
    "spec128kbArabic": dict(retouched=True),
    # The Spectrum +2: a photo of the real computer (scans/SpectrumPlus2.jpg)
    # cut by spec128.py with more of the case round the keys, then
    # retouched by hand.  Never traced.
    "specPlus2kb": dict(retouched=True),
    # The Spanish Spectrum +2: the same, from scans/SpectrumPlus2_Spanish.jpg.
    "specPlus2kbSpanish": dict(retouched=True),
    # The Arabic Spectrum +2: the English +2 with the Arabic legends drawn on
    # it (spec128.py specPlus2kbArabic).  Never traced.
    "specPlus2kbArabic": dict(retouched=True),
    # The Spectrum +3 (also the +2A's): a photo of the real computer
    # (scans/SpectrumPlus3.jpg) cut by spec128.py, then retouched by hand.
    "specPlus3kb": dict(retouched=True),
    # The Spanish Spectrum +3: the same, from scans/SpectrumPlus3_Spanish.jpg.
    "specPlus3kbSpanish": dict(retouched=True),
    # The Arabic Spectrum +3: the English +3 with the Arabic legends drawn on
    # it in yellow (spec128.py specPlus3kbArabic).  Never traced.
    "specPlus3kbArabic": dict(retouched=True),
    # The Spanish 128 keypad: a photo of the real keypad
    # (scans/KeypadSpanish.jpg) straightened and cut by keypad.py, then
    # evened, retouched and darkened by hand.  Never traced.
    "KeypadSpanish": dict(retouched=True),
    # The UK 128 keypad: the Spanish one with the UK words made of its own
    # letters (keypad.py KeypadUk), then retouched by hand.  Never traced.
    "KeypadUk": dict(retouched=True),
    "acekb_traced": dict(scan="Jupiter_ACE.png", style="keys", keys=40, graphic_keys=set(range(0, 7)),
                  corners=0.8, case_from_scan=True, sticker=True, full_frame=True, photo_look=True,
                  level=True),
}

UPSTREAM_COLOURS = ("#000000", "#fcfcfc", "#000000", "#fc0000", "#fcfcfc")  # membrane, keys, ink, red, words
Z = 3                   # the masks are cut from the scan enlarged this much (smooth edges)


# ------------------------------------------------------------------ helpers

def components(mask):
    """The 4-connected regions of boolean 'mask': dicts with their bounding
    box (x0, y0, x1, y1), pixel count n and pixels pts [(y, x) ...]."""
    h, w = mask.shape
    seen = np.zeros(mask.shape, bool)
    out = []
    for y, x in zip(*np.nonzero(mask)):
        if seen[y, x]:
            continue
        q = deque([(y, x)])
        seen[y, x] = True
        pts = []
        while q:
            cy, cx = q.popleft()
            pts.append((cy, cx))
            for ny, nx in ((cy + 1, cx), (cy - 1, cx), (cy, cx + 1), (cy, cx - 1)):
                if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not seen[ny, nx]:
                    seen[ny, nx] = True
                    q.append((ny, nx))
        ys = [p[0] for p in pts]
        xs = [p[1] for p in pts]
        out.append(dict(x0=min(xs), y0=min(ys), x1=max(xs), y1=max(ys), n=len(pts), pts=pts))
    return out


def bbox(mask):
    """(x0, y0, x1, y1) of the set pixels of 'mask', or None."""
    ys, xs = np.nonzero(mask)
    if len(xs) == 0:
        return None
    return int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())


def without_edge(mask):
    """'mask' without the regions touching its border (for a key's box: the
    membrane outside its rounded corners)."""
    m = mask.copy()
    h, w = m.shape
    for c in components(m):
        if c["x0"] == 0 or c["y0"] == 0 or c["x1"] == w - 1 or c["y1"] == h - 1:
            for y, x in c["pts"]:
                m[y, x] = False
    return m


def up(a):
    """'a' enlarged Z times, smoothly (bicubic)."""
    h, w = a.shape
    return np.asarray(Image.fromarray(a.astype(np.float32), "F").resize((w * Z, h * Z), Image.BICUBIC))


def upmask(m):
    """A region mask enlarged Z times (each pixel a ZxZ square)."""
    return np.repeat(np.repeat(m, Z, axis=0), Z, axis=1)


def potrace(mask, colour, speck=12, corners=1.1):
    """Traces boolean 'mask' (True = ink, Z times the scan's size); its SVG
    paths in scan pixels.  Specks of up to 'speck' scan pixels are dropped;
    'corners' is potrace's alphamax (lower: more corners kept sharp)."""
    with tempfile.TemporaryDirectory() as d:
        src, dst = os.path.join(d, "m.pbm"), os.path.join(d, "m.svg")
        Image.fromarray(~mask).convert("1").save(src)          # PBM: black = set
        subprocess.run(["potrace", "-s", "-r", "72", "-t", str(speck * Z * Z), "-a", str(corners), "-O", "0.6",
                        "-C", colour, "-o", dst, src], check=True)
        with open(dst) as f:
            svg = f.read()
    g = re.search(r'<g transform="([^"]*)"[^>]*>(.*?)</g>', svg, re.S)
    return f'<g transform="scale({1 / Z:.6f}) {g.group(1)}" fill="{colour}" stroke="none">{g.group(2)}</g>'


def stroke(m):
    """The mean stroke width of the ink of 'm' (2 x area / outline)."""
    edges = (m[:, 1:] != m[:, :-1]).sum() + (m[1:, :] != m[:-1, :]).sum()
    return 2 * m.sum() / max(1, edges)


def strokes(masks):
    """The mean stroke width of several letters together."""
    area = sum(m.sum() for m in masks)
    edges = sum((np.pad(m, 1)[:, 1:] != np.pad(m, 1)[:, :-1]).sum() +
                (np.pad(m, 1)[1:, :] != np.pad(m, 1)[:-1, :]).sum() for m in masks)
    return 2 * area / max(1, edges)


def dilate(m):
    """'m' grown by one pixel (4 neighbours)."""
    g = m.copy()
    g[1:, :] |= m[:-1, :]
    g[:-1, :] |= m[1:, :]
    g[:, 1:] |= m[:, :-1]
    g[:, :-1] |= m[:, 1:]
    return g


def erode(m):
    """'m' shrunk by one pixel (4 neighbours)."""
    p = np.pad(m, 1)
    return p[1:-1, 1:-1] & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]


def key_region(key, origin):
    """The inside of 'key' in the enlarged masks (no scanned key edge)."""
    ox, oy = origin
    return (slice((key["y0"] + 6 - oy) * Z, (key["y1"] - 5 - oy) * Z),
            slice((key["x0"] + 6 - ox) * Z, (key["x1"] - 5 - ox) * Z))


def word_region(box, origin):
    """Membrane word 'box' (scan pixels) in the enlarged masks, with a margin."""
    ox, oy = origin
    x0, y0, x1, y1 = box
    return (slice((y0 - oy) * Z - 2 * Z, (y1 - oy + 1) * Z + 2 * Z),
            slice((x0 - ox) * Z - 2 * Z, (x1 - ox + 1) * Z + 2 * Z))


def legend_box(mask, region):
    """(x0, y0, x1, y1) of the ink of 'mask' in 'region' (enlarged pixels)."""
    b = bbox(mask[region])
    if b is None:
        return None
    return (b[0] + region[1].start, b[1] + region[0].start, b[2] + region[1].start, b[3] + region[0].start)


def place_of(spec, keys, wordboxes, origin):
    """The enlarged-mask region and layer of a legend ("key", key, layer)
    or ("word", word, "words")."""
    if spec[0] == "key":
        return key_region(keys[spec[1]], origin), spec[2]
    return word_region(wordboxes[spec[1]], origin), "words"


def glyph(spec, src, keys, wordboxes, origin):
    """A letter printed on the scan (see LAYOUTS: glyphs), from the masks
    before any change: (its mask, its top below its line's letters' top,
    their height), enlarged pixels."""
    if spec[0] == "word":
        region = word_region(wordboxes[spec[1]], origin)
        box = src["words"][region]
        letters = []                            # x ranges of the letters, left to right
        ytop, ybottom = box.shape[0], 0         # the letters' height (not specks')
        for c in sorted(components(box), key=lambda c: c["x0"]):
            if c["n"] < 4 * Z * Z:
                continue
            ytop, ybottom = min(ytop, c["y0"]), max(ybottom, c["y1"])
            if letters and c["x0"] <= letters[-1][1]:
                letters[-1][1] = max(letters[-1][1], c["x1"])
            else:
                letters.append([c["x0"], c["x1"]])
        lx0, lx1 = letters[spec[2]]
        m = box[:, lx0:lx1 + 1].copy()
        m[:ytop], m[ybottom + 1:] = False, False
        ink = (0, ytop, 0, ybottom)             # the word's letters
    else:                                       # a key's big character or red legend
        m = src["black" if spec[0] == "key" else "red"][key_region(keys[spec[1]], origin)]
        ink = bbox(m)
    b = bbox(m)
    return m[b[1]:b[3] + 1, b[0]:b[2] + 1], b[1] - ink[1], ink[3] - ink[1] + 1


def scaled(m, s):
    """Boolean mask 'm' scaled by 's', smoothly."""
    img = Image.fromarray(m.astype(np.uint8) * 255).resize(
        (max(1, round(m.shape[1] * s)), max(1, round(m.shape[0] * s))), Image.LANCZOS)
    return np.asarray(img) > 127


def set_text(text, h, weight, src, glyphs, keys, wordboxes, origin, per_letter=False):
    """'text' from the scan's letters, 'h' high and of stroke 'weight':
    [[mask, top offset], ...].  The letters come from words of other sizes
    and weights (the membrane's print lighter, the keys' bold): each pixel
    of thickening or thinning changes the height by two, so they start
    that much smaller or larger.  With per_letter each letter is matched
    on its own (letters from print of different weights in one word)."""
    if per_letter:
        return [set_letter(ch, h, weight, src, glyphs, keys, wordboxes, origin) for ch in text]
    best = None
    for grow in (0, 1, -1, 2, -2, 3, -3, 4, -4, 5, 6):
        parts = []
        for ch in text:
            m, dy, wh = glyph(glyphs[ch], src, keys, wordboxes, origin)
            s = (h - 2 * grow) / wh
            parts.append([scaled(m, s), dy * s])
        for _ in range(abs(grow)):
            parts = [[dilate(np.pad(p, 1)), dy - 1] if grow > 0 else [erode(p), dy] for p, dy in parts]
        error = abs(strokes([p for p, _ in parts]) - weight)
        if best is None or error < best[0] - 0.5:
            best = (error, parts, grow)
    return best[1]


def peel(m):
    """One step of Zhang-Suen thinning: the outline of 'm' peeled by a
    pixel, except where that would break a stroke (pixels whose removal
    keeps the letter's shape), so thick parts thin and thin joints stay."""
    for step in (0, 1):
        p = np.pad(m, 1).astype(np.uint8)
        n = [p[:-2, 1:-1], p[:-2, 2:], p[1:-1, 2:], p[2:, 2:],        # P2 .. P9, clockwise from north
             p[2:, 1:-1], p[2:, :-2], p[1:-1, :-2], p[:-2, :-2]]
        count = sum(n)
        turns = sum(((n[i] == 0) & (n[(i + 1) % 8] == 1)).astype(np.uint8) for i in range(8))
        if step == 0:
            c = (n[0] * n[2] * n[4] == 0) & (n[2] * n[4] * n[6] == 0)
        else:
            c = (n[0] * n[2] * n[6] == 0) & (n[0] * n[4] * n[6] == 0)
        m = m & ~((count >= 2) & (count <= 6) & (turns == 1) & c)
    return m


def grow_round(m, r):
    """'m' grown by about 'r' pixels in every direction (4- and
    8-neighbour steps alternating: an octagon, near a disc)."""
    for i in range(int(round(r))):
        g = dilate(m)
        if i % 2:
            p = np.pad(m, 1)
            g |= p[:-2, :-2] | p[:-2, 2:] | p[2:, :-2] | p[2:, 2:]
        m = g
    return m


def set_letter(ch, h, weight, src, glyphs, keys, wordboxes, origin):
    """Letter 'ch' from the scan, 'h' high with strokes 'weight' wide:
    [mask, top offset], the mask cropped to its ink.  The weight is
    changed on the letter as printed, before it is scaled.  A bolder
    letter (the keys' digits) is cut down to the strokes around its centre
    line: its skeleton (peeled to the bone, no stroke broken) grown to the
    weight, kept within the letter as printed, so thick strokes get the
    weight, thin joints stay whole and the ends stay square.  A lighter
    one is thickened.  Then its outline is smoothed and it is scaled down
    smoothly.'"""
    m, dy, wh = glyph(glyphs[ch], src, keys, wordboxes, origin)
    pad = max(4, m.shape[0] // 6)
    m = np.pad(m, pad)
    ink = bbox(m)
    s = h / wh
    target = weight / s                         # the weight at the letter's printed size
    if stroke(m) > target:
        bone = m
        for _ in range(200):
            nxt = peel(bone)
            if (nxt == bone).all():
                break
            bone = nxt
        best = None
        for r in np.arange(1, target, 0.5):
            cut = m & grow_round(bone, r)
            error = abs(stroke(cut) - target)
            if best is None or error < best[0]:
                best = (error, cut)
        cur = best[1]
    else:
        cur = m
        while stroke(cur) < target - 0.5 / s:
            cur = dilate(cur)
    radius = max(1.0, target / 8)               # smooth the outline
    soft = np.asarray(Image.fromarray(cur.astype(np.uint8) * 255).filter(
        ImageFilter.GaussianBlur(radius))).astype(float) / 255
    cur = soft > 0.5
    letter = scaled(cur[ink[1]:ink[3] + 1, ink[0]:ink[2] + 1], s)
    lb = bbox(letter)
    return [letter[lb[1]:lb[3] + 1, lb[0]:lb[2] + 1], dy * s + lb[1]]


def relabel(rl, keys, masks, src, wordboxes, glyphs, origin):
    """Replaces a legend with rl["lines"] (see LAYOUTS: relabel)."""
    region, layer = place_of(rl["at"], keys, wordboxes, origin)
    mask = masks[layer]
    old = legend_box(src[layer], region)        # the scan's legend there
    if old is None:
        sys.exit(f"{rl['at']}: no legend to replace")
    old_ink = src[layer][old[1]:old[3] + 1, old[0]:old[2] + 1]
    like_region, like_layer = place_of(rl["like"], keys, wordboxes, origin)
    like = legend_box(src[like_layer], like_region)
    h = like[3] - like[1] + 1                   # the letters' height
    weight = stroke(src[like_layer][like_region])
    mask[region] = False

    lines = []                                  # [[mask, top offset], ...] per line, and its height
    for line in rl["lines"]:
        size = line.get("size", 1.0)
        if line.get("old"):
            lines.append(([[scaled(old_ink, size), 0]], h * size))
        else:
            lines.append((set_text(line["text"], h * size, weight * size, src, glyphs, keys,
                                   wordboxes, origin), h * size))
    gap = h * rl.get("gap", 0.5)
    block = sum(lh for _, lh in lines) + gap * (len(lines) - 1)
    place = rl.get("place", "row")
    if place == "top":
        top = old[1]
    elif place == "below":                      # between 'like' and the key's bottom
        top = (like[3] + region[0].stop) / 2 - block / 2
    else:                                       # centred where 'like' sits
        top = (like[1] + like[3] + 1) / 2 - block / 2
    align = rl.get("align", "centre")
    for parts, lh in lines:
        letter_gap = 0.12 * lh
        width = sum(p.shape[1] for p, _ in parts) + letter_gap * (len(parts) - 1)
        if isinstance(align, tuple):            # centred over a key
            k = keys[align[1]]
            x = ((k["x0"] + k["x1"] + 1) / 2 - origin[0]) * Z - width / 2
        else:
            x = {"left": old[0], "right": old[2] + 1 - width}.get(align, (old[0] + old[2] + 1) / 2 - width / 2)
        for p, dy in parts:
            py, px = int(round(top + dy)), int(round(x))
            mask[py:py + p.shape[0], px:px + p.shape[1]] |= p
            x += p.shape[1] + letter_gap
        top += lh + gap


def lift_top_row(lift, keys, blocks, masks, graphic_keys, origin):
    """The top row of keys moved up 'lift' scan pixels, with everything
    printed on and above it (masks above the row's bottom), and the graphics
    blocks on it: (keys, blocks), changed copies."""
    row = [i for i, k in enumerate(keys) if k["y0"] < keys[0]["y1"]]
    bottom = (max(keys[i]["y1"] for i in row) + 4 - origin[1]) * Z
    d = lift * Z
    for m in masks.values():
        m[:bottom - d] = m[d:bottom].copy()
        m[bottom - d:bottom] = False
    keys = [dict(k, y0=k["y0"] - lift, y1=k["y1"] - lift) if i in row else k for i, k in enumerate(keys)]
    # blocks are listed in graphic_keys order; those on the row move too
    moved = []
    for i, ((gx0, gy0, gx1, gy1), g) in zip(sorted(graphic_keys), blocks):
        if i in row:
            gy0, gy1 = gy0 - lift, gy1 - lift
        moved.append(((gx0, gy0, gx1, gy1), g))
    return keys, moved


def add_word(ad, keys, masks, src, wordboxes, glyphs, origin):
    """A new word under a key (see LAYOUTS: add)."""
    like_region, like_layer = place_of(ad["like"], keys, wordboxes, origin)
    like = legend_box(src[like_layer], like_region)
    h = like[3] - like[1] + 1
    weight = stroke(src[like_layer][like_region])
    parts = set_text(ad["text"], h, weight, src, glyphs, keys, wordboxes, origin, per_letter=True)
    # as the membrane's words sit under their keys: SIN under Q (word 10, key 10)
    under = (wordboxes[10][1] - keys[10]["y1"]) * Z
    inset = (wordboxes[10][0] - keys[10]["x0"]) * Z
    k = keys[ad["under"]]
    top = (k["y1"] - origin[1]) * Z + under
    x = (k["x0"] - origin[0]) * Z + inset
    letter_gap = 0.12 * h
    for p, dy in parts:
        py, px = int(round(top + dy)), int(round(x))
        masks["words"][py:py + p.shape[0], px:px + p.shape[1]] |= p
        x += p.shape[1] + letter_gap


def background(vw, vh, pad, colour):
    """The picture's background: a little larger than the picture, as
    wxWidgets' SVG drawing can fall a pixel short of the box it fills."""
    return f'<rect x="-4" y="{-pad - 4:.1f}" width="{vw + 8}" height="{vh + 8:.1f}" fill="{colour}"/>'


def unsharp(a, radius):
    """Array 'a' (0-255) sharpened with an unsharp mask of 'radius'."""
    img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    return np.asarray(img.filter(ImageFilter.UnsharpMask(radius=radius, percent=160, threshold=0))).astype(float)


def hexcolour(pixels):
    """The median colour of 'pixels' (N x 3) as #rrggbb."""
    return "#%02x%02x%02x" % tuple(int(v) for v in np.median(pixels, axis=0))


# ------------------------------------------------------------ the pictures

def upstream_picture(name):
    """Picture 'name' of src/Keyboard_.dfm as an RGB array."""
    with open(os.path.join(ROOT, "src", "Keyboard_.dfm"), encoding="latin-1") as f:
        dfm = f.read()
    m = re.search(r"object " + re.escape(name) + r": TImage.*?Picture\.Data = \{(.*?)\}", dfm, re.S)
    if not m:
        sys.exit(f"{name}: no such picture in src/Keyboard_.dfm")
    data = bytes.fromhex(re.sub(r"\s", "", m.group(1)))
    cls = data[1:1 + data[0]].decode()
    body = data[1 + data[0]:]
    if cls == "TBitmap":
        body = body[4:]                                         # its length
    return np.asarray(Image.open(io.BytesIO(body)).convert("RGB"))


def upstream_blocks(a, graphic_keys):
    """The graphics block of each key in 'graphic_keys' in upstream picture
    'a': {key index: boolean pattern}.  Keys are its large light regions in
    reading order; a block is the black right of the key's character."""
    lum = a.mean(axis=2)
    keys = [c for c in components(lum > 200) if c["n"] > 300]
    keys.sort(key=lambda k: (k["y0"] // 30, k["x0"]))
    blocks = {}
    for i in graphic_keys:
        k = keys[i]
        m = without_edge(np.all(a[k["y0"]:k["y1"] + 1, k["x0"]:k["x1"] + 1] == 0, axis=2))
        cols = np.nonzero(m.any(axis=0))[0]
        gaps = [cols[j] for j in range(len(cols) - 1) if cols[j + 1] > cols[j] + 2]
        g = m[:, (gaps[-1] + 1 if gaps else 0):]
        b = bbox(g)
        blocks[i] = g[b[1]:b[3] + 1, b[0]:b[2] + 1]
    return blocks


# ------------------------------------------------------------------ tracing

def trace(name, scan_colours=False):
    """Picture NAME traced from its scan (LAYOUTS); the SVG's text."""
    layout = LAYOUTS.get(name)
    if layout is None:
        sys.exit(f"{name}: no layout in LAYOUTS (kbtrace.py): add one")
    if layout.get("style") == "tiles":
        return trace_tiles(name, layout)
    if layout.get("style") == "keys":
        return trace_keys(name, layout)
    if layout.get("style") == "palette":
        return trace_palette(name, layout)
    a = np.asarray(Image.open(os.path.join(ROOT, "tools", "keyboards", "scans", layout["scan"])).convert("RGBA"))
    rgb, alpha = a[..., :3].astype(int), a[..., 3].astype(int)
    lum = rgb.mean(axis=2)
    redness = rgb[..., 0] - (rgb[..., 1] + rgb[..., 2]) / 2
    H, W = lum.shape

    # Keys: the large light regions (with any red on them)
    light = (lum > 120) & (alpha > 200) | (rgb[..., 0] > 120) & (redness > 60)
    keys = [c for c in components(light) if c["n"] > 2500]
    keys.sort(key=lambda k: ((k["y0"] + k["y1"]) // 2 // 100, k["x0"]))
    if len(keys) != layout["keys"]:
        sys.exit(f"{name}: {len(keys)} keys found in the scan, {layout['keys']} expected")

    # Crop: the keys and the words above and below them, nothing more.
    kx0, kx1 = min(k["x0"] for k in keys), max(k["x1"] for k in keys)
    ky0, ky1 = min(k["y0"] for k in keys), max(k["y1"] for k in keys)
    lift = layout.get("lift", 0)                # the top row moved up (room for 'add')
    cx0, cy0, cx1, cy1 = max(0, kx0 - 45), max(0, ky0 - 45 - lift), min(W, kx1 + 46), min(H, ky1 + 62)
    area = np.zeros(lum.shape, bool)
    area[cy0:cy1, cx0:cx1] = True

    # Clean keys: one size (the median) at each scanned key's centre.
    kw = int(np.median([k["x1"] - k["x0"] + 1 for k in keys]))
    kh = int(np.median([k["y1"] - k["y0"] + 1 for k in keys]))
    inkey = np.zeros(lum.shape, bool)
    interior = np.zeros(lum.shape, bool)        # well inside the keys: no scanned key edge
    for k in keys:
        inkey[k["y0"]:k["y1"] + 1, k["x0"]:k["x1"] + 1] = True
        interior[k["y0"] + 6:k["y1"] - 5, k["x0"] + 6:k["x1"] - 5] = True

    if scan_colours:
        keylum = np.median(lum[interior])
        r = interior & (redness > 40)
        w = area & ~inkey & (alpha > 200) & (lum > 90)
        colours = (hexcolour(rgb[area & ~inkey & (alpha > 200) & (lum < 40)]),
                   hexcolour(rgb[interior & (lum > keylum - 15) & (np.abs(redness) < 25)]),
                   hexcolour(rgb[interior & (lum < 45) & (redness < 20)]),
                   hexcolour(rgb[r & (redness > np.percentile(redness[r], 60))]),
                   hexcolour(rgb[w & (lum > np.percentile(lum[w], 60))]))
    else:
        colours = UPSTREAM_COLOURS
    c_bg, c_key, c_ink, c_red, c_words = colours

    # Red legends: thin strokes print faintly, so each key's red is cut
    # halfway up its own strength.
    red_cut = np.full(lum.shape, 1e9, np.float32)
    for k in keys:
        sl = (slice(k["y0"] + 6, k["y1"] - 5), slice(k["x0"] + 6, k["x1"] - 5))
        r = redness[sl]
        if (r > 40).sum() > 20:
            red_cut[sl] = max(35, np.percentile(r[r > 40], 95) / 2)

    # Graphics blocks: upstream's patterns in the boxes the scan shows (the
    # largest dark region in the lower right of the key).
    black = (lum < 104) & interior & (redness < 30)
    patterns = upstream_blocks(upstream_picture(name), layout["graphic_keys"])
    blocks = []
    for i in sorted(layout["graphic_keys"]):
        k = keys[i]
        x0, y0 = k["x0"] + (k["x1"] - k["x0"]) // 2, k["y0"] + (k["y1"] - k["y0"]) * 35 // 100
        c = max(components(black[y0:k["y1"] + 1, x0:k["x1"] + 1]),
                key=lambda c: (c["x1"] - c["x0"]) * (c["y1"] - c["y0"]))
        blocks.append(((x0 + c["x0"], y0 + c["y0"], x0 + c["x1"] + 1, y0 + c["y1"] + 1), patterns[i]))

    # The light words on the membrane, printed more or less brightly: each
    # word, found with a low threshold, is cut halfway between the membrane
    # and its own brightness.  The keys' soft scanned edges are not words.
    nearkey = inkey.copy()
    for d in range(1, 6):
        nearkey[d:, :] |= inkey[:-d, :]
        nearkey[:-d, :] |= inkey[d:, :]
        nearkey[:, d:] |= inkey[:, :-d]
        nearkey[:, :-d] |= inkey[:, d:]
    seeds = (lum > 55) & (alpha > 200) & ~nearkey & area
    grown = seeds.copy()                        # letters of a word together
    for d in range(1, 9):
        grown[:, d:] |= seeds[:, :-d]
        grown[:, :-d] |= seeds[:, d:]
    for d in range(1, 4):
        grown[d:, :] |= grown[:-d, :]
    word_cut = np.full(lum.shape, 1e9, np.float32)
    wordboxes = []                              # (x0, y0, x1, y1) in reading order
    for c in components(grown):
        if (c["n"] < 60 or c["y1"] - c["y0"] < 12 or c["x0"] <= cx0 or c["x1"] >= cx1 - 1
                or c["y0"] <= cy0 or c["y1"] >= cy1 - 1):
            continue                            # specks of texture, the membrane's edge
        sl = (slice(c["y0"] - 2, c["y1"] + 3), slice(c["x0"] - 2, c["x1"] + 3))
        peak = np.percentile(lum[sl][seeds[sl]], 95)
        word_cut[sl] = np.minimum(word_cut[sl], 20 + 0.42 * (peak - 20))
        wordboxes.append((c["x0"], c["y0"], c["x1"], c["y1"]))
    word_cut[nearkey] = 1e9
    wordboxes.sort(key=lambda b: ((b[1] + b[3]) // 2 // 40, b[0]))
    if "--list-words" in sys.argv:
        for i, b in enumerate(wordboxes):
            print(f"word {i:2d}: x={b[0]:4d} y={b[1]:3d} w={b[2] - b[0] + 1:3d} h={b[3] - b[1] + 1:2d}")
        for i, k in enumerate(keys):
            print(f"key {i:2d}: x={k['x0']:4d} y={k['y0']:3d}")

    # The masks, cut from the enlarged scan, and the SVG.
    crop = (slice(cy0, cy1), slice(cx0, cx1))
    no_block = np.ones(lum.shape, bool)          # the blocks are drawn, not traced
    for (gx0, gy0, gx1, gy1), _ in blocks:
        no_block[gy0 - 3:gy1 + 3, gx0 - 3:gx1 + 3] = False
    L, R = up(lum[crop]), up(redness[crop])
    # 'sharpen': the membrane's words and the red legends cut from the scan
    # sharpened (an unsharp mask of that radius), for crisper edges
    Lw, Rw = L, R
    if layout.get("sharpen"):
        Lw = up(unsharp(lum, layout["sharpen"])[crop])
        Rw = up(unsharp(redness + 128, layout["sharpen"])[crop] - 128)
    words = Lw > upmask(word_cut[crop])
    red_ink = Rw > upmask(red_cut[crop])
    black_ink = (L < 104) & (R < 30) & upmask((interior & no_block)[crop])
    masks = {"red": red_ink, "black": black_ink, "words": words}
    src = {k: m.copy() for k, m in masks.items()}   # letters and sizes come from the scan as printed
    for rl in layout.get("relabel", []):
        relabel(rl, keys, masks, src, wordboxes, layout["glyphs"], (cx0, cy0))
    if lift:
        keys, blocks = lift_top_row(lift, keys, blocks, masks, layout["graphic_keys"], (cx0, cy0))
    for ad in layout.get("add", []):
        add_word(ad, keys, masks, src, wordboxes, layout["glyphs"], (cx0, cy0))

    vw, ch = cx1 - cx0, cy1 - cy0
    vh = vw * 223 / 505                         # upstream's picture shape
    pad = (vh - ch) / 2
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 {-pad:.1f} {vw} {vh:.1f}" '
           f'width="{vw}" height="{vh:.0f}">',
           f"<!-- {name}: traced from tools/keyboards/scans/{layout['scan']} by tools/keyboards/kbtrace.py -->",
           background(vw, vh, pad, c_bg)]
    for k in keys:
        x = (k["x0"] + k["x1"] + 1) / 2 - kw / 2 - cx0
        y = (k["y0"] + k["y1"] + 1) / 2 - kh / 2 - cy0
        out.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{kw}" height="{kh}" rx="11" fill="{c_key}"/>')
    corners = layout.get("corners", 1.1)         # sharper corners for the words and red legends
    out.append(potrace(words, c_words, corners=corners))
    out.append(potrace(red_ink, c_red, corners=corners))
    out.append(potrace(black_ink, c_ink))
    for (gx0, gy0, gx1, gy1), g in blocks:
        # one path per block: separate rectangles would show seams
        ph, pw = g.shape
        sx, sy = (gx1 - gx0) / pw, (gy1 - gy0) / ph
        d = []
        for y in range(ph):
            x = 0
            while x < pw:
                if g[y, x]:
                    s0 = x
                    while x < pw and g[y, x]:
                        x += 1
                    d.append(f"M{gx0 - cx0 + s0 * sx:.2f},{gy0 - cy0 + y * sy:.2f}h{(x - s0) * sx:.2f}"
                             f"v{sy:.2f}h{-(x - s0) * sx:.2f}z")
                else:
                    x += 1
        out.append(f'<path d="{"".join(d)}" fill="{c_ink}"/>')
    out.append("</svg>")
    return "\n".join(out) + "\n"


# ------------------------------------------------------------ tiles style

def reading_order(items):
    """Regions (dicts with x0, y0, x1, y1) in reading order: rows by their
    centres' height (a new row where the centres jump by more than half a
    region's height), left to right in each."""
    items = sorted(items, key=lambda c: c["y0"] + c["y1"])
    half = np.median([c["y1"] - c["y0"] for c in items]) / 2
    rows, last = [], None
    for c in items:
        centre = (c["y0"] + c["y1"]) / 2
        if last is None or centre - last > half:
            rows.append([])
        rows[-1].append(c)
        last = centre
    return [c for row in rows for c in sorted(row, key=lambda c: c["x0"])]


def upstream_tile_blocks(a, graphic_keys, keycap_colour):
    """The graphics blocks of an upstream "tiles" picture 'a': {key index:
    white pattern}.  Keycaps are its large regions of 'keycap_colour' in
    reading order; a block is the largest white region in a keycap's
    lower right, with all white inside its box."""
    cap = np.all(a == keycap_colour, axis=2)
    white = np.all(a == (255, 255, 255), axis=2)
    keys = reading_order([c for c in components(cap) if c["n"] > 300])
    blocks = {}
    for i in graphic_keys:
        k = keys[i]
        x0, y0 = (k["x0"] + k["x1"]) // 2, (k["y0"] + k["y1"]) // 2
        w = white[y0:k["y1"] + 1, x0:k["x1"] + 1]
        c = max(components(w), key=lambda c: (c["x1"] - c["x0"] + 1) * (c["y1"] - c["y0"] + 1))
        blocks[i] = w[c["y0"]:c["y1"] + 1, c["x0"]:c["x1"] + 1]
    return blocks


def block_path(box, pattern, origin, colour):
    """'pattern' (boolean) scaled into 'box' (scan pixels) as one SVG path:
    separate rectangles would show seams."""
    gx0, gy0, gx1, gy1 = box
    ox, oy = origin
    ph, pw = pattern.shape
    sx, sy = (gx1 - gx0) / pw, (gy1 - gy0) / ph
    d = []
    for y in range(ph):
        x = 0
        while x < pw:
            if pattern[y, x]:
                s0 = x
                while x < pw and pattern[y, x]:
                    x += 1
                d.append(f"M{gx0 - ox + s0 * sx:.2f},{gy0 - oy + y * sy:.2f}h{(x - s0) * sx:.2f}"
                         f"v{sy:.2f}h{-(x - s0) * sx:.2f}z")
            else:
                x += 1
    return f'<path d="{"".join(d)}" fill="{colour}"/>'


def find_tiles(lum, expected, tile_level, name):
    """The tiles of a "tiles" keyboard picture (regions lighter than
    'tile_level') in reading order, and in each its keycap: the largest
    dark region, opened (shrunk, then grown back) so that words close to the
    keycap's shadow (BREAK above SPACE) do not join it."""
    tiles = reading_order([c for c in components(lum > tile_level)
                           if c["n"] > 1500 and c["x1"] - c["x0"] > 50 and c["y1"] - c["y0"] > 50])
    if len(tiles) != expected:
        sys.exit(f"{name}: {len(tiles)} tiles found, {expected} expected")
    caps = []
    for t in tiles:
        sub = lum[t["y0"]:t["y1"] + 1, t["x0"]:t["x1"] + 1] < 160
        for _ in range(3):
            sub = erode(sub)
        c = max(components(sub), key=lambda c: c["n"])
        caps.append(dict(x0=t["x0"] + c["x0"] - 3, y0=t["y0"] + c["y0"] - 3,
                         x1=t["x0"] + c["x1"] + 3, y1=t["y0"] + c["y1"] + 3))
    return tiles, caps


def keycap_face(lum, cap):
    """The top face of a photographed keycap (x0, y0, x1, y1): its rows and
    columns at the face's brightness, without the shadowed sides and the
    lower lip the camera sees."""
    sub = lum[cap["y0"]:cap["y1"] + 1, cap["x0"]:cap["x1"] + 1]
    level = np.median(sub) - 12
    def run(medians):
        # from the first to the last row (column) at the face's level: rows
        # across a legend are darker, but inside the face
        at = np.nonzero(np.asarray(medians) >= level)[0]
        return at[0], at[-1] + 1
    r0, r1 = run(np.median(sub, axis=1))
    c0, c1 = run(np.median(sub, axis=0))
    return cap["x0"] + c0, cap["y0"] + r0, cap["x0"] + c1 - 1, cap["y0"] + r1 - 1


def photo_legends(layout, caps, origin, guide, white):
    """The keycaps' light print (their characters, GRAPHICS, SPACE ...)
    traced from the photo layout["legends"], each key's put on our keycap
    'caps' (scan pixels; 'origin' the crop's corner) at one scale and
    centred, keeping its proportions.  A mark is kept where the scan's own
    light print ('guide', scan pixels) has one: worn legends and glare on
    the photographed keys are left out.  (Its dark print is worn and its
    keycaps' shading gets in the way: that comes from the scan.)"""
    rgb = np.asarray(Image.open(os.path.join(ROOT, "tools", "keyboards", "scans", layout["legends"])).convert("RGB")).astype(int)
    lum = rgb.mean(axis=2)
    _, pcaps = find_tiles(lum, layout["keys"], layout["legends_tile_level"], layout["legends"])
    out = []
    for i, (cap, pcap) in enumerate(zip(caps, pcaps)):
        fx0, fy0, fx1, fy1 = keycap_face(lum, pcap)
        fx0, fy0, fx1, fy1 = fx0 + 2, fy0 + 2, fx1 - 2, fy1 - 2     # inside its edges
        face = lum[fy0:fy1 + 1, fx0:fx1 + 1]
        med, low, high = np.median(face), np.percentile(face, 0.3), np.percentile(face, 99.7)
        light_cut, dark_cut = med + max(30, 0.4 * (high - med)), med - max(30, 0.5 * (med - low))

        # onto our keycap: one scale, centred
        fw, fh = fx1 - fx0 + 1, fy1 - fy0 + 1
        cw, ch = cap["x1"] - cap["x0"] + 1, cap["y1"] - cap["y0"] + 1
        sc = min(cw / fw, ch / fh)
        tx = (cap["x0"] + cap["x1"] + 1) / 2 - origin[0] - sc * fw / 2
        ty = (cap["y0"] + cap["y1"] + 1) / 2 - origin[1] - sc * fh / 2

        # the light marks the scan has too (where they land on our keycap);
        # not a graphics key's block (the largest light region in the face's
        # lower right): upstream's exact pattern is drawn there
        light = face > light_cut
        notblock = np.ones(face.shape, bool)
        if i in layout["graphic_keys"]:
            hy, hx = face.shape[0] // 2, face.shape[1] // 2
            c = max(components(light[hy:, hx:]), key=lambda c: (c["x1"] - c["x0"] + 1) * (c["y1"] - c["y0"] + 1))
            notblock[max(0, hy + c["y0"] - 3):hy + c["y1"] + 4, max(0, hx + c["x0"] - 3):hx + c["x1"] + 4] = False
        light &= notblock
        keep = np.zeros(face.shape, bool)
        for c in components(light):
            # the box it lands in on the scan, with a margin: the photo and
            # the scan do not line up exactly
            gx0 = int(origin[0] + tx + sc * c["x0"]) - 3
            gy0 = int(origin[1] + ty + sc * c["y0"]) - 3
            gx1 = int(origin[0] + tx + sc * (c["x1"] + 1)) + 4
            gy1 = int(origin[1] + ty + sc * (c["y1"] + 1)) + 4
            glare = (c["x0"] <= 1 or c["y0"] <= 1 or c["x1"] >= face.shape[1] - 2
                     or c["y1"] >= face.shape[0] - 2) and c["n"] < 40     # at the keycap's edge
            if c["n"] >= 4 and not glare and guide[max(0, gy0):gy1, max(0, gx0):gx1].any():
                for y, x in c["pts"]:
                    keep[y, x] = True
        for _ in range(2):
            keep = dilate(keep)
        light_mask = (up(face) > light_cut) & upmask(keep & notblock)

        g = f'<g transform="translate({tx:.2f},{ty:.2f}) scale({sc:.5f})">'
        out.append(g + potrace(light_mask, white, speck=3) + "</g>")
    return out


def upstream_black_groups(a):
    """The black print of an upstream "tiles" picture 'a', per key in
    reading order: {"above": (mask, corner), "below": ..., "cap": ...},
    each the pixels of the word above the keycap, below it and on it,
    cropped to their box, and the box's top left corner in the picture
    (missing where there is none)."""
    black = a.mean(axis=2) < 60
    tiles = reading_order([c for c in components(np.all(a == (211, 209, 209), axis=2)) if c["n"] > 200])
    caps = reading_order([c for c in components(np.all(a == (145, 143, 143), axis=2)) if c["n"] > 200])
    groups = []
    for t, k in zip(tiles, caps):
        g = {}
        parts = {"above": (slice(t["y0"], k["y0"]), slice(t["x0"], t["x1"] + 1)),
                 "below": (slice(k["y1"] + 1, t["y1"] + 1), slice(t["x0"], t["x1"] + 1)),
                 "cap": (slice(k["y0"], k["y1"] + 1), slice(k["x0"], k["x1"] + 1))}
        for part, sl in parts.items():
            m = black[sl]
            b = bbox(m)
            if b:
                g[part] = (m[b[1]:b[3] + 1, b[0]:b[2] + 1], (sl[1].start + b[0], sl[0].start + b[1]))
        groups.append(g)
    return groups


def pixel_black(name, tiles, caps, tile_ink, cap_ink, origin, colour, base=None):
    """The black print in upstream's pixel font: each word above, below
    and on a keycap drawn as squares, as high as what the scan shows there
    (and not much wider) ('tile_ink', 'cap_ink': scan-pixel masks) and centred on
    it.  Straight strokes, readable at any size.  Upstream's words are all
    one size, so each kind (tile words, keycap legends) is kept at most a
    little above its usual scale: a box swollen by shading does not swell
    the word.

    With 'base' (an upstream picture the scan shows, e.g. ts1500kb for
    ts1500zxpandkb), each word is placed and scaled as base's word there,
    and picture NAME's word drawn at the same scale and offset as in
    upstream's pictures: ZXPAND stacked over LPRINT, CAT/COPY centred where
    COPY was."""
    placed = []                                 # (kind, pattern, box, fitting scale, offset, base size)
    drawn = upstream_black_groups(upstream_picture(name))
    for t, k, g, d in zip(tiles, caps, upstream_black_groups(upstream_picture(base or name)), drawn):
        regions = {"above": (slice(t["y0"], k["y0"] - 2), slice(t["x0"], t["x1"] + 1), tile_ink),
                   "below": (slice(k["y1"] + 3, t["y1"] + 1), slice(t["x0"], t["x1"] + 1), tile_ink),
                   "cap": (slice(k["y0"], k["y1"] + 1), slice(k["x0"], k["x1"] + 1), cap_ink)}
        for part, (pattern, corner) in g.items():
            if part not in d:
                continue
            new, new_corner = d[part]
            ys, xs, ink = regions[part]
            b = bbox(ink[ys, xs])
            if b is None:
                continue                        # nothing traced there: no place to put it
            box = (b[0] + xs.start, b[1] + ys.start, b[2] + xs.start + 1, b[3] + ys.start + 1)
            # as high as it, and not much wider (traced thin strokes make
            # narrow symbols' boxes narrower than the pixel font's)
            fit = min((box[3] - box[1]) / pattern.shape[0], 1.6 * (box[2] - box[0]) / pattern.shape[1])
            offset = (new_corner[0] - corner[0], new_corner[1] - corner[1])
            changed = new.shape != pattern.shape or not np.array_equal(new, pattern)
            placed.append(("cap" if part == "cap" else "tile", new, box, fit, offset, pattern.shape, changed))
    usual = {kind: np.median([p[3] for p in placed if p[0] == kind]) for kind in ("tile", "cap")}
    # the scale words actually get (of their kind): a changed word gets it
    typical = {kind: np.median([min(p[3], usual[kind] * 1.15) for p in placed if p[0] == kind and not p[6]])
               for kind in ("tile", "cap")}
    out = []
    for kind, pattern, (x0, y0, x1, y1), fit, (dx, dy), (bh, bw), changed in placed:
        s = min(fit, usual[kind] * 1.15)        # square pixels
        if changed:                             # a word base does not have: the size words get,
            s = typical[kind]                   # not the replaced one's (ZXPAND/LPRINT as CONFIG/LLIST)
        # where base's word goes (centred on the traced box), then NAME's
        # word at its offset from base's
        left = (x0 + x1) / 2 - bw * s / 2 + dx * s
        top = (y0 + y1) / 2 - bh * s / 2 + dy * s
        w, h = pattern.shape[1] * s, pattern.shape[0] * s
        out.append(block_path((left, top, left + w, top + h), pattern, origin, colour))
    return out


def trace_tiles(name, layout):
    """Picture NAME of a keyboard with keycaps in tiles (the TS1500): the
    SVG's text.  Tiles and keycaps are drawn clean where the scan's are;
    the tiles' dark words, the keycaps' white legends and their black marks
    (arrows, the Q's quotes) are traced; graphics blocks are upstream's."""
    plate, tile, keycap, white, black = "#7b7b7b", "#d3d1d1", "#918f8f", "#ffffff", "#000000"   # upstream's
    rgb = np.asarray(Image.open(os.path.join(ROOT, "tools", "keyboards", "scans", layout["scan"])).convert("RGB")).astype(int)
    lum = rgb.mean(axis=2)
    H, W = lum.shape

    tiles, caps = find_tiles(lum, layout["keys"], 160, name)

    # Each tile and keycap gets its own cuts: thin strokes print (or are
    # photographed) fainter than thick ones, and the light varies.
    intile = np.zeros(lum.shape, bool)          # the tiles' faces, away from their edges
    incap = np.zeros(lum.shape, bool)           # the keycaps' faces, away from their edges
    nearcap = np.zeros(lum.shape, bool)         # a keycap and its shadow
    dark_cut = np.full(lum.shape, -1.0, np.float32)     # tile words: darker than this
    white_cut = np.full(lum.shape, 1e9, np.float32)     # keycap legends: lighter than this
    black_cut = np.full(lum.shape, -1.0, np.float32)    # keycap marks: darker than this
    for t, k in zip(tiles, caps):
        intile[t["y0"] + 3:t["y1"] - 2, t["x0"] + 3:t["x1"] - 2] = True
        incap[k["y0"] + 5:k["y1"] - 4, k["x0"] + 5:k["x1"] - 4] = True
        nearcap[k["y0"] - 2:k["y1"] + 3, k["x0"] - 2:k["x1"] + 3] = True
    for t, k in zip(tiles, caps):
        tsl = (slice(t["y0"], t["y1"] + 1), slice(t["x0"], t["x1"] + 1))
        face = lum[tsl][(intile & ~nearcap)[tsl]]
        med, low = np.median(face), np.percentile(face, 0.5)
        dark_cut[tsl] = med - max(30, 0.45 * (med - low))
        csl = (slice(k["y0"], k["y1"] + 1), slice(k["x0"], k["x1"] + 1))
        face = lum[csl][incap[csl]]
        med, low, high = np.median(face), np.percentile(face, 0.3), np.percentile(face, 99.7)
        white_cut[csl] = med + max(30, 0.4 * (high - med))
        black_cut[csl] = med - max(30, 0.5 * (med - low))
    # a keycap's shadowed sides are not marks (the arrows beside them are)
    marks = (lum < black_cut) & incap
    for k in caps:
        csl = (slice(k["y0"], k["y1"] + 1), slice(k["x0"], k["x1"] + 1))
        m = marks[csl]
        # first the shadow itself: columns and rows dark for over half the
        # keycap (an arrow beside it would otherwise join it)
        m[:, m.sum(axis=0) > (k["y1"] - k["y0"]) * 0.5] = False
        m[m.sum(axis=1) > (k["x1"] - k["x0"]) * 0.5, :] = False
        for c in components(m):
            # what is left of the shadow: long slivers along the edges (not
            # letters, which can sit as close)
            w, h = c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1
            at_side = c["x0"] <= 10 or c["x1"] >= m.shape[1] - 11
            side = at_side and w < 6 and h >= 2 * w + 2
            flat = (c["y0"] <= 10 or c["y1"] >= m.shape[0] - 11) and h < 5 and w >= m.shape[1] * 0.3
            speck = at_side and c["n"] < 14             # its broken bits
            if side or flat or speck:
                for y, x in c["pts"]:
                    m[y, x] = False
        marks[csl] = m

    # Graphics blocks: the largest light region in a keycap's lower right.
    patterns = upstream_tile_blocks(upstream_picture(name), layout["graphic_keys"], (145, 143, 143))
    blocks, noblock = [], np.ones(lum.shape, bool)
    for i in sorted(layout["graphic_keys"]):
        k = caps[i]
        x0, y0 = (k["x0"] + k["x1"]) // 2, (k["y0"] + k["y1"]) // 2
        c = max(components((lum > 170)[y0:k["y1"] - 3, x0:k["x1"] - 3]),
                key=lambda c: (c["x1"] - c["x0"] + 1) * (c["y1"] - c["y0"] + 1))
        box = (x0 + c["x0"], y0 + c["y0"], x0 + c["x1"] + 1, y0 + c["y1"] + 1)
        blocks.append((box, patterns[i]))
        noblock[box[1] - 2:box[3] + 2, box[0] - 2:box[2] + 2] = False

    # Crop: the tiles and a little of the plate.
    cx0, cy0 = max(0, min(t["x0"] for t in tiles) - 6), max(0, min(t["y0"] for t in tiles) - 6)
    cx1, cy1 = min(W, max(t["x1"] for t in tiles) + 7), min(H, max(t["y1"] for t in tiles) + 7)
    crop = (slice(cy0, cy1), slice(cx0, cx1))
    L = up(lum[crop])
    tile_ink = (L < upmask(dark_cut[crop])) & upmask((intile & ~nearcap)[crop])
    cap_white = (L > upmask(white_cut[crop])) & upmask((incap & noblock)[crop])
    near_marks = marks.copy()                   # the marks, cut finely from the enlarged scan
    for _ in range(2):
        near_marks = dilate(near_marks)
    cap_black = (L < upmask(black_cut[crop])) & upmask((near_marks & incap & noblock)[crop])

    vw, ch = cx1 - cx0, cy1 - cy0
    vh = max(ch, vw * 223 / 505)                # upstream's picture shape
    pad = (vh - ch) / 2
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 {-pad:.1f} {vw} {vh:.1f}" '
           f'width="{vw}" height="{vh:.0f}">',
           f"<!-- {name}: traced from tools/keyboards/scans/{layout['scan']} by tools/keyboards/kbtrace.py -->",
           background(vw, vh, pad, plate)]
    for t in tiles:
        out.append(f'<rect x="{t["x0"] - cx0}" y="{t["y0"] - cy0}" width="{t["x1"] - t["x0"] + 1}" '
                   f'height="{t["y1"] - t["y0"] + 1}" rx="2" fill="{tile}"/>')
    for k in caps:
        out.append(f'<rect x="{k["x0"] - cx0}" y="{k["y0"] - cy0}" width="{k["x1"] - k["x0"] + 1}" '
                   f'height="{k["y1"] - k["y0"] + 1}" rx="5" fill="{keycap}"/>')
    if not layout.get("pixel_black"):
        out.append(potrace(tile_ink, black, speck=3))     # a small scan: the dots of : and ; are tiny
    if layout.get("legends"):                   # light print from a sharper photo
        guide = (lum > white_cut) & incap & noblock
        out += photo_legends(layout, caps, (cx0, cy0), guide, white)
    else:
        out.append(potrace(cap_white, white, speck=3))
    if layout.get("pixel_black"):              # the black print in upstream's pixel font
        out += pixel_black(name, tiles, caps, (lum < dark_cut) & intile & ~nearcap,
                           (lum < black_cut) & marks & incap & noblock,
                           (cx0, cy0), black, layout.get("pixel_black_base"))
    else:
        out.append(potrace(cap_black, black, speck=3))
    for box, pattern in blocks:
        out.append(block_path(box, pattern, (cx0, cy0), white))
    out.append("</svg>")
    return "\n".join(out) + "\n"


# ------------------------------------------------------------- keys style

def svg_frame(vw, ch, colour, name, layout):
    """The SVG's first elements for a crop 'vw' x 'ch': margins (above and
    below, or at the sides) give it upstream's 505x223 shape, so it is not
    squeezed when stretched to that box."""
    vh = max(ch, vw * 223 / 505)
    fw = max(vw, ch * 505 / 223)
    padx, pady = (fw - vw) / 2, (vh - ch) / 2
    return [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{-padx:.1f} {-pady:.1f} {fw:.1f} {vh:.1f}" '
            f'width="{fw:.0f}" height="{vh:.0f}">',
            f"<!-- {name}: traced from tools/keyboards/scans/{layout['scan']} by tools/keyboards/kbtrace.py -->",
            f'<rect x="{-padx - 4:.1f}" y="{-pady - 4:.1f}" width="{fw + 8:.1f}" height="{vh + 8:.1f}" fill="{colour}"/>']


KEY_EDGE = 70           # photo_look: a key's edge (keys ~25, bevels under 70, their shadows lighter)


def trace_keys(name, layout):
    """Picture NAME of a keyboard with dark keycaps on a light case (the
    Jupiter Ace), from a photo: the SVG's text.  Keycaps are drawn clean
    where the photo's are, their white legends traced (each keycap cut at
    its own brightness), graphics blocks upstream's; the dark labels on the
    case between the keys are traced too.  Upstream's colours."""
    case, keycap, white, black = "#ffffff", "#1e1709", "#ffffff", "#000000"   # upstream's
    sticker_colour = "#ffffff"
    photo = Image.open(os.path.join(ROOT, "tools", "keyboards", "scans", layout["scan"])).convert("RGB")
    rgb = np.asarray(photo).astype(int)
    lum = rgb.mean(axis=2)

    def find_keys(lum):
        """Keycaps: solid dark regions of a key's size and shape (not the
        logo's letters), in reading order."""
        keys = []
        for c in components(lum < 110):
            w, h = c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1
            if 40 <= h <= 200 and 0.6 <= w / h <= 3.5 and c["n"] > 0.7 * w * h:
                keys.append(c)
        keys = reading_order(keys)
        if len(keys) != layout["keys"]:
            sys.exit(f"{name}: {len(keys)} keys found in the photo, {layout['keys']} expected")
        return keys
    keys = find_keys(lum)

    # level: the photo turned so that its rows of keys are horizontal (the
    # median of the rows' slopes through their keys' centres)
    if layout.get("level"):
        slopes, row = [], [keys[0]]
        for k in keys[1:] + [None]:
            if k is None or k["x0"] < row[-1]["x0"]:     # a new row starts at the left
                if len(row) >= 3:
                    xs = [(c["x0"] + c["x1"]) / 2 for c in row]
                    ys = [(c["y0"] + c["y1"]) / 2 for c in row]
                    slopes.append(np.polyfit(xs, ys, 1)[0])
                row = [k]
            else:
                row.append(k)
        angle = np.degrees(np.arctan(np.median(slopes)))
        fill = tuple(int(v) for v in np.median(rgb[lum > 200], axis=0))
        photo = photo.rotate(angle, resample=Image.BICUBIC, fillcolor=fill)
        rgb = np.asarray(photo).astype(int)
        lum = rgb.mean(axis=2)
        keys = find_keys(lum)
        print(f"{name}: turned {angle:+.2f} degrees to level its rows")
    H, W = lum.shape
    radius = 0.12 * np.median([k["y1"] - k["y0"] for k in keys])

    # Each keycap's white print, cut halfway up its own brightness range
    inkey = np.zeros(lum.shape, bool)
    white_cut = np.full(lum.shape, 1e9, np.float32)
    for k in keys:
        sl = (slice(k["y0"] + 2, k["y1"] - 1), slice(k["x0"] + 2, k["x1"] - 1))   # legends reach near the edge
        inkey[sl] = True
        face = lum[sl]
        med, high = np.median(face), np.percentile(face, 99.7)
        white_cut[sl] = med + max(40, 0.45 * (high - med))

    # Graphics blocks: the largest light region in a key's right side, below
    # its top third (a block can reach above the key's middle)
    patterns = upstream_tile_blocks(upstream_picture(name), layout["graphic_keys"], (30, 23, 9))
    blocks, noblock = [], np.ones(lum.shape, bool)
    for i in sorted(layout["graphic_keys"]) if not layout.get("photo_look") else ():
        k = keys[i]
        x0, y0 = (k["x0"] + k["x1"]) // 2, k["y0"] + (k["y1"] - k["y0"]) * 35 // 100
        c = max(components((lum > white_cut)[y0:k["y1"] - 3, x0:k["x1"] - 3]),
                key=lambda c: (c["x1"] - c["x0"] + 1) * (c["y1"] - c["y0"] + 1))
        box = (x0 + c["x0"], y0 + c["y0"], x0 + c["x1"] + 1, y0 + c["y1"] + 1)
        blocks.append((box, patterns[i]))
        noblock[box[1] - 2:box[3] + 3, box[0] - 2:box[2] + 3] = False

    # Crop: the keys and the labels between them, or with full_frame the
    # whole photo, 1:1 (a photo of just the keyboard, framed as it should be)
    if layout.get("full_frame"):
        cx0, cy0, cx1, cy1 = 0, 0, W, H
    else:
        cx0, cy0 = max(0, min(k["x0"] for k in keys) - 12), max(0, min(k["y0"] for k in keys) - 12)
        cx1, cy1 = min(W, max(k["x1"] for k in keys) + 13), min(H, max(k["y1"] for k in keys) + 13)
    crop = (slice(cy0, cy1), slice(cx0, cx1))

    # The labels on the case: dark print away from the keys (and their
    # shadows).  Thin strokes print light (2 pixels in the photo), so each
    # word, found with a loose threshold, is cut 30% of the way from the
    # case's brightness to its own darkest.
    nearkey = inkey.copy()
    for _ in range(6):
        nearkey = dilate(nearkey)
    area = np.zeros(lum.shape, bool)
    area[cy0:cy1, cx0:cx1] = True
    seeds = (lum < 200) & area & ~nearkey
    grown = seeds.copy()                        # the letters of a word together
    for d in range(1, 7):
        grown[:, d:] |= seeds[:, :-d]
        grown[:, :-d] |= seeds[:, d:]
    for d in range(1, 3):
        grown[d:, :] |= grown[:-d, :]
    case_level = np.median(lum[area & ~nearkey])
    label_cut = np.full(lum.shape, -1.0, np.float32)
    for c in components(grown):
        w, h = c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1
        if c["n"] < 40 or h > 40 or h < 6:
            continue                            # specks, shadows, edges of the label strip
        sl = (slice(c["y0"], c["y1"] + 1), slice(c["x0"], c["x1"] + 1))
        low = np.percentile(lum[sl][seeds[sl]], 2)     # its own pixels (its box may reach a key)
        if low > 140:
            continue                            # too faint to be print: a key's soft edge
        label_cut[sl] = case_level - 0.3 * (case_level - low)
    label_cut[nearkey] = -1
    labels = (lum < label_cut)
    for c in components(labels):                # no specks, no flat edges (of the label strip, of shadows)
        w, h = c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1
        if c["n"] < 6 or (h <= 3 and w >= 3 * h):
            for y, x in c["pts"]:
                labels[y, x] = False
    near_labels = labels.copy()
    for _ in range(2):
        near_labels = dilate(near_labels)

    # a keycap's lit bevel is not a legend: thin slivers along its edges go
    white_marks = (lum > white_cut) & inkey & noblock
    for k in keys:
        sl = (slice(k["y0"], k["y1"] + 1), slice(k["x0"], k["x1"] + 1))
        # the case showing at the key's rounded corners: light connected to
        # the edge of its box (a legend never is)
        outside = without_edge(lum[sl] > white_cut[k["y0"] + 2, k["x0"] + 2]) ^ (lum[sl] > white_cut[k["y0"] + 2, k["x0"] + 2])
        m = white_marks[sl] & ~outside
        h_, w_ = m.shape
        for c in components(m):
            w, h = c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1
            edge = c["x0"] <= 4 or c["y0"] <= 4 or c["x1"] >= w_ - 5 or c["y1"] >= h_ - 5
            if edge and (min(w, h) <= 3 and max(w, h) >= 2 * min(w, h) or c["n"] < 6):
                for y, x in c["pts"]:
                    m[y, x] = False
        white_marks[sl] = m
    near_white = white_marks.copy()
    for _ in range(2):
        near_white = dilate(near_white)

    # Cut from the photo sharpened (an unsharp mask: the print's edges are
    # soft in a photo) and enlarged
    sharp = lum
    if layout.get("sharpen"):
        img = Image.fromarray(np.clip(lum, 0, 255).astype(np.uint8))
        sharp = np.asarray(img.filter(ImageFilter.UnsharpMask(radius=layout["sharpen"], percent=160, threshold=0))).astype(float)
    L = up(sharp[crop])
    key_white = (L > upmask(white_cut[crop])) & upmask((near_white & inkey & noblock)[crop])
    label_ink = (L < upmask(label_cut[crop])) & upmask(near_labels[crop])

    # The case's colour, and the label sticker (whiter and less blue than
    # the case) as the photo shows them
    sticker_box = None
    if layout.get("case_from_scan"):
        case = hexcolour(rgb[area & ~nearkey & (lum > 200)])
    if layout.get("sticker"):
        neutral = (rgb[..., 2] - rgb[..., 0] < 8) & (lum > 240) & area & ~inkey
        c = max(components(neutral), key=lambda c: c["n"])
        sticker_box = (c["x0"], c["y0"], c["x1"] + 1, c["y1"] + 1)
        sticker_colour = hexcolour(rgb[neutral])

    # photo_look: as much as possible as the photo shows it: the keys'
    # shapes traced (filled: their legends lie on them), the graphics blocks
    # traced like the rest of the print, every colour the photo's own
    key_shapes = None
    if layout.get("photo_look"):
        filled = np.zeros(lum.shape, bool)
        for k in keys:
            sl = (slice(k["y0"], k["y1"] + 1), slice(k["x0"], k["x1"] + 1))
            dark = lum[sl] < KEY_EDGE           # the key and its bevel, not its shadow
            holes = without_edge(~dark)         # the legends inside the key
            filled[sl] |= dark | holes
        grown, shrunk = filled.copy(), filled.copy()
        for _ in range(2):
            grown, shrunk = dilate(grown), erode(shrunk)
        key_shapes = ((L < KEY_EDGE) & upmask(grown[crop])) | upmask(shrunk[crop])
        core = shrunk & ~(lum > white_cut)
        for _ in range(3):
            core = erode(core)
        keycap = hexcolour(rgb[core])
        white = hexcolour(rgb[white_marks & (lum > white_cut + 20)])
        black = hexcolour(rgb[labels & (lum < label_cut - 20)])

    out = svg_frame(cx1 - cx0, cy1 - cy0, case, name, layout)
    if sticker_box:
        sx0, sy0, sx1, sy1 = sticker_box
        out.append(f'<rect x="{sx0 - cx0}" y="{sy0 - cy0}" width="{sx1 - sx0}" height="{sy1 - sy0}" '
                   f'fill="{sticker_colour}"/>')
    if key_shapes is not None:
        out.append(potrace(key_shapes, keycap, speck=3))
    else:
        for k in keys:
            out.append(f'<rect x="{k["x0"] - cx0}" y="{k["y0"] - cy0}" width="{k["x1"] - k["x0"] + 1}" '
                       f'height="{k["y1"] - k["y0"] + 1}" rx="{radius:.1f}" fill="{keycap}"/>')
    corners = layout.get("corners", 1.1)
    out.append(potrace(label_ink, black, speck=3, corners=corners))
    out.append(potrace(key_white, white, speck=3, corners=corners))
    for box, pattern in blocks:
        out.append(block_path(box, pattern, (cx0, cy0), white))
    out.append("</svg>")
    return "\n".join(out) + "\n"


# ----------------------------------------------------------- palette style

def trace_palette(name, layout):
    """Picture NAME from a photo whose every part is one of a few flat
    colours (the ZX Spectrum): each pixel of the photo, enlarged, taken as
    the nearest of layout["palette"] (each refined to the mean of the
    photo's pixels nearest it, so they are the photo's own colours), and
    each colour traced: the keys first, filled (their legends lie on
    them), then every other colour on top.  The SVG's text."""
    rgb = np.asarray(Image.open(os.path.join(ROOT, "tools", "keyboards", "scans", layout["scan"])).convert("RGB")).astype(float)
    H, W, _ = rgb.shape
    names = [n for n, _ in layout["palette"]]
    colours = np.array([c for _, c in layout["palette"]], float)

    # the keys: regions of the key colour of a key's size
    keymask = np.abs(rgb - np.array(layout["key"])).sum(axis=2) < 70
    keys = reading_order([c for c in components(keymask) if c["n"] > 1500 and 30 <= c["y1"] - c["y0"] <= 200])
    if len(keys) != layout["keys"]:
        sys.exit(f"{name}: {len(keys)} keys found in the photo, {layout['keys']} expected")
    kh = np.median([k["y1"] - k["y0"] for k in keys])
    kw = np.median([k["x1"] - k["x0"] for k in keys])
    # crop: the keys, the labels above and below them, a little to the right
    # (not the edges of the keyboard's panel)
    cx0 = max(0, int(min(k["x0"] for k in keys) - 0.2 * kw))
    cx1 = min(W, int(max(k["x1"] for k in keys) + 0.6 * kw))
    cy0 = max(0, int(min(k["y0"] for k in keys) - 1.05 * kh))
    cy1 = min(H, int(max(k["y1"] for k in keys) + 0.65 * kh))
    # and not past the case: its last mostly dark column (the photo's
    # background beyond it is light)
    columns = np.median(rgb[cy0:cy1].mean(axis=2), axis=0)
    dark = np.nonzero(columns[:cx1] < 80)[0]
    cx1 = min(cx1, int(dark[-1]) - 3)
    crop = rgb[cy0:cy1, cx0:cx1]

    greys = [i for i, n in enumerate(names) if n in ("case", "key", "white")]

    def hue(img):
        """Hue in degrees of each pixel of 'img' (..., 3)."""
        r, g, b = img[..., 0], img[..., 1], img[..., 2]
        return np.degrees(np.arctan2(np.sqrt(3) * (g - b), 2 * r - g - b)) % 360

    def nearest(img):
        """Each pixel's palette colour (index).  With 'chroma' (a photo whose
        coloured print is faded): a pixel clearly coloured (saturation over
        layout["chroma"]) is the coloured entry of nearest hue, any other
        the case, a key or white by its brightness; else the nearest colour."""
        if layout.get("chroma"):
            lum = img.mean(axis=2)
            sat = img.max(axis=2) - img.min(axis=2)
            index = np.zeros(img.shape[:2], np.int8)
            best = np.full(img.shape[:2], 1e18)
            for i in greys:
                d = np.abs(lum - colours[i].mean())
                better = d < best
                best[better], index[better] = d[better], i
            coloured = (sat >= layout["chroma"]) & (lum >= 35)
            h = hue(img)
            best = np.full(img.shape[:2], 1e18)
            pick = np.zeros(img.shape[:2], np.int8)
            for i, n in enumerate(names):
                if i in greys:
                    continue
                d = np.abs((h - hue(colours[i]) + 180) % 360 - 180)
                better = d < best
                best[better], pick[better] = d[better], i
            index[coloured] = pick[coloured]
            return index
        best = np.full(img.shape[:2], 1e18)
        index = np.zeros(img.shape[:2], np.int8)
        for i, c in enumerate(colours):
            d = ((img - c) ** 2).sum(axis=2)
            better = d < best
            best[better], index[better] = d[better], i
        return index

    # the palette refined to the photo's own colours (the mean of the
    # pixels nearest each, away from edges: those of a 5x5 block alike)
    for _ in range(2):
        idx = nearest(crop)
        for i in range(len(colours)):
            m = idx == i
            core = m.copy()
            for _ in range(2):
                core = erode(core)
            if core.sum() > 50:
                colours[i] = crop[core].mean(axis=0)
            elif layout.get("chroma") and i not in greys and m.sum() > 20:
                # faded thin print: its most saturated pixels, not its mean
                px = crop[m]
                sat = px.max(axis=1) - px.min(axis=1)
                colours[i] = np.median(px[sat >= np.percentile(sat, 70)], axis=0)
    hexes = ["#%02x%02x%02x" % tuple(int(v) for v in c) for c in colours]
    print(name + ": " + ", ".join(f"{n} {h}" for n, h in zip(names, hexes)))

    # classify the enlarged photo
    big = np.stack([up(crop[..., ch]) for ch in range(3)], axis=2)
    idx = nearest(big)
    del big

    ch_, cw_ = cy1 - cy0, cx1 - cx0
    out = svg_frame(cw_, ch_, hexes[names.index("case")], name, layout)
    key_i = names.index("key")
    case_i = names.index("case")
    white_i = names.index("white")
    red_i = names.index("red") if "red" in names else None

    def key_slices(k, top=0.0, bottom=1.0, left=0.0):
        """Part of key k in the enlarged picture (fractions of the key)."""
        y0 = k["y0"] - cy0 + int((k["y1"] - k["y0"]) * top)
        y1 = k["y0"] - cy0 + int((k["y1"] - k["y0"]) * bottom)
        x0 = k["x0"] - cx0 + int((k["x1"] - k["x0"]) * left)
        return slice(y0 * Z, (y1 + 1) * Z), slice(x0 * Z, (k["x1"] - cx0 + 1) * Z)

    # fix_dash: keys whose legend's last red sign, a dash, should be the
    # "=" printed on another key (<- and >- become <= and >=)
    if layout.get("fix_dash"):
        keys_with_dash, eq_key = layout["fix_dash"]
        sl = key_slices(keys[eq_key], 0.0, 0.6, 0.4)
        eq = idx[sl] == red_i
        b = bbox(eq)
        eq = eq[b[1]:b[3] + 1, b[0]:b[2] + 1]
        for ki in keys_with_dash:
            sl = key_slices(keys[ki], 0.0, 0.6, 0.4)
            reds = [c for c in components(idx[sl] == red_i) if c["n"] > 20]
            dash = max(reds, key=lambda c: c["x1"])
            region = idx[sl]
            for y, x in dash["pts"]:
                region[y, x] = key_i
            cy_, cx_ = (dash["y0"] + dash["y1"]) // 2, (dash["x0"] + dash["x1"]) // 2
            y0, x0 = cy_ - eq.shape[0] // 2, cx_ - eq.shape[1] // 2
            target = region[y0:y0 + eq.shape[0], x0:x0 + eq.shape[1]]
            target[eq] = red_i

    # erase_mark: keys with a stray small white mark above their keyword
    for ki in layout.get("erase_mark", []):
        sl = key_slices(keys[ki], 0.0, 1.0, 0.35)
        region = idx[sl]
        hk = region.shape[0]
        wk = region.shape[1]
        marks = [c for c in components(region == white_i) if c["n"] > 4 and c["x0"] > 0
                 and c["y0"] > 6 * Z and c["x1"] < wk - 6 * Z   # not cut by the area, not glare at the edges
                 and (c["y0"] + c["y1"]) / 2 < hk * 0.6]
        if marks:
            for y, x in min(marks, key=lambda c: c["n"])["pts"]:
                region[y, x] = key_i

    # quadrant_blocks: the graphics blocks, squares split in four equal
    # quadrants, each white or key colour (key index -> its key-colour
    # quadrants), drawn where the photo shows the square; the photo's own
    # (blurred, sometimes misprinted) blocks are removed
    quadrant_squares = []
    for ki, dark in sorted(layout.get("quadrant_blocks", {}).items()):
        k = keys[ki]
        sl = key_slices(k, 0.0, 0.65, 0.5)
        small = idx[sl][::Z, ::Z] == white_i
        h_, w_ = small.shape
        # all the block's white (its dark parts split it), not glare at the
        # key's edges
        parts = [c for c in components(small) if c["n"] >= 3
                 and c["y0"] > 1 and c["x1"] < w_ - 2]
        biggest = max(parts, key=lambda c: c["n"])
        near = [c for c in parts if c["x1"] >= biggest["x0"] - 3 and c["x0"] <= biggest["x1"] + 3
                and c["y1"] >= biggest["y0"] - 3 and c["y0"] <= biggest["y1"] + 3]
        c = dict(x0=min(p_["x0"] for p_ in near), y0=min(p_["y0"] for p_ in near),
                 x1=max(p_["x1"] for p_ in near), y1=max(p_["y1"] for p_ in near))
        side = max(c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1)
        cxq = sl[1].start / Z + (c["x0"] + c["x1"] + 1) / 2
        cyq = sl[0].start / Z + (c["y0"] + c["y1"] + 1) / 2
        x0q, y0q = cxq - side / 2, cyq - side / 2
        pad = 3
        idx[int((y0q - pad) * Z):int((y0q + side + pad) * Z), int((x0q - pad) * Z):int((x0q + side + pad) * Z)] = key_i
        quadrant_squares.append((x0q, y0q, side, dark))

    if layout.get("clean_keys"):
        # the keys' lit edges (glare) are not print (after
        # the blocks are found: they sit close to the keys' tops): marks of any colour but
        # the case's touching a key's outer band become key colour
        for k in keys:
            ys = slice((k["y0"] - cy0) * Z, (k["y1"] - cy0 + 1) * Z)
            xs = slice((k["x0"] - cx0) * Z, (k["x1"] - cx0 + 1) * Z)
            region = idx[ys, xs]
            small = region[::Z, ::Z]
            hk, wk = small.shape
            band = 6
            for i in range(len(names)):
                if i in (case_i, key_i):
                    continue
                for c in components(small == i):
                    w, h = c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1
                    edge = c["y0"] < band or c["x0"] < band or c["y1"] >= hk - band or c["x1"] >= wk - band
                    if edge and (min(w, h) <= 3 or c["n"] < 12):      # glare is thin or tiny, letters are not
                        m = np.zeros(small.shape, bool)
                        for y, x in c["pts"]:
                            m[y, x] = True
                        big = upmask(m)[:region.shape[0], :region.shape[1]]
                        region[big & (region == i)] = key_i
    on_key = None
    if layout.get("clean_keys"):
        # the keys as clean rounded rectangles where the photo's are: no 3D
        # shading, shadows or lit edges.  On them only the print is kept;
        # their dark pixels are key colour, except those white print
        # encloses (the graphics blocks' black)
        radius = 0.12 * kh
        keyrects = np.zeros((ch_, cw_), bool)
        for k in keys:
            out.append(f'<rect x="{k["x0"] - cx0}" y="{k["y0"] - cy0}" width="{k["x1"] - k["x0"] + 1}" '
                       f'height="{k["y1"] - k["y0"] + 1}" rx="{radius:.1f}" fill="{hexes[key_i]}"/>')
            keyrects[k["y0"] - cy0:k["y1"] - cy0 + 1, k["x0"] - cx0:k["x1"] - cx0 + 1] = True
        on_key = upmask(keyrects)
        white = (idx == names.index("white"))[::Z, ::Z] & keyrects
        enclosed = np.zeros((ch_, cw_), bool)
        for k in keys:
            sl = (slice(k["y0"] - cy0, k["y1"] - cy0 + 1), slice(k["x0"] - cx0, k["x1"] - cx0 + 1))
            w = white[sl]
            enclosed[sl] = without_edge(~w) & ~w     # inside white print
        blocks_black = (idx == case_i) & upmask(enclosed) & on_key
        if blocks_black.any() and not layout.get("quadrant_blocks"):   # (drawn blocks need none)
            out.append(potrace(blocks_black, hexes[case_i], speck=3))
    else:
        # the keys: key colour near the keys found (not the panel's edges),
        # filled (a key's legends are holes in it)
        near = np.zeros((ch_, cw_), bool)
        for k in keys:
            near[max(0, k["y0"] - cy0 - 3):k["y1"] - cy0 + 4, max(0, k["x0"] - cx0 - 3):k["x1"] - cx0 + 4] = True
        keys_layer = (idx == key_i) & upmask(near)
        small = keys_layer[::Z, ::Z]
        filled = small | without_edge(~small)
        keys_layer |= upmask(filled & near) & ~(idx == case_i)
        out.append(potrace(keys_layer, hexes[key_i], speck=20))
    for i, n in enumerate(names):
        if n in ("case", "key"):
            continue
        layer = idx == i
        # no long thin marks (glare along the case's edges): print is thicker
        small = layer[::Z, ::Z]
        for c in components(small):
            w, h = c["x1"] - c["x0"] + 1, c["y1"] - c["y0"] + 1
            if min(w, h) <= 6 and max(w, h) >= 8 * min(w, h) and max(w, h) >= 30:
                layer[c["y0"] * Z:(c["y1"] + 1) * Z, c["x0"] * Z:(c["x1"] + 1) * Z] = False
        if layer.any():
            out.append(potrace(layer, hexes[i], speck=3))
    for x0q, y0q, side, dark in quadrant_squares:
        h = side / 2
        d = "".join(f"M{x0q + qx * h:.2f},{y0q + qy * h:.2f}h{h:.2f}v{h:.2f}h{-h:.2f}z"
                    for name_, qx, qy in (("TL", 0, 0), ("TR", 1, 0), ("BL", 0, 1), ("BR", 1, 1))
                    if name_ not in dark)
        if d:
            out.append(f'<path d="{d}" fill="{hexes[white_i]}"/>')
    out.append("</svg>")
    return "\n".join(out) + "\n"


# ------------------------------------------------------------- photo style

def photo_picture(name, layout, dst):
    """Picture NAME as the image itself (style "photo": a photo already
    cropped and corrected by hand), written to 'dst' as a PNG: transparent
    pixels filled with the case colour (the median of its outer rows), and
    margins of that colour above and below (or at the sides) giving it
    upstream's 505x223 shape, so it is not squeezed when stretched to that
    box.  (A PNG, not an SVG: wxWidgets' SVG drawing does not draw embedded
    images.  The program scales it smoothly.)"""
    img = Image.open(os.path.join(ROOT, "tools", "keyboards", "scans", layout["scan"])).convert("RGBA")
    if layout.get("level"):
        # turned so its rows of keys are level (dark keys on a light case:
        # the median slope of the rows through their keys' centres), then
        # trimmed of the wedges the turn leaves at the edges
        lum = np.asarray(img.convert("L")).astype(float)
        keys = reading_order([c for c in components(lum < 110)
                              if 40 <= c["y1"] - c["y0"] + 1 <= 200
                              and 0.6 <= (c["x1"] - c["x0"] + 1) / (c["y1"] - c["y0"] + 1) <= 3.5
                              and c["n"] > 0.7 * (c["x1"] - c["x0"] + 1) * (c["y1"] - c["y0"] + 1)])
        slopes, row = [], [keys[0]]
        for k in keys[1:] + [None]:
            if k is None or k["x0"] < row[-1]["x0"]:
                if len(row) >= 3:
                    slopes.append(np.polyfit([(c["x0"] + c["x1"]) / 2 for c in row],
                                             [(c["y0"] + c["y1"]) / 2 for c in row], 1)[0])
                row = [k]
            else:
                row.append(k)
        slope = float(np.median(slopes))
        img = img.rotate(np.degrees(np.arctan(slope)), resample=Image.BICUBIC)
        w0, h0 = img.size
        dx, dy = int(np.ceil(h0 * abs(slope))) + 1, int(np.ceil(w0 * abs(slope))) + 1
        img = img.crop((dx, dy, w0 - dx, h0 - dy))
        print(f"{name}: turned {np.degrees(np.arctan(slope)):+.2f} degrees to level its rows")
    a = np.asarray(img).astype(float)
    edge = np.concatenate([a[:6, :, :3].reshape(-1, 3), a[-6:, :, :3].reshape(-1, 3)])
    case = np.median(edge, axis=0)
    alpha = a[..., 3:] / 255
    rgb = a[..., :3] * alpha + case * (1 - alpha)
    h, w = rgb.shape[:2]
    fw, fh = max(w, round(h * 505 / 223)), max(h, round(w * 223 / 505))
    out = np.empty((fh, fw, 3))
    out[:] = case
    y0, x0 = (fh - h) // 2, (fw - w) // 2
    out[y0:y0 + h, x0:x0 + w] = rgb
    Image.fromarray(np.clip(out + 0.5, 0, 255).astype(np.uint8)).save(dst, optimize=True)


def main():
    """Traces the picture named on the command line; usage on bad arguments."""
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 1:
        sys.exit(__doc__)
    name = args[0]
    if LAYOUTS.get(name, {}).get("retouched") and "--force" not in sys.argv:
        sys.exit(f"{name}: retouched by hand in tools/keyboards/png/{name}.png; "
                 "--force traces it again (and loses the retouching)")
    port = os.path.join(ROOT, "port", "resources", "keyboards")
    here = os.path.dirname(os.path.abspath(__file__))
    dst = os.path.join(port, name + ".png")
    if LAYOUTS.get(name, {}).get("style") == "photo":
        photo_picture(name, LAYOUTS[name], dst)
    else:
        # The trace, an SVG in a temporary folder, drawn as a PNG about
        # 2000 pixels wide (the program shows only PNGs), then thrown away.
        with tempfile.TemporaryDirectory() as d:
            svg = os.path.join(d, name + ".svg")
            with open(svg, "w") as f:
                f.write(trace(name, "--scan-colours" in sys.argv))
            width = float(re.search(r'<svg[^>]* width="([\d.]+)"', open(svg).read()).group(1))
            zoom = max(1, round(2000 / width))
            subprocess.run(["rsvg-convert", "-z", str(zoom), "-o", dst, svg], check=True)
    copy = os.path.join(here, "png", name + ".png")     # the copy to edit by hand
    os.makedirs(os.path.dirname(copy), exist_ok=True)
    shutil.copyfile(dst, copy)
    print(f"{dst}: {os.path.getsize(dst)} bytes (copy: {copy})")

if __name__ == "__main__":
    main()
