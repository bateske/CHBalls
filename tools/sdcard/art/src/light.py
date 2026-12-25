"""light: form and shade for the covers drawn with toon.py. The drawing stays
toon's (masks on the pixel grid, a dark line); this lights it.

    import light as L
    n = L.ball(64, 70, 24)                          # which way each pixel faces
    a.tone(m, L.lit(n), ["plum", "hot", "cream"], [0.05, 0.93])

THE METHOD (CHGame's docs/cover-art.md: "paint surfaces as levels"). One key
light from the top left. Every surface is a value per pixel, the light on it
(-1 facing away, 1 facing the lamp), and a RAMP: its colours from dark to
light. `cuts` are the values where one colour gives way to the next. Round
each cut lies a seam of 50% checker, so a five-colour ramp shows nine tones.
A seam is at least three pixels wide or it is not there at all: a lone
dotted row beside a solid one reads as fuzz, a wide one as shading.

Forms:   ball, tube, lathe (turned wood, a pin, a cup), inflate (any drawn
         shape, puffed up), plane
Values:  lit, bounce, glow, slope, noise
Paint:   Art.tone (a surface), Art.step (what is already painted, moved along
         its ramps: pools of light, vignettes), Art.cast (a shadow on ground)
"""
from __future__ import annotations

import math

import numpy as np

import toon as T
from artkit.paint import BAYER, tube as _tube

N = T.N
X, Y = T.XX + 0.5, T.YY + 0.5                      # the pixels' centres


def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v)


KEY = unit((-0.52, -0.62, 0.58))                   # the lamp: top left, a little in front
BACK = unit((0.62, 0.66, 0.10))                    # the light the floor and the neon throw back


# ---- forms: a normal per pixel, (128, 128, 3): x right, y down, z at us -------------

