"""toon: how every CHBalls cover is drawn: shapes on the pixel grid, a dark
line, hard edges, the family's colours and lettering. light.py lights them
(its Art is this one with a lamp); on its own this paints flat.

    import pathlib, sys
    ROOT = pathlib.Path(__file__).resolve().parents[3]          # from games/<Name>/tools
    sys.path.insert(0, str(ROOT / "tools" / "sdcard" / "art" / "src"))
    import toon as T

    def draw():
        a = T.Art({"grass": "#1FA34A", "grass0": "#0F5C38"})    # the family's colours and yours
        a.fill("night")
        a.put(T.box(0, 90, 128, 38), "grass")                   # a mask, a colour
        a.shape(T.ell(70, 80, 26), "cream")                     # and one with its line
        a.title(HERE / "art" / "title.txt")
        return a.image()

A SHAPE is a (128, 128) bool mask. poly, blob, ell, disc, box, bar, stroke,
burst make them from picture coordinates (floats are fine); each is drawn 8x
too big and a pixel is in when half of it is covered, so edges step evenly
and nothing is ever half in. Combine them with & | ~; move them with
shift(m, dx, dy), grow them with grow(m, n), take a rim with rim(m, n).

THE RULES (docs/style-guide.md, "Covers and the game menu"): a.check()
enforces what a program can.
"""
from __future__ import annotations

import math
import os
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent             # tools/sdcard/art/src


def _chgame_tools():
    env = os.environ.get("CHGAME_REPO")
    for c in ([pathlib.Path(env)] if env else []) + [HERE.parents[4] / "CHGame"]:
        if (c / "tools" / "artkit").is_dir():
            return c / "tools"
    raise SystemExit("CHGame's tools/ not found: set CHGAME_REPO")


TOOLS = _chgame_tools()
for _p in (TOOLS, TOOLS / "art"):
    if str(_p) not in sys.path:
        sys.path.insert(0, str(_p))

import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402
import artkit as ak  # noqa: E402
from artkit.pixel import shift, dilate, erode, load_mask, place  # noqa: E402,F401
from artkit.quant import Palette, Picture  # noqa: E402

N, S = 128, 8
YY, XX = np.mgrid[0:N, 0:N]

# The family: every cover paints with these. The lettering needs mint1, mint2,
# violet, hot and plum, which leaves a picture four colours of its own (11 in
# all, beside the free cream, grey, black and red).
FAMILY = {
    "night": "#1C0F30",      # the hall's dark, never plain black in a big field
    "plum": "#5A1F5C",       # the hall's middle
    "violet": "#8F4DFF",     # its light; the lettering's side
    "hot": "#FF2E74",        # the accent
    "gold": "#FFCF1F",       # the other accent
}
MINT = {"mint1": "#3DFFC8", "mint2": "#DCFFF2"}


# ---- shapes: masks from picture coordinates ---------------------------------------

def _down(im):
    a = np.asarray(im, dtype=np.uint8).reshape(N, S, N, S).mean(axis=(1, 3))
    return a >= 0.5


def _canvas():
    im = Image.new("1", (N * S, N * S), 0)
    return im, ImageDraw.Draw(im)


def poly(pts):
    """A straight-sided shape."""
    im, d = _canvas()
    d.polygon([(x * S, y * S) for x, y in pts], fill=1)
    return _down(im)


def curve(pts, closed=False, n=14):
    """A smooth line through the points (Catmull-Rom): a list of points."""
    p = [np.array(q, float) for q in pts]
    if closed:
        p = [p[-1]] + p + [p[0], p[1]]
    else:
        p = [2 * p[0] - p[1]] + p + [2 * p[-1] - p[-2]]
    out = []
    for i in range(1, len(p) - 2):
        a, b, c, d = p[i - 1:i + 3]
        for t in np.arange(n) / n:
            out.append(tuple(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t
                                    + (3 * b - a - 3 * c + d) * t ** 3)))
    if not closed:
        out.append(tuple(p[-2]))
    return out


def blob(pts):
    """A smooth closed shape through the points."""
    return poly(curve(pts, closed=True))


