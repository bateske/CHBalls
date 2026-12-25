"""Air Hockey's cover: the smash.

    python tools/cart.py [out.png]      writes docs/cart.png

Your mallet has just let the puck go and it leaves on fire; the rival at the
far end sees it coming. The table, the mallets and the puck are real solids
(tools/sdcard/art/src/solid.py) under one lamp; the ice, the fire and the
face are drawn by hand (docs/style-guide.md, "Covers and the game menu").
"""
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

CAM = R.Camera((0, 2.2, 3.2), (0, 0, 0), fov=40, shift=(0, 22))
FAR, NEAR, PUCK = (0.44, -0.74), (0.60, 0.86), (-0.58, 0.02)             # where they stand on the ice: x, z
BIG, BIGGER, WIDE = 0.44, 0.50, 0.32                                     # how wide: the rival, you, the puck
HOT, MINT, DISC, GOLD, RAIL, LINER, SLOT, HEAD, GRIP = range(9)
PAINT = {HOT: (["plum", "hot", "cream"], [0.02, 0.975]),
         HEAD: (["night", "plum", "hot", "cream"], [-0.62, 0.02, 0.975]),
         MINT: (["plum", "violet", "teal", "mint1", "mint2"], [-0.95, -0.60, 0.42, 0.965]),
         GRIP: (["plum", "violet", "teal", "mint1", "mint2"], [-0.95, -0.52, 0.02, 0.88]),
         DISC: (["black", "night", "plum", "violet"], [-0.10, 0.52, 0.93]),
         GOLD: (["plum", "gold", "cream"], [-0.20, 0.96]),
         LINER: (["night", "plum", "hot"], [-0.40, 0.18]),
         SLOT: (["black"], [])}


def rink():
    """Two rails and the far end, a padded inner face, the goal's slot."""
    p, h = R.prim, 0.10
    out = []
    for s in (-1, 1):
        out += [R.xf(p(R.box((0.13, h, 3.0), 0.03), RAIL), (s * 1.17, h, 0.6)), R.xf(p(R.box((0.03, h * 0.8, 3.0)), LINER), (s * 1.02, h * 0.8, 0.6))]
    end = R.U(R.xf(p(R.box((1.3, h, 0.13), 0.03), RAIL), (0, h, -1.71)), R.xf(p(R.box((1.05, h * 0.8, 0.03)), LINER), (0, h * 0.8, -1.56)))
    out.append(R.Sub(end, R.xf(p(R.box((0.42, 0.09, 0.40)), SLOT), (0, 0.06, -1.60))))
    return R.U(*out)


def arcade(a):
    """The room behind the table: dark, a glow round the lettering."""
    a.fill("night")
    a.step(T.box(1, 1, 126, 126), 3.3 - np.hypot((L.X - 64) / 1.55, L.Y - 36) / 13, {"night": "plum"}, q=4)


def ice(a, scene):
    """Polished ice: the lamp's long streaks, the lines, every solid's shadow
    lying to the lower right."""
    dark, at, ok = S.floor_shadow(scene, CAM, 0.0)
    x, z = at[..., 0], at[..., 2]
    m = ok & (np.abs(x) < 1.0) & (z > -1.55)
    streak = lambda at_, w: np.exp(-((x * 0.80 + z * 0.34 - at_) / w) ** 2)
    v = 0.56 - 0.30 * np.hypot(x * 0.8, (z - 0.2) * 0.62) + 0.32 * streak(-0.02, 0.11) + 0.32 * streak(0.24, 0.05)
    a.tone(m, v, ["ice0", "ice", "mint2"], [0.20, 0.66], [0.14, 0.0], q=2)
    line = m & (np.abs(z - 0.04) < 0.036)
    a.put(m & (dark > 0.5), "ice0")
    a.put(line, "hot")
    a.put(line & (dark > 0.5), "plum")
    return m


