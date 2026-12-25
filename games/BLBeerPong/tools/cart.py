"""Beer Pong's cover: right in the cup.

    python tools/cart.py [out.png]      writes docs/cart.png

The rack of ten on the violet table, seen over its corner cup. The ball drops
into that one and the beer goes up round it, highest the way the ball was
going, with drops flying off its tips; the nine behind stand calm, full, and
throw long shadows. Lit from the top left (docs/style-guide.md, "Covers and
the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

# The nine behind, back row first: the rim's middle and half size, how far down
# the foot is, how deep the beer stands. The last of a row shows its red side.
RACK = [[(40.5, 42.5, 12.5, 3.5, 17, 2), (64, 45, 13, 5, 18, 3), (89.5, 49.5, 13.5, 5.5, 19, 3), (119, 55, 15, 6, 20, 4)],
        [(40.5, 53, 12.5, 6, 20, 3), (68, 58, 15, 7, 21, 4), (99, 64, 16, 8, 23, 4)],
        [(45, 67, 15, 7, 24, 4), (74, 75, 18, 9, 25, 5)]]
FRONT = (39, 89, 21, 11, 26, 4)

# The splash, from the middle of the front cup: the tips of its far and its near
# wall, left to right (the outer two are shared), and how far each scoop
# between two tips sags; no two tips are alike, or it is a crown. The drops:
# where, how big, and which way they fly (90 is up).
FAR = [(-28, -17), (-17, -27), (10, -36), (25, -45), (36, -24)], [-16, -17, -23, -20]
NEAR = [(-28, -17), (-12, -13), (13, -12), (36, -24)], [-9, -9, -13]
DROPS = [(-31, -32, 3.8, 135), (40, -46, 4, 48), (51, -31, 3.6, 22)]

# by hand: the foam running over
FOAM = ["################",
        ".##############.",
        "..############..",
        "...####..#####..",
        "...####..####o..",
        "..######..##o...",
        "..#####o........",
        "..#####o........",
        "..#####o........",
        "...###o........."]
PLASTIC = (["night", "wine", "red", "hot"], [-0.36, 0.20, 0.699])
BEER = (["wine", "amber", "gold", "cream"], [0.18, 0.52, 0.93])


def table(a):
    """Lacquer: a pool of light round the front cup, the far edge lit, the
    corners in the dark."""
    top = T.YY >= 35
    g = 1.10 - np.hypot((L.X - 30) / 108, (L.Y - 76) / 66)
    a.tone(top, g + 0.03 * L.noise(4, 5, 7, 1), ["night", "plum", "table", "violet"], [-0.02, 0.22, 0.80], [0.09, 0.09, 0.12], q=4)
    a.put(T.YY == 35, "violet")
    a.put((T.YY == 35) & (np.abs(L.X - 44) < 26), "lilac")
    a.put(T.YY == 36, "night")


def shadow(a, x, y, rx, ry, h, deep):
    """A cup's long shadow on the table, away to the right."""
    u, v, r = x + rx * 1.7, y + h + rx * 0.48, ry * 0.9
    a.put(T.poly([(x, y + h - r), (u, v - r), (u, v + r), (x, y + h + r)]) | T.ell(u, v, rx * 0.9, r), "night")


def cup(a, x, y, rx, ry, h, deep):
    """A plastic cup of beer: its side turned to the light, two moulded
    rings round it, the wall's shadow on the beer. Returns its rim and the hole in it."""
    foot = rx - h / 4
    m = T.poly([(x - rx, y), (x + rx, y), (x + foot, y + h), (x - foot, y + h)]) | T.ell(x, y + h, foot, ry * 0.75) | T.ell(x, y, rx, ry)
    a.put(T.rim(m, 1), "black")
    half = np.maximum(rx - np.clip(L.Y - y, 0, h) / 4, 1)
    u = np.clip((L.X - x) / half, -0.999, 0.999)
    z = np.sqrt(1 - u * u)
    v = L.lit(np.stack([u, np.full_like(u, 0.12), z], -1))
    big = rx > 17
    a.tone(m, v, *PLASTIC, [0.0, 0.16, 0.02] if big else [0.0, 0.0, 0.0], least=2)
    for t in (0.36, 0.72):                                      # the rings: a groove, its lower lip lit
        k = L.Y - y - ry * 0.88 * z - h * t
        a.put(m & (np.abs(k) < 0.5) & (u < 0.86), "wine")
        if big:
            a.put(m & (np.abs(k - 1) < 0.5) & (u > -0.86) & (u < 0.25), "hot")
    lip, hole = T.ell(x, y, rx, ry), T.ell(x, y - 0.5, rx - 1.8, ry - 1.4)
    a.put(T.rim(lip, 1) & m, "wine")
    a.put(lip, "cream")
    a.put(lip & (L.X > x + rx * 0.35) & (L.Y > y), "lilac")
    a.put(hole, "wine")
    a.put(hole & (L.X > x + rx * 0.30) & (L.Y < y + ry * 0.2), "red")       # the inside of the far wall, lit
    beer = hole & T.shift(hole, 0, deep)
    b = 0.62 + 0.30 * (L.X - x) / rx * -0.4 + 0.34 * (L.Y - y) / ry
    a.tone(beer, b - 0.5 * (beer & ~T.shift(beer, 0, 1 if ry < 6 else 2)), *BEER, [0.0, 0.10, 0.0], least=2)
    if ry > 4:                                                  # froth along the near wall
        froth = beer & ~T.shift(beer, 0, -1) & (np.abs(L.X - x + 2) < rx * 0.62)
        a.put(froth, "cream")
    return lip, hole


