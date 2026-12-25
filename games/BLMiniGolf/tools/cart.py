"""Mini Golf's cover: up the ramp and through the mill.

    python tools/cart.py [out.png]      writes docs/cart.png

The hole everybody remembers: a whitewashed mill with canvas sails, a red ramp
up to its dark gate, and the volcano of the last hole going off behind. One lamp, top left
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

HX, HY = 75, 74                  # the pixel the sails turn on; the mill is even about its column
FOOT = 111                       # the mill's last row
DOOR = 88                        # the top of its gate
CONE = 28, 57                    # the middle of the volcano's crater
SILL = 105                       # where the ramp meets it
RAMP = ((66, SILL), (85, SILL), (77, 126), (38, 126))      # its corners: far left, far right, near right, near left


def even(y0, half):
    """A shape even about the mill's middle: half its width, row by row from y0."""
    m = np.zeros((T.N, T.N), bool)
    for y, w in enumerate(half, y0):
        m[y, HX - w:HX + w + 1] = True
    return m


def arms(u0, u1, v0, v1):
    """Four straight pieces round the hub, a quarter turn apart, on the exact
    diagonals: from v0 to v1 steps out, from u0 to u1 across."""
    x, y = T.XX - HX, T.YY - HY
    m = np.zeros((T.N, T.N), bool)
    for _ in range(4):
        m |= (x - y >= u0) & (x - y <= u1) & (x + y >= v0) & (x + y <= v1)
        x, y = y, -x
    return m


def night(a):
    """The volcano, the game's last hole, going off behind the rail: its glow
    in the air, a painted cone, lava over the lip, a few stars."""
    x, y = CONE
    a.step(T.YY < 90, 1.45 * L.glow(x, y, 50, 38), {"night": "plum"}, q=4)
    a.stars([(112, 45), (121, 54, 2), (99, 50), (6, 50)])
    m, n, _, _ = L.lathe(x + 0.5, y, 0, [(0, 9.5), (8, 13.5), (18, 21), (29, 34), (44, 48)])
    a.put(T.rim(m, 1), "black")
    a.tone(m, L.lit(n) + 0.16 * L.noise(5, 3), ["night", "plum", "rust"], [-0.72, 0.36], [0.04, 0.12])
    # what it throws, up out of the crater
    jet = T.poly([(x - 6, y + 1), (x - 7, y - 4), (x - 5, y - 8), (x - 3, y - 5), (x, y - 12), (x + 3, y - 6), (x + 6, y - 9), (x + 7, y - 3), (x + 6, y + 1)])
    a.put(T.rim(jet, 1) & (T.YY < y), "hot")
    a.put(jet, "gold")
    a.put(T.poly([(x - 3, y + 1), (x - 1, y - 7), (x + 3, y + 1)]), "cream")
    # the lip in front of it, and one river winding down
    a.put(T.box(x - 9, y + 1, 19, 1) | T.box(x - 8, y + 2, 17, 1), "rust")
    a.put(T.box(x - 10, y + 1, 1, 1) | T.box(x + 10, y + 1, 1, 1) | T.box(x - 9, y + 2, 1, 1) | T.box(x + 9, y + 2, 1, 1) | T.box(x - 8, y + 3, 17, 1), "black")
    river = T.stroke([(x + 1, y + 1), (x + 2, y + 6), (x - 1, y + 11), (x + 2, y + 16), (x + 1, y + 24)], 4.6, 6.4) & (T.YY > y)
    a.put(T.rim(river, 1) & (T.YY > y + 1), "night")
    a.put(river, "hot")
    a.put(T.shift(river, 1, 0) & T.shift(river, -1, 0), "gold")
    for u, v in ((-13, -5), (13, -3), (-18, 3), (17, 5)):
        a.put(T.box(x + u, y + v, 3, 3) & ~T.box(x + u + 2, y + v + 2, 1, 1), "hot")
        a.put(T.box(x + u, y + v, 2, 2), "gold")


def course(a):
    """The carpet in its rail, one corner at the left; the mill's shadow on it."""
    for x, y, y1, c in ((20, 77, 87, "black"), (20, 78, 88, "lilac"), (20, 79, 89, "violet"), (22, 82, 93, "plum"), (24, 85, 97, "black"), (24, 86, 98, "grass0"),
                        (25, 90, 103, "grass")):
        a.put(T.poly([(0, y1), (x, y), (128, y), (128, 128), (0, 128)]), c)
    pool = 1.10 - np.hypot((L.X - 56) / 74, (L.Y - 106) / 27)
    a.step(T.YY > 88, np.clip(0.55 - 2.6 * pool, 0, 1), {"grass": "grass0"}, q=4)
    a.put(T.poly([(HX, 107), (HX + 20, 101), (128, 107), (128, 119), (HX + 12, 118), (HX, 119)]) & a.pic.where("grass"), "grass0")


