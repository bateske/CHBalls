"""tools/sdcard/art/golf.png: the GOLF folder. `python tools/sdcard/covers.py`
redraws it.

So close: the ball has stopped on the lip of the eighteenth, under a fat
pink flag, and the mini golf's windmill turns behind it in the last light
(docs/style-guide.md, "Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

EIGHTEEN = [".##..####.",
            "###.##..##",
            ".##.##..##",
            ".##.##..##",
            ".##..####.",
            ".##.##..##",
            ".##.##..##",
            ".##.##..##",
            ".##..####."]


def dusk(a):
    """Plum air low over the course, a few stars, the far hill."""
    a.fill("night")
    a.tone(T.box(1, 46, 126, 60), L.slope(0, 50, 0, 84), ["night", "plum"], [0.42], 0.34, q=4)
    a.stars([(8, 52), (52, 55, 1), (70, 50, 2), (122, 56), (112, 50, 1)])
    hill = T.ell(40, 150, 130, 66)
    a.put(T.rim(hill, 1) & (T.YY < 100), "black")
    a.tone(hill, 1.0 - np.hypot((L.X - 40) / 96, (L.Y - 84) / 30), ["night", "grass0"], [0.02], 0.22, q=4)


def windmill(a, x, y):
    """Hub at (x, y): a whitewashed tower with a tin cap and the door the ball
    goes in at, four canvas sails, each on its spar."""
    m, n, h, u = L.lathe(x, y, 0, [(-8, 10.0), (6, 11.4), (40, 15.6)])
    a.line_round(m, "black")
    a.tone(m, L.lit(n) - 0.3 * np.clip(1 - (L.Y - y + 4) / 8, 0, 1), *P.WHITE, 0.10, least=2)
    cap = T.poly(T.curve([(x - 12, y - 5), (x - 8, y - 13), (x, y - 18), (x + 8, y - 13), (x + 12, y - 5)]) + [(x + 12, y - 4), (x - 12, y - 4)])
    a.line_round(cap, "black")
    a.tone(cap, L.lit(L.ball(x, y - 5, 12.5, 14)), ["night", "plum", "hot"], [-0.40, 0.12], 0.0)
    door = T.box(x - 4, y + 21, 9, 24, 4)
    a.put(T.rim(door, 1) & m, "plum")
    a.put(door, "black")
    for i in range(4):
        q = T.turned(x, y, 45 + 90 * i)
        sail = T.poly([q(-1, -8), q(-1, -25), q(6, -25), q(6, -8)])
        spar = T.poly([q(-1.1, 0), q(-1.1, -26), q(1.1, -26), q(1.1, 0)])
        a.put(T.rim(sail | spar, 1), "black")
        a.tone(sail, 0.72 - 0.10 * i + 0.0 * L.X, ["rust", "gold", "cream"], [0.2, 0.66], 0.0)
        for k in (-13, -19):
            a.line([q(0, k), q(6, k)], "rust", where=sail)
        a.put(spar, "rust")
    P.orb(a, x, y, 3.5, ["rust", "gold", "cream"], [0.0, 0.80], glint=None)


def green(a):
    """The near green: a pool of light on it, mown in broad bands."""
    m = T.ell(70, 170, 130, 76)
    a.put(T.rim(m, 1), "black")
    a.put(m, "grass")
    for k in range(-2, 5):
        a.put(m & T.poly([(k * 36 + 14, 90), (k * 36 + 32, 90), (k * 36 + 24, 128), (k * 36 - 4, 128)]), "grass0")
    lit = np.hypot((L.X - 58) / 66, (L.Y - 108) / 24)
    a.step(m, np.clip(3.0 * (1.02 - lit), 0, 1), {"grass0": "grass"}, q=4)
    a.step(m, np.clip(2.2 * (lit - 1.12), 0, 1), {"grass": "grass0", "grass0": "night", "night": "night"}, q=4)


def flag(a, x, y, top):
    """The cup at (x, y), its pin up to `top`, a fat pennant flying right in two folds."""
    cup = T.ell(x + 2.5, y + 0.5, 10.5, 4.5)
    a.put(T.shift(cup, 0, 1), "grass0")
    a.put(cup, "black")
    a.put(cup & ~T.shift(cup, 0, -1), "plum")
    cloth = T.poly(T.curve([(x + 2, top + 1), (x + 12, top + 5), (x + 21, top + 11), (x + 30, top + 14)]) + T.curve([(x + 21, top + 19), (x + 12, top + 24), (x + 2, top + 28)]))
    a.shape(cloth, "hot")
    a.put(cloth & ~T.shift(cloth, 0, -3), "red")                                  # lit from above, one deep fold past the number
    fold = np.abs(L.X - x - 20.5 - 1.6 * np.sin((L.Y - top) * 0.28)) < 1.6
    a.put(cloth & fold, "red")
    a.put(cloth & fold & ~T.shift(fold, -2, 0), "plum")
    a.stamp(x + 5, top + 10, EIGHTEEN, {"#": "cream"})
    pole = T.box(x - 1, top, 3, y - top)
    a.shape(pole, "cream", [(T.box(x, top, 1, y - top), "lilac"), (T.box(x + 1, top, 1, y - top), "violet")])
    P.orb(a, x + 0.5, top - 1, 2.6, ["rust", "gold", "cream"], [0.0, 0.7], glint=None)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "grass": "#2BB552", "grass0": "#137A3C", "rust": "#C4521E"})
    dusk(a)
    windmill(a, 27.5, 72.5)
    green(a)
    a.cast(T.ell(72, 119, 27, 5), {"grass": "grass0", "grass0": "night", "night": "night"})
    flag(a, 94, 112, 52)
    P.golf(a, 56, 99, 23, rim=("violet", 1.8, 48, 60))
    word = T.load_mask(HERE / "word_golf.txt")
    word[13:16, 8:15] = True                                                      # the G's bar higher: it read as a C at 1x
    a.sign(word, y=9)
    a.frame()
    return a


if __name__ == "__main__":
    print(T.save(draw(), HERE.parent / "golf.png"))
