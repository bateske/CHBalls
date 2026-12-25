"""Hoops' cover: nothing but net.

    python tools/cart.py [out.png]      writes docs/cart.png

The ball hangs over the rim an instant before it drops through; behind it the
glass backboard with its target square, below it the net and the court far
down, the stand full and dark. Board, rim and bracket are
one real scene (tools/sdcard/art/src/solid.py) under the set's lamp, top left;
the ball is the kit's own (props.py); the net is drawn line by line
(docs/style-guide.md, "Covers and the game menu").

Font: ONE HUNDRED AND FIFTY TWO by Daniel Guldkrantz (bmf, freeware),
tools/art/title.txt.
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

CAM = R.Camera((1.7, 5.0, 7.2), (0.0, 2.95, 0.0), fov=38, shift=(0, 15))
RIM, RIM_R = (0.0, 2.62, 0.75), 1.2
BALL, BALL_R = (-0.05, 3.5, 0.85), 0.88
GLASS, HOOP, IRON, SPHERE = range(4)


def hall(a):
    """The stand in the dark, the boards along the court, and the court far
    below, its planks running away under one lamp."""
    a.fill("night")
    P.crowd(a, T.box(1, 36, 126, 70), 56, 104, mid="ink", up=3)
    a.put(T.box(1, 103, 126, 6), "plum")
    a.put(T.box(1, 103, 126, 1), "violet")
    a.put(T.box(1, 107, 126, 1), "ink")
    a.put(T.box(1, 108, 126, 1), "black")
    floor = T.box(1, 109, 126, 18)
    a.tone(floor, 1.0 - np.hypot((L.X - 62) / 72, (L.Y - 118) / 14), ["night", "ink"], [0.10], 0.14, q=4)
    for k in range(-14, 15):                                                    # planks
        a.line([(64 + k * 9, 109), (64 + k * 17.5, 127)], "night", where=floor)
    for pts in ([(1, 114), (126, 114)], [(27, 114), (10, 127)], [(101, 114), (118, 127)]):
        a.line(pts, "plum", where=floor)


def board(a, s):
    """Smoked glass in a painted frame, two sheens across it, the target painted on it."""
    m = s.where(GLASS)
    x, y = s.p[..., 0], s.p[..., 1] - 3.75
    front = m & (s.p[..., 2] > -0.66)
    a.put(m, "violet")                                                          # its edge
    a.put(front, "night")
    k = x * 0.8 + y
    a.put(front & (k > 0.55) & (k < 1.05), "plum")
    a.put(front & (k > 1.20) & (k < 1.34), "plum")
    frame = front & ((np.abs(x) > 2.13) | (np.abs(y) > 1.30))
    a.put(frame, "lilac")
    a.put(frame & (x < -2.13), "cream")
    a.put(frame & (x > 2.13), "violet")
    out = front & (np.abs(x) < 0.97) & (y > -1.02) & (y < 0.34)
    inn = front & (np.abs(x) < 0.80) & (y > -0.85) & (y < 0.17)
    a.put(out & ~inn, "lilac")
    a.put(out & ~inn & (x > 0.8), "violet")


def net(a, front, skip):
    """Cord, from the rim to a narrower hem, crossing: the far half in the dark."""
    def at(t, k):
        r = RIM_R * (1 - 0.46 * k ** 0.8)
        return CAM.project((RIM[0] + r * np.cos(t), RIM[1] - 1.55 * k, RIM[2] + r * np.sin(t)))[:2]

    n = 12
    for i in range(n):
        for way in (1, -1):
            a0 = 2 * np.pi * i / n
            ts = [(a0 + way * np.pi * 4 / n * k, k) for k in np.linspace(0, 1, 40)]
            seg = [at(t, k) for t, k in ts if (np.sin(t) >= 0) == front]
            if len(seg) > 1:
                x = np.mean([p[0] for p in seg])
                a.line(seg, ("cream" if x < 62 else "lilac") if front else "plum", where=~skip)


def draw():
    a = L.Art({"orange0": "#B4431A", "orange1": "#FF8A1F", "ink": "#34205E", "lilac": "#B9A4E8"})
    hall(a)
    things = R.U(R.xf(R.prim(R.box((2.3, 1.46, 0.06), 0.04), GLASS), (0, 3.75, -0.7)),
                 R.xf(R.prim(R.torus(RIM_R, 0.075), HOOP), RIM),
                 R.xf(R.prim(R.box((0.32, 0.12, 0.2)), IRON), (0, RIM[1], RIM[2] - RIM_R - 0.14)),
                 R.xf(R.prim(R.sphere(BALL_R), SPHERE), BALL))
    s = S.trace(things, CAM, ss=3)
    board(a, s)
    a.put(T.rim(s.where(GLASS), 1) & ~s.on, "black")
    a.put(s.where(IRON), "hot")
    hoop, sphere = s.where(HOOP), s.where(SPHERE)
    net(a, False, hoop | sphere)
    a.put(T.rim(hoop, 1), "black")
    a.tone(hoop, s.v, ["plum", "hot", "cream"], [-0.12, 0.90], 0.0, least=1, scrap=0)
    x, y = CAM.project(BALL)[:2]
    r = 64 * BALL_R / (np.linalg.norm(np.array(BALL) - CAM.pos) * np.tan(np.radians(19)))
    P.basket(a, x, y, r, ramp=("plum", "orange0", "orange1", "gold", "cream"), cuts=(-0.46, 0.14, 0.84, 0.982), soft=[0.12, 0.14, 0.10, 0.0], rim=("violet", 2.0, 60, 60))
    net(a, True, hoop)
    a.put(T.box(1, 1, 126, 32), "night")                                        # nothing looks through the lettering
    a.title(HERE / "art" / "title.txt", x=5, y=5)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
