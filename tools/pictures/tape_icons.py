#!/usr/bin/env python3
"""tape_icons.py - draws the Tape Manager's and Wave Loader's button icons
(src/tzx/TZXMan.dfm, src/wavtape/wavload_.dfm), upstream's small glyphs
redrawn clean: the same subjects and sizes, as vector drawings.

usage: tools/pictures/tape_icons.py

Each icon is drawn in its glyph's own pixels (a 16x16 glyph: a 16x16
viewBox) and written as tools/pictures/svg/FORM.NAME.svg, drawn with
rsvg-convert four times as large as port/resources/pictures/FORM.NAME.png
(the program shows it at the glyph's size times the font scale), with a
copy in tools/pictures.  Needs rsvg-convert.
"""

import os
import shutil
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SCALE = 4

INK = "#232629"         # the transport symbols, outlines
SHADE = "#5f6873"


def svg(w, h, body):
    """An SVG document w x h icon pixels, drawn SCALE times larger."""
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" '
            f'width="{w * SCALE}" height="{h * SCALE}">\n{body}\n</svg>\n')


def tri(points):
    """A filled polygon in the ink colour, corners rounded."""
    pts = " ".join(f"{x},{y}" for x, y in points)
    return (f'<polygon points="{pts}" fill="{INK}" stroke="{INK}" stroke-width="1.2" '
            'stroke-linejoin="round"/>')


# --- transport (16x16) -------------------------------------------------

def play():
    return svg(16, 16, tri([(4.5, 2.5), (13, 8), (4.5, 13.5)]))


def stop():
    return svg(16, 16, f'<rect x="3" y="3" width="10" height="10" rx="1.6" fill="{INK}"/>')


def record():
    return svg(16, 16, '<circle cx="8" cy="8" r="5.6" fill="#e5262b" stroke="#a3151a" stroke-width="0.9"/>'
                       '<circle cx="6.4" cy="6.3" r="1.6" fill="#ffffff" fill-opacity="0.45"/>')


def rewind():
    return svg(16, 16, tri([(8, 3.5), (2, 8), (8, 12.5)]) + tri([(14, 3.5), (8, 8), (14, 12.5)]))


def forward():
    return svg(16, 16, tri([(8, 3.5), (14, 8), (8, 12.5)]) + tri([(2, 3.5), (8, 8), (2, 12.5)]))


def rewind_end():
    return svg(16, 16, f'<rect x="2.5" y="3" width="2.4" height="10" rx="0.8" fill="{INK}"/>'
                       + tri([(13, 3.5), (6.5, 8), (13, 12.5)]))


def forward_end():
    return svg(16, 16, f'<rect x="11.1" y="3" width="2.4" height="10" rx="0.8" fill="{INK}"/>'
                       + tri([(3, 3.5), (9.5, 8), (3, 12.5)]))


# --- files ---------------------------------------------------------------

def new():          # 13x14: a blank page, its corner folded
    return svg(13, 14, f'<path d="M1.5 0.75 H8.25 L12 4.5 V13.25 H1.5 Z" fill="#ffffff" stroke="{INK}" '
                       'stroke-width="1" stroke-linejoin="round"/>'
                       f'<path d="M8.25 0.75 V4.5 H12" fill="#d5dade" stroke="{INK}" stroke-width="1" '
                       'stroke-linejoin="round"/>')


def open_():        # 17x14: a folder opening, an arrow curving into it
    return svg(17, 14,
               f'<path d="M0.75 3.5 H5 L6.5 5 H12.25 V13.25 H0.75 Z" fill="#e9b53c" stroke="{INK}" '
               'stroke-width="1" stroke-linejoin="round"/>'
               f'<path d="M0.75 13.25 L3.5 7.5 H15.5 L12.25 13.25 Z" fill="#f7d46b" stroke="{INK}" '
               'stroke-width="1" stroke-linejoin="round"/>'
               f'<path d="M8.5 2.2 Q12 -0.4 14.6 2.6" fill="none" stroke="{INK}" stroke-width="1.1" '
               'stroke-linecap="round"/>'
               f'<polygon points="16.2,1.4 15.4,4.8 12.6,3.2" fill="{INK}"/>')


def save():         # 16x15: a floppy disk
    return svg(16, 15,
               f'<path d="M1 1.5 Q1 0.5 2 0.5 H12.5 L15 3 V13.5 Q15 14.5 14 14.5 H2 Q1 14.5 1 13.5 Z" '
               f'fill="#3c5a80" stroke="{INK}" stroke-width="1" stroke-linejoin="round"/>'
               '<rect x="3.5" y="0.5" width="8" height="5" fill="#ffffff"/>'
               f'<rect x="9" y="1.3" width="1.6" height="3.3" fill="{SHADE}"/>'
               '<rect x="3.5" y="8.5" width="9" height="6" rx="0.5" fill="#c8d0d8"/>'
               '<rect x="4.8" y="10" width="6.4" height="1" fill="#8a96a3"/>'
               '<rect x="4.8" y="12" width="6.4" height="1" fill="#8a96a3"/>')


