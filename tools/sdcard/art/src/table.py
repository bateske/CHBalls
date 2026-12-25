"""tools/sdcard/art/table.png: the TABLE folder. `python tools/sdcard/covers.py`
redraws it.

One thing off each table, left on the pool cloth after closing: the 8 ball,
an air hockey mallet with its puck, and a table football man, still on his
rod, who has seen it all. Real solids under the hall's lamp (solid.py,
pieces.py); the colours and his face by hand (docs/style-guide.md, "Covers
and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import pieces as Q  # noqa: E402
import props as P  # noqa: E402
import solid as S  # noqa: E402
import toon as T  # noqa: E402
from artkit import render3d as R  # noqa: E402

CAM = R.Camera((0, 10.0, 18.6), (0, 2.2, 0), fov=28.4, shift=(0, 21))
BALL, BR = (-2.20, 1.92, 0.2), 1.92
MAN = (0.98, 2.46, -0.5)
MALLET, PUCK = (2.92, 0, 1.0), (-0.16, 0, 2.05)
MINT, WOOD, CUSHION, EIGHTS = 20, 21, 22, 23
PAINT = {MINT: (["plum", "violet", "teal", "mint1", "mint2"], [-0.72, -0.30, 0.30, 0.92]),
         CUSHION: (["night", "teal"], [0.62])}
EIGHT = ["..#####..",
         ".#######.",
         "###...###",
         "###...###",
         ".##...##.",
         "..#####..",
         ".#######.",
         "###...###",
         "##.....##",
         "##.....##",
         "###...###",
         ".#######.",
         "..#####.."]
FACE = [".###...###.",
        "...........",
        "..##...##..",
        "..##...##..",
        "...........",
        "...........",
        "..###.###..",
        ".#########.",
        ".##.....##."]


def scene():
    p = R.prim
    man = R.xf(R.U(Q.man(), Q.rod(9, ((2.55, 0.46, 0.22), (-2.9, 0.46, 0.22)))), MAN)
    things = R.U(man, R.xf(Q.mallet(MINT, 1.50), MALLET), R.xf(Q.puck(0.96, 0.17), PUCK), R.xf(p(R.sphere(BR), EIGHTS), BALL))
    rail = R.U(R.xf(p(R.box((12, 0.55, 0.35), 0.10), CUSHION), (0, 0.55, -4.2)), R.xf(p(R.box((12, 0.80, 0.9), 0.12), WOOD), (0, 0.55, -5.5)))
    return things, rail


def cloth(a, things):
    """Lamp-lit cloth, everybody's shadow on it."""
    dark, at, ok = S.floor_shadow(things, CAM, 0.0)
    m = ok & (at[..., 2] > -3.9)
    a.tone(m, 1.0 - np.hypot((L.X - 60) / 78, (L.Y - 104) / 40), ["night", "teal"], [0.02], 0.22, q=4)
    a.put(m & (dark > 0.45), "night")


def draw():
    a = L.Art({"teal": "#0B9A8D", "lilac": "#B9A4E8", "skin": "#FFB878", "skin0": "#E0703C"})
    a.fill("night")
    a.tone(T.box(1, 46, 126, 26), L.slope(0, 48, 0, 70), ["night", "plum"], [0.66], 0.32, q=4)        # the hall's haze
    things, rail = scene()
    cloth(a, things)
    s = S.trace(R.U(things, rail), CAM, ss=3, ao=0.35)
    wood = s.where(WOOD)
    y0, y1 = (np.nonzero(wood.any(1))[0][i] for i in (0, -1))
    a.tone(wood, (y1 - L.Y) / (y1 - y0) + 0.16 * L.noise(3.0, 4, 8, 1), ["plum", "skin0", "skin"], [0.20, 0.88], 0.0, scrap=0)
    for x in (12, 56, 122):                                                     # its diamonds
        a.put(T.box(x - 1, (y0 + y1) // 2 - 1, 2, 2), "cream")
    a.tone(s.where(CUSHION), s.v, *PAINT[CUSHION], 0.0)
    s.lines(a, where=s.where(WOOD, CUSHION) | ~s.on)
    Q.steel(a, s)
    Q.paint(a, s, *Q.MAN, Q.DISC, Q.GOLD)
    a.tone(s.where(MINT), s.v, *PAINT[MINT], 0.10, least=2)
    dish = np.hypot(s.p[..., 0] - MALLET[0], s.p[..., 2] - MALLET[2]) / 1.5
    a.step(s.where(MINT) & (dish < 0.84) & (s.p[..., 1] < 0.21 * 1.5), np.ones((T.N, T.N)), {"mint2": "mint1", "mint1": "teal", "teal": "violet"})      # down inside its lip
    Q.kit(a, s, at=MAN)
    front = s.where(Q.ROD, *Q.MAN, Q.DISC, Q.GOLD, MINT, EIGHTS)
    a.put(T.rim(front, 1), "black")
    s.lines(a, jump=0.16, where=front & ~s.where(MINT, Q.DISC, Q.GOLD))
    s.lines(a, jump=0.75, where=s.where(MINT))
    x, y = Q.on_head(CAM, at=MAN)(0, 0.42, 0.55)
    a.stamp(x - 5, y - 5, FACE, {"#": "black"})
    # the 8 ball, black lacquer
    x, y = CAM.project(BALL)
    r = CAM.project((BALL[0] + BR, BALL[1], BALL[2]))[0] - x
    P.pool(a, x, y, r, ("black", "night", "plum"), (0.12, 0.88), rim=("violet", 3.0, 44, 70), soft=[0.17, 0.05])
    spot = P.disc(x + 0.12 * r, y + 0.10 * r, r * 0.46)
    a.tone(spot, L.lit(L.ball(x, y, r)) + 0.10, *P.WHITE, 0.17)
    a.stamp(round(x + 0.12 * r) - 5, round(y + 0.10 * r) - 7, EIGHT, {"#": "black"})
    a.sign(HERE / "word_table.txt", y=9)
    a.frame()
    return a


if __name__ == "__main__":
    print(T.save(draw(), HERE.parent / "table.png"))
