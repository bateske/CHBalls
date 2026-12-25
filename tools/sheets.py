"""The README sheets that show everything a game holds, from its own screens.

    python tools/sheets.py [golf] [marble] [pinball]        (default: all)

golf     games/BLGolf/docs/courses.png: a tee of each of the 25 courses, and
         docs/maps.png, the maps its card holds.
marble   games/BLMarble/docs/courses.png: the six courses, each whole, put
         together from slices the game draws (its debug command q).
pinball  nothing is drawn: checks that games/BLPinball/docs/overview.png is
         still, pixel for pixel, what the game draws for its 19 tables.
"""
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "games/BLGolf/tools"))
from course_maps import FONT            # noqa: E402  (5x7 capitals)

BACK = (12, 15, 23)
AQUA, WHITE, VIOLET = (45, 255, 210), (255, 255, 255), (153, 85, 255)
DIGITS = {"1": ("00110", "01110", "00110", "00110", "00110", "00110", "01111"),
          "3": ("11110", "00011", "00011", "01110", "00011", "00011", "11110"),
          "4": ("11011", "11011", "11011", "11111", "00011", "00011", "00011"),
          "5": ("11111", "11000", "11110", "00011", "00011", "11011", "01110"),
          "6": ("01110", "11000", "11000", "11110", "11011", "11011", "01110")}

# The most telling tee of each course (its hole, from 1).
TEES = {"pine_valley": 15, "cypress_point": 16, "st_andrews_old": 18, "royal_county_down": 3, "shinnecock_hills": 7,
        "national_golf_links": 13, "royal_melbourne_west": 7, "augusta_national": 12, "oakmont": 13, "sand_hills": 8,
        "muirfield": 16, "royal_dornoch": 9, "merion_east": 9, "royal_portrush": 10, "pebble_beach": 7,
        "fishers_island": 14, "chicago_golf_club": 10, "turnberry_ailsa": 9, "tara_iti": 17, "pinehurst_no2": 9,
        "los_angeles_north": 15, "sunningdale_old": 4, "friars_head": 10, "kingston_heath": 15, "north_berwick_west": 2}
NAMES = {"st_andrews_old": "ST. ANDREWS OLD", "royal_county_down": "ROYAL COUNTY DOWN", "national_golf_links": "NATIONAL GOLF LINKS",
         "royal_melbourne_west": "ROYAL MELBOURNE", "merion_east": "MERION EAST", "chicago_golf_club": "CHICAGO GOLF CLUB",
         "turnberry_ailsa": "TURNBERRY AILSA", "pinehurst_no2": "PINEHURST NO. 2", "los_angeles_north": "LOS ANGELES NORTH",
         "sunningdale_old": "SUNNINGDALE OLD", "north_berwick_west": "NORTH BERWICK WEST"}
MARBLE = ("WARM UP", "INK ALLEY", "GOO GARDEN", "SKY WIRES", "TOPSY TURVY", "LAST ROLL")


def label(im, cx, y, text):
    """Capitals centred on cx, white into aqua down their height."""
    x = cx - (len(text) * 6 - 1) // 2
    for ch in text:
        for r, row in enumerate({**FONT, **DIGITS}.get(ch, ())):
            for c, bit in enumerate(row):
                if bit == "1":
                    im.putpixel((x + c, y + r), WHITE if r < 2 else AQUA)
        x += 6