def cassette():     # 16x15: a tape (convert the next block)
    return svg(16, 15,
               f'<rect x="0.5" y="2" width="15" height="11" rx="1.5" fill="#3d4450" stroke="{INK}" stroke-width="1"/>'
               '<rect x="2.5" y="3.5" width="11" height="5.5" rx="1" fill="#f2efe6"/>'
               '<rect x="2.5" y="3.5" width="11" height="1.4" fill="#e5262b"/>'
               '<circle cx="5.2" cy="6.6" r="1.5" fill="#3d4450"/><circle cx="10.8" cy="6.6" r="1.5" fill="#3d4450"/>'
               '<circle cx="5.2" cy="6.6" r="0.6" fill="#f2efe6"/><circle cx="10.8" cy="6.6" r="0.6" fill="#f2efe6"/>'
               '<path d="M4 13 L5 10.5 H11 L12 13 Z" fill="#6c7480"/>')


# --- options ------------------------------------------------------------

def sound():        # 18x18: a loudspeaker, sound coming from it
    return svg(18, 18,
               f'<path d="M2 6.5 H5 L10 2.5 V15.5 L5 11.5 H2 Z" fill="#f6c915" stroke="{INK}" '
               'stroke-width="1" stroke-linejoin="round"/>'
               f'<g fill="none" stroke="{INK}" stroke-width="1.2" stroke-linecap="round">'
               '<path d="M12.3 6.6 Q13.6 9 12.3 11.4"/><path d="M14.4 4.6 Q17 9 14.4 13.4"/></g>')


def flash():        # 11x15: a lightning bolt (flash loading)
    return svg(11, 15, '<polygon points="7.5,0.6 1.2,8.4 5,8.4 3.2,14.4 9.8,5.8 6,5.8 8.4,0.6" '
                       'fill="#ffd23f" stroke="#7a5c00" stroke-width="0.9" stroke-linejoin="round"/>')


def flag():         # 15x15: a chequered start flag (auto start/stop)
    cells = []
    x0, y0, cw, ch = 3.5, 1.5, 2.75, 2.5
    for r in range(3):
        for c in range(4):
            if (r + c) % 2 == 0:
                cells.append(f'<rect x="{x0 + c * cw}" y="{y0 + r * ch}" width="{cw}" height="{ch}" fill="{INK}"/>')
    return svg(15, 15,
               f'<rect x="{x0}" y="{y0}" width="{4 * cw}" height="{3 * ch}" fill="#ffffff"/>' + "".join(cells) +
               f'<rect x="{x0}" y="{y0}" width="{4 * cw}" height="{3 * ch}" fill="none" stroke="{INK}" stroke-width="0.8"/>'
               f'<line x1="2.5" y1="1" x2="2.5" y2="14.2" stroke="{SHADE}" stroke-width="1.6" stroke-linecap="round"/>')


# LOAD "" in a 3x7 pixel alphabet (auto load on insert), as the original.
LETTERS = {
    "L": ["X..", "X..", "X..", "X..", "X..", "X..", "XXX"],
    "O": [".X.", "X.X", "X.X", "X.X", "X.X", "X.X", ".X."],
    "A": [".X.", "X.X", "X.X", "XXX", "X.X", "X.X", "X.X"],
    "D": ["XX.", "X.X", "X.X", "X.X", "X.X", "X.X", "XX."],
    '"': ["X.X", "X.X", "...", "...", "...", "...", "..."],
}


def autoload():     # 26x9
    rects = []
    x = 1
    for ch in 'LOAD ""':
        if ch == " ":
            x += 2
            continue
        for r, row in enumerate(LETTERS[ch]):
            for c, v in enumerate(row):
                if v == "X":
                    rects.append(f'<rect x="{x + c}" y="{1 + r}" width="1" height="1"/>')
        x += 4
    return svg(26, 9, f'<g fill="{INK}">{"".join(rects)}</g>')


ICONS = {
    "TZX": {"NewBtn": new, "OpenBtn": open_, "SaveBtn": save, "SoundOn": sound,
            "FlashLoadBtn": flash, "AutoLoadBtn": autoload, "AutoStartBtn": flag,
            "RewEnd": rewind_end, "Rewind": rewind, "StopBtn": stop, "PlayBtn": play,
            "FForward": forward, "FFEnd": forward_end},
    "WavLoad": {"NewWav1": new, "OpenWav1": open_, "SavWav1": save, "SoundOn": sound,
                "ConvertNextBlock1": cassette, "AutoStartStop1": flag, "AutoloadonInsert1": autoload,
                "RewStart": rewind_end, "Rewind": rewind, "PlayBtn": play, "StopBtn": stop,
                "RecordBtn": record, "FastForward": forward, "FFEnd": forward_end},
}


def main():
    for form, icons in ICONS.items():
        for button, draw in icons.items():
            name = f"{form}.{button}"
            src = os.path.join(HERE, "svg", name + ".svg")
            os.makedirs(os.path.dirname(src), exist_ok=True)
            with open(src, "w") as f:
                f.write(draw())
            dst = os.path.join(ROOT, "port", "resources", "pictures", name + ".png")
            subprocess.run(["rsvg-convert", "-o", dst, src], check=True)
            shutil.copyfile(dst, os.path.join(HERE, name + ".png"))
            print(f"{dst} ({draw.__name__})")


if __name__ == "__main__":
    main()
