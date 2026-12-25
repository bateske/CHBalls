"""Marble Rush's cover: the last stretch.

    python tools/cart.py [out.png]      writes docs/cart.png

The game as it looks, close up: the road's teal facets, its violet and plum
walls and the night below. Your marble comes over the crest with its tail
behind it, the bright ramp and the chequered finish right in front of it and
the flag out over the void; INKY, the black marble, has been left behind and
scowls. The road behind the lettering is one quiet facet. Two glass marbles
under one lamp, top left (docs/style-guide.md, "Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

# a tile's colour and its grid line, by which way it falls: right, nowhere (or both ways), left; the finish's two
DARK, FLAT, LIGHT = ("teal0", "teal0"), ("teal1", "teal0"), ("teal2", "teal1")
WHITE, DIMMED, BLACK = ("cream", "lilac"), ("lilac", "violet"), ("night", "night")
WIND = [0, 0, 1, 1, 2, 2, 2, 2, 1, 1, 0, 0, -1, -1, -1, -1, 0, 0]      # the flag, column by column

INKY = ["oo............oo",
        "oooo........oooo",
        "oooooo....oooooo",
        "oooo##o..oooo##o",
        ".ooo##o..oooo##.",
        "..oooo....oooo.."]


def edge(p, q, x):
    """The row, in column x, of the line from corner p to corner q (a corner
    is two pixels wide): two to one on the flat, a plain diagonal on a slope."""
    (x0, y0), (x1, y1) = sorted((p, q))
    down = y1 > y0
    if abs(y1 - y0) == x1 - x0:
        return y0 + x - x0 if down else y1 + x1 + 1 - x
    return y0 + (x - x0) // 2 * (1 if down else -1)


def course(a, ox, oy, tiles, height, tone, deep):
    """A piece of the course as the game draws it, two to one, 16 x 8 pixels a
    tile: height(x, y) at every corner, tone(x, y) for every tile, walls
    `deep` pixels down, one black line round it all."""
    n = T.N
    at = lambda x, y, drop=0: (n + ox + 8 * (x - y), n + oy + 4 * (x + y) - height(x, y) + drop)
    col = np.full((3 * n, 3 * n), "", object)           # with room all round for what runs out of the picture
    for x, y in sorted(tiles, key=sum):
        back, right, front, left = at(x, y), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1)
        right0, front0, left0 = at(x + 1, y, deep), at(x + 1, y + 1, deep), at(x, y + 1, deep)
        fill, grid = tone(x, y)
        for c in range(left[0], right[0] + 2):
            if c <= front[0]:
                top, low, base = edge(left, back, c), edge(left, front, c), edge(left0, front0, c)
                wall, behind = "violet", (x - 1, y)
            else:
                top, low, base = edge(back, right, c), edge(front, right, c), edge(front0, right0, c)
                wall, behind = "plum", (x, y - 1)
            lines = [low] if top <= low else []
            if lines and (behind in tiles or col[top - 1, c] in ("violet", "plum")):
                lines += [top]                          # along the outside the black line does
            if c - back[0] in (0, 1):
                lines += [back[1]]
            col[low + 1:base + 1, c] = wall
            col[top:low + 1, c] = fill
            for r in lines:
                if col[r, c] != "":
                    col[r, c] = grid
    col = col[n:2 * n, n:2 * n]
    a.put(T.grow(col != ""), "black")
    for c in set(col[col != ""]):
        a.put(col == c, c)


def flag(a, x, foot, top):
    """The finish's flag, three squares by three, each column up or down with
    the wind and lit by the way it turns; a gold ball on the pole."""
    pole = T.box(x, top, 3, foot - top)
    a.shape(pole, "cream", [(T.box(x + 1, top, 1, foot - top), "lilac"), (T.box(x + 2, top, 1, foot - top), "violet")])
    ball = T.ell(x + 1, top - 2, 3)
    a.put(T.rim(ball, 1), "black")
    a.tone(ball, L.lit(L.ball(x + 1, top - 2, 3)), ["plum", "gold", "cream"], [-0.10, 0.92], 0.0)
    cloth, black, dim = (np.zeros((T.N, T.N), bool) for _ in range(3))
    for i, down in enumerate(WIND):
        fall = (WIND[min(i + 1, len(WIND) - 1)] - WIND[max(i - 1, 0)]) > 0           # turning away from the lamp
        for j in range(18):
            cloth[top + 3 + j + down, x + 4 + i] = True
            black[top + 3 + j + down, x + 4 + i] = (i // 6 + j // 6) % 2
            dim[top + 3 + j + down, x + 4 + i] = fall
    a.shape(cloth, "cream", [(dim, "lilac"), (black, "black"), (black & ~dim, "night")])


def road(x, y):
    """How high the road is: level, three tiles down, level, and down again
    under the finish; its near half falls away to the left as well."""
    return -4 * (min(max(x - 3, 0), 3) + max(x - 9, 0) + max(y - 3, 0))


def look(x, y):
    """A tile's colours: the finish's squares, or which way the road falls."""
    if x >= 9:
        return BLACK if (x + y) % 2 else WHITE if x - y < 9 else DIMMED      # out of the lamp at the far corner
    if x < 3 and y < 3:
        return DARK                                     # behind the lettering: no grid to read
    right, left = 3 <= x < 6, y >= 3
    return FLAT if right == left else DARK if right else LIGHT


DIM = {"violet": "plum", "plum": "night"}


def shadow(a, x, y):
    """A marble's shadow, on the road only."""
    a.put(T.ell(x, y, 12, 5.5) & np.isin(a.pic.idx, [a.pic.pal["teal1"], a.pic.pal["teal2"]]), "teal0")


