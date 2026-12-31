#!/usr/bin/env python3
"""The Spanish Spectrum 128 keypad's picture (2026-12-31), from a photo of the
real keypad (scans/KeypadSpanish.jpg, 1090x1019, taken at a slant; the
second photo, scans/KeypadSpanish_2.jpg, is more slanted and not used).

1. Straightened by one perspective correction: the centres of 16 of the
   keys' white characters in the photo (all but the ")", which a highlight
   on its key moves) put where upstream's drawing has them (600x892), on a
   canvas 80 px wider each side.
2. Levelled by a second one: the dark gaps between the keys (three columns,
   four rows) fitted as lines, and their 11 crossings moved onto a square
   grid (the rows leaned up to 1.5 px in 100).
3. Cut to 600x892 (the key block as wide as upstream's).

    keypad.py [DST]                          the cut (default: png/KeypadSpanish.png)
    keypad.py KeypadUk SRC [DST]             the UK words (default DST: png/KeypadUk.png)
    keypad.py finish NAME SRC [DST]          NAME KeypadSpanish or KeypadUk (DST: png/NAME.png)

Then, by hand and with throwaway scripts, not here: the plastic evened (the
reflections on the key tops and in the scoops toned down, the dust taken
off, the print kept), the flat tops of the top three rows made one even
grey like the 0 key's, retouched, made as dark as the 128's keyboard map
(its dark tones matched to spec128kb.png's), and the four orange cursor
arrows replaced by copies of the white arrows under BORR. (turned to point
each way), in the orange of the keypad's dots.  So running this again
overwrites all of that.

KeypadUk, the UK keypad, is the Spanish one with the UK words: no photo of
a real one was at hand, and the two differ only in their words.  The
Spanish words are cleared (each gap in the key filled straight across and
down from around it) and the UK ones put in their place, made of the
keypad's own white letters, copied: D from CMND, E, T, N, R, S and I from
INSERTAR, O and C from CAMBIO, each cut to its own shape; the keypad has
no L, F, H or G, so they are put together from those: L and F the E
without arms, H two of the I's stems joined by the E's middle arm, G the C
with an upright and a bar from them.  DEL where BORR. is (on /, ( and
1, 2, 4, 5), TOGGLE where INSERTAR is, SHIFT where CAMBIO is, ENTER
stacked down the ENTER key (in place of the arrow), 2 px between letters
as in INSERTAR.  It was then retouched by hand.  SRC is the Spanish
picture as it was before `finish` (the words' places are those of the cut),
for example `git show 990acf4:tools/keyboards/png/KeypadSpanish.png`.

`finish` gives either keypad its 128's look in the window, where it stands
beside the 128's keyboard map (both were then retouched by hand again):
1. The plastic smoothed like the map's: an edge-keeping (bilateral) blur,
   the print and the orange left out of it, the light above the flat tops'
   level (the scoops' glow, the lit edges) halved, a little grain, grey.
2. The keys squashed to 148/176.6 of their height: upstream's drawing has
   its rows 176.6 px apart and its columns 148, the real keypad both the
   same, so its keys came out a fifth too tall beside the 128's.  The
   photo's case put above them (112 px, the panel above the keys, at the
   map's case grey) and below them (32 px, the lit lip and the dark front),
   cut from the photo with the same corrections, so it is still 600x892.
3. The grey given the map's tint, level by level (KeypadSpanish
   spec128kbSpanish's, KeypadUk twice spec128kb's slight cool one).
4. Each row and column of keys made straight: each dark line between and
   around them fitted, and the picture warped smoothly between those lines
   so that each is level or upright (the squash made their unevenness show).

Then copy it to port/resources/keyboards."""
import os, sys
from collections import deque
import numpy as np
from PIL import Image, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
SCAN = os.path.join(HERE, 'scans', 'KeypadSpanish.jpg')
W, H, M = 600, 892, 80
CUT = (79, 77)          # where the 600x892 picture starts on the canvas
# The characters' centres in the photo, and where upstream's drawing has them:
# / * ( 7 8 9 - 4 5 6 + 1 2 3 0 .
PHOTO = [(649.3, 391.0), (758.4, 389.8), (868.7, 390.6), (653.0, 496.3), (759.2, 500.3),
         (871.7, 501.3), (985.7, 507.9), (650.7, 611.5), (762.1, 610.0), (871.9, 612.6),
         (986.1, 615.2), (650.9, 723.6), (761.6, 724.8), (875.0, 728.1), (709.0, 836.6),
         (876.0, 844.0)]
