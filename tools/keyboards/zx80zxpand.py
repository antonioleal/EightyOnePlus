#!/usr/bin/env python3
"""The ZX80 with a ZXpand (zx80zxpandkb.png): png/zx80kb.png, the photo of
the ZX80 overlay card, with the three words the ZXpand adds (as upstream's
picture has them): DELETE above P, CONFIG above L and CAT above Z.  Each
word is put together from letters of the card's own white words (the D of
DIM, the C, O and N of CONT, ...), letter by letter, and placed above its key
the way the other words of that row sit above theirs.  Run it again after
editing png/zx80kb.png; it writes png/zx80zxpandkb.png and the copy in
port/resources/keyboards."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "png", "zx80kb.png")
OUTS = [os.path.join(HERE, "png", "zx80zxpandkb.png"),
        os.path.join(HERE, "..", "..", "port", "resources", "keyboards", "zx80zxpandkb.png")]
GAP = 3                                   # between letters, as on the card (2-4 px)

a = np.asarray(Image.open(SRC).convert("RGB")).astype(float)
H, W, _ = a.shape
blue = (a[..., 2] > 150) & (a[..., 0] < 120)
white = (a.min(axis=2) > 140) & (np.abs(a[..., 2] - a[..., 0]) < 50)   # white print, not the yellow or blue

def runs(v):
    # the (first, last) runs of true values in v
    xs = np.where(v)[0]
    out, s, p = [], xs[0], xs[0]
    for x in xs[1:]:
        if x != p + 1:
            out.append((s, p)); s = x
        p = x
    return out + [(s, p)]

keyrows = runs(blue.mean(axis=1) > 0.3)                # the 4 rows of keys
assert len(keyrows) == 4, keyrows
def keys(r):                                           # the keys of row r, left to right
    y0, y1 = keyrows[r]
    ks = [k for k in runs(blue[y0:y1 + 1].mean(axis=0) > 0.5) if k[1] - k[0] > 60]
    assert len(ks) == 10, (r, ks)
    return ks
def band(r):                                           # the white words' rows above key row r
    y0 = keyrows[r - 1][1] + 2
    ys = np.where(white[y0:keyrows[r][0] - 1].any(axis=1))[0]
    return y0 + ys.min(), y0 + ys.max()
def words(r):                                          # [(x0, x1, [letter column runs])]
    y0, y1 = band(r)
    rs = runs(white[y0:y1 + 1].any(axis=0))
    out, cur = [], [rs[0]]
    for q in rs[1:]:
        if q[0] - cur[-1][1] > 20:
            out.append(cur); cur = [q]
        else:
            cur.append(q)
    out.append(cur)
    return [(w[0][0], w[-1][1], w) for w in out]

def offset(r):
    """How far right of its key's centre a word of row r sits (median)."""
    ks = keys(r); d = []
    for x0, x1, _ in words(r):
        c = (x0 + x1) / 2
        k = min(ks, key=lambda k: abs((k[0] + k[1]) / 2 - c))
        if abs((k[0] + k[1]) / 2 - c) < 60:
            d.append(c - (k[0] + k[1]) / 2)
    return float(np.median(d))

def glyph(r, word, i):
    """Letter i of the word-th white word above key row r: its pixels."""
    y0, y1 = band(r)
    x0, x1 = words(r)[word][2][i]
    return a[y0 - 2:y1 + 3, x0 - 1:x1 + 2]

# source letters: (key row the word is above, word index in that row, letter index)
D = (2, 2, 0); E = (2, 7, 1); L = (2, 7, 0); T = (2, 7, 2)              # DIM, LET
C = (1, 4, 0); O = (1, 4, 1); N = (1, 4, 2)                             # CONT
F = (2, 3, 0); I = (2, 0, 1); G = (2, 4, 0)                             # FOR, LIST, GOTO
C3 = (3, 1, 0); A3 = (3, 0, 3); T3 = (3, 3, 2)                          # CLS, CLEAR, RET
NEW = [("DELETE", [D, E, L, E, T, E], 1, 9),           # above P: key row 1, key 9
       ("CONFIG", [C, O, N, F, I, G], 2, 8),           # above L: key row 2, key 8
       ("CAT", [C3, A3, T3], 3, 1)]                    # above Z: key row 3, key 1

def check_sources():
    # the source words, by their letter counts, so a changed picture is caught
    want = {(1, 4): 4, (2, 0): 4, (2, 2): 3, (2, 3): 3, (2, 4): 4, (2, 7): 3,
            (3, 0): 5, (3, 1): 3, (3, 3): 3}
    for (r, w), n in want.items():
        got = len(words(r)[w][2])
        assert got == n, ("row", r, "word", w, "has", got, "letters, not", n)

def main():
    check_sources()
    out = a.copy()
    bg = np.median(a[(a.max(axis=2) < 100)], axis=0)
    for text, letters, r, k in NEW:
        gl = [glyph(*s) for s in letters]
        width = sum(g.shape[1] - 2 for g in gl) + GAP * (len(gl) - 1)
        kx0, kx1 = keys(r)[k]
        x = int(round((kx0 + kx1) / 2 + offset(r) - width / 2))
        y = band(r)[0] - 2
        # nothing there yet
        assert not white[y:y + 25, x - 10:x + width + 10].any(), text
        for g in gl:
            h, w, _ = g.shape
            al = np.clip((g.min(axis=2) - bg.max() - 15) / 120, 0, 1)[..., None]
            dst = out[y:y + h, x - 1:x - 1 + w]
            out[y:y + h, x - 1:x - 1 + w] = dst * (1 - al) + g * al
            x += w - 2 + GAP
        print("%-6s above key %d of row %d" % (text, k, r))
    img = Image.fromarray(np.clip(out, 0, 255).round().astype(np.uint8))
    for p in OUTS:
        img.save(p, optimize=True)
        print("wrote", os.path.normpath(p))

if __name__ == "__main__":
    main()
