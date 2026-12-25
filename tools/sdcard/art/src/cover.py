"""tools/sdcard/art/cover.png: the CHBalls card's own cover, the splash at
power-on. `python tools/sdcard/covers.py` redraws it.

The gang's all here: the balls on the card, piled up in the light of the
hall, and the 8 ball out in front with a grin that says it runs the place
(docs/style-guide.md, "Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
from boss import boss  # noqa: E402
import toon as T  # noqa: E402

BALLS = ((41, 58, 16), (88, 57, 15), (23, 84, 20), (105, 84, 20), (27, 111, 12), (101, 111, 13), (64, 90, 27))


def hall(a):
    """Beams of light out of the middle, sinking into the dark round the picture's edge."""
    a.fill("night")
    beams = T.rays(64, 88, 12, rot=8, duty=0.5)
    far = np.hypot((L.X - 64) / 76, (L.Y - 88) / 62)
    a.tone(beams, 1.0 - far, ["night", "plum"], [0.10], 0.13, q=4)


def draw():
    a = L.Art({"lilac": "#B9A4E8", "orange": "#FF8A1F", "rust": "#A83A1C"})
    hall(a)
    on = np.zeros((T.N, T.N), bool)

    def ball(i, paint):
        """Ball i, its shadow on those behind it."""
        nonlocal on
        x, y, r = BALLS[i]
        P.shade(a, T.ell(x + r * 0.20, y + r * 0.16, r * 1.10) & on)
        paint(x, y, r)
        on = on | P.disc(x, y, r)

    ball(0, lambda x, y, r: P.bowling(a, x, y, r, w=1))
    ball(1, lambda x, y, r: P.baseball(a, x, y, r, turn=-20, ticks=0, w=1))
    ball(2, lambda x, y, r: P.soccer(a, x, y, r, turn=(0, 0, -8), w=1))
    ball(3, lambda x, y, r: P.basket(a, x, y, r, cuts=(-0.50, 0.10, 0.78, 0.965), soft=[0.15, 0.15, 0.10, 0.0], w=1, rim=("violet", 1.8, 50, 60)))
    ball(4, lambda x, y, r: P.golf(a, x, y, r, w=1))
    ball(5, lambda x, y, r: P.pool(a, x, y, r, ("plum", "rust", "orange", "gold"), (-0.60, -0.25, 0.10), "stripe", axis=(0.35, -0.85, 0.3), w=1))
    ball(6, lambda x, y, r: boss(a, x, y))
    a.title(HERE / "title_chballs.txt", y=5)
    a.frame()
    return a


if __name__ == "__main__":
    print(T.save(draw(), HERE.parent / "cover.png"))