def marble(a, x, y, r):
    """Yours: clear glass with a mint ribbon in it. The lamp goes in at the
    top left and gathers at the far side."""
    m, (x, y, r) = P.disc(x, y, r), P.fit(x, y, r)
    a.put(T.rim(m, 1), "black")
    a.put(T.shift(m, 1, 1) & ~m, "black")
    v = L.lit(L.ball(x, y, r))
    deep = np.hypot(L.X - (x + r * 0.34), L.Y - (y + r * 0.40)) / r                      # where the light comes out again
    a.tone(m, np.where(deep < 0.62, np.maximum(v, 0.62 - deep * 0.7), v), ["plum", "violet", "lilac", "mint2"], [-0.62, -0.18, 0.44], [0.10, 0.10, 0.0], least=2)
    ribbon = T.stroke([(x - r * 1.05, y + r * 0.55), (x - r * 0.36, y + r * 0.42), (x + r * 0.18, y - r * 0.10), (x + r * 0.42, y - r * 1.02)], r * 0.62) & m
    a.tone(ribbon, v, ["plum", "teal0", "teal1", "mint1"], [-0.66, -0.36, 0.10], 0.0)
    P.shine(a, x, y, r, m)
    return m


def inky(a, x, y, r):
    """The black marble: hot light from below, and eyes that want you off the road."""
    P.orb(a, x, y, r, *P.INKY, rim=("hot", 2.2, 58, 70), soft=0.10)
    a.stamp(x - 8, y - 3, INKY, {"#": "black", "o": "cream"})


def draw():
    a = L.Art({"teal0": "#12708C", "teal1": "#1AB3A4", "teal2": "#66F4D8", "lilac": "#B9A4E8"})
    a.fill("night")
    a.step(T.box(1, 1, 126, 126), 1.4 * L.glow(106, 58, 40, 36), {"night": "plum"}, q=4)
    a.stars([(121, 114), (8, 119, 2), (20, 124), (112, 123)])
    flag(a, 101, 90, 53)                                # its foot is behind the road
    # the road, x down to the right and y down to the left
    course(a, 23, 21, [(x, y) for x in range(-6, 12) for y in range(6)], road, look, 24)
    # the walls fall away into the dark; the road's far corner is out of the lamp
    walls = np.isin(a.pic.idx, [a.pic.pal["violet"], a.pic.pal["plum"]]) & (T.YY > 60) & ~((T.XX > 98) & (T.YY < 84))
    down = np.where(L.X < 72, L.Y - (92 + (L.X - 10) * 0.52), L.Y - (118 - (L.X - 72) * 0.56))          # how far below the road's edge
    a.step(walls & (L.X < 73), np.clip((down - 1) / 24, 0, 0.8), DIM, q=4)
    a.step(walls & (L.X >= 73), np.clip((down - 14) / 12, 0, 0.8), DIM, q=4)
    shadow(a, 31, 79)
    shadow(a, 75, 71)
    # your marble's tail, INKY in front of it, and your marble
    P.comet(a, [(-14, 20), (22, 46), (66, 61)], 18, over=marble(a, 66, 60, 12), reach=6)
    inky(a, 22, 70, 11.5)
    a.title(HERE / "art" / "title.txt", y=3)
    a.title(HERE / "art" / "title2.txt", y=23)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
