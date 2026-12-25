"""tools/sdcard/art/sports.png: the SPORTS folder. `python tools/sdcard/covers.py`
redraws it.

Four balls off the pitch, piled up on the turf under the hall's sign, the
stand behind them in the dark (docs/style-guide.md, "Covers and the game
menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

LACE = ["##...", "###..", ".##..", ".###.", "..##.", "..###", "...##"]


def turf(a):
    """The pitch, a pool of light where they lie, the stand behind it."""
    a.fill("night")
    P.crowd(a, T.box(1, 50, 126, 50), 55, 96, seed=2, up=1)
    a.put(T.poly([(0, 91), (128, 84), (128, 92), (0, 99)]), "plum")
    a.put(T.poly([(0, 91), (128, 84), (128, 85), (0, 92)]), "violet")
    ground = T.poly([(0, 97), (128, 90), (128, 128), (0, 128)])
    a.put(T.rim(ground, 1) & (T.YY < 99), "black")
    far = np.hypot((L.X - 60) / 76, (L.Y - 108) / 26)
    a.tone(ground, 1.0 - far, ["night", "grass"], [-0.02], 0.30, q=4)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "orange": "#FF8A1F", "brown": "#A8502A", "grass": "#1F9E48"})
    turf(a)
    dark = {"grass": "night", "orange": "brown", "brown": "plum"}
    for x, y, rx, ry in ((44, 116, 26, 5), (80, 122, 18, 4.5), (112, 110, 26, 6)):              # their shadows on the grass
        a.put(T.ell(x, y, rx, ry) & a.pic.where("grass"), "night")
    P.basket(a, 66, 74, 24, ramp=("plum", "brown", "orange", "gold", "cream"), cuts=(-0.42, 0.14, 0.80, 0.965), soft=[0.17, 0.17, 0.12, 0.0])
    P.shade(a, T.ell(100, 96, 40, 23, -32) & T.ell(66, 74, 24), dark)
    m, n, along, u = P.football(a, 95, 91, 34, 19, ang=-32, ramp=("night", "plum", "brown", "orange"), cuts=(-0.62, -0.12, 0.94), soft=[0.17, 0.17, 0.0])
    seam = T.stroke([(74, 93), (89, 80), (107, 72)], 1.6, cap=False) & m
    a.put(seam, "night")
    for x, y in ((79, 83), (85, 79), (91, 75), (97, 71)):                                       # its seam, laced four times
        rows = T.text(LACE, x, y)
        a.put(T.shift(rows, 1, 1) & m, "night")
        a.stamp(x, y, LACE, {"#": "cream"})
    P.shade(a, T.ell(70, 108, 17) & m, dark)
    P.shade(a, T.ell(33, 93, 26) & T.ell(66, 74, 24), dark)
    P.soccer(a, 28, 90, 24, turn=(36, 24, 6))
    P.baseball(a, 66, 106, 15, turn=40, ticks=0)
    a.sign(HERE / "word_sports.txt", y=9)
    a.frame()
    return a


if __name__ == "__main__":
    print(T.save(draw(), HERE.parent / "sports.png"))
