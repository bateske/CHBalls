"""tools/sdcard/art/lanes.png: the LANES folder. `python tools/sdcard/covers.py`
redraws it.

Before the first throw: a big violet ball resting on the oiled maple, and
three pins that have huddled as far from it as they dare (docs/style-guide.md,
"Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

HZ = 80                                            # where the lane begins
PINS = ((16, 79, 60, -2, "grit", (0.4, 0.5)), (64, 79, 60, -8, "shock", (0.8, 0.5)), (40, 82, 63, -5, "shock", (0.9, 0.4)))


def lane(a):
    """The pit in the dark, its lamps, and the lane's boards running up to it."""
    a.fill("night")
    a.tone(T.box(0, 46, 128, HZ - 46), L.slope(0, 48, 0, HZ), ["night", "plum"], [0.52], 0.34, q=4)
    for x in (12, 40, 68, 96, 124):
        a.put(T.box(x - 7, 53, 14, 2), "violet")
        a.put(T.box(x - 5, 53, 10, 1), "lilac")
    wood = T.YY >= HZ
    depth = (L.Y - HZ) / 48.0
    across = (L.X - 64) / (52 + 40 * depth)
    n = np.floor((across + 1.6) * 5.0).astype(int)
    a.put(wood, "lane")
    a.put(wood & (n % 5 == 3), "lane0")
    a.step(wood, np.clip(2.6 * (np.hypot((L.X - 62) / 80, (L.Y - 96) / 34) - 0.82), 0, 1), {"lane": "lane0", "lane0": "plum"}, q=4)
    a.put(wood & (n != np.roll(n, 1, 1)) & (T.YY > HZ + 1), "lane0")
    a.put(T.box(0, HZ - 1, 128, 1), "black")


def pin(a, x, y, h, ang, mood, look):
    foot = T.turned(x, y, ang)(0, h * 0.485)
    a.cast(T.ell(foot[0] + 9, foot[1] - 0.5, 15, 3.6) & (T.YY >= HZ), {"lane": "lane0", "lane0": "plum", "plum": "night"})
    m, n, v, u = P.pin(a, x, y, h, ang)
    at = T.turned(*T.turned(x, y, ang)(0, h * 0.075), ang)
    P.face(a, lambda p, q: at(p * 4.6 + 0.8, q * 4.6), 5.4, mood, where=m, ang=ang)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "lane": "#FF9A3C", "lane0": "#B4481E"})
    lane(a)
    for p in PINS:
        pin(a, *p)
    a.cast(T.ell(108, 118.5, 25, 5.5), {"lane": "lane0", "lane0": "plum", "plum": "night"})
    P.bowling(a, 101, 97, 23, ramp=("night", "plum", "violet"), cuts=(-0.60, -0.02), rim=("lane", 2.2, 74, 60), lipc="lilac")
    a.sign(HERE / "word_lanes.txt", y=9)
    a.frame()
    return a


if __name__ == "__main__":
    print(T.save(draw(), HERE.parent / "lanes.png"))
