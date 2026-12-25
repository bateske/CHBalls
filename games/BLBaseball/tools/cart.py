"""Baseball's cover: the crack of the bat, as the ball feels it.

    python tools/cart.py [out.png]      writes docs/cart.png

A maple bat swings through and meets the ball, which did not expect it. Two light
towers, a full stand, the dirt round home plate: no grass. Lit from the top
left (docs/style-guide.md, "Covers and the game menu").
"""
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

# the bat stands two up for one across, so its long edges step evenly
KNOB, LEAN = (18, 121.5), 26.565
#      along it, half its width
BAT = [(5, 4.4), (8, 3.9), (24, 3.9), (34, 4.8), (43, 7.0), (52, 9.4), (60, 10.8), (69, 11.4), (83, 11.4), (89, 10.2), (93, 7.2), (95.5, 2.0)]
WOOD = ["night", "wood0", "wood", "gold", "cream"]
LAMP = [".##.", "####", "####", ".##."]


def tower(a, x, post=None):
    """A bank of lamps on its pole, the glare round it."""
    glare = L.glow(x + 11, 42, 30, 26)
    a.step(T.YY < 90, np.clip(glare * 2.4, 0, 1.0), {"night": "plum"}, q=4)
    if post:
        a.put(T.box(x + 8, post, 7, 112 - post), "black")
        a.put(T.box(x + 9, post, 2, 112 - post), "violet")
    a.put(T.box(x - 1, 33, 25, 18), "black")
    a.put(T.box(x, 34, 23, 16), "plum")
    a.put(T.box(x, 34, 23, 1), "violet")
    for i in range(3):
        for j in range(2):
            q = (x + 2 + i * 7, 36 + j * 7)
            a.put(T.rim(T.text(LAMP, *q), 1), "gold")
            a.put(T.text(LAMP, *q), "cream")


def beam(a, pts, src):
    """Light in the night air, thinner the farther it gets."""
    m = T.poly(pts)
    a.step(m, np.clip(1.25 - np.hypot(L.X - src[0], L.Y - src[1]) / 74, 0, 1), {"night": "plum", "plum": "violet"}, q=4)


def ground(a):
    """Raked dirt, lit round the plate, the box's chalk line."""
    m = T.box(0, 112, 128, 16)
    a.put(T.box(0, 111, 128, 1), "black")
    v = 0.60 - np.hypot((L.X - 92) / 90, (L.Y - 120) / 30) + 0.16 * L.noise(3, 5, 5, 1)
    a.tone(m, v, ["night", "dirt", "wood0"], [-0.28, 0.30], [0.14, 0.10], q=4, least=2)
    a.put(T.poly([(62, 128), (72, 113), (75, 113), (66, 128)]), "lilac")
    plate = [(88, 115), (116, 115), (120, 120), (103, 125.5), (84, 120)]
    a.put(T.poly([(x + 1, y + 2) for x, y in plate]), "black")
    a.tone(T.poly(plate), L.slope(120, 126, 90, 112), ["lilac", "cream"], [0.34], 0.12)


def bat(a):
    """Maple: turned, oiled, its grain running the length of it, the handle taped."""
    m, n, y, u = L.lathe(*KNOB, LEAN, [(-t, w) for t, w in reversed(BAT)])
    k, kn, ky, ku = L.lathe(*KNOB, LEAN, [(-6.4, 4.0), (-5.0, 6.6), (-2.6, 7.7), (-0.6, 6.8), (0.6, 2.5)])
    a.put(T.rim(m | k, 1), "black")
    a.put(T.shift(m | k, 1, 1) & ~(m | k), "black")
    v = L.lit(n)
    a.tone(m, v, WOOD, [-0.66, -0.06, 0.70, 0.965], [0.0, 0.16, 0.10, 0.0])
    along = -y
    at = T.turned(*KNOB, LEAN)
    for x0, x1, t0, t1, w in ((-7.4, -6.0, 50, 88, 0.8), (-2.6, -1.4, 40, 62, 0.6), (3.4, 2.2, 38, 92, 0.9), (6.6, 7.6, 52, 86, 0.5), (0.6, 1.6, 84, 94, 0.3)):
        pts = [at(x0 + (x1 - x0) * k + w * math.sin(k * 9 + x0), -(t0 + (t1 - t0) * k)) for k in np.linspace(0, 1, 9)]       # the grain wanders
        a.line(pts, "wood0", where=m & (v < 0.72), smooth=True)
        a.line(pts, "wood", where=m & (v >= 0.72), smooth=True)
    ring = np.abs(np.hypot((along - 73) / 9.0, (u + 0.10) / 0.42) - 1) < 0.13                     # the maker's oval, burnt in
    a.put(ring & m, "wood0")
    grip = m & (along > 7) & (along < 31)
    a.tone(grip, v, ["night", "plum", "hot", "cream"], [-0.66, -0.02, 0.95], 0.0)
    a.put(grip & ((along + u * 2.2) % 5 < 1.0), "plum")
    a.put(grip & (np.abs(along - 30.4) < 0.8), "cream")
    a.put(T.rim(k, 1) & m, "black")
    a.tone(k, L.lit(kn), WOOD, [-0.60, -0.02, 0.66, 0.97], 0.0)
    return m


