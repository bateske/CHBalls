"""Soccer's cover: top corner.

    python tools/cart.py [out.png]      writes docs/cart.png

A night match: the ball burns past an open goal, dragging the net with it.
Lit from the top left (docs/style-guide.md, "Covers and the game menu").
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

BX, BY, R = 78, 76, 25
TURF = {"grass": "grass0", "grass0": "grass1", "grass1": "night"}
SHADE = {"grass": "grass1", "grass0": "grass1", "grass1": "night", "cream": "lilac", "lilac": "violet"}


def net(x, y):
    """A knot of the net, dragged along by the ball; the frame holds its edges."""
    dx, dy = x - BX, y - BY
    hold = lambda d, w: min(max(d / w, 0), 1)
    k = math.exp(-(dx * dx + dy * dy) / 1500.0) * hold(x - 18, 26) * hold(110 - x, 18) * hold(y - 46, 18) * hold(106 - y, 22)
    return x + 10 * k + dx * 0.25 * k, y - 9 * k + dy * 0.25 * k


def stand(a):
    """The far stand in the dark, and the lit boards at the edge of the pitch."""
    P.crowd(a, T.box(1, 60, 126, 37), 65, 98, up=1)
    a.put(T.box(1, 96, 126, 9), "plum")
    a.put(T.box(1, 96, 126, 1), "violet")
    for i in range(-1, 9):
        a.put(T.poly([(i * 18 + 6, 98), (i * 18 + 15, 98), (i * 18 + 12, 103), (i * 18 + 3, 103)]), "hot")


def draw():
    a = L.Art({"lilac": "#B9A4E8", "grass": "#2BB552", "grass0": "#137A3C", "grass1": "#0B4F3C"})
    a.fill("night")
    stand(a)
    # the pitch, mown in broad stripes, lit where the ball is
    pitch = T.box(0, 104, 128, 24)
    a.put(pitch, "grass0")
    for k in range(-5, 6, 2):                                                   # stripes running away from us, to a point far behind the goal
        x0, x1 = k * 11, (k + 1) * 11
        a.put(T.poly([(64 + x0, 103), (64 + x1, 103), (64 + x1 * 2.5, 128), (64 + x0 * 2.5, 128)]), "grass")
    a.put(T.box(0, 107, 128, 3), "cream")
    # the net: cords with knots
    goal = T.box(15, 46, 98, 60)
    for i in range(-3, 14):
        a.line([net(20 + i * 11, 40 + j) for j in range(70)], "violet", where=goal)
        a.line([net(10 + j, 46 + i * 11) for j in range(110)], "violet", where=goal)
    # posts and bar: round, lit from the left and from above
    for x in (12, 110):
        m = T.box(x, 40, 6, 68)
        a.put(T.rim(m, 1), "black")
        a.tone(m, -(L.X - x - 1.4) / 4.6, ["violet", "lilac", "cream"], [-0.72, -0.28], 0.0)
    bar = T.box(12, 40, 104, 6)
    a.put(T.rim(bar, 1), "black")
    a.tone(bar, -(L.Y - 40 - 1.4) / 4.6, ["violet", "lilac", "cream"], [-0.72, -0.28], 0.0)
    # its shadow, and the light falling off towards the corners
    a.cast(T.ell(98, 120, 25, 4.4), SHADE)
    a.step(pitch, 3.0 * np.clip(np.hypot((L.X - 62) / 80, (L.Y - 104) / 44) - 0.62, 0, 1), TURF, q=4)
    # the shot
    P.comet(a, [(2, 140), (26, 122), (52, 100), (76, 78)], 44, over=P.soccer(a, BX, BY, R, turn=(36, 24, 6)))
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
