"""docs/social.png, the picture GitHub shows when someone links to the
repository (1280 x 640; uploaded by hand under Settings > Social preview).

    python tools/social.py

The README banner's hall, sign and balls (tools/banner.py), set in this shape:
drawn at 256x128 and enlarged 5x, everything 5 pixels or more from the edge
because some sites trim it. Needs a CHGame checkout.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "games/BLGolf/tools"))
import banner as B  # noqa: E402
from course_maps import FONT  # noqa: E402  (5x7 capitals)

W, H, SCALE = 256, 128, 5
LINE = "18 BALL GAMES FOR CHGAME"
GLYPHS = {**FONT, "1": ("00110", "01110", "00110", "00110", "00110", "00110", "01111"),
          "8": ("01110", "11011", "11011", "01110", "11011", "11011", "01110")}
# (kind, radius, x, how high it is off the floor, its turn), back to front
BACK = [("solid", 11, 34, 34, 4), ("stripe", 11, 223, 30, 3)]
FRONT = [("dodge", 17, 26, 0, 0), ("base", 11, 53, 0, 4), ("bowling", 16, 81, 0, 1),
         ("hoop", 17, 176, 0, 2), ("golf", 9, 203, 0, 0), ("soccer", 17, 230, 0, 1)]


def main():
    B.W, B.H, B.HORIZON, B.FLOOR = W, H, 80, 117
    B.YY, B.XX = np.mgrid[0:H, 0:W]
    idx = B.hall(0.0)
    for balls, floor in ((BACK, 100), (FRONT, B.FLOOR)):
        for kind, r, x, up, turn in balls:
            idx[B.disc(x + 1, floor + 1, r * (1 - up * 0.01), max(2.0, r * 0.2))] = B.IX["black"]
        for kind, r, x, up, turn in balls:
            B.paste(idx, B.sprite(kind, r, turn), x - r - 4, floor - up - 2 * r - 4)
    idx[B.disc(W / 2 + 1, B.FLOOR + 2, 25, 4)] = B.IX["black"]
    B.paste(idx, B.the_boss(False, 0), W // 2 - 40, B.FLOOR - 29 - 40)
    B.sign(idx, 0)
    # the line: gold on a black plate with a hot tube round it, like the games' own signs
    w = len(LINE) * 6 - 1
    x, y = (W - w) // 2, 46
    idx[y - 5:y + 12, x - 7:x + w + 7] = B.IX["black"]
    idx[y - 4:y + 11, x - 6:x + w + 6] = B.IX["hot"]
    idx[y - 3:y + 10, x - 5:x + w + 5] = B.IX["black"]
    for k, ch in enumerate(LINE):
        for r, row in enumerate(GLYPHS.get(ch, ())):
            for c, bit in enumerate(row):
                if bit == "1":
                    idx[y + r, x + k * 6 + c] = B.IX["gold"]
    im = Image.fromarray(idx.astype(np.uint8), "P")
    im.putpalette(B.RGB.flatten().tolist() + [0] * (768 - B.RGB.size))
    out = ROOT / "docs" / "social.png"
    im = im.resize((W * SCALE, H * SCALE), Image.NEAREST)
    im.save(out, optimize=True)
    print(out, im.size, out.stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main()
