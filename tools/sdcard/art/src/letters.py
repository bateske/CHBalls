"""letters: the hall's own block lettering, drawn from straight cuts on the
pixel grid, for the names no pixel font set well enough.

    python tools/sdcard/art/src/letters.py       writes the title.txt files listed in TITLES

word(text, w=, h=, s=, ...) returns a mask: w a letter's width, h its height,
s the stroke, c the cut corners, slant how many pixels the top leans right,
gap the space between letters, r True for round corners in place of cuts.
Widths of single letters can be set with wide={"M": 20}.
"""
from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

K = 8


class _G:
    """One letter on an 8x canvas: add and cut shapes in pixels."""

    def __init__(self, w, h, s, c, r, sv=None):
        self.w, self.h, self.s, self.c, self.r = w, h, s, c, r
        self.v = sv or s                                       # the horizontal bars' weight
        self.im = Image.new("1", (int((w + 40) * K), int((h + 8) * K)), 0)
        self.d = ImageDraw.Draw(self.im)

    def poly(self, pts, on=1):
        self.d.polygon([((x + 4) * K, (y + 4) * K) for x, y in pts], fill=on)

    def box(self, x0, y0, x1, y1, on=1, c=(0, 0, 0, 0)):
        """A box; c: how much each corner is cut or rounded (tl, tr, br, bl)."""
        if x1 <= x0 or y1 <= y0:
            return
        if self.r:
            self.poly(_round(x0, y0, x1, y1, c), on)
        else:
            a, b, e, f = c
            self.poly([(x0 + a, y0), (x1 - b, y0), (x1, y0 + b), (x1, y1 - e), (x1 - e, y1), (x0 + f, y1),
                       (x0, y1 - f), (x0, y0 + a)], on)


def _round(x0, y0, x1, y1, c):
    pts = []
    for (cx, cy, sx, sy, r) in ((x0, y0, 1, 1, c[0]), (x1, y0, -1, 1, c[1]), (x1, y1, -1, -1, c[2]), (x0, y1, 1, -1, c[3])):
        t = np.linspace(0, np.pi / 2, 10)
        arc = [(cx + sx * r * (1 - np.sin(k)), cy + sy * r * (1 - np.cos(k))) for k in t]
        pts += arc[::-1] if sx * sy < 0 else arc
        if sx * sy > 0:
            pts[-10:] = arc
    # order each corner so the outline runs clockwise
    out = []
    for i, (cx, cy, r) in enumerate(((x0, y0, c[0]), (x1, y0, c[1]), (x1, y1, c[2]), (x0, y1, c[3]))):
        a0 = np.pi + i * np.pi / 2
        ox, oy = cx + (r if i in (0, 3) else -r), cy + (r if i in (0, 1) else -r)
        for k in np.linspace(0, np.pi / 2, 10):
            out.append((ox + r * np.cos(a0 + k), oy + r * np.sin(a0 + k)))
    return out


