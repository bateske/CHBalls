"""Skee-Ball's cover: off the hop.

    python tools/cart.py [out.png]      writes docs/cart.png

The whole alley as one solid (tools/sdcard/art/src/solid.py), seen from beside
the player: lacquered boards, the cream hop, the leaning board with its hoops
and the three small holes above them, a string of lamps along each wall. The
ball has jumped off the hop, straight for the middle
(docs/style-guide.md, "Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import solid as S  # noqa: E402
import toon as T  # noqa: E402
from artkit import render3d as R  # noqa: E402

# The alley in its own measure: x across (the lane is 2 wide), y up, z toward
# the player with the lane's end at 0. The board's foot, its height, its lean.
FOOT, HIGH, LEAN = (0.05, -1.15), 2.62, 42
NEAR = 4.0                                              # where the lane runs out of the picture
TOP = FOOT[0] + HIGH * np.cos(np.radians(LEAN)), FOOT[1] - HIGH * np.sin(np.radians(LEAN))              # y, z
RAIL = [(-z, y) for z, y in ((NEAR, -0.6), (NEAR, 0.30), (-0.15, 0.30), (FOOT[1] + 0.35, 0.85), (TOP[1], TOP[0] + 0.08), (TOP[1], -0.6))]      # a wall, from the side
CAM = R.Camera((2.5, 3.9, 4.8), (0, 0.9, -0.85), fov=36.9, up=(-0.176, 1, 0), shift=(15, 21))
LANE, HOP, WALL, FACE, BIG, MID, LAMP = range(7)
PAINT = {LANE: (["plum", "rust", "orange", "cream"], [-0.30, 0.22, 1.02]),
         HOP: (["violet", "lilac", "cream"], [-0.10, 0.52]),
         WALL: (["night", "plum", "violet", "lilac"], [-0.52, 0.30, 0.93]),
         FACE: (["night", "violet0", "violet"], [-0.05, 0.92]),
         BIG: (["plum", "hot"], [0.30]),
         MID: (["plum", "rust", "orange", "gold"], [-0.60, 0.05, 0.46]),
         LAMP: (["orange", "gold", "cream"], [0.0, 0.62])}
HOOPS = [(0.98, 0.89, 0.20, 0.20, BIG), (1.05, 0.52, 0.165, 0.16, MID)]      # up the board, radius, rim, how tall
HOLES = (-0.68, 0.0, 0.68)
BALL = (47, 82, 15)


def on_board(node, x=0.0, up=0.0, out=0.0):
    """Something built facing us, put on the leaning board."""
    c, s = np.cos(np.radians(LEAN)), np.sin(np.radians(LEAN))
    return R.xf(node, (x, FOOT[0] + up * c + out * s, FOOT[1] - up * s + out * c), R.rot_x(-LEAN))


def alley():
    p, top = R.prim, TOP
    wall = R.extrude(S.poly2d(RAIL), 0.07)                                                               # its length along x
    parts = [R.xf(p(wall, WALL), (sx * 1.07, 0, 0), R.rot_y(90)) for sx in (-1, 1)]
    parts.append(R.xf(p(R.box((1.0, 0.1, NEAR / 2)), LANE), (0, -0.1, NEAR / 2)))
    hop = R.Sub(R.xf(p(R.box((1.0, 0.18, 0.31)), HOP), (0, 0.16, -0.30)), R.xf(p(R.cylinder(0.80, 1.5), HOP), (0, 0.80, 0.02), R.rot_z(90)))
    parts.append(hop)
    parts.append(on_board(p(R.box((1.0, HIGH / 2, 0.04)), FACE), up=HIGH / 2, out=-0.04))
    for up, r, rim, tall, m in HOOPS:
        parts.append(on_board(R.xf(p(R.torus(r - rim / 2, rim / 2), m), rot=R.rot_x(90)), up=up, out=tall / 2))
    for sx in (-1, 1):                                                                                   # lamps up both walls
        for k in np.linspace(0.06, 0.94, 6):
            z, y = FOOT[1] + 0.35 + k * (top[1] - FOOT[1] - 0.35), 0.85 + k * (top[0] + 0.08 - 0.85)
            parts.append(R.xf(p(R.sphere(0.062), LAMP), (sx * 1.07, y + 0.05, z)))
    return R.U(*parts)


def at(x, up, out=0.04):
    """A point of the leaning board on the picture."""
    c, sn = np.cos(np.radians(LEAN)), np.sin(np.radians(LEAN))
    return CAM.project((x, FOOT[0] + up * c + out * sn, FOOT[1] - up * sn + out * c))[:2]


def draw():
    a = L.Art({"lilac": "#B9A4E8", "orange": "#FF9A3C", "rust": "#B4481E", "violet0": "#4F27A6"})
    a.fill("night")
    a.step(T.box(1, 1, 126, 126), 4.2 - np.hypot(L.X - 80, L.Y - 76) / 13.5, {"night": "plum"}, q=4)
    s = S.trace(alley(), CAM, ss=3, ao=0.5)
    a.put(T.rim(s.on, 1), "black")
    y, z = s.p[..., 1], s.p[..., 2]
    light = np.where(s.where(HOP), 0.26 + y * 2.4 + 0.08 * (L.X - 70) / 40,                  # the hop curls up into the lamp
                     np.where(s.where(LANE), 0.62 + 0.55 * np.exp(-z / 0.22) - 0.10 * z, s.v))      # and stands in the boards' lacquer
    for k, (ramp, cuts) in PAINT.items():
        a.tone(s.where(k), light, ramp, cuts, 0.13 if k == LANE else 0.0, least=2)
    side = s.where(WALL) & (s.p[..., 0] > 1.13)
    edge = [CAM.project((1.14, y_ - 0.20, -x_))[:2] for x_, y_ in RAIL[1:5]]
    a.put(T.stroke(edge, 1.8, smooth=False, cap=False) & side, "hot")                      # the cabinet's stripe
    s.lines(a, jump=0.10, where=~s.where(WALL, LANE))
    s.lines(a, jump=0.45, where=s.where(WALL, LANE))
    for x in np.linspace(-1, 1, 6)[1:-1]:                              # the boards
        a.line([CAM.project((x, 0, z))[:2] for z in (0.02, NEAR)], "rust", where=s.where(LANE))
    # inside the hoops it is dark, darker under the edge that stands towards the lamp; the hole in the middle of them
    c, sn = np.cos(np.radians(LEAN)), np.sin(np.radians(LEAN))
    up = (s.p[..., 1] - FOOT[0]) * c - (s.p[..., 2] - FOOT[1]) * sn
    x = s.p[..., 0]
    f = s.where(FACE)
    for hu, r, floor, under in ((0.98, 0.80, "plum", "night"), (1.05, 0.42, "night", "black")):
        m = f & (np.hypot(x, up - hu) < r)
        a.put(m, floor)
        a.put(m & ~T.shift(T.dilate(m, 1), 4, 4), under)
    # the lamp along the hoops' near edge
    for hu, r, k in ((0.98, 0.79, BIG), (1.05, 0.44, MID)):
        arc = [at(-r * np.cos(np.radians(t)), hu + r * np.sin(np.radians(t)), 0.21) for t in np.linspace(12, 58, 9)]
        a.put(T.stroke(arc, 1.5, smooth=False, cap=False) & s.where(k), "cream")
    # the holes, the middle one enamel, the three small ones brass, lit from the top left
    for x, up, ramp in [(0, 1.08, ["violet", "lilac", "cream", "cream"])] + [(h, 2.26, ["rust", "orange", "gold", "cream"]) for h in HOLES]:
        x, y = (int(v) + 0.5 for v in at(x, up))
        rim = P.disc(x, y, 4.6)
        a.put(T.rim(rim, 1), "black")
        a.tone(rim, L.lit(L.ball(x, y, 4.6)), ramp, [0.02, 0.36, 0.90], 0.0)
        a.put(P.disc(x, y, 2.6), "black")
    # the ball in the air, its shadow on the hop
    P.shade(a, T.ell(68, 108, 12, 4.5, 14) & s.where(HOP, LANE), {"cream": "lilac", "lilac": "violet", "violet": "plum", "orange": "rust", "rust": "plum"})
    m, _ = P.orb(a, *BALL, *P.WHITE, rim=("violet", 1.6, 60, 60))
    P.comet(a, [(4, 132), (20, 118), (34, 102), BALL[:2]], 24, ramp=("mint1", "mint2"), cuts=(0.12, 0.46), over=m, reach=7)
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
