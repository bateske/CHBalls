"""props: what the covers share, lit: the balls, their trails, the hits.

    import props as P
    P.soccer(a, 78, 76, 25, turn=(36, 24, 6))       # a: light.Art; where, how big, which way it faces

Every ball is one form under the one lamp (light.py): four or five steps of
its ramp with checker seams where they are wide enough, its marks (patches,
seams, stripes, holes) painted on their own ramps under the same light, a
glint towards the lamp and a thin line of light from the hall on the far rim.
"""
from __future__ import annotations

import functools
import math

import numpy as np

import balls as B
import light as L
import toon as T

WHITE = (["night", "plum", "violet", "lilac", "cream"], [-0.74, -0.52, -0.16, 0.30])       # leather, ivory, enamel
INKY = (["black", "night", "plum"], [0.30, 0.90])                                          # a black that still has a shape


def _soft(r):
    return (0.17, 3) if r >= 17 else (0.13, 2) if r >= 11 else (0.05, 2)


@functools.lru_cache(maxsize=None)
def _round(d):
    """The radius that draws a circle `d` pixels across the roundest. Every
    radius near d / 2 gives another staircase: this one's four level sides and
    four diagonals are as short as they come, and on the way down from the top
    no step is longer than the one before."""
    y = np.arange(d) - d / 2 + 0.5
    best = (1e9, d / 2)
    for r in np.arange(d / 2 - 0.45, d / 2 + 0.25, 0.01):
        m = y[:, None] ** 2 + y[None] ** 2 <= r * r
        if not m[0].any():
            continue
        left = [int(np.flatnonzero(q)[0]) for q in m[:(d + 1) // 2]]
        top, step = d - 2 * left[0], [i - k for i, k in zip(left, left[1:])]
        run = diag = 0
        for s in step:
            run = run + 1 if s == 1 else 0
            diag = max(diag, run)
        half = [top / 2 + 0.5] + step[:next((i for i, x in enumerate(left[1:]) if x <= i + 1), len(step)) + 1]
        back = sum(max(k - i, 0) for i, k in zip(half, half[1:]))
        slant = (diag + 1) * 1.41
        best = min(best, (round(max(top, slant) + 1.6 * back + 0.15 * abs(top - slant), 3), r))
    return best[1]


def fit(cx, cy, r):
    """The nearest circle that lies true on the grid: a whole number of pixels
    across, its middle on a pixel's centre or corner to match."""
    at = lambda q, d: math.floor(q - d / 2 + 0.5) + d / 2
    d = min(range(max(int(2 * r) - 1, 1), int(2 * r) + 3), key=lambda d: 0.6 * abs(d - 2 * r) + abs(at(cx, d) - cx) + abs(at(cy, d) - cy))
    return at(cx, d), at(cy, d), d / 2


def disc(cx, cy, r):
    """A round (toon's ell flattens some sizes; this looks for the best staircase)."""
    cx, cy, r = fit(cx, cy, r)
    return (L.X - cx) ** 2 + (L.Y - cy) ** 2 <= _round(int(2 * r)) ** 2


def orb(a, cx, cy, r, ramp, cuts, marks=(), glint="cream", rim=None, line="black", lit_line=None, w=1, soft=None, m=None, n=None):
    """A ball. marks: [(mask, ramp, cuts)], each its own paint under the same
    light. rim: (colour, how thick in pixels[, which way, degrees][, how far
    round, degrees]): the hall's own light on its far edge."""
    if m is None:
        m, (cx, cy, r) = disc(cx, cy, r), fit(cx, cy, r)
    n = L.ball(cx, cy, r) if n is None else n
    v = L.lit(n)
    s, least = _soft(r)
    s = s if soft is None else soft
    if line:
        a.line_round(m, line, lit_line, w)
    a.tone(m, v, ramp, cuts, s, least=least)
    for k in marks:
        a.tone(k[0] & m, v, k[1], k[2], (s if np.isscalar(s) else _soft(r)[0]) if len(k) < 4 else k[3], least=least)
    if rim:
        a.put(crescent(cx, cy, r, *rim[1:]) & m, rim[0])
    if glint:
        shine(a, cx, cy, r, m, glint)
    return m, v


def crescent(cx, cy, r, thick=1.6, way=47, spread=62):
    """The sliver of light along a ball's edge, thickest at `way` (degrees,
    clockwise from the right), gone `spread` degrees to either side."""
    x, y = L.X - cx, L.Y - cy
    d = np.abs((np.degrees(np.arctan2(y, x)) - way + 180) % 360 - 180)
    return (np.hypot(x, y) > r - 0.6 - thick * np.cos(np.radians(np.clip(d / spread, 0, 1) * 90))) & (d < spread)


DARKER = {"cream": "lilac", "lilac": "violet", "violet": "plum", "gold": "orange", "orange": "rust", "rust": "plum", "hot": "plum", "plum": "night", "night": "black"}


def shade(a, m, chain=None):
    """A hard shadow of one thing on another: every colour in it one step
    down its own ramp, seams and all (chain: the picture's own colours)."""
    names = a.pic.pal.names
    a.step(m, m.astype(float), {c: d for c, d in {**DARKER, **(chain or {})}.items() if c in names and d in names})


def shine(a, cx, cy, r, m, colour="cream", at=(-0.42, -0.48), size=(0.20, 0.115), turn=-42):
    """The lamp in the polish: a leaning lozenge and a small one beside it."""
    x, y = cx + at[0] * r, cy + at[1] * r
    if r >= 9:
        a.put(T.ell(x, y, size[0] * r, max(size[1] * r, 1.0), turn) & m, colour)
        if r >= 16:
            t = math.radians(turn)
            a.put(T.ell(x + math.cos(t) * r * 0.33, y + math.sin(t) * r * 0.33 + r * 0.02, r * 0.055, r * 0.045, turn) & m, colour)
    else:
        a.put(T.box(round(x) - 1, round(y) - 1, 2, 2) & m, colour)


# ---- the balls ----------------------------------------------------------------------

def soccer_marks(cx, cy, r, turn, sw=None):
    """The patches and the seams of a soccer ball, as masks (balls.py's geometry)."""
    V = B._V @ B.rot(turn).T
    pent, seams = np.zeros((T.N, T.N), bool), np.zeros((T.N, T.N), bool)
    sw = sw or max(1.1, r * 0.062)
    m = disc(cx, cy, r)
    out = 1 - max(2.0 / r, 0.07)
    for i, v in enumerate(V):
        nb = [k for k in range(12) if k != i and V[k] @ v > 0.3]
        if v[2] > -0.40:
            c = [B._unit(v + (V[k] - v) * 0.355) for k in nb]
            u = B._unit(c[0] - v * (c[0] @ v))
            b = np.cross(v, u)
            c.sort(key=lambda q: math.atan2(q @ b, q @ u))
            e = np.concatenate([B._arc(c[j], c[(j + 1) % 5], 6) for j in range(5)])
            rr = np.maximum(np.hypot(e[:, 0], e[:, 1]), 1e-6)
            k = np.where((e[:, 2] < 0) | (rr > out), 1.10 / rr, 1.0)
            if (e[:, 2] > 0).any():
                pent |= T.poly([(cx + x * r, cy + y * r) for x, y in e[:, :2] * k[:, None]]) & m
        for k in nb:
            if k > i:
                P = B._arc(B._unit(v + (V[k] - v) * 0.34), B._unit(v + (V[k] - v) * 0.66))
                if P[:, 2].min() > 0.34:
                    seams |= B._line(cx, cy, r, P, sw)
    return pent & m, seams & m & ~pent


def soccer(a, cx, cy, r, turn=(18, 24, 8), line="black", w=1, sw=None, edge=("violet", "lilac"), **kw):
    """White leather hexagons, black pentagons with a sheen, stitched seams.
    edge: the light along the ball's rim where a patch meets it, away from the
    lamp and towards it, so that black leather on a dark hall stays round."""
    pent, seams = soccer_marks(cx, cy, r, turn, sw)
    ramp, cuts = WHITE
    seam = (["black", "night", "plum", "violet"], [-0.74, -0.50, 0.05]) if r >= 15 else (["night", "plum", "violet"], [-0.5, 0.0])
    m, v = orb(a, cx, cy, r, ramp, cuts, marks=[(seams, seam[0], seam[1], 0.0)], glint=None, line=line, w=w, **kw)
    a.put(pent, "black")
    if r >= 12:                                       # the patches: a night sheen towards the lamp, set in from their edges
        s, least = _soft(r)
        a.tone(T.erode(pent, 1) & m, v, ["black", "night", "plum"], [0.16, 0.90], [s, 0.0], least=least)
    if edge:
        rim = pent & ~T.erode(m, 1)
        a.put(rim, edge[0])
        a.put(rim & (v > 0.42), edge[1])
    return m


def _around(axis, angle, k=60):
    """A circle on the ball `angle` degrees from `axis`: 90 is a great circle."""
    ax = B._unit(np.array(axis, float))
    u = B._unit(np.cross(ax, (0.3, 0.9, 0.2) if abs(ax[1]) < 0.9 else (1, 0, 0)))
    w = np.cross(ax, u)
    t = np.linspace(0, 2 * math.pi, k)[:, None]
    s, c = math.sin(math.radians(angle)), math.cos(math.radians(angle))
    return ax * c + (u * np.cos(t) + w * np.sin(t)) * s


def basket(a, cx, cy, r, turn=(0, -20, -22), ramp=("plum", "rust", "orange", "gold", "cream"), cuts=(-0.62, -0.02, 0.66, 0.975), seam="black",
           sw=None, lip=True, line="black", w=1, side=42, bow=18, **kw):
    """Pebbled leather: a cross and two side curves let into it, each groove
    with a lit lip. side: how far round the curves run from the ball's two
    ends, degrees; bow: how far they bend in towards the middle."""
    M = B.rot(turn)
    sw = sw or max(1.2, r * 0.066)
    g = np.zeros((T.N, T.N), bool)
    c, s = math.cos(math.radians(bow)), math.sin(math.radians(bow))
    for axis, ang in (((1, 0, 0), 90), ((0, 1, 0), 90), ((c, 0, s), side), ((-c, 0, s), side)):
        g |= B._line(cx, cy, r, _around(M @ np.array(axis, float), ang), sw)
    m, v = orb(a, cx, cy, r, list(ramp), list(cuts), glint=None, line=line, w=w, **kw)
    if lip and r >= 15:                                # the groove's far lip looks at the lamp
        up = {c: d for c, d in zip(ramp[1:-2], ramp[2:-1])}
        e = T.shift(g, 1, 1) & ~g & m & (v > -0.30) & (L.ball(cx, cy, r)[..., 2] > 0.35)
        idx = a.pic.idx.copy()
        for c, d in up.items():
            a.put(e & (idx == a.pic.pal[c]), d)
        a.patterns |= e
    a.put(g & m, seam)
    return m


def baseball(a, cx, cy, r, turn=-20, ticks=5, gap=0.40, bend=0.80, sw=None, span=1.9, small=None, red="red", red0="plum", line="black", w=1, m=None, n=None, **kw):
    """White leather, two raised seams, a few separate stitches each."""
    P = T.turned(cx, cy, turn)
    sw = sw or max(1.1, r * 0.05)
    kit = B.STITCH_S if (r < 17 if small is None else small) else B.STITCH
    g, st = np.zeros((T.N, T.N), bool), np.zeros((T.N, T.N), bool)
    for sg in (-1, 1):
        ox = sg * (gap + bend)
        at = lambda k: ((ox - sg * bend * math.cos(k)) * r, bend * 1.05 * math.sin(k) * r)
        g |= T.stroke([P(*at(k)) for k in np.linspace(-1.35, 1.35, 31)], sw, smooth=False, cap=False)
        for i in range(ticks):
            k = (i - (ticks - 1) / 2) * (span / max(ticks - 1, 1))
            x, y = P(*at(k))
            nx, ny = -sg * math.cos(k), math.sin(k)
            t = math.radians(turn)
            lean = math.degrees(math.atan2(nx * math.sin(t) + ny * math.cos(t), nx * math.cos(t) - ny * math.sin(t))) % 180
            q = kit[int(round(lean / 45)) % 4]
            st |= T.text(q, int(round(x - len(q[0]) / 2)), int(round(y - len(q) / 2)))
    ramp, cuts = WHITE
    seam = (["night", "plum", "violet", "lilac"], [-0.6, -0.2, 0.42], 0.0)
    marks = [(g, *seam)] if ticks else [(g, [red0, red], [-0.28], 0.0)]
    m, v = orb(a, cx, cy, r, ramp, cuts, marks=marks, glint=None, line=line, w=w, m=m, n=n, **kw)
    a.tone(st & m, v, [red0, red], [-0.28], 0.0)
    return m


def pool(a, cx, cy, r, ramp=("night", "plum", "violet"), cuts=(-0.66, -0.1), kind="solid", spot=None, num=None, axis=(0.3, -0.9, 0.3), line="black", w=1,
         rim=None, digit="black", **kw):
    """Polished ivory: solid, stripe (white caps round `axis`) or cue. spot
    (x, y, size): the white number disc, seen from where it faces."""
    marks = []
    if kind == "stripe":
        ax = B._unit(np.array(axis, float))
        n = L.ball(cx, cy, r)
        marks.append((np.abs(n @ ax) > 0.50, *WHITE))
    if spot:
        sx, sy, sr = spot
        f = max(math.sqrt(max(1 - sx * sx - sy * sy, 0.02)), 0.35)
        marks.append((T.ell(cx + sx * r, cy + sy * r, sr * r * f, sr * r, math.degrees(math.atan2(sy, sx))), *WHITE))
    if kind == "cue":
        ramp, cuts = WHITE
    m, v = orb(a, cx, cy, r, list(ramp), list(cuts), marks=marks, glint=None, line=line, w=w, rim=rim, **kw)
    if num == "8":
        k = max(int(round(spot[2] * r * 0.95)), 3)
        B._eight(a, cx + spot[0] * r, cy + spot[1] * r, k, digit)
    if kind != "cue":
        shine(a, cx, cy, r, m)
    return m


def bowling(a, cx, cy, r, ramp=("night", "plum", "hot"), cuts=(-0.62, -0.02), at=(0.10, -0.30), turn=0.0, line="black", w=1, rim=None, lipc="hot", **kw):
    """Lacquer: a deep even colour, a hard glint, three drilled holes with
    their far walls lit."""
    m, v = orb(a, cx, cy, r, list(ramp), list(cuts), glint=None, line=line, w=w, rim=rim, **kw)
    t = math.radians(turn)
    d = max(2, round(r * 0.20))
    for x, y in ((-0.17, -0.10), (0.17, -0.13), (0.03, 0.22)):
        X, Y = x * math.cos(t) - y * math.sin(t), x * math.sin(t) + y * math.cos(t)
        x0, y0 = math.floor(cx + (at[0] + X) * r - d / 2 + 0.5), math.floor(cy + (at[1] + Y) * r - d / 2 + 0.5)
        h = T.ell(x0 + d / 2, y0 + d / 2, d / 2)
        a.put(h & m, "black")
        if d >= 4:                                     # its far wall, lit
            a.put(h & ~T.shift(h, -1, -1) & m, "plum")
        a.put(T.shift(h, 1, 1) & ~h & m & (v > -0.2), lipc)
    shine(a, cx, cy, r, m)
    return m


def golf(a, cx, cy, r, turn=(20, 10, 30), line="black", w=1, soft=0.0, glare=0.84, **kw):
    """Enamel with dents, on a real ball's net but a third as many: each a
    round hollow a step darker than the skin, its far lip in the light, thinner
    towards the edge; none in the lamp's glare. A small ball's are three dark
    pixels and a lit one, a very small one's a few plain dots."""
    cx, cy, r = fit(cx, cy, r)
    m, v = orb(a, cx, cy, r, *WHITE, glint=None, line=line, w=w, soft=soft, **kw)
    ramp, cuts = WHITE
    big, skin = r >= 18, T.erode(m, 1)
    half = max(round(r * 0.178), 4) / 2 if big else 1.0
    for d in B.net(*((2, 2) if big else (3, 0) if r >= 13 else (2, 1) if r >= 10 else (2, 0))) @ B.rot(turn).T:
        lit = d @ L.KEY
        if d[2] < 0.5 or not -0.5 < lit < glare:
            continue
        ex, ey = d[0] / max(math.hypot(d[0], d[1]), 1e-9), d[1] / max(math.hypot(d[0], d[1]), 1e-9)      # which way it leans
        wide, tall = (max(2, round(2 * half * math.hypot(d[2] * p, q))) for p, q in ((ex, ey), (ey, ex)))
        x, y = (math.floor(c + r * k - n / 2 + 0.5) + n / 2 for c, k, n in ((cx, d[0], wide), (cy, d[1], tall)))
        dx, dy = L.X - x, L.Y - y
        if big:
            dent = ((dx * ex + dy * ey) / (half * d[2])) ** 2 + ((dy * ex - dx * ey) / half) ** 2 <= 1.0
            lip = T.shift(dent, 1, 1) & ~dent
        else:
            dent = (np.abs(dx) < 1) & (np.abs(dy) < 1)
            lip = dent & (dx > 0) & (dy > 0) & (r >= 13)
            dent = dent & ~lip
        i = sum(lit >= c for c in cuts)
        a.put(dent & skin, ramp[max(i - 1, 1)])
        if i < 4:
            a.put(lip & skin, ramp[i + 1])
        a.patterns |= dent | lip
    return m


def football(a, cx, cy, Lh, H, ang=-28, ramp=("night", "brown0", "brown", "tan"), cuts=(-0.60, -0.02, 0.80), bands=True, line="black", w=1, soft=None, sheen=False):
    """Pebbled leather in two halves: a lemon turned about its own length,
    two painted bands, the long seam. Lh, H: half its length and height.
    sheen: the lightest colour only as a checker, never flat."""
    prof = [(y * Lh, (1 - abs(y) ** 1.95) ** 1.02 * H) for y in np.linspace(-1, 1, 41)]
    m, n, along_, u = L.lathe(cx, cy, ang + 90, prof, smooth=False)
    v = L.lit(n)
    s, least = _soft(H)
    s = s if soft is None else soft
    if line:
        a.line_round(m, line, None, w)
    a.tone(m, np.minimum(v, cuts[-1]) if sheen else v, list(ramp), list(cuts), s, least=least)
    if bands:
        for sg in (-1, 1):
            y = along_ / Lh * sg
            k = 0.60 + 0.07 * (1 - u * u)
            a.tone(m & (y > k) & (y < k + 0.14), v, *WHITE, _soft(H)[0], least=2)
    return m, n, along_ / Lh, u


PIN = [(0.5 - t, w) for t, w in reversed(B.PIN)]


def pin(a, cx, cy, h, ang, line="black", w=1, band="hot", band0="plum", soft=None, cuts=None):
    """A maple pin in white lacquer, turned; two painted rings at its neck."""
    m, n, y, u = L.lathe(cx, cy, ang, [(t * h, r * h) for t, r in PIN], n=6)
    v = L.lit(n)
    ramp = WHITE[0]
    s, least = ((0.15, 2) if h > 36 else (0.0, 1)) if soft is None else (soft, 2)
    if line:
        a.line_round(m, line, None, w)
    a.tone(m, v, ramp, WHITE[1] if cuts is None else cuts, s, least=least)
    bow = 0.030 * (1 - u * u)                          # a ring on something round bows
    for t in (0.625, 0.735):
        k = 0.5 - t + bow
        a.tone(m & (y / h > k - 0.030) & (y / h < k + 0.030), v, [band0, band], [-0.22], 0.0)
    return m, n, y / h, u


# ---- what moves ---------------------------------------------------------------------

def along(pts):
    """A path's own frame: how far along it each pixel is (0..1), how far off
    to its side (pixels), and its distance from it."""
    p = np.array(T.curve(pts, n=16) if len(pts) > 2 else [np.array(pts[0], float) + (np.array(pts[1], float) - pts[0]) * k for k in np.linspace(0, 1, 40)], float)
    seg = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
    Q = np.stack([L.X, L.Y], -1).reshape(-1, 2)
    best, t, u = np.full(len(Q), 1e9), np.zeros(len(Q)), np.zeros(len(Q))
    for i in range(len(p) - 1):
        d = p[i + 1] - p[i]
        ln = max(np.hypot(*d), 1e-9)
        k = np.clip(((Q - p[i]) @ d) / ln ** 2, 0, 1)
        off = Q - p[i] - k[:, None] * d
        dist = np.hypot(off[:, 0], off[:, 1])
        s = dist < best
        best = np.where(s, dist, best)
        t = np.where(s, (seg[i] + k * ln) / seg[-1], t)
        u = np.where(s, (d[0] * off[:, 1] - d[1] * off[:, 0]) / ln, u)
    return t.reshape(T.N, T.N), u.reshape(T.N, T.N), best.reshape(T.N, T.N), seg[-1]


def _inside(m, go=None):
    """How many pixels inside m each of its pixels lies: from the nearest edge,
    or from where a line going `go` came in."""
    if go is None:
        y, x = np.nonzero(T.grow(m, 1) & ~m)
        d = np.sqrt((L.X[..., None] - x - 0.5) ** 2 + (L.Y[..., None] - y - 0.5) ** 2).min(-1)
        return np.where(m, d, 0.0)
    d = np.full((T.N, T.N), 99.0)
    for k in np.arange(26, -0.1, -0.5):
        x, y = (np.clip(np.floor(q - g * k).astype(int), 0, T.N - 1) for q, g in ((L.X, go[0]), (L.Y, go[1])))
        d[~m[y, x]] = k
    return np.where(m, d, 0.0)


def comet(a, pts, w, ramp=("plum", "hot", "gold", "cream"), cuts=(0.0, 0.23, 0.48, 0.70), strands=None, seed=0, power=0.85, tear=0.34, soft=0.030, edge=0.62,
          where=None, over=None, reach=11.0):
    """A ball's trail: fire, white hot only where it leaves the ball (the last
    point) and cooling down its length, drawn out into strands that let go one
    by one at the tail. w: its width at the ball; cuts: the heat at which each
    colour of the ramp begins; strands: how many lie side by side; tear: how
    unevenly they end. over: the ball, already painted: it flies in its fire,
    so the same strands run on over its edge, cooling and thinning out within
    some `reach` pixels."""
    t, u, dist, ln = along(pts)
    half = np.maximum(w / 2 * np.clip(t, 0, 1) ** power, 0.4)
    u = u / half
    strands = strands or max(w / 7.0, 2.0)                             # none thinner than the grid can draw
    z = (u + 1) / 2 * strands + 0.35 * np.sin(t * 5.0 + seed)          # which strand, and where across it
    k = np.floor(z)
    f = np.abs(z - k - 0.5) * 2                                        # 0 along its middle, 1 at its sides
    own = (np.sin(k * 2.4 + seed * 1.7 + 0.6) * 0.5 + 0.5)             # each strand's own length
    heat = 1.42 * t - 0.30 - edge * np.abs(u) ** 2.4 * (0.55 + 0.45 * t) + tear * (own - 0.45) * (1.15 - t) - 0.30 * f ** 2 * (1.10 - 0.75 * t)
    on = (dist <= half) & (np.abs(u) < 1.0) & (heat > cuts[0])
    on |= T.shift(on, 1, 0) & T.shift(on, -1, 0) & T.shift(on, 0, 1) & T.shift(on, 0, -1)          # no pinholes
    if where is not None:
        on = on & where
    if over is not None:
        body = T.grow(over, 1)                                         # the ball and its line
        p = np.array(T.curve(pts) if len(pts) > 2 else pts, float)
        go = (p[-1] - p[-2]) / np.hypot(*(p[-1] - p[-2]))
        cool = heat - _inside(body, go) / (reach * (0.55 + 0.75 * own)) * (0.75 + 1.6 * f ** 1.5)
        lap = on & body & (cool > cuts[1])
        for q in L.parts(body & ~over & on & ~lap):                    # no crumbs of the line between two strands
            if q.sum() < 4:
                lap |= q
        a.tone(lap, cool, list(ramp[1:]), list(cuts[2:len(ramp)]), soft, least=1, scrap=0)
        on = on & ~body
    a.tone(on, heat, list(ramp), list(cuts[1:len(ramp)]), soft, least=2)


def _blast(a, shape, ramp, shrink, where, over, reach):
    """An impact in its steps of heat: shape(k) is the whole of it drawn k
    times as big. over: what it goes off at, already painted: the same spikes
    run on over its edge and shrink away within some `reach` pixels."""
    far = np.full((T.N, T.N), 9.0)
    for k in np.linspace(1, 0.02, 50):
        far[shape(k)] = k                                              # how near its end a spike is here
    if over is not None:
        far += _inside(T.grow(over, 1)) / reach
    for c, k in zip(ramp, shrink):
        a.put(far <= k if where is None else (far <= k) & where, c)
    return far <= 1


def hit(a, cx, cy, spikes, inner=0.6, rot=0.0, ramp=("hot", "gold", "cream"), shrink=(1.0, 0.74, 0.47), where=None, over=None, reach=6.0):
    """An impact: a star of uneven spikes in hot steps (_blast)."""
    return _blast(a, lambda k: T.burst(cx, cy, [q * k for q in spikes], inner, rot), ramp, shrink, where, over, reach)


def spray(a, cx, cy, spikes, ramp=("hot", "gold", "cream"), shrink=(1.0, 0.74, 0.46), where=None, over=None, reach=6.0):
    """An impact between two things: spikes of light out of where they touch
    (_blast). spikes: (degrees clockwise from up, length, half its width at the root)."""
    def shape(k):
        m, o = np.zeros((T.N, T.N), bool), np.array([cx, cy], float)
        for ang, ln, w in spikes:
            t = math.radians(ang - 90)
            d, q = np.array([math.cos(t), math.sin(t)]) * ln * k, np.array([-math.sin(t), math.cos(t)]) * w * k
            m |= T.poly([tuple(o - q), tuple(o + d * 0.30 - q * 1.15), tuple(o + d), tuple(o + d * 0.30 + q * 1.15), tuple(o + q)])
        return m
    return _blast(a, shape, ramp, shrink, where, over, reach)


# ---- who they are -------------------------------------------------------------------

def on_ball(cx, cy, r, turn=(0, 0, 0), k=0.25):
    """Face coordinates (x right, y down, one unit from the middle to an eye)
    wrapped round a ball that looks where `turn` (yaw, pitch, roll) says; k:
    a unit, in radii (0.25 on a big ball, 0.4 on a small one)."""
    M = B.rot(turn)

    def at(x, y):
        v = M @ B._unit(np.array([x * k, y * k, math.sqrt(max(1 - (x * k) ** 2 - (y * k) ** 2, 0.05))]))
        return cx + v[0] * r, cy + v[1] * r
    return at


def face(a, at, k, mood="shock", where=None, ang=0.0, white="cream", open_=False, look=(0, 0)):
    """A small painted face, one hand for the whole cast: two dabs for eyes,
    a glint in each, a few strokes. at(x, y): face coordinates to the picture
    (the eyes are at x -1 and 1, y 0); k: pixels to a unit; mood: shock, grit,
    wince, happy, smug, cross, dizzy. open_: eyes with whites, for a face on
    something dark, the pupils `look` pixels off the middle."""
    w = max(1.5, k * 0.24)
    ink = lambda pts, a0=w, a1=None: a.put(_in(T.stroke([at(*q) for q in pts], a0, a1), where), "black")
    ex, ey = max(1.4, k * 0.29), max(2.2, k * 0.50)
    for sg in (-1, 1):
        if mood == "wince":
            ink([(sg * 1.45, -0.42), (sg * 0.60, 0.02), (sg * 1.45, 0.42)][:2], w * 0.8, w * 1.2)
            ink([(sg * 1.45, 0.42), (sg * 0.60, 0.02)], w * 0.8, w * 1.2)
            continue
        if mood == "dizzy":
            ink([(sg - 0.36, -0.36), (sg + 0.36, 0.36)])
            ink([(sg - 0.36, 0.36), (sg + 0.36, -0.36)])
            continue
        x, y = at(sg, 0)
        e = T.ell(x, y, ex, ey, ang)
        if open_:
            e = T.ell(x, y, ex * 1.35, ey * 1.05, ang)
            a.put(_in(T.rim(e, 1), where), "black")
            a.put(_in(e, where), white)
            a.put(_in(T.ell(x + look[0], y + look[1], max(1.1, ex * 0.62), max(1.5, ey * 0.55), ang) & e, where), "black")
        else:
            a.put(_in(e, where), "black")
        ys, xs = np.nonzero(e)
        wide = int(xs.max() - xs.min()) + 1
        g = T.box(int(xs.min()) + 1, int(ys.min()) + 1, 2 if wide >= 6 else 1, 2 if wide >= 4 else 1) & e
        if not open_:
            a.put(_in(g, where), white)
            a.glints |= g
        if mood in ("smug", "cross"):                  # a lid, level or bearing down
            lo, hi = (-0.08, -0.08) if mood == "smug" else (-0.55, 0.0) if sg < 0 else (0.0, -0.55)
            lid = T.poly([at(sg - 0.6, -1.2), at(sg + 0.6, -1.2), at(sg + 0.6, hi), at(sg - 0.6, lo)])
            a.put(_in(lid & e, where), "black")
        brow = {"shock": [(sg * 1.42, -0.88), (sg * 0.72, -1.22)], "grit": [(sg * 1.45, -1.02), (sg * 0.55, -0.72)], "cross": [(sg * 1.55, -1.05), (sg * 0.45, -0.52)],
                "smug": [(sg * 1.40, -0.80 - 0.2 * (sg > 0)), (sg * 0.60, -0.80 - 0.4 * (sg > 0))]}.get(mood)
        if brow:
            ink(brow, w * 0.8, w * 1.1)
    if mood == "shock":
        x, y = at(0, 1.45)
        o = T.ell(x, y, max(1.6, k * 0.30), max(2.0, k * 0.40), ang)
        a.put(_in(o, where), "black")
        a.put(_in(o & T.shift(o, 0, max(2, round(k * 0.42))), where), "hot")
    elif mood in ("grit", "cross"):
        m = T.poly([at(-0.95, 1.18), at(0.0, 1.02), at(0.95, 1.18), at(0.80, 1.86), at(0.0, 1.96), at(-0.80, 1.86)])
        a.put(_in(T.rim(m, 1), where), "black")
        a.put(_in(m, where), white)
        for x in (-0.42, 0.0, 0.42) if k >= 9 else (-0.27, 0.27):
            a.line([at(x, 0.95), at(x, 2.0)], "black", where=m)
    elif mood == "wince":
        ink([(-0.75, 1.50), (-0.35, 1.22), (0.0, 1.50), (0.40, 1.22), (0.75, 1.42)], w * 0.8)
    elif mood == "happy":
        m = T.poly(T.curve([at(-0.95, 0.85), at(-0.5, 1.05), at(0, 1.12), at(0.5, 1.05), at(0.95, 0.85)]) + T.curve([at(0.75, 1.40), at(0, 1.85), at(-0.75, 1.40)]))
        a.put(_in(m, where), "black")
        a.put(_in(T.ell(*at(0.05, 1.70), k * 0.42, k * 0.26) & m, where), "hot")
    elif mood == "smug":
        ink([(-0.55, 1.30), (0.20, 1.42), (0.90, 1.05)], w * 0.7, w * 1.1)
    elif mood == "dizzy":
        o = T.ell(*at(0, 1.30), k * 0.26, k * 0.30)
        a.put(_in(o, where), "black")


def _in(m, where):
    return m if where is None else m & where


# ---- where they play ----------------------------------------------------------------

def person(x, y, k=1.0):
    """Somebody in a stand, from the chest up: the head's middle at (x, y)."""
    return T.ell(x, y, 2.3 * k, 2.7 * k) | T.ell(x, y + 6.0 * k, 3.7 * k, 3.2 * k) | T.box(round(x - 3.6 * k), round(y + 6 * k), round(7.2 * k), 6)


def crowd(a, m, y0, y1, step=8, seed=0, far="night", near="plum", mid=None, slope=0.0, up=2):
    """A stand full of people in the dark: rows of heads and shoulders, every
    one with the dark round him, the back `up` rows sinking into it (`mid`: a
    colour between the two for them; without one they are half there)."""
    a.put(m, far)
    for j, y in enumerate(range(y0, y1, step)):
        for i in range(-3, 21):
            x = i * 8.2 + (j % 2) * 4.1 + ((i * 7 + j * 5 + seed) % 3 - 1) * 0.6
            h = y + x * slope + ((i * 5 + j * 3 + seed) % 3 - 1) * 0.9
            p = person(x, h)
            a.put(T.rim(p, 1) & m, far)
            p = p & m & (L.Y < h + 8.5)
            if j >= up:
                a.put(p, near)
            elif mid:
                a.put(p, mid)
            else:
                a.put(p, far)
                q = p & ((T.XX + T.YY) % 2 == 0) if j == up - 1 else p & (T.XX % 2 == 0) & (T.YY % 2 == 0)
                a.put(q, near)
                a.patterns |= p