def run(game, name, lines):
    """Run a script in the game's simulator; -> a reader of its pictures, 128x128."""
    d = ROOT / "games" / game / "out"
    d.mkdir(exist_ok=True)
    (d / (name + ".txt")).write_text("\n".join(lines) + "\n")
    r = subprocess.run("chgame run out/%s.txt out/%s" % (name, name), shell=True, cwd=d.parent, capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    return lambda f: Image.open(d / name / (f + ".png")).convert("RGB").resize((128, 128), Image.NEAREST)


def save(im, path):
    im = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
    im.quantize(256, dither=Image.Dither.NONE).save(path, optimize=True)
    print(path.relative_to(ROOT).as_posix(), im.size, path.stat().st_size // 1024, "KB")


def grid(cells, w, h, columns, gap=12):
    rows = (len(cells) + columns - 1) // columns
    im = Image.new("RGB", (columns * (w + gap) + gap, rows * (h + 16 + gap) + gap), BACK)
    for k, (text, cell) in enumerate(cells):
        x, y = gap + k % columns * (w + gap), gap + k // columns * (h + 16 + gap)
        label(im, x + w // 2, y + 1, text)
        im.paste(cell, (x, y + 13))
    return im


def golf():
    courses = json.loads((ROOT / "games/BLGolf/content/courses/index.json").read_text(encoding="utf-8"))["courses"]
    lines = ["wait 30", "tap A", "wait 5"]
    for k, c in enumerate(courses):
        lines += ["say JG%d" % k, "say JPS%d" % (TEES[c["id"]] - 1), "wait 24", "tap A", "wait 50", "tap SELECT", "wait 50", "snap " + c["id"]]
    shot = run("BLGolf", "sheet", lines)
    named = [(NAMES.get(c["id"], c["name"]), c["id"]) for c in courses]
    save(grid([(n, shot(i)) for n, i in named], 128, 128, 5), ROOT / "games/BLGolf/docs/courses.png")
    maps = [(n, Image.open(ROOT / "games/BLGolf/content/courses" / (i + ".png")).convert("RGB").crop((0, 22, 128, 106))) for n, i in named]
    save(grid(maps, 128, 84, 5), ROOT / "games/BLGolf/docs/maps.png")


def marble():
    tops = range(0, 1664, 128)
    lines = []
    for n in range(1, 7):
        lines += ["say JQ%d" % n, "wait 3"]
        for y in tops:
            lines += ["say q%d" % y, "wait 2", "snap c%d_%d" % (n, y)]
        lines += ["say q9999"]
    shot = run("BLMarble", "sheet", lines)
    strips = []
    for n in range(1, 7):
        im = Image.new("RGB", (128, 1664))
        for y in tops:
            im.paste(shot("c%d_%d" % (n, y)), (0, y))
        a = np.asarray(im).astype(int)
        rows = np.where((np.abs(a - a[0, 0]).sum(2) > 0).sum(1) > 9)[0]     # not the stars alone
        strips.append(im.crop((0, rows.min() - 4, 128, rows.max() + 5)))
    gap = 14
    im = Image.new("RGB", (6 * (128 + gap) + gap, max(s.height for s in strips) + 36), strips[0].getpixel((0, 0)))
    for k, s in enumerate(strips):
        x = gap + k * (128 + gap)
        label(im, x + 64, 10, "%d. %s" % (k + 1, MARBLE[k]))
        im.paste(s, (x, 24))
    save(im, ROOT / "games/BLMarble/docs/courses.png")


def pinball():
    lines = ["wait 30", "tap A", "wait 10"]
    for t in range(19):
        lines += ["say I%d" % t, "wait 6", "tap A", "wait 20"]
        for half in (0, 128):
            lines += ["say q%d" % half, "wait 2", "snap t%d_%d" % (t, half)]
        lines += ["say q999", "say JM", "wait 4"]
    shot = run("BLPinball", "sheet", lines)
    sheet = Image.open(ROOT / "games/BLPinball/docs/overview.png").convert("RGB")
    stale = []
    for t in range(19):
        x, y = 32 + t % 5 * 288, 74 + t // 5 * 592
        for half in (0, 128):
            a = np.asarray(shot("t%d_%d" % (t, half))).astype(int)
            b = np.asarray(sheet.crop((x, y + half * 2, x + 256, y + half * 2 + 256)).resize((128, 128), Image.NEAREST)).astype(int)
            if (np.abs(a - b).sum(2) > 60).mean() > 0.001:
                stale.append(t)
    print("games/BLPinball/docs/overview.png:", "STALE, tables %s" % sorted(set(stale)) if stale else "all 19 tables as the game draws them")
    return bool(stale)


if __name__ == "__main__":
    which = sys.argv[1:] or ["golf", "marble", "pinball"]
    sys.exit(any([{"golf": golf, "marble": marble, "pinball": pinball}[w]() for w in which]))
