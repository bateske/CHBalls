"""Foosball's cover: the kick.

    python tools/cart.py [out.png]      writes docs/cart.png

One table football man on his rod, swung up into the ball. He, the rod and
the table round him are real solids (tools/sdcard/art/src/solid.py), so the
rod runs off to its bushing in the far wall, his shadow lies on the pitch and
the swing is a circle about the rod; the colours, the painted face and the
kit are drawn by hand (docs/style-guide.md, "Covers and the game menu").
"""
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import pieces as Q  # noqa: E402
import props as P  # noqa: E402
import solid as S  # noqa: E402
import toon as T  # noqa: E402
from artkit import render3d as R  # noqa: E402

SWING = -44                             # how far the man is turned about his rod
TURN = R.rot_x(SWING)
NOD = 34                                # and his head against that: he keeps his eye on the ball
FLOOR = -2.7
WALL, RAIL, GOAL = 20, 21, 22
PAINT = {WALL: (["night", "plum"], [0.34]),
         RAIL: (["plum", "violet", "lilac"], [0.05, 0.93]),
         GOAL: (["black"], [])}


RING = (["plum", "hot", "cream"], [0.02, 0.94])                          # his rubber rings, in the team's colour
FIRE = ("plum", "hot", "skin0", "cream")


def camera():
    a, e, d = math.radians(-36), math.radians(19), 7.0
    x, y, z = 0.42, -0.20, 0.95
    return R.Camera((math.sin(a) * d * math.cos(e) + x, math.sin(e) * d + y, math.cos(a) * d * math.cos(e) + z), (x, y, z), fov=46, shift=(2, 19))


def table():
    """The far wall, the end wall with the goal in it, their rails."""
    p, h = R.prim, 0.55
    m, k = (h + FLOOR) / 2, (h - FLOOR) / 2
    walls = R.U(R.xf(p(R.box((0.3, k, 14)), WALL), (5.6, m, 0)), R.xf(p(R.box((5.6, k, 0.3)), WALL), (0, m, -7.6)))
    slot = R.xf(p(R.box((1.7, 0.85, 0.6)), GOAL), (0, FLOOR + 0.85, -7.5))
    return R.U(R.Sub(walls, slot), R.xf(p(R.box((0.5, 0.12, 14)), RAIL), (5.75, h + 0.1, 0)), R.xf(p(R.box((5.3, 0.12, 0.5)), RAIL), (0, h + 0.1, -7.75)))


BALL = (106, 104, 16)                   # on the picture: where, how big


def pitch(a, cam, figure):
    """The printed pitch: the light pooled where the ball is struck, the lines, the shadows on it."""
    dark, at, ok = S.floor_shadow(figure, cam, FLOOR)
    x, z = at[..., 0], at[..., 2]
    m = ok & (x < 5.3) & (z > -7.3) & (T.YY > 34) & ~((T.XX > 60) & (T.YY < 104))
    a.put(m, "grass")
    far = np.hypot(x - 0.4, z - 1.6)
    box = (np.abs(z + 1.2) < 0.10) & (np.abs(x) < 3.2) | (np.abs(np.abs(x) - 3.1) < 0.10) & (z < -1.2)
    ring = np.abs(np.hypot(x, z - 3.6) - 2.4) < 0.10
    a.put(m & (ring | box | (np.abs(z - 3.6) < 0.10)), "cream")
    chain = {"grass": "grass0", "grass0": "night", "cream": "lilac", "lilac": "violet"}
    a.step(m, np.clip((far - 4.4) / 1.6, 0, 1.75), chain, q=4)
    a.cast(m & (dark > 0.5), chain)


def face(a, cam):
    """Two brush strokes for the brows, two dabs for the eyes, a moustache."""
    at = Q.on_head(cam, SWING, NOD)
    key = {"k": "black", "c": "cream", "o": "skin0"}
    x, y = at(-0.24, 0.50, 0.56)
    a.stamp(x - 4, y - 5, ["kkk....", "kkkkk..", "..kkkkk", ".......", "..ckk..", "..kkk..", "..kkk..", "..ooo.."], key)
    x, y = at(0.24, 0.50, 0.56)
    a.stamp(x - 2, y - 5, ["....kk", "..kkkk", "kkkk..", "......", ".ckk..", ".kkk..", ".kkk..", "......"], key)
    x, y = at(0, 0.24, 0.62)
    a.stamp(x - 6, y - 1, ["....kk.kkk..", "k.kkkkkkkkkk", "kkkkk...kkkk", ".kk........."], key)      # the moustache, the one he wears on the folder


def beads(a, cam):
    """The score: beads on their wire along the far rail, two pushed across."""
    at = lambda z: cam.project((5.2, 1.02, z))
    a.line([at(-6.6), at(1.4)], "lilac")
    for i in range(8):
        z = -5.9 + i * 0.62 + (1.3 if i > 5 else 0)
        x, y = at(z)[:2]
        P.orb(a, x, y, 2.6 + 0.10 * i, ["plum", "hot", "cream"], [-0.15, 0.80], glint=None)


def draw():
    a = L.Art({"skin": "#FFB878", "skin0": "#E0703C", "lilac": "#B9A4E8", "grass": "#1F9E48", "grass0": "#12663A"},
              without=("gold",))                                               # the fire burns in his skin's own oranges
    a.fill("night")
    cam, figure = camera(), R.U(Q.man(SWING, NOD), Q.rod(5.4, ((-1.40, 0.33, 0.20), (1.40, 0.33, 0.20)), ((5.2, 0.30, 0.10),)))
    pitch(a, cam, figure)
    s = S.trace(R.U(figure, table()), cam, ss=3, ao=0.4)
    for k in (WALL, RAIL, GOAL):
        a.tone(s.where(k), s.v, *PAINT[k], 0.0)
    s.lines(a, where=s.where(WALL, RAIL, GOAL) | ~s.on)
    beads(a, cam)

    # the swing: a circle about the rod, up to his heel
    arc = [cam.project(R.rot_x(t) @ np.array([0, -2.35, -0.30])) for t in np.linspace(38, SWING + 4, 8)]
    toe = TURN @ np.array([0.1, -2.12, 0.95])
    hx, hy = cam.project(toe)
    P.comet(a, arc, 15, FIRE)

    Q.steel(a, s)
    Q.paint(a, s, *Q.MAN, Q.BUSH, lift=0.16 * (s.where(Q.SKIN) & (T.YY < 62) & (T.XX < 55)))            # the lamp is kind to his face
    Q.kit(a, s, SWING)
    a.tone(s.where(Q.RUBBER), s.v, *RING, 0.0)
    fig = s.where(Q.ROD, Q.BUSH, *Q.MAN)
    a.put(T.rim(fig, 1), "black")
    s.lines(a, where=fig)
    face(a, cam)

    x, y, r = BALL
    a.cast(T.ell(x + 7, y + r + 1, r, 4.5) & (T.YY > y + 5) & ~T.grow(fig, 1), {"grass": "grass0", "grass0": "night"})
    m = P.soccer(a, *BALL, turn=(24, 32, 30))
    P.hit(a, hx + 6, hy - 6, [26, 34, 24, 32, 19, 26, 34, 24], 0.58, rot=10, ramp=("hot", "skin0", "skin", "cream"), shrink=(1.0, 0.80, 0.60, 0.42),
          where=(T.YY < 112) & ~T.grow(fig, 1), over=m)
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
