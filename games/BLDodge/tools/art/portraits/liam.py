"""LIAM, the arcade kid (HOT / VIOLET): fast hands, reckless.

A young, round face with big bright violet eyes (wide awake, one brow cocked
higher) under a backwards violet cap (the snapback's notch over the
forehead), aqua headphones over the ears, a hot hoodie with its hood bunched
round the cheeks and white drawstrings; a mischievous lopsided smirk.
Light from the upper left: one orange shadow shape down the right, narrow at
the temple, round the cheek and under the jaw; a violet rim on the right.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import portraits as P  # noqa: E402

# Per row y 0..39: (x of the first pixel, runs "V3C2A" = 3 violet, 2 chrome,
# 1 aqua).
ROWS = [
    (0, ""),                                   # 0
    (15, "V10"),                               # cap crown
    (13, "V2C3V9"),
    (11, "V2C3V9L2V2"),
    (10, "V2C2V12L3V"),
    (9, "V2CV15L3V"),                          # 5
    (9, "V18L3V"),
    (9, "V10D4V4L3V"),                         # the snapback's notch
    (9, "L10C2L10"),                           # band
    (9, "D3S15OD3"),                           # forehead, temple shadow
    (9, "D2S11D3S2OD3"),                       # 10 right brow cocked high
    (7, "A3S4D4S3DS3DSO3A3"),                  # flat left brow; right brow's ends
    (6, "W2A3S16O2W2A2V"),                     # temple shadow drops straight
    (6, "A5S2K5S4K5O2A4V"),                    # lash lines, lifted
    (6, "A5S3CWKCS4CWKCSO2A4V"),               # catchlights, pupils under the lash
    (6, "A5S3WV2WS4WV2WSO2A4V"),               # 15 bright irises, white each side
    (6, "A5S4W2S6W2S2O2A4V"),                  # white under the iris, rounded
    (6, "A5S15O3A4V"),                         # cheekbone
    (6, "A5S15O3A4V"),
    (6, "A5S8WOS5O3A4V"),                      # nose tip
    (7, "A3S9O2S5O4A3"),                       # 20 under the nose
    (8, "H2PS14O5H2V"),                        # round cheeks
    (8, "H2PS11PS2O4H3V"),                     # smirk corner up
    (8, "H3PS5P5S3O4H3V"),                     # mouth
    (8, "H3PS12O4H4V"),
    (8, "H4PS10O4H5V"),                        # 25 the jaw turns in
    (8, "H6PS6O4H7V"),
    (8, "H8PS2O4H9V"),                         # small chin
    (5, "O2H9P8H7P3V"),                        # under the chin
    (4, "O2H8P12H6P3V"),
    (3, "O2H11WH6WH10P2V"),                    # 30 drawstrings
    (2, "O2H30P3V"),
    (2, "OH31P3V"),
    (1, "H32P5V"),
    (1, "H32P5V"),
    (1, "H32P5V"),                             # 35
    (1, "H31P6V"),
    (1, "H31P6V"),
    (1, "H31P6V"),
    (1, "H31P6V"),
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


# HAPPY: the lash lines close into smiling arcs; a big open grin, wider on the
# cocky side.
HAPPY = [
    (13, 14, ["KSSSKSSSSKSSSK",
              ".SSSSSSSSSSSS",
              ".SSSSSSSSSSSS"]),
    (16, 22, ["PPPPPPPPP",
              "PWWWWWWWP",
              ".PHHHHHP"]),
]
# CROSS: brows slammed down to the nose, the lids drop to a glare; a frown.
CROSS = [
    (13, 10, [".........SSS",
              "DDSSSSSSSSSSDD",
              "SSDDSSSSSSDD",
              "SSSSDDSSDDSSSS",
              "KKKKKSSSSKKKKK"]),
    (16, 22, ["......S",
              ".PPPPS",
              "PSSSSP"]),
]


def paint():
    c = P.Canvas()
    c.stamp(0, 0, rows40())
    return {"base": c, "happy": HAPPY, "cross": CROSS}


if __name__ == "__main__":
    for y, r in enumerate(rows40()):
        print(f"{y:2d} {r}")
