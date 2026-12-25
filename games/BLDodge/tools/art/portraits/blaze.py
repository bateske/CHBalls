"""BLAZE, the bowler (ORANGE / HOT): all power, a big hook, a big ego.

Hair that is fire: four tongues rising off the head and flicking to the
right (the tallest to row 1), gold tips, orange bodies, hot roots against
the forehead. An orange bowling shirt with a hot yoke, gold piping and a
white camp collar; one raised brow and a cocky smirk. Lit from the upper
left: one clean shadow shape down the right side of the face (narrow at the
temple, out round the cheekbone, in under it, along the jaw); a HOT neon rim
down the right edge. Calm / happy (closed eyes, open grin) / cross (brows
down, eyes narrowed, a frown)."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import portraits as P  # noqa: E402

#         0123456789012345678901234567890123456789
BASE = [
    "........................................",  # 0
    ".....................GG.................",  # 1 the tallest tongue
    "...................GGG..................",  # 2
    "..................GGGG...........G......",  # 3
    ".................GOOOOO.........GG......",  # 4
    "..........G.....GOOOOOO.......GGO.......",  # 5
    ".........GG....GOOOOOOO......GOOO...GG..",  # 6
    "........GGO..OOOOOOOOO......OOOOOH.GGO..",  # 7
    ".......GOOO.OOOOOOOOOH...OOOOOOOHOOOH...",  # 8
    ".......OOOOOOOOOOOOOOOH..OOOOOOOHOOOH...",  # 9
    ".......HHHHHHOOOOOOOHHHHOOOOOOHH........",  # 10 hot roots, broken by the tongues
    "........HHSSSSSSSSSSSHHSSSSSSOOH........",  # 11
    ".........SSSSSSSSSSSSSSSSPPPOOH.........",  # 12 the raised brow
    ".........SSSPPPPPSSSSSSPPSSSOOH.........",  # 13
    ".........SSSSSSSSSSSSSSSSSSOOOH.........",  # 14
    ".........SSSKKKKKSSSSSSKKKKKOOH.........",  # 15
    "........SSSSSCWKCSSSSSSCWKCOOOOH........",  # 16
    "........SSSSSWPPWSSSSSSWPPWOOOOH........",  # 17
    ".........SSSSSOOSSSSSSSSOOOOOOH.........",  # 18
    ".........SSSSSSSSSSSOSSSSOOOOOH.........",  # 19 out round the cheekbone
    ".........SSSSSSSSSSWOSSSSOOOOOH.........",  # 20
    ".........SSSSSSSSSOOOSSSSSOOOOH.........",  # 21
    ".........SSSSSSSSSSSSSSSSSSSOOH.........",  # 22 in under it
    ".........SSSSSSSSSSSSSSSPSSSOOH.........",  # 23 the smirk's corner
    ".........SSSSSSSSPPPPPPPSSSSOOH.........",  # 24
    ".........SSSSSSSSSOOOOSSSSSSOOH.........",  # 25
    "..........SSSSSSSSSSSSSSSOOOOH..........",  # 26 along the jaw
    "...........SSSSSSSSSSSSOOOOOH...........",  # 27
    "............OOSSSSSSSOOOOOOH............",  # 28
    "..............OOOOOOOOOHHH..............",  # 29
    "...............PPPPPPPPPP...............",  # 30
    ".........HHHHWWWSSSSSOOOWWWHHHH.........",  # 31
    ".....HHHHHHHHWWWWSSSSOOWWWWHHHHHHHH.....",  # 32
    "...HHHHHHHHHHWWWWWSSOOWWWWWHHHHHHHHHH...",  # 33
    ".HHHHHHHHHHHHHHWWWSSOOWWWHHHHHHHHHPPPPH.",  # 34
    ".GGGGGGGGGGGGGGGGGGGGGGGGGGGGGGGGPPPPPH.",  # 35
    ".OOOOOOOOOOOOOOOOHHHHHHOOOOOOOOOOPPPPPH.",  # 36
    ".OOOOOOOOOOOOOOOOHHHHHHOOOOOOOOOPPPPPPH.",  # 37
    ".OOOOOOOOOOOOOOOOHHHHHHOOOOOOOOOPPPPPPH.",  # 38
    ".OOOOOOOOOOOOOOOOHHHHHHOOOOOOOOOPPPPPPH.",  # 39
]

HAPPY = [
    (12, 16, ["KSSSK......KSSSK",       # the eyes close into arcs under the lash
              "SSSSS......SSSS"]),
    (17, 25, ["PWWWWWP",                 # the smirk opens into a lopsided grin
              ".PHHHP"]),
]

CROSS = [
    (12, 12, [".............SSS",        # the raised brow drops
              "PPPSS......SSSPPP",       # brows down hard at the nose
              "..PPPP....PPPP",
              "",
              "....K......K"]),          # lids narrow; catchlights stay
    (16, 23, ["SSSSSSSSS",               # the smirk drops to a frown
              "",
              "PSSSSSSSP"]),
]


def paint():
    c = P.Canvas()
    for r in BASE:
        assert len(r) == 40, (len(r), r)
    assert len(BASE) == 40
    c.stamp(0, 0, BASE)
    return {"base": c, "happy": HAPPY, "cross": CROSS}
