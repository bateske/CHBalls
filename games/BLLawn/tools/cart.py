"""Lawn Games' cover: the lawn flamingo plays croquet, and it is better than you.

    python tools/cart.py [out.png]      writes docs/cart.png

A pink garden flamingo on one leg, the mallet back on its shoulder: its ball
is rolling through the hoop and it cannot be bothered to look. The bird is
drawn by hand, a letter a pixel, and lit as the plastic it is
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

LAWN = 90                                                       # where the grass begins
INK = {"h": "hot", "p": "plum", "c": "cream", "g": "gold", "w": "wood", "k": "black", "v": "violet"}

BIRD = """
.........................................hhhhhhhhhh............................
.......................................hhhhhhhhhhhhhhhhh.......................
.....................................hhhhhhhhhhhhhhhhhhhhhhhh..................
....................................hhhhhhhhhhhhhhhhhhhhhhhhhhhgg..............
...................................hhhccchhhhhhhhhhhhhhkkkkkkhhhgggg...........
..................................hhhccchhhhhhhhhhhhhkkvvvvvvkkhhggggg.........
.................................hhhccchhhhh....hhhhkvvvvvvvvvvkhggggggk.......
.................................hhhcchhhh.......hhhkvvvvvvvvvvkhhgggggkkk.....
................................hhhcchhhh.........hhkkkkkkkkkkkkhhgggggkvvk....
................................hhhcchhh..........hhkcccckkcccckhhgggggkkvvk...
................................hhhcchhh..........hhkcccckkcccckhhggggkkkvvkk..
................................hhhcchh...........hhhkcccccccckhhhggggkkkkvvkk.
................................hhhcchh...........hhhhkkkkkkkkhhhgggggkkkkvvkk.
................................hhhcchhh...........hhhhhhhhhhhhhhggggkkkkkvvkkk
................................hhhhhhhh............hhhhhhhhhhhhgggggkkkkkkkkkk
.................................hhhhhhhh............hhhhhhhhhhwwwwwwkkkkkkkkkk
.................................hhhhhhhhh.............hhhhhhwwwwwwwkkkkkkkkkkk
..................................hhhhhhhhh.........................kkkkkkkkkkk
..................................hhhhhhhhhh..........................kkkkkkkkk
...................................hhhhhhhhhhh..........................kkkkkkk
....................................hhhhhhhhhhhh.........................kkkkkk
.....................................hhhhhhhhhhhhh........................kkkk.
......................................hhhhhhhhhhhhhh......................kkkk.
.......................................hhhhhhhhhhhhhhh.....................kk..
........................................hhhhhhhhhhhhhhhh.......................
..........................................hhhhhhhhhhhhhhh......................
............................................hhhhhhhhhhhhhh.....................
..............................................hhhhhhhhhhhhh....................
................................................hhhhhhhhhhhh...................
.................................................hhhhhhhhhhhh..................
..................................................hhhhhhhhhhhh.................
...................................................hhhhhhhhhhh.................
....................................................hhhhhhhhhpp................
.....................................................hhhhhhhhpp................
......................................................hhhhhhhpp................
......................................................hhhhhhhppp...............
............................hhhhhhhhhh.................hhhhhhppp...............
.........................hhhhhhhhhhhhhhhh..............hhhhhhppp...............
.......................hhhhhhhhhhhhhhhhhpphh...........hhhhhhppp...............
.....................hhhhhhhhhhhhhhhhhhhhpphhh........hhhhhhhppp...............
...................hhhhhhhhhhhhhhhhhhhhhhhpphhhh....hhhhhhhhpppp...............
.................hhhhhhhhhhhhhhhhhhhhhhhhhhpphhhhhhhhhhhhhhpppp................
...............hhhhhhhhhhhhhhhhhhhhhhhhhhhhhpphhhhhhhhhhhhppppp................
.............hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhpphhhhhhhhhhhppppp.................
...........hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhpphhhhhhhhhpppppp..................
.........hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhpphhhhhhhppppppp...................
.......hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhppphhhhhpppppppp....................
.....hhhhhhhhpppphhhhhhhhhhhhhhhhhhhhhhhhhppphhhppppppppp......................
...hhhhhhhhpppphhhhhhhhhhhhhhhhhhhhhhhhhhhhhppppppppppp........................
.hhhhhhhhpppphhhhhhhhhhhhhhhhhhhhhhhhhhhhppppppppppp...........................
hhhhhhhpppphhhhhhhpppphhhhhhhhhhhhhhhhpppppppppp...............................
hhhhhpppphhhhhhhpppphhhhhhhhhhhhhhhppppppppp...................................
.hhhhpphhhhhhhpppphhhhhhhhhhhhhppppppppp.......................................
.....hhhhhhhpppphhhhhhhhhhhppppppppp...........................................
.....hhhhhpppphhhhhhhhhppppppppp...............................................
......hhhhpphhhhhhhppppppppp...................................................
..........hhhhhppppppppp.......................................................
...........ppppppppp...........................................................
""".split()
LEG = """
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
hhhhhh.......
hhhhhh.......
hhhhhh.......
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhh........
.hhhhhh......
.hhhhhhhhh...
.hhhhhhhhhhh.
hhhhhhhhhhhhh
""".split()
TURF = {"grass": "grass0", "grass0": "night"}
PINK = ["night", "plum", "hot", "cream"]
GOLD = ["night", "plum", "wood", "gold", "cream"]


def edge(a, m, w=1):
    """The line: one pixel, two on the side away from the lamp."""
    r = T.rim(m, w)
    a.put(r | (T.shift(m | r, 1, 1) & ~m), "black")


def drawn(a, rows, x, y, letters):
    """The letters of a figure drawn by hand, in their colours."""
    for c in letters:
        a.put(T.text(rows, x, y, c), INK[c])


def garden(a):
    """A plum moon behind the head, the hedge, the lawn mown in stripes and
    lit from the left."""
    a.fill("night")
    a.stars([(7, 46), (30, 41, 1), (14, 78), (103, 52), (117, 47, 1), (122, 66), (109, 71, 2), (24, 86), (98, 44)])
    moon = T.ell(62, 63, 35)
    a.put(moon, "plum")
    a.tone(moon, L.lit(L.ball(62, 63, 35)), ["night", "plum"], [-0.62], 0.20, q=2)
    for x, y, r in ((42, 76, 3), (54, 72, 2), (74, 74, 3)):          # its seas
        a.put(T.ell(x, y, r, r * 0.7), "night")
        a.put(T.shift(T.ell(x, y, r, r * 0.7), 1, 1) & ~T.ell(x, y, r, r * 0.7), "violet")
    a.tone(T.box(0, 74, 128, 16) & ~moon, L.slope(0, 70, 0, 91), ["night", "plum"], [0.72], 0.30, q=4)
    hedge = np.zeros((128, 128), bool)
    for x, r in ((-2, 9), (10, 6), (21, 8), (34, 6), (79, 7), (91, 5), (104, 8), (117, 6), (129, 10)):
        hedge |= T.ell(x, 93, r, r * 1.15)
    a.put(hedge, "black")
    a.tone(hedge & (T.YY < 91), L.lit(L.inflate(hedge)), ["black", "night", "grass0"], [0.30, 0.72], 0.0)
    lawn = T.box(0, LAWN, 128, 128 - LAWN)
    a.put(lawn, "grass0")
    for k in range(-4, 7):
        x0, x1 = k * 26 - 6.5, k * 26 + 6.5                          # fanning out from behind its leg
        a.put(T.poly([(43 + x0, LAWN), (43 + x1, LAWN), (43 + x1 * 2.3, 128), (43 + x0 * 2.3, 128)]), "grass")
    a.put(T.box(0, LAWN, 128, 1), "black")


def hoop(a):
    """The hoop and the ball rolling through it: past the near post, clear of the far one."""
    x, y, r = 101, 108, 12
    wire = m = T.box(80, 77, 42, 80, 21) & ~T.box(83, 80, 36, 80, 18) & ((T.XX < x) & (T.YY < 123) | (T.YY < 114))
    edge(a, m)
    out = np.hypot(L.X - x, np.minimum(L.Y - 98, 0))                 # how far across the wire
    side = np.where(L.X < x, out - 19.5, 19.5 - out) * 0.6 + np.where(L.Y < 90, (out - 19.5) * 0.4, 0)
    a.tone(m, side, ["violet", "lilac", "cream"], [-0.75, -0.15], 0.0)
    band = T.stroke([(x - 13.2, y - 2.2), (x - 4.2, y + 1.2), (x + 4.2, y - 1), (x + 12.6, y - 7.4)], 6, cap=False)
    edge(a, T.ell(x, y, r))
    m, _ = P.orb(a, x, y, r, ["night", "plum", "violet", "lilac"], [-0.72, -0.26, 0.80], marks=[(band, *P.WHITE)], line=None)
    P.comet(a, [(40, 133), (64, 129), (84, 119), (x, y)], 20, over=m, reach=6, where=~T.grow(wire, 1))


def mallet(a):
    """A turned head with two painted bands, its handle going down behind the bird's back."""
    grip = T.stroke([(20, 60), (32.5, 87)], 4.4, smooth=False, cap=False)
    n, _, _ = L.tube([(20, 60), (32.5, 87)], 2.4)
    edge(a, grip)
    a.tone(grip, L.lit(n), GOLD[1:3], [0.10], 0.0)
    q = T.turned(20.5, 57.5, -24)
    body = T.poly([q(-9, -8), q(9, -8), q(9, 8), q(-9, 8)]) | T.ell(*q(-9, 0), 2.6, 8, -24)
    cap = T.ell(*q(9, 0), 3.2, 8, -24)
    edge(a, body | cap)
    n, s, _ = L.tube([q(-12, 0), q(12, 0)], 8.0)
    v = L.lit(n)
    a.tone(body, v + 0.06 * L.noise(3.0, 2, 3.0, 1.0), GOLD, [-0.95, -0.42, 0.10, 0.93], [0.0, 0.0, 0.12, 0.0], least=2)
    for k in (0.20, 0.66):
        a.tone(body & (s > k) & (s < k + 0.15), v, ["night", "plum", "violet", "lilac"], [-0.9, -0.30, 0.80], 0.0)
    a.put(cap, "wood")                                               # the end grain, turned away from the lamp
    a.put(T.ell(*q(9, 0), 2.0, 5.6, -24), "plum")
    a.put(T.ell(*q(9, 0), 1.0, 3.4, -24), "wood")