def glyph(ch, w, h, s, c, r=False, sv=None, bar=0.55, lean=0.0, end=0.32):
    g = _G(w, h, s, c, r, sv)
    v, m = g.v, h / 2
    i = max(c - s * 0.55, 0) if not r else max(c - s * 0.8, 0.5)      # an inner corner
    C4 = (c, c, c, c)
    I4 = (i, i, i, i)
    if ch in "OQ0":
        g.box(0, 0, w, h, 1, C4); g.box(s, v, w - s, h - v, 0, I4)
    elif ch == "D":
        g.box(0, 0, w, h, 1, (0, c * 1.3, c * 1.3, 0)); g.box(s, v, w - s, h - v, 0, (0, i, i, 0))
    elif ch == "C":
        g.box(0, 0, w, h, 1, C4); g.box(s, v, w - s, h - v, 0, I4); g.box(w - s - 0.5, h * 0.36, w + 1, h * 0.64, 0)
    elif ch == "G":
        g.box(0, 0, w, h, 1, C4); g.box(s, v, w - s, h - v, 0, I4); g.box(w - s - 0.5, h * 0.33, w + 1, h * 0.5, 0)
        g.box(w * 0.5, h * 0.47, w - s + 0.5, h * 0.47 + v, 1)
    elif ch == "S":
        g.box(0, 0, w, m + v / 2, 1, (c, c, 0, c)); g.box(0, m - v / 2, w, h, 1, (0, c, c, c))
        g.box(s, v, w + 1, m - v / 2, 0, (i, 0, 0, i)); g.box(-1, m + v / 2, w - s, h - v, 0, (0, i, i, 0))
        g.box(w - s, v - 0.01, w, h * end, 1); g.box(0, h * (1 - end), s, h - v + 0.01, 1)
    elif ch == "B":
        g.box(0, 0, w - 0.6, m + v * 0.35, 1, (0, c, c * 0.7, 0)); g.box(0, m - v * 0.35, w, h, 1, (0, c * 0.7, c, 0))
        g.box(s, v, w - s, m - v / 2, 0, (0, i, i, 0)); g.box(s, m + v / 2, w - s, h - v, 0, (0, i, i, 0))
    elif ch in "PR":
        g.box(0, 0, s, h, 1); g.box(0, 0, w, h * 0.62, 1, (0, c, c, 0)); g.box(s, v, w - s, h * 0.62 - v, 0, (0, i, i, 0))
        if ch == "R":
            g.poly([(w * 0.34, h * 0.55), (w * 0.34 + s, h * 0.55), (w, h * 0.78), (w, h), (w - s, h), (w - s, h * 0.82)])
            g.box(w - s, h * 0.72, w, h, 1, (0, c * 0.6, 0, 0))
    elif ch == "A":
        g.box(0, 0, w, h, 1, (c * 1.15, c * 1.15, 0, 0)); g.box(s, v, w - s, h * bar, 0, (i, i, 0, 0)); g.box(s, h * bar + v, w - s, h + 1, 0)
    elif ch == "E":
        g.box(0, 0, w, h, 1, (c * 0.5, 0, 0, c * 0.5)); g.box(s, v, w + 1, m - v / 2, 0); g.box(s, m + v / 2, w + 1, h - v, 0)
        g.box(w - s * 0.45, m - v / 2 - 0.5, w + 1, m + v / 2 + 0.5, 0)
    elif ch == "F":
        g.box(0, 0, w, h, 1, (c * 0.5, 0, 0, 0)); g.box(s, v, w + 1, m - v / 2, 0); g.box(s, m + v / 2, w + 1, h + 1, 0)
        g.box(w - s * 0.45, m - v / 2 - 0.5, w + 1, m + v / 2 + 0.5, 0)
    elif ch == "H":
        g.box(0, 0, w, h, 1); g.box(s, -1, w - s, m - v / 2, 0); g.box(s, m + v / 2, w - s, h + 1, 0)
    elif ch == "I":
        g.box(0, 0, w, h, 1)
    elif ch == "L":
        g.box(0, 0, s, h, 1); g.box(0, h - v, w, h, 1, (0, 0, 0, c * 0.5))
    elif ch == "K":
        g.box(0, 0, s, h, 1)
        g.poly([(s - 0.5, m - v * 0.55), (w - s * 1.15, 0), (w, 0), (w, h * 0.12), (w * 0.62, m), (w, h * 0.88), (w, h), (w - s * 1.15, h), (s - 0.5, m + v * 0.55)])
    elif ch == "Y":
        g.poly([(0, 0), (s, 0), (s, h * 0.34), (w / 2, h * 0.46), (w - s, h * 0.34), (w - s, 0), (w, 0), (w, h * 0.42), (w / 2 + s / 2, h * 0.64),
                (w / 2 + s / 2, h), (w / 2 - s / 2, h), (w / 2 - s / 2, h * 0.64), (0, h * 0.42)])
    elif ch == "N":
        g.box(0, 0, s, h, 1); g.box(w - s, 0, w, h, 1); g.poly([(0, 0), (s * 1.05, 0), (w, h), (w - s * 1.05, h)])
    elif ch == "M":
        g.box(0, 0, s, h, 1); g.box(w - s, 0, w, h, 1)
        g.poly([(0, 0), (s, 0), (w / 2, h * 0.42), (w - s, 0), (w, 0), (w, h * 0.12), (w / 2 + s * 0.35, h * 0.78), (w / 2 - s * 0.35, h * 0.78), (0, h * 0.12)])
    elif ch == "W":
        g.box(0, 0, s, h, 1, (0, 0, 0, c * 0.6)); g.box(w - s, 0, w, h, 1, (0, 0, c * 0.6, 0))
        g.poly([(0, h), (s, h), (w / 2, h * 0.6), (w - s, h), (w, h), (w, h * 0.86), (w / 2 + s * 0.4, h * 0.24), (w / 2 - s * 0.4, h * 0.24), (0, h * 0.86)])
    elif ch == "U":
        g.box(0, 0, w, h, 1, (0, 0, c, c)); g.box(s, -1, w - s, h - v, 0, (0, 0, i, i))
    elif ch == "T":
        g.box(0, 0, w, v, 1, (c * 0.5, c * 0.5, 0, 0)); g.box((w - s) / 2, 0, (w + s) / 2, h, 1)
    elif ch == "V":                                        # leant here: row by row its own slope would fight the lean's steps
        at = lambda x, y: (x + lean * (1 - y / h), y)
        g.poly([at(0, 0), at(s, 0), at(w / 2, h * 0.70), at(w - s, 0), at(w, 0), at(w / 2 + s * 0.5, h), at(w / 2 - s * 0.5, h)])
    elif ch == "-":
        g.box(0, m - v / 2, w, m + v / 2, 1)
    else:
        raise ValueError(ch)
    return g.im