DRAWING = [(77.5, 119.5), (225.5, 121.5), (373.1, 115.5), (80.3, 290.7), (223.5, 297.3),
           (376.3, 297.8), (521.5, 297.5), (77.5, 474.2), (225.6, 472.9), (370.8, 473.3),
           (521.5, 473.5), (77.3, 646.7), (228.0, 650.7), (377.0, 649.6), (153.5, 825.5),
           (371.5, 827.5)]

def homography(src, dst):
    """The 3x3 matrix taking the points src to dst (least squares)."""
    A = []
    for (x, y), (u, v) in zip(src, dst):
        A.append([x, y, 1, 0, 0, 0, -u * x, -u * y, -u])
        A.append([0, 0, 0, x, y, 1, -v * x, -v * y, -v])
    h = np.linalg.svd(np.array(A))[2][-1].reshape(3, 3)
    return h / h[2, 2]

def warp(im, h, size):
    """im seen through h (output pixel -> input pixel)."""
    h = h / h[2, 2]                        # PIL takes the first 8, the 9th being 1
    return im.transform(size, Image.PERSPECTIVE, tuple(h.flatten()[:8]), Image.BICUBIC)

def line(pts):
    """y = k x + b through pts, the points more than 3 px off dropped."""
    a = np.array(pts, float)
    k, b = np.polyfit(a[:, 0], a[:, 1], 1)
    ok = abs(a[:, 1] - (k * a[:, 0] + b)) < 3
    return np.polyfit(a[ok, 0], a[ok, 1], 1)

# The UK keypad --------------------------------------------------------------

INK = 246.0             # the print's white
BG = 42.0               # the keys' black
INS, CMN, CAM = (37, 66), (206, 235), (731, 761)   # the rows of INSERTAR, CMND, CAMBIO
GAP = 2                 # px between letters' bodies (coverage .5), as in INSERTAR
ERASE = [(27, 12, 106, 41), (326, 14, 398, 43), (60, 391, 135, 419), (209, 390, 285, 418),
         (61, 570, 136, 598), (210, 567, 285, 595), (461, 37, 584, 66), (177, 731, 277, 761)]
ARROW = (458, 598, 558, 808)                       # the arrow on ENTER

def components(m):
    """The 4-connected regions of m, each a list of (y, x)."""
    seen = np.zeros_like(m); out = []
    for y, x in zip(*np.nonzero(m)):
        if seen[y, x]:
            continue
        q = deque([(y, x)]); seen[y, x] = True; pts = []
        while q:
            cy, cx = q.popleft(); pts.append((cy, cx))
            for ny, nx in ((cy + 1, cx), (cy - 1, cx), (cy, cx + 1), (cy, cx - 1)):
                if 0 <= ny < m.shape[0] and 0 <= nx < m.shape[1] and m[ny, nx] and not seen[ny, nx]:
                    seen[ny, nx] = True; q.append((ny, nx))
        out.append(pts)
    return out

def trim(m):
    """m cut to the columns with any coverage."""
    xs = np.nonzero((m > 0.02).any(0))[0]
    return m[:, xs.min():xs.max() + 1]

def body(m, axis=1):
    """The first and last row (axis=1) or column (axis=0) with coverage over .5."""
    i = np.nonzero((m > 0.5).any(axis))[0]
    return i.min(), i.max()

def stem(m):
    """The columns of a letter's full-height stroke."""
    full = np.nonzero((m > 0.5).sum(0) > 0.8 * (m > 0.5).any(1).sum())[0]
    return full.min(), full.max()