def flamingo(a):
    leg = T.text(LEG, 40, 100, "h")
    edge(a, leg)
    a.tone(leg, L.lit(L.inflate(leg)), PINK, [-2, -0.05, 0.97], 0.0)
    a.put(leg & (T.YY > 116) & ~T.shift(leg, 0, 1), "cream")         # the foot's top, catching the lamp
    bird = T.text(BIRD, 10, 47, "".join(INK))
    skin = T.text(BIRD, 10, 47, "hpc")
    edge(a, bird)
    v = L.lit(L.inflate(skin))
    neck = (T.YY < 96) & (T.XX < 78) & ((T.YY > 66) | (T.XX < 57))
    a.tone(skin, v - 0.17 * neck, PINK, [-0.62, -0.06, 0.945 - 0.17], [0.10, 0.17, 0.0])
    wing(a, skin, v)
    grasp(a)
    head(a)


def wing(a, skin, v):
    """The folded wing over the body: a form of its own, three long feathers at its tip."""
    m = T.poly(T.curve([(9, 100), (17, 95), (28, 88), (38, 83), (46, 84), (52, 90), (53, 96), (45, 100), (33, 103), (20, 106), (12, 104)], closed=True)) & skin
    w = L.lit(L.inflate(m, 0.9))
    a.put(T.rim(m, 1) & skin & (T.YY > 86), "plum")
    a.tone(m, w + 0.05 * L.noise(5, 3), PINK, [-0.9, -0.22, 0.93], [0.0, 0.16, 0.10], least=2)
    for pts in ([(12, 100), (22, 98), (33, 94), (42, 90)], [(14, 103), (26, 101), (37, 98), (46, 94)]):
        a.line(pts, "plum", where=m, smooth=True)
        a.line([(x, y + 1) for x, y in pts[1:]], "cream", where=m & (w > 0.35), smooth=True)


