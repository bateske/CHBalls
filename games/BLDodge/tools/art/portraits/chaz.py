"""CHAZ, the gym-class jock (GOLD / ORANGE): BLDodge's home rival.

Short dark crew cut under a hot headband with a white stripe, a square
jaw and a thick neck, a gold tank top over big bare shoulders. Light from
the upper left; a gold rim on the shadow (right) edge. CALM is a cocky
half-smile (one corner up). Budget: 459 of 460 B with the patches.
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import portraits as P

BASE = [
    "........................................",
    "..............UUUUUNNNNNNNN.............",
    "..........UUUULLLNNNNNNNNNNNNO..........",
    ".........UUUUUUUUUNNNNNNNNNNNNO.........",
    "........UUUUUUUUUNNNNNNNNNNNNNNO........",
    "........HHHHHHHHHHHHHHHHHHHHHHPP........",
    "........WWWWWWWWWWWWWWWWWWWWWWCC........",
    "........HHHHHHHHHHHHHHHHHHHHHHPP........",
    ".........OOOOOOOOOOOOOOOOOOOOOO.........",
    ".........SSSSSSSSSSSSSSSSSSSSSN.........",
    ".........SSSSSSSSSSSSSSSSSSSSSN.........",
    ".........SSSSSSSSSSSSSSSSSSSOOG.........",
    ".........SSSSSNNNSSSSSSNNNSSOOG.........",
    ".........SSSNNNNNSSSSSSNNNNNOOG.........",
    ".........SSSSSSSSSSSSSSSSSSSOOG.........",
    "........OSSSKKKKKSSSSSSKKKKKOOOG........",
    ".......SOSSSSCWKCSSSSSSCWKCOOOOOG.......",
    ".......SOSSSSWPPWSSSSSSWPPWOOOOOG.......",
    "........OSSSSSOOSSSSSSSSOOSOOOOG........",
    ".........SSSSSSSSSSSOSSSSSSSSOOG........",
    ".........SSSSSSSSSSWOSSSSSSSSOG.........",
    ".........SSSSSSSSSOOOSSSSSOOOOG.........",
    ".........SSSSSSSSSSSSSSSSOOOOOG.........",
    ".........SSSSSSSSSSSSSSSPOOOOOG.........",
    ".........SSSSSSSPPPPPPPPSSOOOOG.........",
    ".........SSSSSSSSSOOOSSSSSOOOOG.........",
    ".........OSSSSSSSSSSSSSSSSOOOOG.........",
    ".........OSSSSSSSSSSSSSSSSOOOOG.........",
    "..........OSSSSSSSSOSSSSSSSOOG..........",
    "............SSSSSSSSSSOOOOOG............",
    ".............PPPPPPPPPPPPOG.............",
    ".............SSSSSSSSSOOOOG.............",
    "........SSSGGGSSSSSSSSOOOOGGSSSG........",
    "....SSSSSSSGGGSSSSSSSSSOOOGGSSSOOOG.....",
    "..SSSSSSSSSGGGGSSSSSSSSOOGGGHSSSOOOOOG..",
    ".SSSSSSSSSSSGGGGGSSSSOOGGGGGHSSOOOOOOOG.",
    ".SSSSSSSSSSSGGGGGGGGGGGGGOOOHOOOOOOOOOG.",
    ".SSSSSSSSSSSGGGGGGGGGGGGGOOOHOOOOOOOOOG.",
    ".SSSSSOSSSSSGGGGGGGGGGGGGOOOHOOOOOOOOOG.",
    ".SSSSSSOSSSSGGGGGGGGGGGGGOOOHOOOOOOOOOG.",
]

# HAPPY: the eyes close into smiling arcs over pushed-up cheeks; a wide
# open grin, teeth over a hot tongue.
HAPPY = [
    (12, 15, ["SKKKS......SKKKS",
              "KSSSK......KSSSK",
              "SSSSS......SSSS"]),
    (14, 22, ["P..........P",
              ".PPPPPPPPPP.",
              ".PWWWWWWWWP.",
              "..PHHHHHHP..",
              "...PPPPPP..."]),
]

# CROSS: brows slam down to the nose, the lids drop to a glare; gritted
# teeth, the smirk's corner gone.
CROSS = [
    (12, 12, ["NNSSS......SSSNN",
              "SNNNS......SNNNS",
              "...NNN....NNN",
              "",
              "....K......K"]),
    (15, 23, [".........S",
              "",
              "PWWWWWWWWP",
              "P.PPPPPP.P"]),
]


def paint():
    assert len(BASE) == 40 and all(len(r) == 40 for r in BASE), "chaz: 40 x 40"
    c = P.Canvas()
    c.stamp(0, 0, BASE)
    return {"base": c, "happy": HAPPY, "cross": CROSS}
