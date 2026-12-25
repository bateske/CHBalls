"""VEX, the pool shark (VIOLET / AQUA): cool, precise, plays the safe shot.
Sleek violet hair swept to the right, dark wraparound shades with aqua
glints (his eyes stay hidden: the brows and the mouth do the talking), a dark
high-collared jacket with violet lapels, a smug half-smile. Lit from the
upper left, an aqua rim on the right."""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import portraits as P  # noqa: E402

# Per row y 0..39: (x of the first pixel, runs "V3C2A" = 3 violet, 2 chrome,
# 1 aqua; '.' runs leave a gap).
ROWS = [
    (0, ""),
    (12, "V1C4V5"),                                   # quiff top
    (10, "V1C2V10L3"),
    (9, "V6C5V6L3"),                                 # the sheen sweeps right
    (8, "V10C6V4L2A1"),
    (8, "V13C6V2L2A1"),
    (8, "V16C5L2A1"),
    (8, "V3L7V9C4L1A1"),                                # sweep tip x 32
    (8, "V3" "S7" "L4V9C1A1"),                        # hairline, forehead
    (8, "V2" "S11O1" "L3V6L1A1"),  
    (8, "V1L1" "S13O2" "L6A1"),     # sideburn L
    (8, "L2" "S11U5O2" "L3A1"),           # right brow raised
    (8, "L1U1" "S3U5S3U2S4O3" "L1A1"),
    (9, "U1" "S6U2S8O3A1"),                             # left brow head
    (10, "S16O3A1"),
    (9, "K1L5K16"),                                       # shades
    (9, "K1" "D2A1W1D5" "K2" "D2A1W1D4A1" "K1"),
    (10, "D1A1D7" "S1O1" "D1A1D6A1"),
    (10, "S1U7S2O2U7A1"),
    (10, "S1O6S3O1S4O4A1"),                           # their cast shadow
    (10, "S9W1O2S3O4A1"),                               # nose tip, cheek
    (10, "S9O4S2O4A1"),                                 # under the nose
    (10, "S16O3A1"),
    (11, "S12P1S2O2A1"),                                # smirk corner up
    (11, "S5O1P6S3O2A1"),                               # mouth
    (12, "S6O3S4O2A1"),
    (13, "S10O3A1"),
    (12, "U1V1" "S9O3" "L1A1"),                       # jaw, collar tips
    (11, "U1V3" "S6O4" "L3A1"),
    (11, "U1V4" "P1O5P1" "L4A1"),                   # chin
    (10, "U1V5" "P8" "L5A1"),
    (8, "L2" "U1V5" "N8" "L7" "A1"),            # collar, shirt
    (5, "L5U4" "V2" "N8" "V2" "U8A1"),
    (3, "L4U8" "V2" "N6" "V2" "U9D2A1"),    # shoulder shade widens
    (2, "L3U11" "V2" "N4" "V2" "U10D3A1"),
    (1, "L2U14" "V2" "N2" "V2" "U11D4A1"),
    (1, "L1U16" "V1N2V1" "U12D4A1"),
    (1, "L1U17" "V2" "U13D4A1"),
    (1, "L1U32D4A1"),                                   # U32: 2 runs of 16
    (1, "L1U32D4A1"),
]


def expand(x, runs):
    s = "." * x
    for ch, n in re.findall(r"([A-Z.])(\d*)", runs):
        s += ch * int(n or 1)
    return s


def rows40():
    out = []
    for y, (x, runs) in enumerate(ROWS):
        r = expand(x, runs)
        assert len(r) <= 40, (y, len(r))
        out.append(r.ljust(40, "."))
    assert len(out) == 40
    return out


# Patches (x, y, rows): '.' leaves the base. His eyes stay behind the shades,
# so the brows and the mouth carry the faces.
HAPPY = [
    (13, 11, [".UUU....S...S",             # both brows arch: smiling eyes
              ".SSS.....S..U",
              "...SS"]),
    (15, 23, ["PPPPPPPPPP",                # a wide grin, teeth
              "OPWWWWWWPO",
              "..PHHHHP"]),
]
CROSS = [
    (12, 11, [".........SSSSS",            # brows down hard at the nose
              "U..SSS...SS..UUU",
              "..UU......UUUU",
              "....UU....UU"]),
    (15, 23, ["SSSSSSSSS",                 # the smirk drops to a frown
              "SPPPPPPPS",
              "PSSSSSSSP"]),
]


def paint():
    c = P.Canvas()
    c.stamp(0, 0, rows40())
    return {"base": c, "happy": HAPPY, "cross": CROSS}


if __name__ == "__main__":
    for y, r in enumerate(rows40()):
        print(f"{y:2d} {r}")
