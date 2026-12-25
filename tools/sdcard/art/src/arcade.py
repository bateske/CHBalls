"""tools/sdcard/art/arcade.png: the ARCADE folder. `python tools/sdcard/covers.py`
redraws it.

The foot of a pinball table from the player's side: a big steel ball coming
down between the two flippers, a pop bumper lit up behind it and a corner of
a pachinko's brass pins. The table is a real one under the hall's lamp, and
what bends round the ball is that table, traced (solid.py; docs/style-guide.md,
"Covers and the game menu").
"""
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import solid as S  # noqa: E402
import toon as T  # noqa: E402
from artkit import render3d as R  # noqa: E402



def camera(up):
    """The player's eye, `up` degrees over the table."""
    e = math.radians(up)
    return R.Camera((0, 9.6 * math.sin(e), 9.6 * math.cos(e)), (0, 0, 0), fov=36.0, shift=(0, 26))


CAM, BALL = camera(50), (-0.02, 1.0, 0.05)
EYE, NEAR = camera(34), (-0.02, 1.0, 0.50)             # for its polish: lower, and the ball closer to the flippers, so that they fill it
BUMPER = (1.86, -1.05)
FLIPPERS = (((-2.42, 1.25), (-0.56, 1.98)), ((2.42, 1.25), (0.56, 1.98)))
PINS = [(-2.80, -1.55), (-2.15, -1.55), (-1.50, -1.55), (-2.48, -0.95), (-1.83, -0.95), (-2.15, -0.35)]
RUBBER, PLASTIC, BRASS, CAP, SKIRT, STALK, STEEL = range(7)
PAINT = {RUBBER: (["night", "plum", "hot", "cream"], [-0.45, 0.10, 0.96]),
         PLASTIC: (["board", "blue", "lilac", "cream"], [-0.30, 0.10, 0.42]),
         BRASS: (["plum", "orange", "gold", "cream"], [-0.30, 0.22, 0.90]),
         CAP: (["plum", "orange", "gold", "cream"], [-0.40, 0.20, 0.96]),
         SKIRT: (["night", "plum", "hot"], [-0.30, 0.22]),
         STALK: (["board", "blue", "lilac", "cream"], [-0.40, 0.05, 0.50])}


def bat(p, q, r0, r1):
    """A flipper from above: round at its pivot p, tapering to its tip q."""
    p, q = np.array(p, float), np.array(q, float)
    ln = np.hypot(*(q - p))
    u = (q - p) / ln
    b = (r0 - r1) / ln
    c = math.sqrt(1 - b * b)

    def f(x, y):
        d = np.stack([x, y], -1) - p
        along, off = d @ u, np.abs(d[:, 0] * -u[1] + d[:, 1] * u[0])
        k = off * -b + along * c
        return np.where(k < 0, np.hypot(off, along) - r0, np.where(k > c * ln, np.hypot(off, along - ln) - r1, off * c + along * b - r0))
    return f


def table(pins=PINS, ball=True):
    p = R.prim
    flat = lambda fn, h, y, m, rr=0.0: R.xf(p(R.extrude((lambda x, z: fn(x, z) + rr), h - rr) if not rr else (lambda q, g=R.extrude(lambda x, z: fn(x, z) + rr, h - rr): g(q) - rr), m), (0, y, 0), R.rot_x(90))
    # extrude runs along z; stood on end its y is the table's depth
    out = []
    for a, b in FLIPPERS:
        out += [flat(bat(a, b, 0.46, 0.25), 0.17, 0.30, RUBBER, 0.06), flat(bat(a, b, 0.33, 0.13), 0.20, 0.32, PLASTIC, 0.03)]
        out += [R.xf(p(R.sphere(0.20), BRASS), (a[0], 0.50, a[1]))]
    x, z = BUMPER
    out += [R.xf(p(R.cylinder(0.52, 0.45), STALK), (x, 0.45, z)), R.xf(p(R.cylinder(0.92, 0.13, 0.05), SKIRT), (x, 0.92, z)), R.xf(p(R.cylinder(0.84, 0.10, 0.06), CAP), (x, 1.06, z))]
    for x, z in pins:
        out += [R.xf(p(R.cylinder(0.07, 0.2), BRASS), (x, 0.2, z)), R.xf(p(R.sphere(0.21), BRASS), (x, 0.42, z))]
    if ball:
        out.append(R.xf(p(R.sphere(1.0), STEEL), BALL))
    return R.U(*out)


