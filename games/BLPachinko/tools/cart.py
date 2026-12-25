"""Pachinko's cover: the flood.

    python tools/cart.py [out.png]      writes docs/cart.png

The board from just over the glass. Steel balls pour out from behind the
lettering, down between the brass nails and at you, inside the chrome rail
with its lamps; the first of them smacks into a nail and bends it. Every ball
and every nail is placed by hand, the far ones first, and lit from the top
left (docs/style-guide.md, "Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

# far to near. A ball: (x, y, radius); a nail: its head, its foot, the head's
# half width and height, the shank's width, how far the hit bends it
FAR = [(111, 31, 7), (94.5, 29.5, 7.5), ((123, 34), (115, 53), 6, 2.5, 3, 0), (108, 43, 8), (63, 33, 8), (119, 54, 8), (76.5, 40.5, 8.5),
       (87.5, 45.5, 8.5), (48.5, 32.5, 8.5), ((98, 38), (91, 59), 6.5, 2.5, 3, 0), (34.5, 35.5, 8.5), (105.5, 59.5, 8.5), (50, 47, 9), (94, 65, 9),
       (77, 60, 9), (25, 43, 9), ((13, 36), (15, 52), 7, 3, 4, 0), ((65, 49), (60, 71), 7, 3, 4, 0),
       (34.5, 58.5, 9.5), (96, 79, 10), (54, 72, 10), (36, 79, 11), ((110, 67), (103, 88), 7, 3, 4, 0)]
HIT = ((84, 82), (74, 109), 9, 3.5, 5, 6), (59, 92, 12)                     # the nail and the ball
NEAR = [((18, 63), (20, 87), 8, 3.5, 4, 0), (33, 96, 12), ((22, 111), (23, 134), 11, 4.5, 6, 0)]
LAMPS = [(122, 101), (117, 112), (110, 122)]            # a row on the cabinet, along the rail
STEEL = ["board", "blue", "lilac", "cream"]
BRASS = ["plum", "orange", "gold", "cream"]


def shadow(a, thing):
    """On the board only, down to the right."""
    if len(thing) == 3:
        x, y, r = thing
        m = T.ell(x + r * 0.5, y + r * 0.65, r * 1.05, r * 0.68)
    else:
        x, y = thing[1]
        m = T.bar(x, y - 1, x + 15, y + 11, 3)
    a.cast(m, {"violet": "board", "board": "night", "night": "night"})


def ball(a, x, y, r):
    """Polished steel: the lamp, the ball's own shade, the floor's light on
    its far edge; the near ones are big enough for a seam between two tones."""
    P.orb(a, x, y, r, STEEL, [-0.40, 0.18, 0.86], rim=("lilac", 1.4 if r > 10 else 1.2, 50, 46), soft=[0.0, 0.17 if r > 10 else 0.0, 0.0])


def nail(a, head, foot, rx, ry, w, bend):
    """A brass nail: a long shank, a small domed head."""
    (hx, hy), (fx, fy) = head, foot
    rx, ry = w * 0.95, w * 0.52
    ks = (0, 0.33, 0.66, 1)
    pts = [(fx + (hx - fx) * k - bend * 4 * k * (1 - k) * 0.6, fy + (hy - fy) * k) for k in ks]
    n, s, u = L.tube(pts, w / 2, smooth=bool(bend))
    a.put(T.ell(fx + 0.5, fy, w * 0.85, w * 0.42), "night")                            # the hole it stands in
    m = T.stroke(pts, w, w, smooth=bool(bend), cap=False) | T.ell(fx, fy - 0.5, w / 2, w / 4)
    a.put(T.rim(m, 1), "black")
    dark = np.clip(1 - (L.Y - hy - ry) / 4, 0, 1) * 0.6                             # under its own head
    a.tone(m, L.lit(n) - dark, BRASS, [-0.40, 0.18, 0.86], 0.0)
    top = T.ell(round(hx) + 0.5, round(hy) + 0.5, rx, ry)
    dome = top | T.shift(top, 0, 1)
    a.put(T.rim(dome, 1), "black")
    a.put(dome, "orange")
    a.tone(top, 0.55 - (L.X - hx) / rx * 0.42 - (L.Y - hy) / ry * 0.36, ["orange", "gold", "cream"], [0.16, 0.80], 0.0, least=1, scrap=0)
    return T.grow(m | dome, 1)


def rail(a):
    """The chrome rail down the right side and the lacquered cabinet beyond it."""
    c = lambda r: T.ell(-10, 30, r)
    low = T.YY > 55                                     # above it a ball is in the way
    out = ~c(136) & low
    a.put(out, "plum")
    d = np.hypot(L.X + 10, L.Y - 30)
    a.tone(out & (d > 145), 1.0 - (d - 145) / 16 + 0.0 * d, ["night", "plum"], [0.45], 0.25, q=2)
    for r, k in ((145, "black"), (144, "board"), (143, "blue"), (141, "lilac"), (139, "cream"), (137, "blue"), (136, "black")):
        a.put(c(r) & ~c(135) & low, k)
    for x, y in LAMPS:
        a.step(out & (d > 145), np.clip(1.5 * L.glow(x, y, 9, 9), 0, 0.75), {"night": "plum", "plum": "hot"}, q=2)
    for x, y in LAMPS:
        lamp = T.ell(x, y, 3)
        a.put(T.rim(lamp, 1), "black")
        a.put(lamp, "orange")
        a.put(T.ell(x - 0.5, y - 0.5, 2.4), "gold")
        a.put(T.box(x - 2, y - 2, 2, 2), "cream")


def draw():
    a = L.Art({"lilac": "#C3C8FF", "blue": "#6E7CE0", "board": "#4527A0", "orange": "#E8701A"})
    a.fill("board")
    a.tone(T.box(0, 28, 128, 100), 1.0 - np.hypot((L.X - 72) / 74, (L.Y - 88) / 62), ["night", "board", "violet"], [0.12, 0.66], [0.13, 0.06], q=4)      # the lamp inside the case
    rail(a)
    thing = lambda t: ball(a, *t) if len(t) == 3 else nail(a, *t)
    for t in FAR + list(HIT) + NEAR:
        shadow(a, t)
    for t in FAR:
        thing(t)
    struck = thing(HIT[0])
    thing(HIT[1])
    P.hit(a, 71, 93, (33, 20, 29, 27, 31, 30, 24, 18, 31), 0.56, rot=10, shrink=(1.0, 0.80, 0.58), over=P.disc(*HIT[1]), where=~struck)
    for t in NEAR:
        thing(t)
    # the lettering's ground, in front of the flood
    a.put(T.box(0, 0, 128, 28), "night")
    a.put(T.box(0, 28, 128, 2), "black")
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