def runs(v):
    """The (start, end) runs of true values in v (end exclusive)."""
    out, y = [], 0
    while y < len(v):
        if v[y]:
            e = y
            while e < len(v) and v[e]:
                e += 1
            out.append((y, e)); y = e
        else:
            y += 1
    return out

def letters(L):
    """The UK words' letters, as coverage (0-1) arrays: copied, or put together."""
    def cut(x0, x1, rows, pad=3):
        r = L[rows[0]:rows[1] + 1, x0 - pad:x1 + pad + 1]
        al = np.clip((r - BG) / (INK - BG), 0, 1)
        core = np.zeros(al.shape, bool); core[:, pad:-pad] = True
        k = np.zeros(al.shape, bool)
        k[tuple(np.array(max(components((al > 0.5) & core), key=len)).T)] = True
        k = Image.fromarray((k * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)) \
                 .filter(ImageFilter.GaussianBlur(1.0))   # a soft edge, not a cut one
        k = np.asarray(k).astype(float) / 255
        k[:, :pad - 1] = 0; k[:, -(pad - 1):] = 0         # no neighbour's edge
        return trim(al * k)
    I = cut(466, 471, INS); N = cut(474, 488, INS); S = cut(490, 502, INS)
    E = cut(504, 516, INS); R = cut(519, 532, INS); T = cut(534, 546, INS)
    D = cut(541, 557, CMN); C = cut(181, 196, CAM); O = cut(256, 272, CAM)
    s0, s1 = stem(E)
    arms = runs((E[:, s1 + 2:] > 0.5).mean(1) > 0.5)       # top, middle, bottom
    cut_top = (arms[0][1] + arms[1][0]) // 2; cut_mid = (arms[1][1] + arms[2][0]) // 2
    edge = np.median(E[list(range(arms[1][1], arms[2][0])) or [cut_mid]][:, s1 - 1:s1 + 3], 0)
    def no_arms(rows):                     # the E's stem alone there, its edge as between the arms
        m = E.copy()
        m[rows, s1 - 1:s1 + 3] = np.minimum(m[rows, s1 - 1:s1 + 3], edge); m[rows, s1 + 3:] = 0
        return trim(m)
    Lt = no_arms(slice(arms[0][0] - 2, cut_mid)); F = no_arms(slice(cut_mid, E.shape[0]))
    bar = E[cut_top:cut_mid, s1 + 3]       # the middle arm's profile, top to bottom
    i0, i1 = stem(I); st = I[:, max(0, i0 - 1):i1 + 2]; sw = st.shape[1]
    w = N.shape[1]
    H = np.zeros((max(N.shape[0], st.shape[0]), w))
    H[:st.shape[0], :sw] = st
    H[:st.shape[0], w - sw:] = np.maximum(H[:st.shape[0], w - sw:], st)
    H[cut_top:cut_mid, sw - 1:w - sw + 1] = np.maximum(H[cut_top:cut_mid, sw - 1:w - sw + 1], bar[:, None])
    G = C.copy(); mid = (cut_top + cut_mid) // 2
    G[mid - 2:-4, -sw:] = np.maximum(G[mid - 2:-4, -sw:], st[mid - 2:G.shape[0] - 4])   # the upright
    G[cut_top:cut_mid, -(G.shape[1] // 2):-1] = np.maximum(G[cut_top:cut_mid, -(G.shape[1] // 2):-1], bar[:, None])
    return dict(I=I, N=N, S=S, E=E, R=R, T=T, D=D, C=C, O=O, L=Lt, F=F, H=H, G=G)

def word(text, LET):
    """text set from LET: the coverage, and its body's last row."""
    pats = [LET[c] for c in text]
    tops = [body(p) for p in pats]; hmax = max(b - t for t, b in tops)
    canvas = np.zeros((hmax + 9, sum(p.shape[1] for p in pats) + 40)); x = 2
    for k, (p, (t, b)) in enumerate(zip(pats, tops)):
        y = 4 - t + (hmax - (b - t))       # bodies on one base line
        y0 = max(0, y); py0 = y0 - y; h = min(p.shape[0] - py0, canvas.shape[0] - y0)
        canvas[y0:y0 + h, x:x + p.shape[1]] = np.maximum(canvas[y0:y0 + h, x:x + p.shape[1]], p[py0:py0 + h])
        if k + 1 < len(pats):
            x += body(p, 0)[1] + 1 + GAP - body(pats[k + 1], 0)[0]
    c = trim(canvas)
    return c, body(c)[1]

def blur3(x):
    """x averaged over 3x3 pixels (edges repeated)."""
    p = np.pad(x, 1, mode='edge')
    return sum(p[dy:dy + x.shape[0], dx:dx + x.shape[1]] for dy in range(3) for dx in range(3)) / 9

def erase(a, L, med, rng, x0, y0, x1, y1, lo=70, over=18, grow=5):
    """The print in the box taken off: each gap filled straight across and down
    from around it (the shorter gap weighing more), with a little grain."""
    Hh, Ww = L.shape
    m = np.zeros((Hh, Ww), bool)
    m[y0:y1, x0:x1] = (L[y0:y1, x0:x1] > lo) & (L[y0:y1, x0:x1] - med[y0:y1, x0:x1] > over)
    m = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(grow))) > 0
    m[:y0 - 1] = False; m[y1 + 1:] = False
    P = 30; Y0, Y1, X0, X1 = max(0, y0 - P), min(Hh, y1 + P), max(0, x0 - P), min(Ww, x1 + P)
    reg = a[Y0:Y1, X0:X1].copy(); hole = m[Y0:Y1, X0:X1]
    acc = np.zeros(reg.shape); ws = np.zeros(hole.shape)
    for axis in (0, 1):
        Rg = reg if axis == 1 else reg.transpose(1, 0, 2); Hl = hole if axis == 1 else hole.T
        Fl = np.zeros(Rg.shape); Wt = np.zeros(Hl.shape)
        for r in range(Hl.shape[0]):
            for x, e in runs(Hl[r]):
                if x > 0 and e < Hl.shape[1]:
                    t = (np.arange(x, e) - (x - 1)) / (e - (x - 1))
                    Fl[r, x:e] = Rg[r, x - 1] * (1 - t)[:, None] + Rg[r, e] * t[:, None]
                    Wt[r, x:e] = 1.0 / (e - x)
        if axis == 0:
            Fl = Fl.transpose(1, 0, 2); Wt = Wt.T
        acc += Fl * Wt[..., None]; ws += Wt
    ok = hole & (ws > 0); reg[ok] = acc[ok] / ws[ok][:, None]
    for _ in range(2):
        for c in range(3):
            sm = blur3(reg[..., c]); reg[..., c][hole] = sm[hole]
    reg[hole] += (blur3(rng.normal(0, 1, hole.shape)) * 2.0)[hole][:, None]
    a[Y0:Y1, X0:X1] = reg

