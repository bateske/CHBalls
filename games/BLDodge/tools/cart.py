"""Dodgeball's cover: the ball that got through.

    python tools/cart.py [out.png]      writes docs/cart.png

The home team's captain (black hair, mint headband) takes a red rubber ball in
the cheek. His head and the ball are real solids (tools/sdcard/art/src/solid.py):
the ball lands on him, flattens a little and lies in front of the cheek, and
his head goes with it. The face, the hair and the sweat are drawn by hand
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

SKIN, SHIRT, BALL, BAND = range(4)
PAINT = {SKIN: (["plum", "skin0", "skin"], [-0.40, 0.20]),
         SHIRT: (["night", "violet", "mint1", "mint2"], [-0.62, -0.02, 0.95]),
         BALL: (["night", "ball0", "red", "hot"], [-0.58, -0.04, 0.86]),
         BAND: (["plum", "violet", "mint1", "mint2"], [-0.50, 0.00, 0.90])}
POSE = R.rot_z(15) @ R.rot_y(-10) @ R.rot_x(-5)          # his head, going over
HIT = np.array([1.44, -0.32, 1.02])                      # the ball's middle, from his head's
CAM = R.Camera((0.60, -0.1, 9), (0.60, -0.28, 0), fov=29.5, shift=(-1, 19))


def egg(r, k):
    """A ball stretched along its axes."""
    k = np.array(k, float)
    return lambda p: (np.linalg.norm(p / k, axis=1) - r) * k.min()


def hero():
    p = R.prim
    h = R.SU(R.xf(p(egg(1.0, (0.98, 1.08, 1.0)), SKIN), (0, 0.12, 0)), R.xf(p(egg(0.70, (1.0, 0.95, 1.0)), SKIN), (0, -0.62, 0.22)), 0.35)
    for s in (-1, 1):
        h = R.SU(h, R.xf(p(R.sphere(0.40), SKIN), (s * 0.46, -0.36, 0.58)), 0.22)
    h = R.SU(h, R.xf(p(R.sphere(0.20), SKIN), (-0.05, -0.10, 1.08)), 0.14)
    h = R.SU(h, p(R.capsule((-0.42, 0.30, 0.86), (0.42, 0.30, 0.86), 0.16), SKIN), 0.16)
    band = R.Inter(R.xf(p(egg(1.06, (0.98, 1.08, 1.0)), BAND), (0, 0.12, 0)), p(lambda q: np.abs(q[:, 1] - 0.62 - 0.10 * q[:, 2]) - 0.15, BAND))
    ears = [R.xf(p(egg(0.34, (0.62, 1.0, 0.70)), SKIN), (s * 1.06, -0.06, 0.06)) for s in (-1, 1)]
    head = R.Sub(R.xf(R.U(h, band, *ears), (0, 0, 0), POSE), R.xf(p(R.sphere(1.05), SKIN), HIT))
    neck = p(R.capsule((-0.10, -0.70, -0.25), (0.15, -1.70, -0.45), 0.42), SKIN)
    chest = R.SU(R.xf(p(egg(1.0, (1.75, 0.75, 0.8)), SHIRT), (0.15, -2.45, -0.5)), R.xf(p(R.sphere(0.5), SHIRT), (-1.3, -2.3, -0.5)), 0.4)
    return R.U(head, neck, chest)


def ball(squash=0.87):
    """Rubber: shorter the way it came, a touch wider across."""
    n = HIT / np.linalg.norm(HIT)

    def f(q):
        d = q @ n
        t = ((q - d[:, None] * n) ** 2).sum(1)
        return (np.sqrt((d / squash) ** 2 + t / 1.05 ** 2) - 1.0) * squash
    return R.xf(R.prim(f, BALL), HIT)


def at(x, y, z=None):
    """A spot on his face, on the picture."""
    if z is None:
        z = np.sqrt(max(1.0 - x * x - (y - 0.1) ** 2 * 0.8, 0.02))
    return CAM.project(POSE @ np.array([x, y, z]))


def ink(pts, w, w1=None, smooth=True):
    """A brush line through spots on his face."""
    return T.stroke([at(*q) for q in pts], w, w1, smooth=smooth)


def face(a, s):
    """Eyes screwed shut, teeth clenched, everything pulled away from the ball."""
    skin = s.where(SKIN)
    # the creases the blow pushes up, a step darker, then the eyes in black
    for pts, w in (([(-0.62, -0.10), (-0.40, -0.16), (-0.22, -0.10)], 1.6), ([(0.16, -0.12), (0.34, -0.20), (0.50, -0.14)], 1.6)):
        a.put(ink(pts, w, 0.8) & skin, "skin0")
    for sg in (-1, 1):
        a.put(ink([(sg * 0.68, 0.28), (sg * 0.46, 0.17), (sg * 0.25, 0.10)], 2.0, 3.2), "black")
        a.put(ink([(sg * 0.64, -0.02), (sg * 0.46, 0.02), (sg * 0.25, 0.10)], 1.6, 3.0), "black")
        a.put(ink([(sg * 0.72, 0.41), (sg * 0.46, 0.37), (sg * 0.22, 0.26)], 2.0, 3.0), "black")          # brows
    a.put(ink([(-1.13, 0.10, 0.10), (-1.20, -0.06, 0.10), (-1.10, -0.24, 0.10)], 1.5, 1.2) & skin, "skin0")          # the ear's fold
    # the mouth, dragged to the left: gums dark, two rows of teeth
    m = T.poly([at(*q) for q in ((-0.66, -0.50), (-0.40, -0.47), (-0.10, -0.52), (0.16, -0.60), (0.14, -0.78), (-0.08, -0.90), (-0.36, -0.90), (-0.60, -0.76))])
    a.put(T.rim(m, 1), "black")
    a.put(m, "cream")
    a.put(ink([(-0.66, -0.64), (-0.30, -0.70), (0.16, -0.70)], 1.2) & m, "black")
    for x in (-0.48, -0.30, -0.12, 0.05):
        a.put(ink([(x, -0.45), (x - 0.02, -0.95)], 1.0, smooth=False) & m, "lilac")
    a.put(ink([(-0.76, -0.42), (-0.74, -0.62), (-0.66, -0.78)], 1.4, 0.8) & skin, "skin0")                # the fold beside it


def hair(a):
    """Black spikes thrown over by the blow, the lamp along their edges."""
    x, y = at(0, 0.75, 0.75)
    tips = [(-24, 10), (-37, 9), (-27, 3), (-39, -3), (-24, -4), (-31, -14), (-16, -10), (-15, -19), (-5, -12), (3, -20), (8, -12), (20, -19), (18, -10), (31, -14),
            (26, -4), (34, 0), (24, 6)]
    m = T.poly([(x + u, y + v) for u, v in tips])
    a.put(T.rim(m, 1), "black")
    a.put(m, "black")
    a.put(m, "plum")
    for u, v in ((-31, 7), (-32, -1), (-26, -10), (-13, -15), (4, -16), (20, -14), (30, -10), (32, 1)):      # the locks, each in the next one's shadow
        a.put(T.stroke([(x + u * 0.30 - 1, y + v * 0.10 + 3), (x + u * 0.72, y + v * 0.66 + 2), (x + u, y + v + 1)], 5.0, 0.6) & m, "night")
    rim = m & (~T.shift(m, 1, 1) | ~T.shift(m, 0, 1)) & (T.YY < y + 2)      # the lamp along every spike's upper side
    a.put(rim & ~T.shift(rim, 0, 1), "violet")
    a.put(m & (T.YY > y + 1) & (T.XX > x - 17), "black")                        # and what the band holds down


def flying(a):
    """What the blow shakes off him: sweat, and the ends of the headband."""
    x, y = at(-0.98, 0.60, 0.05)
    for pts, w in (([(x + 1, y), (x - 6, y - 5), (x - 13, y - 3), (x - 21, y - 9)], 5.4), ([(x + 1, y + 2), (x - 6, y + 4), (x - 11, y + 9), (x - 19, y + 8)], 4.6)):
        n, along, across = L.tube(pts, [w / 2] * 4)
        k = T.stroke(pts, w, w * 0.7)
        a.put(T.rim(k, 1), "black")
        a.tone(k, L.lit(n), ["plum", "violet", "mint1", "mint2"], [-0.5, 0.10, 0.74], 0.0)
    for x, y, r, way in ((9, 97, 2.4, 195), (14, 109, 1.7, 215), (5, 83, 1.6, 180), (19, 119, 1.4, 230)):
        u, v = np.cos(np.radians(way)), -np.sin(np.radians(way))
        m = T.ell(x, y, r) | T.poly([(x - v * r, y + u * r), (x - u * r * 2.8, y - v * r * 2.8), (x + v * r, y - u * r)])
        a.put(T.rim(m, 1), "black")
        a.put(m, "mint2")
        a.put(m & ~T.shift(m, -1, -1), "mint1")


BLOW = 66, 80, [(8, 48, 8), (28, 54, 8), (-12, 40, 6), (168, 46, 7), (150, 52, 8), (190, 40, 6)]          # out of where the ball has him


def draw():
    a = L.Art({"skin": "#FFB878", "skin0": "#E0703C", "lilac": "#B9A4E8", "ball0": "#8E0F3C"})
    a.fill("night")
    a.put(T.rays(74, 82, 11, rot=6, duty=0.52), "plum")
    a.step(T.box(0, 0, 128, 128), np.clip(np.hypot(L.X - 74, L.Y - 82) / 34 - 1.35, 0, 1), {"plum": "night"}, q=4)
    s = S.trace(R.U(hero(), ball()), CAM, ss=3, ao=0.5)
    P.spray(a, *BLOW)
    a.put(T.rim(s.on, 1), "black")
    a.tone(s.where(SKIN), s.v, *PAINT[SKIN], 0.12)
    a.tone(s.where(SHIRT), s.v, *PAINT[SHIRT], [0.12, 0.12, 0.0])
    s.lines(a, jump=0.25, where=s.where(SKIN, SHIRT, BAND))
    collar = s.where(SHIRT) & T.grow(s.where(SKIN) & (T.YY > 100), 4)
    a.put(T.rim(collar, 1) & s.where(SHIRT), "plum")
    a.tone(collar, s.v, *P.WHITE, 0.0)
    nose = s.where(SKIN) & a.pic.where("plum") & T.ell(*at(-0.05, -0.18, 1.1), 7, 6)
    a.put(nose, "skin0")
    for x in (-0.16, 0.04):                                                     # its nostrils
        a.put(T.ell(*at(x, -0.27, 1.12), 1.5, 1.0), "plum")
    face(a, s)
    flying(a)
    hair(a)
    a.tone(s.where(BAND), s.v, *PAINT[BAND], 0.0)
    a.put(T.rim(s.where(BAND), 1) & (s.where(SKIN) | (T.YY < 60) & ~s.where(BALL)), "black")
    a.put(T.rim(s.where(BALL), 1), "black")
    a.tone(s.where(BALL), s.v, *PAINT[BALL], [0.10, 0.26, 0.0])
    x, y = CAM.project(HIT)
    P.shine(a, x - 1, y - 1, 27, s.where(BALL))
    # the shot and the blow burn on over the ball's edge
    P.comet(a, [(140, 30), (126, 50), (112, 66), (92, 84)], 46, over=s.where(BALL))
    P.spray(a, *BLOW, over=s.where(BALL), where=T.grow(s.where(BALL), 1) & ~s.where(SKIN, BAND, SHIRT))
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