def grasp(a):
    """Three feathers folded over the mallet's handle."""
    for x, y, t in ((36.5, 84.5, 24), (32.0, 83.0, 8), (27.5, 84.0, -14)):
        m = T.ell(x, y, 2.7, 5.2, t) & (T.YY < 90)
        a.put(T.rim(m, 1) & (T.YY < 88), "black")
        a.put(m, "hot")
        a.put(m & ~T.shift(m, -1, 0), "plum")
        a.put(m & ~T.shift(m, 1, 1) & (T.YY < 82), "cream")


def head(a):
    """The eye that has seen better shots, and the beak."""
    beak = T.text(BIRD, 10, 47, "gw")
    a.tone(beak, L.lit(L.inflate(T.text(BIRD, 10, 47, "gwk") & (T.XX > 68))), GOLD[2:], [0.10, 0.93], [0.10, 0.0], least=2)
    drawn(a, BIRD, 10, 47, "k")
    sheen = T.text(BIRD, 10, 47, "v") & (T.XX > 76)
    a.put(sheen, "violet")
    a.put(sheen & ~T.shift(sheen, 0, 2), "lilac")
    lid = T.text(BIRD, 10, 47, "v") & (T.XX < 76)
    a.tone(lid, -L.Y, ["plum", "violet", "lilac"], [-54.0, -52.0], 0.0)
    a.put(T.text(BIRD, 10, 47, "c") & (T.XX > 56), "cream")


def shadows(a):
    """The bird's, the hoop's and the ball's, all to the lower right; the
    corners of the lawn go dark."""
    for m in (T.ell(66, 121, 30, 4.0) | T.stroke([(48, 122), (62, 121)], 3, smooth=False), T.ell(112, 121, 13, 3.2) | T.stroke([(83, 122), (96, 126)], 3, smooth=False)):
        a.put(m, "night")
    a.step(T.box(0, LAWN + 1, 128, 128), 2.4 * np.clip(np.hypot((L.X - 56) / 92, (L.Y - 92) / 48) - 0.70, 0, 1), TURF, q=4)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "grass": "#2BB552", "grass0": "#137A3C", "wood": "#C8703A"})
    garden(a)
    shadows(a)
    hoop(a)
    mallet(a)
    flamingo(a)
    a.title(HERE / "art" / "title.txt", y=3)
    a.title(HERE / "art" / "title2.txt", y=22)
    a.px([(115, 31)], "hot")                                    # a nick in the last S
    a.px([(116, 31)], "black")
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