def ell(cx, cy, rx, ry=None, rot=0.0):
    """An ellipse (degrees, clockwise); a disc with one radius. A whole-number
    centre wants whole radii and a half (60.5) half ones: mixed, a nub of one
    to three pixels grows on each of the four sides."""
    ry = rx if ry is None else ry
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    t = np.linspace(0, 2 * math.pi, 180, endpoint=False)
    return poly([(cx + rx * math.cos(k) * c - ry * math.sin(k) * s,
                  cy + rx * math.cos(k) * s + ry * math.sin(k) * c) for k in t])


disc = ell


def box(x, y, w, h, r=0):
    """An upright rectangle from its top-left corner, corners rounded by r."""
    im, d = _canvas()
    q = (x * S, y * S, (x + w) * S - 1, (y + h) * S - 1)
    d.rounded_rectangle(q, r * S, fill=1) if r else d.rectangle(q, fill=1)
    return _down(im)


def stroke(pts, w0, w1=None, smooth=True, cap=True):
    """A brush line through the points, w0 wide at the start and w1 at the
    end (a taper to 0 makes a speed line). cap=False cuts the ends square."""
    p = curve(pts) if smooth and len(pts) > 2 else list(pts)
    w1 = w0 if w1 is None else w1
    P = np.array(p, float)
    if len(P) < 24:                                   # enough steps for the taper
        t = np.linspace(0, len(P) - 1, 40)
        i = np.minimum(t.astype(int), len(P) - 2)
        P = P[i] + (P[i + 1] - P[i]) * (t - i)[:, None]
    seg = np.r_[0, np.cumsum(np.hypot(*np.diff(P, axis=0).T))]
    w = w0 + (w1 - w0) * seg / max(seg[-1], 1e-6)
    d = np.gradient(P, axis=0)
    d /= np.maximum(np.hypot(d[:, 0], d[:, 1]), 1e-6)[:, None]
    nrm = np.stack([-d[:, 1], d[:, 0]], 1) * (w / 2)[:, None]
    m = poly([tuple(q) for q in np.r_[P + nrm, (P - nrm)[::-1]]])
    if cap:
        for q, k in ((P[0], w0), (P[-1], w1)):
            if k >= 2:
                m |= ell(q[0], q[1], k / 2)
    return m


def bar(x0, y0, x1, y1, w, w1=None):
    """A straight round-ended bar."""
    return stroke([(x0, y0), (x1, y1)], w, w1, smooth=False)


def burst(cx, cy, spikes, inner=0.55, rot=0.0, sx=1.0, sy=1.0):
    """An impact star. `spikes`: each point's length in pixels, uneven on
    purpose (a comic's POW, not a cog); inner: how deep the notches go."""
    n, pts = len(spikes), []
    for i, r in enumerate(spikes):
        nxt = spikes[(i + 1) % n]
        for k, q in ((i, r), (i + 0.5, min(r, nxt) * inner)):
            t = math.radians(rot + 360.0 * k / n - 90)
            pts.append((cx + math.cos(t) * q * sx, cy + math.sin(t) * q * sy))
    return poly(pts)


def rays(cx, cy, n=9, rot=0.0, duty=0.5, r=200):
    """n big wedges out of one point: a comic's backdrop."""
    m = np.zeros((N, N), bool)
    for i in range(n):
        a0 = math.radians(rot + 360.0 * i / n)
        a1 = a0 + math.radians(360.0 * duty / n)
        m |= poly([(cx, cy), (cx + math.cos(a0) * r, cy + math.sin(a0) * r), (cx + math.cos(a1) * r, cy + math.sin(a1) * r)])
    return m


def turned(cx, cy, ang, k=1.0):
    """A function (x, y) -> the picture point, for drawing something upright
    round (0, 0) and leaning it: ang degrees clockwise, k times as big."""
    c, s = math.cos(math.radians(ang)) * k, math.sin(math.radians(ang)) * k
    return lambda x, y: (cx + x * c - y * s, cy + x * s + y * c)


def quad_at(q, u, v):
    """The point (u, v) of a flat rectangle seen in perspective as the quad
    q (its corners: top left, top right, bottom right, bottom left)."""
    H = ak.homography([(0, 0), (1, 0), (1, 1), (0, 1)], q)
    x, y, w = H @ np.array([u, v, 1.0])
    return x / w, y / w


