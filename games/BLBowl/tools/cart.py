"""Bowling's cover: the pins' point of view.

    python tools/cart.py [out.png]      writes docs/cart.png

A pink ball ploughs into the rack and the pins know it. Lit from the top left
(docs/style-guide.md, "Covers and the game menu").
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

WOOD = {"lane": "lane0", "lane0": "plum", "plum": "night"}


def hall(a):
    """The pit behind the rack, its lamps, and the lane running up to it:
    maple boards, oiled, the lamps lying on them as long reflections."""
    a.fill("night")
    a.tone(T.box(0, 40, 128, 26), L.slope(0, 34, 0, 66), ["night", "plum"], [0.52], 0.34, q=4)
    for x in (10, 38, 66, 94, 122):                                 # the lamps over the lanes
        a.put(T.box(x - 6, 40, 12, 2), "violet")
        a.put(T.box(x - 4, 40, 8, 1), "lilac")
    a.put(T.poly([(18, 64), (110, 64), (172, 128), (-44, 128)]), "black")
    a.put(T.poly([(19, 64), (109, 64), (169, 128), (-41, 128)]), "violet")
    a.put(T.poly([(21, 64), (107, 64), (164, 128), (-36, 128)]), "plum")
    lane = T.poly([(24, 64), (104, 64), (156, 128), (-28, 128)])
    # boards of two maples, the light of the pit lying on them, the near corners dark
    depth = (L.Y - 64) / 64.0
    across = (L.X - 64) / (40 + 52 * depth)                          # -1..1 over the lane
    board = np.clip(np.floor((across + 1) * 5.5), 0, 10).astype(int)
    a.put(lane, "lane")
    a.put(lane & np.isin(board, (0, 3, 7, 10)), "lane0")
    glow = np.exp(-((across + 0.30) / 0.34) ** 2) * np.clip(1.25 - 1.6 * depth, 0, 1)
    a.step(lane, np.clip(2.6 * glow - 1.35, 0, 1), {"lane": "gold", "lane0": "lane"}, q=4)
    a.step(lane, np.clip(4.2 * (np.hypot(across * 0.95, np.maximum(depth - 0.25, 0) * 0.9) - 0.80), 0, 1), {"lane": "lane0", "lane0": "plum"}, q=4)
    n = np.floor((across + 1) * 5.5)
    a.put(lane & (n != np.roll(n, 1, 1)) & (T.YY > 66), "lane0")
    a.put(T.box(0, 64, 128, 1) & ~T.box(18, 60, 92, 9), "black")


def face(a, m, cx, cy, h, ang, kind):
    """A small face painted on the lacquer: two eyes and what the pin has to say."""
    P_ = T.turned(cx, cy, ang)
    at = lambda x, y: tuple(int(math.floor(q)) for q in P_(x * h, y * h))
    lx, ly = at(-0.105, 0.075)
    rx, ry = at(0.095, 0.075)
    for x, y in ((lx, ly), (rx, ry)):
        a.put(T.box(x - 1, y - 2, 3, 4), "black")
        a.px([(x - 1, y - 2), (x + 1, y + 1)], "cream")
        a.px([(x, y - 1)], "mint2")
    x, y = at(0.0, 0.245)
    if kind == "grit":
        a.stamp(x - 3, y - 1, ["#######", "#o#o#o#", "#######"], {"#": "black", "o": "cream"})
    else:
        o = T.ell(x + 0.5, y + 0.5, 2.5, 3)
        a.put(o, "black")
        a.put(o & T.shift(o, 0, 3), "hot")


def rack(a):
    """Five pins in the air: the outer two turned away."""
    pins = np.zeros((T.N, T.N), bool)
    for cx, cy, h, ang, kind in ((14, 73, 44, -64, None), (114, 71, 44, 62, None), (65, 56, 42, 0, "grit"), (37, 61, 50, -26, "scream"), (93, 60, 50, 27, None)):
        m, n, y, u = P.pin(a, cx, cy, h, ang)
        a.put(P_far(m), "violet")
        if kind:
            face(a, m, cx, cy, h, ang, kind)
        pins |= m
    return pins


def P_far(m):
    """The hall's violet light along a pin's far edge."""
    return m & ~T.shift(m, -1, 0) & ~T.shift(m, 0, -1)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "lane": "#FF9A3C", "lane0": "#B4481E", "wine": "#A81550"})
    hall(a)
    P.spray(a, 64, 76, [(-52, 50, 7), (-20, 48, 7), (18, 50, 7), (46, 52, 7), (-80, 40, 6), (76, 42, 6)], over=rack(a), reach=3.5)
    a.cast(T.ell(72, 117, 30, 6), {"gold": "lane", "lane": "lane0", "lane0": "lane0"})
    m = P.bowling(a, 61, 94, 23, ("plum", "wine", "hot"), (-0.56, 0.12), rim=("lane", 2.0, 78, 58))
    P.comet(a, [(136, 130), (110, 123), (88, 112), (64, 96)], 40, over=m)
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