def uk(src, dst):
    """KeypadUk from the Spanish keypad's picture: the Spanish words erased,
    the UK words put in their places, built from the picture's own letters."""
    a = np.asarray(Image.open(src).convert('RGB')).astype(float)
    L = a.mean(2).copy()
    LET = letters(L)
    med = np.asarray(Image.fromarray(L.astype(np.uint8)).filter(ImageFilter.MedianFilter(31))).astype(float)
    rng = np.random.default_rng(11)
    for b in ERASE:
        erase(a, L, med, rng, *b)
    erase(a, L, med, rng, *ARROW, lo=95, over=14, grow=7)
    def put(text, x, bottom, align='left'):
        c, b = word(text, LET)
        X = {'left': x, 'right': x - c.shape[1], 'centre': round(x - c.shape[1] / 2)}[align]
        Y = bottom - b; al = c[..., None]
        a[Y:Y + c.shape[0], X:X + c.shape[1]] = a[Y:Y + c.shape[0], X:X + c.shape[1]] * (1 - al) + INK * al
    for x, bottom in ((30, 38), (329, 40), (62, 415), (212, 414), (64, 594), (213, 591)):
        put('DEL', x, bottom)              # BORR.'s left and base line
    put('TOGGLE', 522, 62, 'centre'); put('SHIFT', 273, 756, 'right')
    for k, ch in enumerate('ENTER'):
        put(ch, 523, 655 + k * 29, 'centre')   # the key's centre
    Image.frombytes('RGB', (a.shape[1], a.shape[0]), a.clip(0, 255).round().astype(np.uint8).tobytes()).save(dst)
    print(dst)