def quad_poly(q, uv):
    """A flat design's polygon on the quad."""
    return poly([quad_at(q, u, v) for u, v in uv])


def grow(m, n=1):
    """n pixels fatter, corners kept round."""
    for k in range(n):
        m = dilate(m, 1, diag=k % 2 == 1)
    return m


def rim(m, n=1):
    """The n pixels just outside a shape: its line."""
    return grow(m, n) & ~m


def inner(m, n=1):
    """The outer n pixels of a shape itself."""
    e = m
    for k in range(n):
        e = erode(e, 1, diag=k % 2 == 1)
    return m & ~e


def text(rows, x, y, ch="#"):
    """A mask from text art."""
    w = max(len(r) for r in rows)
    m = np.array([[c in ch for c in r.ljust(w)] for r in rows], dtype=bool)
    return place(m, x, y)


# ---- the picture ----------------------------------------------------------------------

def _specks(m, most):
    """The specks of ground, `most` pixels or fewer, that `m` shuts in."""
    seen, out = m.copy(), np.zeros_like(m)
    for y0, x0 in zip(*np.nonzero(~m)):
        if seen[y0, x0]:
            continue
        seen[y0, x0] = True
        spot = [(y0, x0)]
        for y, x in spot:
            for v, u in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
                if 0 <= v < N and 0 <= u < N and not seen[v, u]:
                    seen[v, u] = True
                    spot.append((v, u))
        if len(spot) <= most:
            for y, x in spot:
                out[y, x] = True
    return out


