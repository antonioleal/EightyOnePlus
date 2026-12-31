#!/usr/bin/env python3
"""Makes PNGs of upstream's pictures, the .bmp files in the .dfm forms.

usage: bmp2png.py [--all] [NAME ...]

Two kinds:
- The keyboard maps (src/Keyboard_.dfm, src/Keypad_.dfm and the ZX80
  functions strip in src/KeyboardFunctions_.dfm), NAME the picture's name
  (zx81kb ...): port/resources/keyboards/NAME.png, with a copy to edit by
  hand in tools/keyboards/png.  Kept opaque.
- The other pictures the program shows (PICTURES below: the hardware
  dialog's machine buttons, the splash screen), NAME FORM.COMPONENT (HW.ZX80Btn ...):
  port/resources/pictures/NAME.png, with a copy in tools/pictures.  Button
  pictures and transparent TImages get an alpha channel: the bottom-left
  pixel's colour is transparent, as in Delphi.

Each is enlarged four times with Scale2x (sharp edges, rounded letters).
The program shows a keyboard map stretched to its box, smoothly, and any
other picture at its .bmp's size (the PNG's width over the .bmp's gives
the factor): sharper than the .bmp when the dialogs are scaled up.

With no NAME, every picture that has no PNG yet (a keyboard traced from a
scan, tools/keyboards/kbtrace.py, is never overwritten); --all redoes them
all, traced keyboards included (upstream's pictures again), but not the
ones made or retouched by hand (kbtrace.py's LAYOUTS: retouched, or a
photo), which only a NAME redoes.
"""

import io
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from dfm2cpp import GLYPH_PROPS, load_dfm  # noqa: E402
sys.path.insert(0, os.path.join(HERE, "keyboards"))
from kbtrace import LAYOUTS  # noqa: E402

# Keyboard pictures made or retouched by hand: --all leaves them alone.
HAND_MADE = {name for name, layout in LAYOUTS.items()
             if layout.get("retouched") or layout.get("style") == "photo"}

KEYBOARD_FORMS = ("Keyboard_.dfm", "Keypad_.dfm", "KeyboardFunctions_.dfm")

# The other forms whose pictures the program shows.  Left out: the About
# box's pictures and the hardware dialog's ZXpand "i", which the port
# replaces with its own (port/resources/zx81.png, info.png; forms.cpp),
# the TV Emulation dialog's and the tape buttons' icons (new drawings:
# tools/pictures/tv_icons.py, tape_icons.py), and what the port never loads (image lists, form icons, a button's
# down or disabled picture).
PICTURE_FORMS = ("HW_.dfm", "SplashScreen.dfm")
NOT_SHOWN = {"HW.ZXpandEmulationInfo"}


def form_pictures(form, qualified):
    """name -> (.bmp bytes, transparent) for the pictures of a form."""
    root = load_dfm(os.path.join(ROOT, "src", form))
    found = {}

    def hexbytes(v):
        """A binary property's bytes (hex text in the .dfm, or a list)."""
        return bytes.fromhex(v) if isinstance(v, str) else bytes(v)

    def walk(o):
        """o's picture (a TImage's bitmap) into 'found', then its children's."""
        name = f"{root.name}.{o.name}" if qualified else o.name
        if o.cls == "TImage" and "Picture.Data" in o.props:
            data = hexbytes(o.props["Picture.Data"][1])
            n = data[0]
            if data[1:1 + n] == b"TBitmap":
                size = struct.unpack_from("<I", data, 1 + n)[0]
                transparent = bool(o.props.get("Transparent", (None, False))[1])
                found[name] = (data[5 + n:5 + n + size], transparent and qualified)
        else:
            for prop in GLYPH_PROPS:                    # a button's picture
                if prop in o.props:
                    data = hexbytes(o.props[prop][1])   # 4-byte size, then the .bmp
                    found[name] = (data[4:], True)
                    break
        for c in o.children:
            walk(c)

    walk(root)
    return found