def rails(a, s):
    """The rails' lacquer: lit along the inner edge, darker toward you and
    away; a bright strip of trim, and the pad inside."""
    m, x, z = s.where(RAIL), np.abs(s.p[..., 0]), s.p[..., 2]
    top = m & (s.p[..., 1] > 0.17)
    a.put(m, "plum")
    a.tone(top & (z > -1.5), 0.75 - 0.42 * np.abs(z + 0.3), ["plum", "violet"], [0.0], 0.0)
    a.put(top & (z <= -1.5), "violet")
    edge = np.where(z < -1.55, np.abs(z + 1.61), np.abs(x - 1.09))
    a.put(top & (edge < 0.035), "lilac")
    a.tone(s.where(LINER), s.v, *PAINT[LINER], 0.0)
    a.put(s.where(LINER, SLOT) & (z < -1.5) & (x < 0.46), "black")


def dish(a, s, kind, at, r, chain, light):
    """Down inside the lip a mallet is a step darker, and the lip's far side
    from us, up left, takes the lamp along its whole edge."""
    x, z = s.p[..., 0] - at[0], s.p[..., 2] - at[1]
    q, m = np.hypot(x, z) / r, s.where(kind)
    a.step(m & (q < 0.85) & (s.p[..., 1] < 0.21 * r), np.ones((T.N, T.N)), chain)
    a.put(m & (q > 0.86) & (q < 0.985) & (s.p[..., 1] > 0.12 * r) & (np.abs(np.degrees(np.arctan2(z, x)) + 150) < 62), light)


def draw():
    a = L.Art({"ice": "#8FC8F4", "ice0": "#4C82C4", "teal": "#14A79C", "lilac": "#B9A4E8"})
    arcade(a)
    far, near, disc = (R.xf(o, (x, 0, z)) for o, (x, z) in ((Q.mallet(HOT, BIG, 0.60, HEAD), FAR), (Q.mallet(MINT, BIGGER, 0.50, GRIP), NEAR), (Q.puck(WIDE, 0.07, DISC, GOLD), PUCK)))
    scene = R.U(far, near, disc, rink())
    cloth = ice(a, scene)
    s = S.trace(scene, CAM, ss=3, ao=0.35)
    rails(a, s)
    s.lines(a, jump=0.12, where=s.where(RAIL, LINER, SLOT) | ~s.on)
    a.put(T.ell(88, 73, 20, 8.5) & cloth, "ice0")

    def solid(*kinds, inner=0.10, soft=0.09, v=s.v):
        for k in kinds:
            ramp, cuts = PAINT[k]
            a.tone(s.where(k), v, ramp, cuts, [soft] * (len(cuts) - 1) + [0.0], least=2)
        for line in L.parts(T.rim(T.erode(T.dilate(s.where(*kinds), 1), 1), 1)):
            a.put(line, "black" if line.sum() > 12 else PAINT[kinds[0]][0][0])           # not a hole inside it
        if inner:
            s.lines(a, jump=inner, where=s.where(*kinds))

    solid(HOT, HEAD, inner=0)
    dish(a, s, HOT, FAR, BIG, {"cream": "hot", "hot": "plum"}, "cream")
    a.put(T.rim(s.where(HEAD), 1) & s.where(HOT), "black")
    x, y = CAM.project((FAR[0], 0.90 * BIG, FAR[1]))[:2]
    P.face(a, P.on_ball(x, y, CAM.project((FAR[0] + 0.60 * BIG, 0.90 * BIG, FAR[1]))[0] - x, (-8, 4, 0), 0.38), 4.6, "shock", where=s.where(HEAD))
    # the puck, burning, and what set it off
    a.put(T.ell(43, 95, 17, 8) & cloth, "ice0")
    solid(DISC, GOLD, inner=0, soft=0.0, v=s.v + 0.42 * np.exp(-((L.X + L.Y * 0.8 - 96) / 5) ** 2) * (s.v > 0.4))        # a sheen across the top
    P.comet(a, [(112, 122), (84, 106), (60, 92), (36, 81)], 21, where=T.YY > 77, over=s.where(DISC, GOLD), reach=8)
    solid(MINT, GRIP, inner=0)
    dish(a, s, MINT, NEAR, BIGGER, {"mint2": "mint1", "mint1": "teal", "teal": "violet"}, "mint2")
    a.put(T.rim(s.where(GRIP), 1) & s.where(MINT), "black")
    a.title(HERE / "art" / "title.txt", y=3)
    a.title(HERE / "art" / "title2.txt", y=21)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