def ball(cx, cy, r, ry=None, rot=0.0):
    """A ball (or an egg: ry, turned by rot degrees)."""
    ry = r if ry is None else ry
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    x, y = X - cx, Y - cy
    u, v = (x * c + y * s) / r, (-x * s + y * c) / ry
    k = np.maximum(np.hypot(u, v), 1e-9)
    over = np.minimum(1.0, 0.999 / k)                  # past the rim: as at the rim
    u, v = u * over, v * over
    w = np.sqrt(np.clip(1 - u * u - v * v, 0, 1))
    nx, ny = u / r * min(r, ry), v / ry * min(r, ry)
    n = np.stack([nx * c - ny * s, nx * s + ny * c, w], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def tube(pts, radii, smooth=True):
    """A pipe, a neck, a bat: round, along the points, its radius following
    `radii`. Returns (normals, how far along 0..1, how far across -1..1)."""
    p = T.curve(pts, n=10) if smooth and len(pts) > 2 else [tuple(q) for q in pts]
    r = radii if isinstance(radii, (list, tuple)) else [radii, radii]
    t = _tube((X.astype(np.float32), Y.astype(np.float32)), p, r)
    tx, ty = t["t"]
    across = np.clip(t["n"][..., 0] * -ty + t["n"][..., 1] * tx, -1, 1)
    return t["n"].astype(float), t["s"] / max(t["len"], 1e-6), across


def lathe(cx, cy, ang, side, n=8, smooth=True):
    """Something turned: `side` is its outline [(y, radius)] from top to
    bottom, upright round (0, 0), leaned by ang degrees and moved to cx, cy.
    Returns (mask, normals, y along it, how far across -1..1)."""
    pts = T.curve(side, n=n) if smooth else list(side)
    ys = np.array([q[0] for q in pts], float)
    rs = np.maximum(np.array([q[1] for q in pts], float), 0.0)
    P = T.turned(cx, cy, ang)
    m = T.poly([P(r, y) for y, r in zip(ys, rs)] + [P(-r, y) for y, r in zip(ys[::-1], rs[::-1])])
    c, s = math.cos(math.radians(ang)), math.sin(math.radians(ang))
    x, y = (X - cx) * c + (Y - cy) * s, -(X - cx) * s + (Y - cy) * c
    o = np.argsort(ys, kind="stable")
    r = np.interp(y, ys[o], rs[o])
    dr = np.interp(y, ys[o], np.clip(np.gradient(rs, np.where(np.abs(np.gradient(ys)) < 1e-6, 1e-6, 1.0) * np.arange(len(ys)))
                                     / np.where(np.abs(np.gradient(ys)) < 1e-6, 1e-6, np.gradient(ys)), -4, 4)[o])
    u = np.clip(x / np.maximum(r, 1e-6), -0.999, 0.999)
    k = np.stack([u, -dr, np.sqrt(1 - u * u)], -1)
    k /= np.linalg.norm(k, axis=-1, keepdims=True)
    return m, np.stack([k[..., 0] * c - k[..., 1] * s, k[..., 0] * s + k[..., 1] * c, k[..., 2]], -1), y, u


def inflate(m, fat=1.0, rounds=900):
    """A drawn shape puffed up like a balloon: its height solves a stretched
    skin over the mask, so thick parts stand higher than thin ones."""
    ys, xs = np.nonzero(m)
    y0, y1, x0, x1 = max(ys.min() - 1, 0), min(ys.max() + 2, N), max(xs.min() - 1, 0), min(xs.max() + 2, N)
    k = np.pad(m[y0:y1, x0:x1], 1)
    f = k.astype(float)
    h = f * 4.0
    for _ in range(rounds):
        h = (0.25 * (np.roll(h, 1, 0) + np.roll(h, -1, 0) + np.roll(h, 1, 1) + np.roll(h, -1, 1)) + 1.0) * f
    H = np.zeros((N, N))
    H[y0:y1, x0:x1] = np.sqrt(np.maximum(h, 0))[1:-1, 1:-1] * 1.4 * fat
    gy, gx = np.gradient(H)
    n = np.stack([-gx, -gy, np.ones_like(H)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def plane(nx, ny, nz):
    """A flat side facing one way."""
    return np.broadcast_to(unit((nx, ny, nz)), (N, N, 3))


# ---- values -------------------------------------------------------------------------

def lit(n, lamp=KEY):
    """The light on a form: 1 facing the lamp, 0 edge on, -1 away."""
    return n @ np.asarray(lamp)


def bounce(n, back=BACK):
    """The thin light on the side away from the lamp: 1 at the far rim."""
    return n @ np.asarray(back)


def glow(cx, cy, rx, ry=None):
    """1 in the middle of a pool of light, 0 at its edge and past it."""
    ry = rx if ry is None else ry
    return np.clip(1 - np.hypot((X - cx) / rx, (Y - cy) / ry), 0, 1)


def slope(x0, y0, x1, y1):
    """0 at the first point, 1 at the second, straight between."""
    dx, dy = x1 - x0, y1 - y0
    return np.clip(((X - x0) * dx + (Y - y0) * dy) / (dx * dx + dy * dy), 0, 1)


def noise(scale=6.0, seed=1, sx=1.0, sy=1.0, octaves=2, at=None):
    """Smooth noise, -1..1, stretched by sx, sy (grain: sx 6, sy 1), over the
    picture or over a form's own coordinates (at: two (128, 128) arrays)."""
    from artkit.canvas import noise as f
    x, y = at or (X, Y)
    return f(((x / sx).astype(np.float32), (y / sy).astype(np.float32)), scale, seed, octaves).astype(float) * 2 - 1


# ---- painting -----------------------------------------------------------------------

def level(v, cuts, soft):
    """A value per pixel to a level per pixel: 0 under the first cut, 1 past
    it, ... climbing over `soft` each side of a cut."""
    s = soft if isinstance(soft, (list, tuple)) else [soft] * len(cuts)
    out = np.zeros((N, N))
    for c, w in zip(cuts, s):
        out += np.clip((v - (c - w)) / (2 * w), 0, 1) if w > 0 else (v >= c)
    return out


def parts(m):
    """The separate pieces of a mask (corners touching count as joined)."""
    left = m.copy()
    for y0, x0 in zip(*np.nonzero(m)):
        if not left[y0, x0]:
            continue
        left[y0, x0] = False
        run = [(y0, x0)]
        for y, x in run:
            for v in range(max(y - 1, 0), min(y + 2, N)):
                for u in range(max(x - 1, 0), min(x + 2, N)):
                    if left[v, u]:
                        left[v, u] = False
                        run.append((v, u))
        out = np.zeros_like(m)
        out[tuple(np.array(run).T)] = True
        yield out


def steps(lv, where, q=2, least=3, scrap=22):
    """Whole levels from float ones: a checker (q=2) or quarters (q=4) in the
    seams, plain elsewhere, and no seam thinner than `least` pixels. Also
    says where the pattern is."""
    b = np.floor(lv)
    f = np.round((lv - b) * q) / q
    seam = where & (f > 0) & (f < 1)
    if least > 1 and seam.any():
        fat = np.zeros_like(seam)
        for k in np.unique(b[seam]):                   # each seam on its own: only what holds a least x least square
            s = seam & (b == k)
            core = s
            for i in range(1, least):
                core = core & T.shift(s, -i, 0)
            for i in range(1, least):
                core = core & T.shift(core, 0, -1)
            for i in range(least):
                for j in range(least):
                    fat |= T.shift(core, i, j)
        fat &= seam
        for part in parts(fat):                        # and no crumb of one
            if part.sum() < scrap:
                fat &= ~part
        f = np.where(seam & ~fat, np.round(lv - b), f)
        seam = fat
    th = np.where((T.XX + T.YY) % 2 == 0, 0.25, 0.75) if q == 2 else BAYER
    return (b + (f > th)).astype(int), seam


class Art(T.Art):
    """toon's picture, with a lamp."""

    def tone(self, m, v, ramp, cuts, soft=0.09, q=2, least=3, scrap=22):
        """The surface `m` from a value per pixel: `ramp` dark to light,
        changing at `cuts`, a checker `soft` each side of a cut."""
        i, seam = steps(level(v, cuts, soft), m, q, least, scrap)
        for k, c in enumerate(ramp):
            self.put(m & (i == k), c)
        self.patterns |= T.grow(seam, 1) & m
        return i

    def step(self, m, v, chain, q=4, least=3):
        """What is painted under `m` moved along its ramps: `chain` says each
        colour's neighbour ({"grass": "grass0", "grass0": "night"}), `v` how
        many steps (0.5: a checker of both). For cast shadows and pools of
        light on ground that is already drawn."""
        i, seam = steps(np.maximum(v, 0), m, q, least)
        idx = self.pic.idx
        lut = np.arange(16, dtype=np.uint8)
        for c, d in chain.items():
            lut[self.pic.pal[c]] = self.pic.pal[d]
        for k in range(1, int(i[m].max(initial=0)) + 1):
            w = m & (i >= k)
            idx[w] = lut[idx[w]]
        self.patterns |= T.grow(seam, 1) & m

    def line_round(self, m, dark="black", lit=None, w=1, where=None):
        """The shape's line: `dark`, but `lit` (a dark step of the shape's
        own ramp) on the side the lamp shines on."""
        r = T.rim(m, w)
        if where is not None:
            r = r & where
        self.put(r, dark)
        if lit:
            up = np.zeros_like(m)
            for k in range(1, w + 1):
                for dx, dy in ((-k, 0), (0, -k), (-k, -k)):
                    up |= T.shift(m, dx, dy)
            dn = np.zeros_like(m)
            for k in range(1, w + 1):
                for dx, dy in ((k, 0), (0, k), (k, k)):
                    dn |= T.shift(m, dx, dy)
            self.put(r & up & ~dn, lit)

    def cast(self, m, chain):
        """A shadow lying on painted ground: every colour one step down its
        ramp; the last one (whose neighbour `chain` does not lead on from) only
        as a checker, so a shadow never cuts a hole in the ground."""
        idx = self.pic.idx.copy()
        for c, d in chain.items():
            w = m & (idx == self.pic.pal[c])
            if d not in chain:
                self.patterns |= w
                w = w & ((T.XX + T.YY) % 2 == 0)
            self.put(w, d)

    def shine(self, x, y, k=3, colour="cream", tip="lilac"):
        """A four-pointed glint: a cross of light, its tips a step darker."""
        self.px([(x + d * sx, y + d * sy) for d in range(k) for sx, sy in ((1, 0), (-1, 0), (0, 1), (0, -1))], colour)
        self.px([(x + k * sx, y + k * sy) for sx, sy in ((1, 0), (-1, 0), (0, 1), (0, -1))], tip)
        if k >= 4:
            self.px([(x + 1, y + 1), (x - 1, y - 1), (x + 1, y - 1), (x - 1, y + 1)], tip)

    def stars(self, pts, colour="violet", bright="lilac"):
        """A few stars, one pixel each: (x, y) dim, (x, y, 1) bright, (x, y, 2) a small cross."""
        for q in pts:
            k = q[2] if len(q) > 2 else 0
            if k == 2:
                self.px([(q[0], q[1] - 1), (q[0], q[1] + 1), (q[0] - 1, q[1]), (q[0] + 1, q[1])], colour)
            self.px([(q[0], q[1])], bright if k else colour)