def bmp_image(bmp):
    """A .bmp as an RGB array.  Delphi stores only the palette entries in
    use (biClrUsed) but may leave the file header's offset as for a full
    palette: recompute it, as the program does."""
    bmp = bytearray(bmp)
    info, bpp = struct.unpack_from("<I", bmp, 14)[0], struct.unpack_from("<H", bmp, 28)[0]
    colours = struct.unpack_from("<I", bmp, 46)[0] or (1 << bpp if bpp <= 8 else 0)
    struct.pack_into("<II", bmp, 2, len(bmp), 0)
    struct.pack_into("<I", bmp, 10, 14 + info + 4 * colours)
    return np.asarray(Image.open(io.BytesIO(bytes(bmp))).convert("RGB"))


def scale2x(a):
    """Scale2x (AdvMAME2x) of an HxWx3 array."""
    p = np.pad(a, ((1, 1), (1, 1), (0, 0)), mode="edge")
    e = p[1:-1, 1:-1]
    b, h = p[:-2, 1:-1], p[2:, 1:-1]
    d, f = p[1:-1, :-2], p[1:-1, 2:]
    eq = lambda x, y: np.all(x == y, axis=2)[..., None]  # noqa: E731
    ok = ~eq(b, h) & ~eq(d, f)
    e0 = np.where(ok & eq(d, b), d, e)
    e1 = np.where(ok & eq(b, f), f, e)
    e2 = np.where(ok & eq(d, h), d, e)
    e3 = np.where(ok & eq(h, f), f, e)
    out = np.empty((a.shape[0] * 2, a.shape[1] * 2, 3), a.dtype)
    out[0::2, 0::2], out[0::2, 1::2] = e0, e1
    out[1::2, 0::2], out[1::2, 1::2] = e2, e3
    return out


def shift(a, dy, dx):
    """'a' moved dy rows down and dx columns right, zeros coming in."""
    out = np.zeros_like(a)
    h, w = a.shape[:2]
    out[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = \
        a[max(-dy, 0):h + min(-dy, 0), max(-dx, 0):w + min(-dx, 0)]
    return out


def with_alpha(a, key):
    """RGBA: pixels of colour 'key' transparent.  Their colour is that of
    the nearest opaque pixels (spread outwards), so scaling the picture
    down does not darken or tint its edges."""
    opaque = ~np.all(a == key, axis=2)
    rgb = a.astype(float) * opaque[..., None]
    known = opaque.astype(float)
    for _ in range(16):                     # spread opaque colours 16 pixels out
        if known.all():
            break
        s = np.zeros_like(rgb)
        n = np.zeros_like(known)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            s += shift(rgb * known[..., None], dy, dx)
            n += shift(known, dy, dx)
        grow = (known == 0) & (n > 0)
        rgb[grow] = s[grow] / n[grow][:, None]
        known = known + grow
    if not opaque.any():
        rgb[:] = key
    out = np.dstack([np.clip(rgb + 0.5, 0, 255), opaque * 255]).astype(np.uint8)
    return out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    every = "--all" in sys.argv
    targets = {}            # name -> (bmp, transparent, port folder, copy folder)
    for form in KEYBOARD_FORMS:
        for name, (bmp, tr) in form_pictures(form, False).items():
            targets[name] = (bmp, tr, os.path.join(ROOT, "port", "resources", "keyboards"),
                             os.path.join(HERE, "keyboards", "png"))
    for form in PICTURE_FORMS:
        for name, (bmp, tr) in form_pictures(form, True).items():
            if name not in NOT_SHOWN:
                targets[name] = (bmp, tr, os.path.join(ROOT, "port", "resources", "pictures"),
                                 os.path.join(HERE, "pictures"))
    unknown = [a for a in args if a not in targets]
    if unknown:
        sys.exit(f"no such picture: {' '.join(unknown)}\n\n{__doc__}")
    for name in args or sorted(targets):
        bmp, transparent, port, copy = targets[name]
        dst = os.path.join(port, name + ".png")
        if not args and not every and os.path.exists(dst):
            continue
        if not args and name in HAND_MADE:
            continue
        a = bmp_image(bmp)
        key = a[-1, 0].copy()                   # bottom-left pixel
        a = scale2x(scale2x(a))
        img = Image.fromarray(with_alpha(a, key) if transparent else a)
        for folder in (port, copy):
            os.makedirs(folder, exist_ok=True)
            img.save(os.path.join(folder, name + ".png"), optimize=True)
        print(f"{dst}: {img.size[0]}x{img.size[1]}{' (alpha)' if transparent else ''}, "
              f"{os.path.getsize(dst)} bytes")


if __name__ == "__main__":
    main()