def word(text, w=16, h=24, s=6, c=4, gap=1, slant=0.0, r=False, sv=None, wide=None, space=6, bar=0.55, end=0.32):
    """The word as a mask. slant: how many pixels the top row leans right.
    bar: how far down an A's crossbar starts (a low letter needs it higher,
    or its depth fills the legs and it reads as an O). end: how far down an
    S's upper end reaches (short: an open S)."""
    wide, x, rows = wide or {}, 0.0, None
    out = np.zeros((h, 400), bool)
    for ch in text:
        if ch == " ":
            x += space
            continue
        lw = wide.get(ch, s if ch == "I" else round(w * 0.6) if ch == "-" else w)
        im = glyph(ch, lw, h, s, c, r, sv, bar, slant, end)
        a = np.asarray(im, np.uint8)[4 * K:(4 + h) * K]
        # lean row by row, whole pixels at a time, so every slope steps evenly
        a = a.reshape(h, K, a.shape[1] // K, K).mean((1, 3)) >= 0.5
        for y in range(h):
            dx = int(round(slant * (h - 1 - y) / max(h - 1, 1))) if slant and ch != "V" else 0
            for px in np.nonzero(a[y])[0]:
                q = int(x) + px - 4 + dx
                if 0 <= q < 400:
                    out[y, q] = True
        x += lw + gap
    xs = np.nonzero(out.any(0))[0]
    return out[:, xs[0]:xs[-1] + 1]


def rows(m):
    return ["".join("#" if v else "." for v in r) for r in m]


# ---- the names set with it ------------------------------------------------------------
# game -> its lines, one title.txt each (the second line is title2.txt)
TITLES = {
    "BLAirHockey": [("AIR", dict(w=19, h=14, s=6, c=3, sv=3, slant=5, bar=0.43)), ("HOCKEY", dict(w=18, h=19, s=6, c=3, sv=5, slant=6))],
    "BLBeerPong": [("BEER PONG", dict(w=12, h=26, s=4, c=5, sv=5, r=True, space=5))],
    "BLDodge": [("DODGEBALL", dict(w=12, h=26, s=4, c=4, sv=5))],
    "BLFootball": [("GRIDIRON", dict(w=15, h=27, s=5, c=5, sv=5, wide={"I": 7}))],
    "BLLawn": [("LAWN", dict(w=22, h=17, s=6, c=3, sv=4, wide={"W": 26})), ("GAMES", dict(w=19, h=17, s=5, c=3, sv=3, wide={"M": 20}))],
    "BLMarble": [("MARBLE", dict(w=17, h=17, s=5, c=3, sv=3, wide={"M": 19})), ("RUSH", dict(w=17, h=17, s=5, c=3, sv=3))],
    "BLMiniGolf": [("MINI", dict(w=17, h=15, s=5, c=4, sv=4, r=True, wide={"M": 20})), ("GOLF", dict(w=22, h=19, s=7, c=6, sv=5, r=True))],
    "BLPinball": [("SILVER", dict(w=18, h=19, s=6, c=3, sv=3, slant=5, end=0.16, wide={"I": 7, "L": 16, "V": 20})),
                  ("CIRCUIT", dict(w=17, h=19, s=6, c=3, sv=3, slant=5, wide={"I": 7, "T": 18}))],
    "BLPong": [("PONG", dict(w=27, h=30, s=9, c=2, sv=7))],
    "BLSkee": [("SKEE-BALL", dict(w=12, h=25, s=4, c=4, sv=4, r=True))],
}


def main():
    root = pathlib.Path(__file__).resolve().parents[4]
    for game, lines in TITLES.items():
        for i, (t, k) in enumerate(lines):
            m = word(t, **k)
            p = root / "games" / game / "tools" / "art" / ("title.txt" if i == 0 else "title2.txt")
            head = [f"// title: {t}", "// the hall's own block lettering (tools/sdcard/art/src/letters.py)",
                    f"// {m.shape[1]}x{m.shape[0]}"]
            p.write_text("\n".join(head + rows(m)) + "\n", encoding="utf-8", newline="\n")
            print(f"{game}: {p.name} {m.shape[1]}x{m.shape[0]}")


if __name__ == "__main__":
    main()
