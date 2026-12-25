"""Golf's cover: the tee shot, still to come.

    python tools/cart.py [out.png]      writes docs/cart.png

A ball on its tee, the flag a long way off, the sun going down behind the
trees. The fairway is mown both ways: light where two light stripes cross,
dark where two dark ones do, a weave of both where they differ. The lamp is
top left as everywhere, and the sun warms the ball's far edge
(docs/style-guide.md, "Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

HZ = 78                          # where the ground starts
BX, BY, R = 39, 78, 28           # the ball
SUN = 85
FIR = [["......#......", "......#......", ".....###.....", ".....###.....", "....#####....", "....#####....", "...#######...",
        ".....###.....", "....#####....", "...#######...", "..#########..", "....#####....", "...#######...", "..#########..",
        ".###########.", "#############"],
       ["....#....", "...###...", "...###...", "..#####..", "...###...", "..#####..", ".#######.", "..#####..", ".#######.", "#########"],
       ["...#...", "..###..", ".#####.", "..###..", ".#####.", "#######"]]
FLAG = ["...............###",
        ".............#####",
        "..........########",
        "........##########",
        ".....#############",
        "...###############",
        "##################",
        "##################",
        "...###############",
        ".....#############",
        "........##########",
        "..........########",
        ".............#####",
        "...............###"]
TUFT = ["....#.......#....",
        "#...##..#..##...#",
        "##..##.##.###..##",
        ".##.#########.##.",
        "..#############..",
        "...###########..."]


def mown(a, far, left, right, last):
    """The fairway: two families of stripes, one running to the point (left,
    far), one to (right, far). A stripe is one pixel wider with every row, so
    each edge is a perfect line: straight down, 1 across for 1 down, 2, 3...
    Only whole patches, `last` rows of them deep; beyond, the plain dark."""
    d = np.maximum(T.YY + 1 - far, 1)
    i, j = (T.XX - left) // d, (right - 1 - T.XX) // d
    on = (i + j < last) & (T.YY >= HZ)
    one, two = i % 2 == 0, j % 2 == 1
    a.put(on & one & two, "grass")
    a.put(on & (one ^ two) & ((T.XX + T.YY) % 2 == 0), "grass")
    a.patterns |= T.grow(on, 1)


def sunset(a):
    """The sun half down, its foot in bands that close towards the horizon, a
    haze round it, two long clouds lit from under, the firs against it all."""
    a.step(T.YY < HZ, np.clip(2.75 - np.hypot((L.X - SUN) / 1.25, L.Y - HZ) / 17, 0, 1), {"night": "plum"}, q=4)
    sun = T.ell(SUN, HZ, 27)
    for y, h in ((63, 1), (67, 2), (72, 3)):
        sun &= (T.YY < y) | (T.YY >= y + h)
    a.tone(sun & (T.YY < HZ), HZ - L.Y, ["hot", "orange", "gold"], [9, 14], 0.0)
    for x, y, w in ((72, 60, 13), (119, 70, 15)):
        c = T.ell(x, y, w, 2.0) | T.ell(x + w * 0.3, y - 1.4, w * 0.5, 1.8)
        a.put(c, "plum")
        a.put(c & ~T.shift(c, 0, -1), "hot")
    a.put(T.box(0, HZ - 3, 128, 4), "night")
    for k, x in ((0, 70), (1, 79), (2, 86), (2, 114), (0, 122)):
        m = FIR[k]
        a.put(T.text(m, x - len(m[0]) // 2, HZ - 2 - len(m)), "night")


def ground(a):
    a.put(T.box(0, HZ, 128, 50), "grass0")
    mown(a, 66, -30, 170, 6)
    # the green, its hole and its flag
    a.put(T.ell(103, 85, 19, 3.6), "night")
    green = T.ell(103, 83.5, 18, 3.4)
    a.put(green, "grass")
    a.put(T.ell(103, 84.5, 5.5, 1.6), "black")
    pole, flag = T.box(102, 47, 2, 38), T.text([row[::-1] for row in FLAG], 104, 48)
    a.put(T.rim(pole | flag), "black")
    a.put(flag, "hot")
    a.put(flag & ~T.shift(flag, 0, -3), "red")
    for x, w in ((109, 2), (116, 1)):                            # two folds, where the wind turns it from the lamp
        a.put(flag & (np.abs(L.X - x - 2.5 * np.sin((L.Y - 48) * 0.30)) < w * 0.75), "plum" if w > 1 else "red")
    a.put(pole, "cream")
    a.put(pole & (T.XX == 103), "lilac")


def tee(a):
    """Turned wood, a tuft at its foot."""
    m, n, y, u = L.lathe(39.5, 104, 0, [(0, 9.2), (2.5, 9.0), (5, 7.6), (8, 4.6), (11, 3.0), (20, 2.4)])
    a.put(T.rim(m, 1), "black")
    a.put(T.shift(m, 1, 1) & ~m, "black")
    a.tone(m, L.lit(n) - 0.55 * np.clip(1 - y / 5, 0, 1), ["plum", "orange", "gold", "cream"], [-0.42, 0.16, 0.90], 0.0, scrap=0)
    a.shape(T.text(TUFT, 31, 119), "grass")
    t = T.text(TUFT, 31, 119)
    a.put(t & (T.XX > 41), "grass0")


def draw():
    a = L.Art({"lilac": "#B9A4E8", "orange": "#FF9A3C", "grass": "#2BB552", "grass0": "#137A3C"})
    a.fill("night")
    a.stars([(8, 44), (14, 52, 2), (62, 45), (4, 62), (122, 41)])
    sunset(a)
    ground(a)
    a.put(T.ell(54, 121, 28, 6), "night")
    a.put(T.box(26, 126, 56, 1) & a.pic.where("grass"), "grass0")
    tee(a)
    P.golf(a, BX, BY, R, rim=("orange", 1.8, 8, 50))
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
