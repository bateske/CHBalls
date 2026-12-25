"""Pong's cover: the rally.

    python tools/cart.py [out.png]      writes docs/cart.png

The oldest ball game there is, as everybody remembers it: two bats, a dashed
line, a ball coming off the wall. The bats take it personally: the red one is
cross, the green one thinks this is easy. Lit from the top left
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

TOP, BOT = 45, 119                      # the court, between its two walls
BALL = (77, 82, 13)


def court(a):
    """A dark table with the light in its middle; two walls of neon tube, their
    glow on it, the dashed line."""
    a.fill("night")
    m = T.box(1, TOP, 126, BOT - TOP)
    a.tone(m, 1.0 - np.hypot((L.X - 66) / 42, (L.Y - 82) / 42), ["night", "ink", "plum"], [0.10, 0.50], [0.10, 0.08], q=4)      # a lamp over the ball
    for y, s in ((TOP - 4, 1), (BOT, -1)):
        a.put(T.box(0, y - 1, 128, 6), "black")
        for i, c in enumerate(("lilac", "violet", "violet", "plum")):
            a.put(T.box(0, y + i, 128, 1), c)
    a.put(T.box(0, BOT + 5, 128, 6), "night")
    for y in range(TOP + 4, 114, 13):
        a.put(T.box(63, y + 1, 4, 8), "black")
        a.put(T.box(62, y, 4, 8), "violet")
        a.put(T.box(62, y, 4, 1) | T.box(62, y, 1, 8), "lilac")


def bat(a, x, y, w, h, ramp, side, d=5):
    """A moulded slab: its face, a bevel that takes the light, its thickness."""
    m = T.box(x + 1, y, w - 2, h) | T.box(x, y + 1, w, h - 2)            # the corners a pixel off
    block = m.copy()
    for k in range(1, d + 1):
        block |= T.shift(m, k, k)
    a.put(T.rim(block, 1), "black")
    a.put(block, side[1])
    a.put(block & ~T.shift(block, -1, -1), side[0])
    a.put(m, ramp[2])
    v = 0.86 - (L.X - x) / w * 0.42 - (L.Y - y) / h * 0.44
    face = T.box(x + 2, y + 2, w - 4, h - 4)
    a.tone(face, v, ramp[1:3], [0.26], 0.13, least=2)
    a.put(m & ~T.shift(m, -2, -2), ramp[1])                             # the bevel: two sides in shade ...
    a.put(m & ~T.shift(m, 2, 2), ramp[3])                               # ... two in the light
    a.put(T.box(x + 1, y + 1, 5, 1) | T.box(x + 1, y + 1, 1, 4), "cream")
    for x0, k in ((0.62, 4), (0.86, 1.6)):                              # the lamp in its gloss
        a.put(T.stroke([(x + w * x0, y + 3), (x + w * (x0 - 0.42), y + h * 0.27)], k, smooth=False, cap=False) & face, ramp[3])
    return m


def bounce(a, p, wall, q, w, ball):
    """The shot, folded at the wall: one trail, cooling all the way back to the bat."""
    for y0, y1 in ((p[1], 2 * wall - q[1]), (2 * wall - p[1], q[1])):
        P.comet(a, [(p[0], y0), (q[0], y1)], w, where=T.YY < wall, over=ball, reach=7)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "wine": "#8E0F3C", "teal": "#14A79C", "ink": "#34205E"})
    court(a)
    inside = T.box(1, TOP, 126, BOT - TOP - 1)
    # the shot: down off the red bat, up off the wall
    wall = BOT - 1
    a.cast(T.ell(BALL[0] + 8, BALL[1] + 12, 14, 12) & inside, {"plum": "ink", "ink": "night", "night": "night", "violet": "plum"})
    m, _ = P.orb(a, *BALL, *P.WHITE, rim=("mint1", 1.6, 20, 60))
    bounce(a, (18, 78), wall, BALL[:2], 25, m)
    P.hit(a, 47, wall, [18, 13, 20, 12, 12, 20, 13], 0.42, rot=0, ramp=("gold", "cream"), shrink=(1.0, 0.62), where=T.YY < wall)
    # the two of them
    m = bat(a, 5, 56, 22, 52, ["night", "wine", "hot", "cream"], ["night", "wine"])
    P.face(a, lambda x, y: (16 + x * 5.0, 76 + y * 5.0), 5.4, "cross", where=m, open_=True, look=(0.9, 0.4))
    m = bat(a, 97, 50, 22, 52, ["night", "teal", "mint1", "mint2"], ["plum", "violet"])
    P.face(a, lambda x, y: (108 + x * 5.0, 71 + y * 5.0), 5.4, "smug", where=m, open_=True, look=(-0.9, 0.9))
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