def mill(a):
    """Whitewash over brick, a tin cap, the gate and its ramp."""
    m, n, y, u = L.lathe(HX + 0.5, HY, 0, [(-13, 12.6), (0, 13.6), (24, 17.0), (FOOT - HY + 0.5, 19.6)])
    a.put(T.rim(m, 1), "black")
    a.put(T.shift(m, 1, 0) & ~m, "black")
    v = L.lit(n) - 0.35 * np.clip(1 - (L.Y - HY + 9) / 9, 0, 1)                          # the cap's shadow on it
    a.tone(m, v, *P.WHITE, 0.0)
    for bx, by in ((59, 97), (61, 100), (58, 103), (66, 84), (69, 87), (89, 92), (91, 99), (88, 102), (92, 106)):      # the brick showing through
        b = T.box(bx, by, 4, 1) & m
        a.tone(b, v, ["night", "plum", "violet", "lilac"], [-0.60, -0.20, 0.25], 0.0, scrap=0)
    cap = even(HY - 24, [2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 14, 14, 15, 15, 15])
    a.put(T.rim(cap, 1), "black")
    a.put(T.shift(cap, 1, 1) & ~cap, "black")
    a.tone(cap, L.lit(L.ball(HX + 0.5, HY - 7, 15.5, 17.5)), ["night", "plum", "hot"], [-0.45, 0.10], [0.0, 0.10], least=2)
    for x in (-6, 6):                                                                     # its seams
        a.put(T.stroke([(HX + 0.5, HY - 24), (HX + 0.5 + x * 0.75, HY - 17), (HX + 0.5 + x * 1.2, HY - 7)], 1.0, cap=False) & cap, "plum")
    a.stamp(HX - 6, HY - 20, ["..##", ".##.", "##.."], {"#": "cream"})
    # the gate: an arch of dressed stone, dark inside
    a.tone(even(DOOR, [4, 7, 9, 11, 12] + [13] * (FOOT - DOOR - 4)), v, ["plum", "violet", "lilac"], [-0.62, -0.05], 0.0, scrap=0)
    a.put(even(DOOR + 2, [4, 7, 9, 10] + [10] * (SILL - DOOR - 5)), "black")
    ramp(a)
    sails(a)


def ramp(a):
    """The ramp up to the gate: red boards between two gold rails, its side in
    the shade, the arch's shadow across its top."""
    at = lambda u, v: T.quad_at(RAMP, u, v)
    top = T.poly(RAMP)
    side = T.poly([RAMP[1], (RAMP[1][0], FOOT + 1), (RAMP[2][0] + 1, RAMP[2][1] + 1), RAMP[2]])
    a.put(T.rim(top | side, 1) & (T.YY >= SILL), "black")
    a.put(side, "plum")
    a.put(top, "hot")
    for v in (0.24, 0.38, 0.55, 0.76):                                          # where the boards meet
        a.put(top & (T.YY == int(at(0.5, v)[1])), "plum")
    for u in (0.0, 0.90):
        a.put(T.poly([at(u, 0), at(u + 0.10, 0), at(u + 0.10, 1), at(u, 1)]) & top, "gold")
    a.put(T.poly([at(0.0, 0.10), at(0.035, 0.10), at(0.035, 1), at(0.0, 1)]) & top, "cream")      # the lamp along the near one
    a.step(top & (T.YY < SILL + 3), np.ones((T.N, T.N)), {"hot": "plum", "gold": "rust", "cream": "gold"})


def sails(a):
    """Four canvas sails on a cross of spars: laths, a light edge, a dark one."""
    board, spar = arms(-5, 5, 18, 48), arms(-1, 1, 0, 48)
    a.put(T.rim(board | spar, 1), "black")
    a.put(T.shift(board | spar, 1, 1) & ~(board | spar), "black")
    a.put(spar, "rust")
    x, y = T.XX - HX, T.YY - HY
    a.put(board, "gold")
    a.put(arms(-5, -4, 18, 48) | arms(2, 5, 18, 48) & ((x + y) % 2 == 0) & (np.abs(x) + np.abs(y) > 20), "cream")
    a.put(arms(4, 5, 18, 48), "rust")
    for v in (18, 28, 38, 47):
        a.put(arms(-5, 5, v, v + 1), "rust")
    a.put(arms(0, 0, 18, 48), "rust")
    hub = (HX + 0.5, HY + 0.5, 4.5)
    P.orb(a, *hub, ["plum", "rust", "gold", "cream"], [-0.45, 0.10, 0.90], glint=None)


def flag(a, x, y, h):
    """The cup with its middle at (x, y), its pin h high, a pennant flying in towards the mill."""
    for j, k in enumerate((4, 6, 7, 6, 4), -2):
        a.put(T.box(x - k, y + j, 2 * k + 1, 1), "black")
    cloth = T.poly([(x, y - h), (x - 19, y - h + 7.5), (x, y - h + 15)])
    a.shape(cloth, "hot", [(~T.shift(cloth, 0, -3), "plum"), (cloth & (np.abs(L.X - x + 7 - 2 * np.sin(L.Y * 0.35)) < 1), "plum")])
    a.shape(T.box(x - 1, y - h, 3, h), "cream", [(T.box(x, y - h, 1, h), "lilac"), (T.box(x + 1, y - h, 1, h), "violet")])


def ball(a, x, y, r):
    a.cast(T.ell(x + 7, y + r - 1, r + 1, 5), {"grass": "grass0", "grass0": "night"})
    P.comet(a, [(-8, 136), (8, 122), (x, y)], 24, over=P.golf(a, x, y, r, rim=("violet", 1.6, 50, 60)), reach=7)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "rust": "#C4521E", "grass": "#2BB552", "grass0": "#137A3C"})
    a.fill("night")
    night(a)
    course(a)
    flag(a, 117, 104, 48)
    mill(a)
    ball(a, 24, 107, 14)
    a.title(HERE / "art" / "title.txt", y=3)
    a.title(HERE / "art" / "title2.txt", y=21)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