def star(s, m):
    """The hot star on the bumper's cap, lying flat on it."""
    x, z = s.p[..., 0] - BUMPER[0], s.p[..., 2] - BUMPER[1]
    t, r = np.arctan2(z, x) + math.pi / 2, np.hypot(x, z)
    k = np.abs((t / (2 * math.pi / 5) + 0.5) % 1 - 0.5) * 2                      # 0 at a point, 1 in a notch
    return m & (r < 0.60 * (1 - k) + 0.25 * k)


def steel(a, cx, cy, r, w=2):
    """The ball: an even black line, and in its polish the hall, dark overhead
    and brighter down to a hard horizon, the lamp, then the table with the two
    flippers bent along the ball's foot and its own shadow behind it."""
    m, (cx, cy, r) = P.disc(cx, cy, r), P.fit(cx, cy, r)
    a.put(P.disc(cx, cy, r + w), "black")
    s, lamp, key = S.mirror(table((), False), EYE, NEAR, 1.0, m)
    air, floor = s.where(-2), s.where(-1)
    a.tone(air, np.hypot((L.X - cx) / r * 0.6, (L.Y - cy) / r + 1), ["board", "blue", "lilac", "cream"], [0.24, 0.52, 1.08], 0.0, scrap=0)
    a.put(air & (lamp > 0.94), "cream")
    a.tone(floor, -np.hypot(s.p[..., 0], s.p[..., 2]), ["night", "board", "violet"], [-7.0, -3.0], 0.0, scrap=0)
    q = np.array(NEAR) - s.p
    a.put(floor & a.pic.where("violet") & ((q ** 2).sum(-1) - (q @ key) ** 2 < 1), "board")
    for k, c in ((RUBBER, "hot"), (PLASTIC, "cream"), (BRASS, "gold"), (CAP, "gold"), (SKIRT, "hot"), (STALK, "blue")):
        a.put(s.where(k), c)


def draw():
    a = L.Art({"lilac": "#C3C8FF", "blue": "#6E7CE0", "board": "#4527A0", "orange": "#E8701A"})
    a.fill("night")
    a.tone(T.box(1, 44, 126, 16), L.slope(0, 46, 0, 58), ["night", "plum"], [0.60], 0.35, q=4)
    scene = table()
    dark, at, ok = S.floor_shadow(scene, CAM, 0.0)
    m = ok & (at[..., 2] > -3.4)
    a.put(T.rim(m, 1), "black")
    a.put(m, "board")
    a.step(m, 1.45 * L.glow(74, 92, 54, 44), {"board": "violet"}, q=2)
    a.step(m, np.clip(1.5 * np.hypot((L.X - 66) / 82, (L.Y - 88) / 60) - 0.95, 0, 1), {"violet": "board", "board": "night"}, q=4)
    a.step(m & (dark > 0.5), np.ones((T.N, T.N)), {"violet": "board", "board": "night"})
    s = S.trace(scene, CAM, ss=3, ao=0.35)
    tip = 0.40 * np.clip((s.p[..., 2] - 1.25) / 0.7, 0, 1)                       # the lamp falls off along the flippers
    for k in PAINT:
        a.tone(s.where(k), s.v - (tip if k == PLASTIC else 0.0), *PAINT[k], 0.10 if k in (RUBBER, CAP, PLASTIC) else 0.0, least=2)
    a.tone(star(s, s.where(CAP)), s.v, ["plum", "hot"], [0.1], 0.0)
    a.put(T.rim(s.on, 1), "black")
    s.lines(a, jump=0.22)
    x, y = CAM.project(BALL)
    r = CAM.project((BALL[0] + 1, BALL[1], BALL[2]))[0] - x
    steel(a, x, y, r)
    a.sign(HERE / "word_arcade.txt", y=9)
    a.frame()
    return a


if __name__ == "__main__":
    print(T.save(draw(), HERE.parent / "arcade.png"))
