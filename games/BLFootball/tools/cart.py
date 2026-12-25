"""Gridiron's cover: straight through the uprights.

    python tools/cart.py [out.png]      writes docs/cart.png

The football comes at you on fire, spinning, dead set on the gap between the
posts, and the whole stadium leans with it. Lit from the top left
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

# the stadium leans, one down for five across: its own grid, so that every edge of it steps evenly
U, V = T.XX + T.YY // 5, T.YY - T.XX // 5

CX, CY, LONG, HIGH, LEAN = 66, 69, 46, 26, -31      # the ball: its middle, half its length and height
at = T.turned(CX, CY, LEAN)                         # x along the ball to its nose, y across it, down
HIDE = (["night", "plum", "brown", "tan"], [-0.66, -0.16, 0.40])
LACE = ["##....", "###...", ".##...", ".###..", "..##..", "..###.", "...##.", "...###", "....##"]
PIPE = ["brown", "tan", "gold", "cream"]


def stadium(a):
    """The stand, the boards along the field, the field and its lines."""
    a.fill("night")
    a.step(T.YY > 38, np.clip((V - 46) / 16, 0, 0.75) * (V < 90), {"night": "plum"}, q=4)      # the lamps' haze over the stand
    people(a)
    a.put((V >= 80) & (V < 87), "plum")
    a.put(V == 80, "violet")
    a.put((V >= 82) & (V < 85) & ((U // 9) % 2 == 0), "hot")
    field = V >= 87
    a.put(field, "grass")
    a.put(V == 87, "black")
    far = np.hypot((L.X - 46) / 92, (L.Y - 104) / 44)
    a.step(field, 2.6 * np.clip(far - 0.66, 0, 0.4), {"grass": "night"}, q=4)
    line = (V >= 107) & (V < 110)                                   # the line the post stands on
    a.put(line, "cream")
    a.put(line & (far > 0.88), "lilac")


def people(a):
    """The crowd, on the stadium's own slope."""
    P.crowd(a, (V < 80) & (T.YY > 36), 50, 82, slope=0.2, up=1)


def pipe(a, m, across, bright=0.0):
    """Painted steel: light along its near edge, its own shade on the far one."""
    v = np.sqrt(np.clip(1 - across ** 2, 0, 1)) * 0.58 - across * 0.62 + bright
    a.put(T.rim(m, 1), "black")
    a.tone(m, v, PIPE, [-0.30, 0.18, 0.80], 0.0)


def goal(a):
    """The posts and the bar; the uprights end where the lettering begins."""
    box = lambda u, v, w, h: (U >= u) & (U < u + w) & (V >= v) & (V < v + h)
    a.cast(box(80, 109, 30, 4), {"grass": "night", "night": "night", "cream": "lilac", "lilac": "lilac"})
    pipe(a, box(72, 91, 8, 99) & (T.YY < 121), (U - 75.5) / 4)
    for u in (24, 120):
        pipe(a, box(u, 0, 7, 97) & (T.YY > 34), (U - u - 3) / 3.5)
    pipe(a, box(24, 91, 103, 7), (V - 94) / 3.5)
    for u in (24, 120):                                             # the uprights stand in it: no line across the joint
        m = box(u, 88, 7, 6)
        a.tone(m, np.sqrt(np.clip(1 - ((U - u - 3) / 3.5) ** 2, 0, 1)) * 0.58 - (U - u - 3) / 3.5 * 0.62, PIPE, [-0.30, 0.18, 0.80], 0.0)


def football(a):
    m, n, along, u = P.football(a, CX, CY, LONG, HIGH, LEAN, *HIDE, soft=[0.15, 0.18, 0.17])
    v = L.lit(n)
    # the seam and its laces, along the top
    line = [at(x, -HIGH * 0.60 * (1 - abs(x / LONG) ** 2.4) ** 0.8) for x in np.linspace(-24, 22, 15)]
    a.put(T.stroke(line, 1.3, smooth=False, cap=False) & m, "plum")
    for x in (-13, -4.5, 4, 12.5):
        x, y = at(x, -HIGH * 0.60 * (1 - abs(x / LONG) ** 2.4) ** 0.8)
        bar = T.text(LACE, round(x - 3), round(y - 4.5))
        a.put(T.shift(bar, 1, 1) & m, "plum")
        a.put(bar & m, "cream")
    a.put(m & (u > 0.90) & (np.abs(along) < 0.60), "violet")         # the hall's light along its far side
    t = T.turned(CX + 7, CY + 7, LEAN + 17)
    P.face(a, lambda x, y: t(x * 7.6, y * 7.6), 7.6, "cross", where=m, ang=LEAN + 17, open_=True, look=(0.8, 0.6))
    return m


def draw():
    a = L.Art({"lilac": "#B9A4E8", "brown": "#A5441C", "tan": "#E07A2A", "grass": "#1C9447"})
    stadium(a)
    goal(a)
    P.comet(a, [(-12, 150), (4, 124), (22, 102), (52, 78)], 36, over=football(a))
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
