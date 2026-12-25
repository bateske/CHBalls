"""Silver Circuit's cover: the silver ball on its rails, over the wordmark.

    python tools/cart.py [out.png]      writes docs/cart.png

A steel ball runs down a wireform against the sunset, the city and the hills
behind it in the polish; under the wordmark the two flippers wait. The
lettering is the collection's (tools/art/title.txt, title2.txt), the same on
the title screen (tools/title.py); PINBALL and the count are read off the
first picture (tools/art/cover.png); the rest is drawn here in the
collection's colours, under its lamp (docs/style-guide.md, "Covers and the
game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402
from PIL import Image  # noqa: E402

HZ = 45                                                  # the ground
BX, BY, R = 64, 27, 21                                    # the ball


def dusk(a):
    """The sun in bands behind the ball, a haze round it, hills in neon line,
    the city and its lit windows."""
    a.fill("night")
    a.stars([(3, 4), (17, 5), (28, 3, 2), (45, 2), (80, 2), (88, 5), (109, 9, 2), (121, 8), (101, 9), (7, 15), (118, 20), (12, 8), (35, 7)])
    a.step(T.YY < HZ, np.clip(1.75 - np.hypot((L.X - BX) / 1.5, L.Y - 38) / 27, 0, 0.9), {"night": "plum"}, q=4)
    sun = T.ell(BX, 38, 35, 32)
    band = np.zeros((T.N, T.N), bool)
    for y0, y1 in ((0, 19), (21, 26), (28, 32), (34, 36)):
        band |= (T.YY >= y0) & (T.YY < y1)
    a.tone(sun & band, -L.Y, ["hot", "orange", "gold"], [-33, -27], 0.0)
    for hill in ([(0, 45), (0, 33), (8, 24), (15, 32), (22, 27), (31, 37), (37, 31), (48, 45)], [(82, 45), (91, 35), (98, 40), (110, 31), (119, 36), (128, 27), (128, 45)]):
        m = T.poly(hill)
        a.put(m, "night")
        a.line(hill[1:-1], "violet")
        for x, y in hill[1:-1]:
            if y < 34:
                a.line([(x, y + 1), (x - 5, HZ)], "indigo")
    for x, w, h, lit in ((18, 7, 9, 0), (26, 5, 13, 1), (84, 6, 9, 1), (91, 5, 15, 0), (97, 8, 11, 1), (106, 5, 18, 0), (112, 7, 12, 1), (120, 5, 8, 0)):
        a.put(T.box(x, HZ - h, w, h), "black")
        for j in range(HZ - h + 2, HZ - 1, 3):
            for i in range(x + 1, x + w - 2, 3):
                if (i * 7 + j * 5 + lit) % 4 < 2:
                    a.put(T.box(i, j, 2, 1), "gold" if (i + j) % 3 else "hot")
    a.put(T.box(0, HZ, 128, 83), "night")


def wire(a, pts, w=3):
    """One steel wire of the ramp: a black line, the lamp along its top."""
    m = T.stroke(pts, w, w, cap=False)
    n, s, u = L.tube(pts, w / 2)
    a.put(T.rim(m, 1), "black")
    a.tone(m, -u, ["indigo", "blue", "cream"], [-0.34, 0.28], 0.0, scrap=0, least=1)


def ball(a):
    """The chrome: the sky brightening down to a hard horizon, the city and the
    sun in the floor under it, the lamp as a window in its shoulder."""
    m = P.disc(BX, BY, R)
    n = L.ball(*P.fit(BX, BY, R))
    a.put(T.rim(m, 1), "black")
    a.put(T.shift(m, 1, 1) & ~m, "black")
    x = n[..., 0]
    h = n[..., 1] - 0.30 * x ** 2 + 0.05 * x + 0.22                     # 0: the horizon, high enough to clear the rails
    a.put(m, "indigo")
    sky = m & (h < 0)
    v = np.clip(1.02 + h * 0.98, 0, 1) - 0.62 * np.clip(x - 0.30, 0, 1) - 0.25 * np.clip(-x - 0.62, 0, 1)
    a.tone(sky, v, ["indigo", "blue", "lilac", "cream"], [0.18, 0.50, 0.95], 0.0)
    a.put(P.crescent(BX, BY, R, 1.4, 215, 66) & m, "lilac")             # the evening round its edge
    lamp = T.ell(BX - R * 0.36, BY - R * 0.55, R * 0.34, R * 0.17, -34) & sky
    a.put(lamp, "cream")
    floor = m & (h >= 0)
    a.tone(floor, h, ["indigo", "blue", "lilac"], [0.62, 0.98], 0.08, least=2)
    for x0, k in ((-15, 3), (-9, 5), (-3, 2.5), (4, 3), (10, 5.5), (15, 3)):                                              # the hills standing on it
        a.put(m & (h > -(k - np.abs(L.X - BX - x0) * 0.75) / R) & (h < 0.06), "night")
    for x0, w, k in ((-1, 3, 5), (3, 2, 7), (6, 3, 4)):                                                                    # and a few roofs between them
        a.put(m & (L.X > BX + x0) & (L.X < BX + x0 + w) & (h > -k / R) & (h < 0.06), "night")
    a.put(floor & (h < 0.07), "night")
    for y0, y1, w, c in ((0.12, 0.20, 0.50, "gold"), (0.25, 0.33, 0.40, "orange"), (0.38, 0.46, 0.30, "hot")):            # the sun, lying in the floor
        a.put(floor & (h > y0) & (h < y1) & (np.abs(x + 0.04) < w), c)
    a.put(P.crescent(BX, BY, R, 1.8, 50, 46) & m, "violet")
    back = P.crescent(BX, BY, R, 3.4, 158, 44) & m & (h > 0.10)
    a.tone(back, -L.X, ["blue", "lilac", "cream"], [-(BX - R * 0.72), -(BX - R * 0.86)], 0.0)


def words(a):
    a.title(HERE / "art" / "title2.txt", y=71)
    a.title(HERE / "art" / "title.txt", y=48)
    src = np.array(Image.open(HERE / "art" / "cover.png").convert("RGB"))
    m = (src == (187, 255, 255)).all(-1) & (T.YY >= 95) & (T.YY < 104) & (T.XX > 28) & (T.XX < 100)
    a.put(m, "mint2")
    for y, x, c in ((97, 23, "violet"), (99, 27, "mint1"), (101, 23, "plum")):
        a.put(T.box(1, y, x, 1) | T.box(127 - x, y, x, 1), c)


def apron(a):
    """The foot of the table: the lamp on its floor, the card with the count
    screwed down between the flippers."""
    a.step(T.box(1, 105, 126, 22), 1.55 - np.hypot((L.X - 64) / 58, (L.Y - 122) / 17), {"night": "plum"}, q=4)
    plate = T.poly([(33, 110), (95, 110), (99, 115.5), (95, 121), (33, 121), (29, 115.5)])
    a.put(T.shift(T.grow(plate), 2, 3), "night")
    a.put(T.rim(plate, 1), "black")
    a.put(plate, "indigo")
    a.put(plate & ~T.shift(plate, 0, 1), "lilac")
    a.put(plate & ~T.shift(plate, 0, -1), "violet")
    for x in (32, 95):
        a.put(T.box(x, 115, 2, 2), "violet")
        a.px([(x, 115)], "cream")
    src = np.array(Image.open(HERE / "art" / "cover.png").convert("RGB"))
    count = (src == (255, 238, 153)).all(-1) & (T.YY >= 110) & (T.YY < 121)
    a.put(T.shift(count, 1, 1) & plate, "night")
    a.put(count, "gold")
    a.put(count & (T.YY < 115), "cream")


def flipper(a, p, q):
    """A flipper lying on the table: its shadow, the rubber round it, the
    plastic lit from the top left, the bolt it turns on."""
    whole = T.stroke([p, q], 13, 7.5, smooth=False)
    thick = whole | T.shift(whole, 0, 1) | T.shift(whole, 0, 2)
    a.put(T.shift(T.grow(thick), 3, 3) & (T.YY < 127), "black")
    a.put(T.rim(thick, 1), "black")
    a.put(thick, "plum")                                                   # the rubber's side
    n, s, u = L.tube([p, q], [6.5, 3.75])
    v = L.lit(n)
    a.tone(whole, v, ["plum", "hot"], [-0.45], 0.0)
    top = T.stroke([p, q], 9, 4, smooth=False)
    a.tone(top, v, ["lilac", "cream"], [0.18], 0.10, least=2)
    x, y = p
    a.put(T.ell(x, y, 2.7), "violet")
    a.put(T.ell(x - 0.5, y - 0.5, 2.0), "lilac")
    a.put(T.box(int(x) - 1, int(y) - 1, 1, 1), "cream")


def draw():
    a = L.Art({"lilac": "#C3C8FF", "blue": "#6E7CE0", "indigo": "#4527A0", "orange": "#FF8A1F"})
    dusk(a)
    for w in ([(-4, 9), (18, 14), (42, 19), (70, 19), (100, 11), (132, -3)], [(-4, 16), (18, 21), (42, 26), (70, 26), (100, 18), (132, 4)]):
        wire(a, w)                                       # the ramp going round behind it
    ball(a)
    up, down = [(-4, 38), (20, 39), (44, 38), (66, 35), (90, 28), (132, 13)], [(-4, 45), (22, 46), (48, 45), (70, 42), (94, 35), (132, 20)]
    wire(a, up)
    wire(a, down)
    words(a)
    apron(a)
    flipper(a, (9.5, 111.5), (25, 119))
    flipper(a, (118.5, 111.5), (103, 119))
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