def cut(top=M):
    """The photo straightened and levelled on a canvas with top px above the
    picture (M below and at the sides), and where the picture starts on it."""
    shift = np.array([[1, 0, -M], [0, 1, -top], [0, 0, 1.0]])
    big = warp(Image.open(SCAN).convert('RGB'), homography(DRAWING, PHOTO) @ shift,
               (W + 2 * M, H + M + top))
    cx, cy = CUT[0], CUT[1] - M + top
    L = np.asarray(big.crop((cx, cy, cx + W, cy + H)).convert('L')).astype(float)
    # the gaps: the darkest column (row) near each, in steps of 20 px
    cols = [line([(y + 10, gx - 15 + np.argmin(L[y:y + 20, gx - 15:gx + 15].mean(0)))
                  for y in range(20, 870, 20)]) for gx in (150, 302, 450)]
    rows = [line([(x + 10, gy - 15 + np.argmin(L[gy - 15:gy + 15, x:x + 20].mean(1)))
                  for x in range(10, x1, 20)])
            for gy, x1 in ((183, 590), (360, 590), (537, 590), (713, 440))]  # the last stops at ENTER
    gx = [np.polyval(c, 446) for c in cols]
    gy = [np.polyval(r, 300) for r in rows]
    src, dst_pts = [], []
    for i, c in enumerate(cols):
        for j, r in enumerate(rows):
            if (i, j) == (2, 3):
                continue                   # ENTER spans that crossing
            y = (r[0] * c[1] + r[1]) / (1 - r[0] * c[0]); x = c[0] * y + c[1]
            src.append((x + cx, y + cy)); dst_pts.append((gx[i] + cx, gy[j] + cy))
    return warp(big, homography(dst_pts, src), big.size), cx, cy

# The 128's look (finish) -----------------------------------------------------

F = 148 / 176.6         # the rows brought as close as the columns
CASE = 45.0             # the 128 map's case grey above its keys
BOTD = 38               # drawing rows of the photo below the keys: the lip and the front
BOT = round(BOTD * F)   # 32 px below the keys ...
TOPH = H - round(H * F) - BOT   # ... and 112 above
TINT = {'KeypadSpanish': ('spec128kbSpanish.png', 1.0), 'KeypadUk': ('spec128kb.png', 2.0)}

def grey(L):
    """A grey picture (RGB) from lightness values."""
    return Image.fromarray(np.repeat(L.clip(0, 255)[..., None], 3, 2).round().astype(np.uint8))

def smooth(a, sr=10.0, keep=0.5):
    """The plastic smoothed (bilateral 13x13), its light above the flat tops'
    level kept by keep, a little grain, grey; the print left as it is."""
    Hh, Ww = a.shape[:2]; L = a.mean(2)
    med = np.asarray(Image.fromarray(L.astype(np.uint8)).filter(ImageFilter.MedianFilter(31))).astype(float)
    # the print: compact bright parts (not the keys' lit edges; ENTER's all), and the orange
    keepm = np.zeros((Hh, Ww), bool)
    for pts in components((L > 150) & (L - med > 50)):
        p = np.array(pts); h = np.ptp(p[:, 0]) + 1; w = np.ptp(p[:, 1]) + 1
        if len(p) >= 4 and (len(p) / max(h, w) >= 2.0 or max(h, w) < 12
                            or (p[:, 1].min() > 460 and p[:, 0].min() > 560)):
            keepm[p[:, 0], p[:, 1]] = True
    pr = keepm | ((a[..., 0] - a[..., 2]) > 40)
    pr = np.asarray(Image.fromarray((pr * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5))) > 0
    R, ss = 6, 4.0
    P = np.pad(np.where(pr, np.nan, L), R, mode='edge')
    num = np.zeros((Hh, Ww)); den = np.zeros((Hh, Ww))
    for dy in range(-R, R + 1):
        for dx in range(-R, R + 1):
            n = P[R + dy:R + dy + Hh, R + dx:R + dx + Ww]
            wgt = np.exp(-(dx * dx + dy * dy) / (2 * ss * ss)) * np.exp(-((n - L) ** 2) / (2 * sr * sr))
            wgt = np.where(np.isnan(n), 0, wgt); num += wgt * np.nan_to_num(n); den += wgt
    sm = num / np.maximum(den, 1e-6)
    TOP = 41.0
    newL = np.where(sm > TOP, TOP + (sm - TOP) * keep, sm)
    newL += np.random.default_rng(2).normal(0, 0.8, (Hh, Ww))
    ratio = np.where(pr, 1.0, newL / np.maximum(L, 1))
    soft = np.asarray(Image.fromarray((pr * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))).astype(float) / 255
    ratio = ratio * (1 - soft) + soft
    out = a * ratio[..., None]
    g = out.mean(2, keepdims=True)
    return out * soft[..., None] + g * (1 - soft[..., None])