def bend(p, c, q, n=8):
    """From p to q, bent towards c."""
    return [((1 - t) ** 2 * p[0] + 2 * t * (1 - t) * c[0] + t * t * q[0],
             (1 - t) ** 2 * p[1] + 2 * t * (1 - t) * c[1] + t * t * q[1]) for t in (i / n for i in range(n + 1))]


def scoop(p, q, low, n=16):
    """From tip to tip, sagging to `low`: a deep U, so both tips stay sharp."""
    d, c = 0.28 * (q[0] - p[0]), (8 * low - p[1] - q[1]) / 6
    return [((1 - t) ** 3 * p[0] + 3 * t * (1 - t) ** 2 * (p[0] + d) + 3 * t * t * (1 - t) * (q[0] - d) + t ** 3 * q[0],
             (1 - t) ** 3 * p[1] + 3 * t * (1 - t) * c + t ** 3 * q[1]) for t in (i / n for i in range(n + 1))]


def sheet(x, y, tips, lows):
    """One wall of the splash, standing in the cup at x, y."""
    pts = bend((-18, 0), (-25, -4), tips[0])
    for p, q, low in zip(tips, tips[1:], lows):
        pts += scoop(p, q, low)
    return T.poly([(x + u, y + v) for u, v in pts + bend(tips[-1], (26, -4), (18, 0))])


def drop(a, x, y, r, way):
    """A drop, its tail pointing back at the cup: light comes in at the top
    left and gathers at the far side."""
    u, v = np.cos(np.radians(way)), -np.sin(np.radians(way))
    m = T.ell(x, y, r) | T.poly([(x - v * r * 0.95, y + u * r * 0.95), (x - u * r * 2.2, y - v * r * 2.2), (x + v * r * 0.95, y - u * r * 0.95)])
    a.put(T.rim(m, 1), "black")
    a.tone(m, L.lit(L.ball(x, y, r * 1.1)), ["amber", "gold"], [0.10], 0.0)
    a.put(P.crescent(x, y, r, 1.1, 50, 50) & T.ell(x, y, r - 1), "gold")
    a.put(T.box(round(x - r * 0.6), round(y - r * 0.6), 2, 2), "cream")


def splash(a, far, near, hole, x, y):
    """Two walls of beer: the far one in the ball's shade, the near one thin
    enough at its top for the light to come through."""
    a.put(T.rim(far | near, 1), "black")
    f = L.lit(L.inflate(far, 1.3)) - 0.030 * (L.Y - y + 30)
    a.tone(far, f, ["wine", "amber", "gold", "cream"], [-0.50, 0.18, 0.80], [0.10, 0.14, 0.05], least=2)
    a.put(T.ell(x, y - 6, 20, 9) & far, "amber")
    return f


def draw():
    a = L.Art({"lilac": "#B9A4E8", "wine": "#8E0F3C", "amber": "#FF9A3C", "table": "#5A32C8"})
    a.fill("night")
    table(a)
    for c in RACK[0] + RACK[1] + RACK[2] + [FRONT]:
        shadow(a, *c)
    for row in RACK:
        for c in row:
            cup(a, *c)
    lip, hole = cup(a, *FRONT)
    foam = T.text(FOAM, 31, 99, "#o")
    a.put(T.rim(foam, 1) & ~lip & (T.YY > 99), "wine")
    a.tone(foam, L.lit(L.inflate(foam)), ["violet", "lilac", "cream"], [-0.52, 0.06], 0.0)

    # the drops, then the splash with the ball dropping in between its two walls
    x, y = FRONT[:2]
    for u, v, r, way in DROPS:
        drop(a, x + u, y + v, r, way)
    far, near = sheet(x, y, *FAR), sheet(x, y, *NEAR) | (hole & (T.YY >= y))
    splash(a, far, near, hole, x, y)
    m, _ = P.orb(a, 39, 73, 9, *P.WHITE, glint=None, rim=("amber", 1.6, 80, 70))
    P.comet(a, [(12, 38), (24, 46), (34, 59), (39, 73)], 16, ("violet", "mint1", "mint2"), over=m, reach=4)
    a.put(T.rim(near) & (T.shift(far, 0, 1) | T.ell(39, 73, 11)), "black")
    n = L.lit(L.inflate(near, 1.2)) + 0.022 * (y - L.Y)
    a.tone(near, n, ["wine", "amber", "gold", "cream"], [-0.44, 0.10, 0.90], [0.08, 0.16, 0.05], least=2)
    a.put(near & ~T.shift(near, 0, 2) & (T.YY < y - 1), "cream")
    a.put(lip & ~hole & (T.YY >= y), "cream")
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