def blend(top, h, n=3):
    """Which of a lettering's n colours each pixel takes. They run into each
    other down the h rows from `top`: a quarter more of the next one every
    other row, the dots of each row between those of the row above; low
    letters go by halves, in plain checker. hud::logo() paints the title
    screens with the same steps."""
    row = YY - top
    step = np.clip(row * (4 * n - 1) // h - 1, 0, 4 * n - 4)
    if h < 16:
        step = (step + 1) // 2 * 2
    odd = row % 2
    dot = XX % 4 == 2 * odd
    return step // 4 + np.select([step % 4 == 1, step % 4 == 2, step % 4 == 3], [dot, (XX + odd) % 2 == 1, ~dot], False)


class Art:
    def __init__(self, own=None, family=True, without=()):
        """own: the picture's own colours; without: family ones it has no use for (their slots are free)."""
        cols = {**(FAMILY if family is True else family or {}), **MINT, **(own or {})}
        cols = {k: c for k, c in cols.items() if k not in without}
        self.pic = Picture.blank(Palette(cols))
        self.patterns = np.zeros((N, N), bool)         # where a pattern was meant (check() lets it be)
        self.glints = np.zeros((N, N), bool)
        self.lettering = np.zeros((N, N), bool)

    def fill(self, colour):
        self.pic.idx[:] = self.pic.pal[colour]

    def put(self, m, colour, where=None):
        self.pic.put(m if where is None else m & where, colour)

    def px(self, pts, colour):
        """Single pixels put down on purpose."""
        for x, y in pts:
            self.pic.px(int(x), int(y), colour)
            if 0 <= x < N and 0 <= y < N:
                self.glints[int(y), int(x)] = True

    def line(self, pts, colour, where=None, smooth=False):
        """A clean 1-px line: even steps, no corners."""
        ak.paint.ink(self.pic, curve(pts) if smooth else pts, colour, where=where)

    def stamp(self, x, y, rows, key, flip=False):
        """Pixels by hand: rows of characters, key {char: colour}."""
        if flip:
            rows = [r[::-1] for r in rows]
        for j, r in enumerate(rows):
            ink = [i for i, c in enumerate(r) if c in key and 0 <= x + i < N and 0 <= y + j < N]
            for i in ink:
                self.pic.px(x + i, y + j, key[r[i]])
            if ink:                                          # its gaps too: the holes of an 8 are the drawing
                self.glints[y + j, x + ink[0]:x + ink[-1] + 1] = True

    def shape(self, m, colour, tones=(), line="black", w=1):
        """A shape with its line round it and flat tones on it, in order:
        tones [(mask, colour)], each kept inside the shape."""
        if line:
            self.put(rim(m, w), line)
        self.put(m, colour)
        for t, c in tones:
            self.put(t & m, c)
        return m

    # ---- the lettering ---------------------------------------------------------------
    def fade(self, m, top, h, bands=("mint2", "mint1", "violet")):
        """The lettering's fill, h rows from `top` (blend)."""
        b = blend(top, h, len(bands))
        for k, c in enumerate(bands):
            self.put(m & (b == k), c)
        self.patterns |= m

    def title(self, m, x=None, y=5, bands=("mint2", "mint1", "violet"), side="hot", under="plum", depth=3, line="black", seat=1):
        """The hall's lettering: white over mint over violet, as on the title
        screens (fade), each letter a solid block with its own depth and its
        own line, the next one standing in front of it. seat: the line's
        weight round the whole word."""
        if not isinstance(m, np.ndarray):
            m = load_mask(m)
        if m.shape != (N, N):
            x = (N - m.shape[1] - depth + 1) // 2 if x is None else x
            m = place(m, x, y)
        top = int(np.nonzero(m.any(1))[0][0])
        ink = m.sum(1)                     # a tail (POOL's L, GOLF's) hangs below the letters' foot
        h = int(np.nonzero(ink >= ink.max() * 0.4)[0][-1]) - top + 1
        parts = _parts(m)
        body = m.copy()
        for k in range(1, depth + 1):
            body |= shift(m, k, k)
        # one line round the word; slits and pinholes a pixel or two wide are the line's too
        shut = erode(dilate(dilate(body, 1, True), 1), 2, False) & ~body
        halo = body | rim(body, 1) | shut
        halo |= _specks(halo, 11)
        self.put(grow(halo, seat - 1) if seat > 1 else halo, line)
        for p in parts:
            E, acc = np.zeros_like(p), p.copy()
            for k in range(1, depth + 1):
                acc |= shift(p, k, k)
            E = acc & ~p
            self.put(rim(acc, 1), line)
            und, src = np.zeros_like(p), p.copy()
            for _ in range(depth + 1):
                src = shift(src, 0, 1) & E
                und |= src
            for q in _parts(E & ~und):     # no crumb of the side in a counter that is nearly all shade
                if q.sum() < 6:
                    und |= q
            self.put(E, side)
            self.put(E & und, under)
            self.fade(p, top, h, bands)
        self.lettering |= grow(halo, 2)
        return halo

    def sign(self, m, y=9, pad=(7, 5), frame="rainbow", board="night", cut=6, **kw):
        """A folder's name on its neon sign: a plain dark board, one solid
        tube two pixels wide (rainbow: it turns with the menu), black round
        it, and the lettering."""
        if not isinstance(m, np.ndarray):
            m = load_mask(m)
        d = kw.get("depth", 3)
        w, h = m.shape[1] + d, m.shape[0] + d
        x0 = (N - w) // 2
        X0, Y0, X1, Y1 = x0 - pad[0], y - pad[1], x0 + w + pad[0], y + h + pad[1]
        P = lambda k: poly([(X0 - k + cut, Y0 - k), (X1 + k - cut, Y0 - k), (X1 + k, Y0 - k + cut), (X1 + k, Y1 + k - cut),
                            (X1 + k - cut, Y1 + k), (X0 - k + cut, Y1 + k), (X0 - k, Y1 + k - cut), (X0 - k, Y0 - k + cut)])
        self.put(P(2), "black")
        self.put(P(1), frame)
        self.put(P(-1), "black")
        self.put(P(-2), board)
        return self.title(m, x=x0, y=y, **kw)

    # ---- the finish -------------------------------------------------------------------
    def tidy(self, where=None, rounds=4):
        """The last pass by hand: a pixel with no neighbour of its own colour
        takes the colour round it (px() and stamp() pixels are left alone)."""
        idx = self.pic.idx
        ok = self.patterns | self.glints
        for _ in range(rounds):
            p = np.pad(idx.astype(int), 1, constant_values=-1)
            around = np.stack([p[1 + dy:N + 1 + dy, 1 + dx:N + 1 + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dx or dy])
            lone = ~(around == idx).any(0) & ~ok
            if where is not None:
                lone &= where
            if not lone.any():
                break
            for y, x in zip(*np.nonzero(lone)):
                v = around[:, y, x]
                v = v[v >= 0]
                side = [int(p[y + 1 + dy, x + 1 + dx]) for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0))]
                c = np.bincount(np.r_[v, [q for q in side if q >= 0]])
                idx[y, x] = int(c.argmax())

    def frame(self):
        """The outermost pixel black (the menu's border goes there), and the last pass."""
        b = (XX == 0) | (XX == N - 1) | (YY == 0) | (YY == N - 1)
        self.put(b, "black")
        self.tidy()
        self.put(b, "black")

    def image(self):
        return self.pic.image()

    def check(self):
        return check(self.pic.rgb_array(), self.patterns, self.glints)