def square(a):
    """The keys squashed, the photo's case above and below them."""
    level, cx, cy = cut(260)
    s = level.crop((cx, cy - round(TOPH / F), cx + W, cy)).convert('L').filter(ImageFilter.GaussianBlur(1.6))
    sL = np.asarray(s).astype(float)
    dev = np.clip(sL - np.median(sL[20:]), -75, None)          # the groove stays dark
    strip = grey(CASE + dev * (4.0 / np.percentile(np.abs(dev[20:]), 80))).resize((W, TOPH), Image.LANCZOS)
    b = level.crop((cx, cy + H, cx + W, cy + H + BOTD)).convert('L').filter(ImageFilter.GaussianBlur(1.0))
    bottom = grey(4 + np.asarray(b).astype(float)).resize((W, BOT), Image.LANCZOS)
    keys = Image.fromarray(a.clip(0, 255).round().astype(np.uint8)).resize((W, H - TOPH - BOT), Image.LANCZOS)
    out = np.zeros((H, W, 3))
    out[:TOPH] = np.asarray(strip); out[TOPH:H - BOT] = np.asarray(keys); out[H - BOT:] = np.asarray(bottom)
    # the seam: the case strip's last rows eased to the keys' own top rows
    k0 = np.asarray(keys).astype(float)[:6].mean((0, 1)); s0 = np.asarray(strip).astype(float)[-12:].mean((0, 1))
    for i in range(12):
        t = (i + 1) / 13
        out[TOPH - 12 + i] = out[TOPH - 12 + i] * (1 - t) + (out[TOPH - 12 + i] - s0 + k0) * t
    return out.clip(0, 255).round()

def tint(a, ref, k):
    """The grey given ref's tint, k times, level by level (print and orange untouched)."""
    r = np.asarray(Image.open(ref).convert('RGB')).astype(float); rL = r.mean(2)
    cen, off = [], []
    for lo in range(0, 120, 5):
        m = (rL >= lo) & (rL < lo + 5) & (np.abs(r[..., 0] - r[..., 2]) < 15)
        if m.sum() > 500:
            c = r[m].mean(0); cen.append(lo + 2.5); off.append(c - c.mean())
    cen = np.array(cen); off = np.array(off); L = a.mean(2)
    w = np.clip((130 - L) / 20, 0, 1) * ((np.abs(a[..., 0] - a[..., 2]) < 15) & (L < 120))
    o = np.stack([np.interp(L, cen, off[:, c]) for c in range(3)], -1)
    return (a + k * o * w[..., None]).clip(0, 255).round()