def ball(a, m_bat):
    """Round, and flat only where the barrel has it."""
    cx, cy = 80, 80
    m = T.ell(cx, cy, 28.5, 29.8, LEAN) & ~T.grow(m_bat, 1)
    n = L.ball(cx, cy, 28.5, 29.8, LEAN)
    a.put(T.rim(m, 1), "black")
    a.put(T.shift(m, 1, 1) & ~m, "black")
    v = L.lit(n) - 0.75 * np.clip(1 - T_far(m_bat) / 5.0, 0, 1)                             # the barrel's shadow on the leather
    a.tone(m, v, *P.WHITE, 0.17)
    seam = lambda pts: T.stroke(pts, 1.4, cap=False) & m
    right = [(100, 54), (93.5, 63), (91, 75), (93, 88), (100, 101)]
    a.tone(seam(right), v, ["night", "plum", "violet", "lilac"], [-0.5, -0.1, 0.5], 0.0)
    p = np.array(T.curve(right, n=12))
    for i in np.linspace(6, len(p) - 7, 7).astype(int):
        d = p[i + 1] - p[i - 1]
        d /= np.hypot(*d)
        q = np.array([-d[1], d[0]])
        for sg in (-1, 1):
            e = p[i] + q * sg * 3.6 - d * 1.6
            a.tone(T.stroke([tuple(p[i]), tuple(e)], 1.3, smooth=False, cap=False) & m, v, ["plum", "red"], [-0.30], 0.0)
    P.face(a, P.on_ball(71, 80, 30, (0, 2, 16), 0.27), 9.0, "shock", where=m, ang=14)
    return m


def T_far(m):
    """How many pixels away a shape is, counted out to eight."""
    out, k = np.full((128, 128), 8.0), m
    for i in range(1, 8):
        g = T.grow(k, 1)
        out[g & ~k] = i
        k = g
    out[m] = 0
    return out


def draw():
    a = L.Art({"lilac": "#B9A4E8", "wood": "#FF9A3C", "wood0": "#B4481E", "dirt": "#7A2E24"})
    a.fill("night")
    beam(a, [(4, 50), (24, 50), (104, 112), (60, 112)], (14, 44))
    beam(a, [(104, 50), (124, 50), (70, 112), (30, 112)], (114, 44))
    P.crowd(a, T.box(1, 80, 126, 32), 80, 110)
    a.put(T.box(1, 104, 126, 8), "night")
    a.put(T.box(1, 104, 126, 1), "violet")
    tower(a, 2, 51)
    tower(a, 103, 51)
    ground(a)
    m = bat(a)
    P.comet(a, [(-8, 126), (-2, 100), (12, 80), (34, 66), (62, 60)], 32, ("plum", "violet", "lilac", "cream"), over=m)      # the swing: air, not fire
    both = ball(a, m) | m
    P.spray(a, 58, 72, [(18, 42, 6), (30, 50, 7), (44, 50, 7)], over=both)                  # out of the gap above the ball ...
    P.spray(a, 53, 82, [(146, 44, 6), (165, 40, 6), (187, 31, 6), (208, 31, 5)], over=both)  # ... and below it
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