def _parts(m):
    """A title's letters as masks, line by line, left to right (a letter in
    pieces, one over the other, stays one)."""
    lab = ak.paint.letters(m)
    b = []
    for i in range(1, lab.max() + 1):
        ys, xs = np.nonzero(lab == i)
        b.append([xs.min(), xs.max(), ys.min(), ys.max(), lab == i])
    b.sort(key=lambda q: -(q[3] - q[2]))                     # the whole letters first
    out = []
    for q in b:
        for o in out:
            near = min(abs(q[2] - o[3]), abs(o[2] - q[3])) < 4 or (q[2] >= o[2] and q[3] <= o[3])
            if q[0] >= o[0] - 1 and q[1] <= o[1] + 1 and near and q[4].sum() * 3 < o[4].sum():
                o[4] = o[4] | q[4]
                break
        else:
            out.append(q)
    first = min(o[2] for o in out)
    low = [o for o in out if o[2] > first + 8 and o[2] >= min(p[3] for p in out) - 1]
    line2 = {id(o) for o in low}
    return [o[4] for o in sorted(out, key=lambda o: (id(o) in line2, o[0]))]


def check(rgb, patterns=None, glints=None):
    """What reads as fuzz: a list of (what, how many, where) for lone pixels,
    dotted rows (a run of six or more alternating pixels along a row or a
    column) and small checkers, outside `patterns` and `glints`."""
    a = np.asarray(rgb).astype(int)
    k = a[..., 0] << 16 | a[..., 1] << 8 | a[..., 2]
    ok = np.zeros((N, N), bool)
    for m in (patterns, glints):
        if m is not None:
            ok |= m
    out = []
    p = np.pad(k, 1, constant_values=-1)
    same = np.zeros((N, N), int)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dx or dy:
                same += p[1 + dy:N + 1 + dy, 1 + dx:N + 1 + dx] == k
    lone = (same == 0) & ~ok
    if lone.any():
        ys, xs = np.nonzero(lone)
        out.append(("lone pixels", int(lone.sum()), [(int(x), int(y)) for x, y in zip(xs, ys)][:12]))
    dots = np.zeros((N, N), bool)
    for t, sw in ((k, False), (k.T, True)):
        alt = (t[:, 2:] == t[:, :-2]) & (t[:, 1:-1] != t[:, :-2])          # x, x+1, x+2 alternate
        run = np.zeros_like(t, int)
        for i in range(alt.shape[1]):
            run[:, i + 2] = np.where(alt[:, i], run[:, i + 1] + 1, 0)
        hit = run >= 4
        d = np.zeros_like(t, bool)
        for y, x in zip(*np.nonzero(hit)):
            d[y, x - run[y, x] - 1:x + 1] = True
        dots |= d.T if sw else d
    dots &= ~ok
    if dots.any():
        ys, xs = np.nonzero(dots)
        out.append(("dotted runs (pixels)", int(dots.sum()), [(int(x), int(y)) for x, y in zip(xs, ys)][:12]))
    return out


def save(pic_or_image, path):
    import boxart
    im = pic_or_image.image() if hasattr(pic_or_image, "image") else pic_or_image
    return boxart.save(im, path)