def straighten(a):
    """Each row and column of keys made straight (a warp between the gap lines)."""
    Hh, Ww = a.shape[:2]; L = a.mean(2)
    def fit(pts):
        p = np.array(pts, float); k, b = np.polyfit(p[:, 0], p[:, 1], 1)
        for _ in range(2):
            ok = abs(p[:, 1] - (k * p[:, 0] + b)) < 2.0; k, b = np.polyfit(p[ok, 0], p[ok, 1], 1)
        return k, b
    rows = [fit([(x + 8, gy - 10 + np.argmin(L[gy - 10:gy + 10, x:x + 16].mean(1))) for x in range(10, x1, 16)])
            for gy, x1 in ((119, 590), (267, 590), (410, 590), (563, 590), (711, 440), (858, 590))]
    cols = [fit([(y + 8, gx - 10 + np.argmin(L[y:y + 16, gx - 10:gx + 10].mean(0))) for y in range(130, 850, 16)])
            for gx in (150, 302, 450)]
    TY = np.array([b + 300 * k for k, b in rows]); TX = np.array([b + 490 * k for k, b in cols])
    yy, xx = np.mgrid[0:Hh, 0:Ww].astype(float)
    def source(t, T, lines, other):        # where coordinate t (across the lines) comes from
        S = np.stack([k * other + b for k, b in lines])
        i = np.clip(np.searchsorted(T, t) - 1, 0, len(T) - 2)
        s0 = np.take_along_axis(S, i[None], 0)[0]; s1 = np.take_along_axis(S, (i + 1)[None], 0)[0]
        f = (t - T[i]) / (T[i + 1] - T[i])
        return np.where((t >= T[0]) & (t <= T[-1]), s0 + f * (s1 - s0),
                        np.where(t < T[0], S[0] + (t - T[0]), S[-1] + (t - T[-1])))
    sy = source(yy, TY, rows, xx); sx = source(xx, TX, cols, yy)
    top = np.clip(yy / max(TY[0], 1), 0, 1); bot = np.clip((Hh - 1 - yy) / max(Hh - 1 - TY[-1], 1), 0, 1)
    sx = xx + (sx - xx) * np.minimum(top, bot)          # nothing moved at the top and bottom edges
    sy = yy + (sy - yy) * np.where(yy < TY[0], top, np.where(yy > TY[-1], bot, 1))
    x0 = np.clip(np.floor(sx).astype(int), 0, Ww - 2); y0 = np.clip(np.floor(sy).astype(int), 0, Hh - 2)
    fx = np.clip(sx - x0, 0, 1)[..., None]; fy = np.clip(sy - y0, 0, 1)[..., None]
    return (a[y0, x0] * (1 - fx) * (1 - fy) + a[y0, x0 + 1] * fx * (1 - fy)
            + a[y0 + 1, x0] * (1 - fx) * fy + a[y0 + 1, x0 + 1] * fx * fy)

def finish(name, src, dst):
    """The last steps for a keypad: smoothed, keys squared, tinted like the
    128's map (TINT), rows and columns straightened."""
    ref, k = TINT[name]
    a = smooth(np.asarray(Image.open(src).convert('RGB')).astype(float))
    a = straighten(tint(square(a), os.path.join(HERE, 'png', ref), k))
    Image.frombytes('RGB', (W, H), a.clip(0, 255).round().astype(np.uint8).tobytes()).save(dst)
    print(dst)

def main():
    arg = sys.argv[1:]
    if arg[:1] == ['KeypadUk'] and len(arg) >= 2:
        return uk(arg[1], arg[2] if len(arg) > 2 else os.path.join(HERE, 'png', 'KeypadUk.png'))
    if arg[:1] == ['finish'] and len(arg) >= 3 and arg[1] in TINT:
        return finish(arg[1], arg[2], arg[3] if len(arg) > 3 else os.path.join(HERE, 'png', arg[1] + '.png'))
    if arg[:1] in (['KeypadUk'], ['finish']):
        sys.exit('usage: keypad.py [DST] | KeypadUk SRC [DST] | finish KeypadSpanish|KeypadUk SRC [DST]')
    dst = arg[0] if arg else os.path.join(HERE, 'png', 'KeypadSpanish.png')
    level, cx, cy = cut()
    out = level.crop((cx, cy, cx + W, cy + H))
    Image.frombytes('RGB', out.size, out.tobytes()).save(dst)
    print(dst)

if __name__ == '__main__':
    main()
