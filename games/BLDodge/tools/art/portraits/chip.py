"""CHIP, the golfer (AQUA / GOLD): patient, reads every slope.

A plum golf cap with an aqua band and a gold brim, an aqua polo with a white
collar, a calm and friendly face lit from the upper left with a gold rim.
The terminator wraps the forms: a narrow shadow at the temple, the
cheekbone lit, the shadow under it running along the jaw to the chin.
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import portraits as P  # noqa: E402

BASE = [
    "........................................",  # 0
    "..............LLLLLPPPPPUG..............",  # 1
    "............LLLLLLPPPPPPPUGG............",  # 2
    "...........LLLLPPPPPPPPPPPUUG...........",  # 3
    "..........LLLPPPPPPPPPPPPPPUUG..........",  # 4
    "..........AWWAAAAAACVAAAAAAAAG..........",  # 5
    "..........AAAAAAAAAVCAAAAAAAAG..........",  # 6
    ".........GWWWGGGGGGGGGGGGGGGGGO.........",  # 7
    "........GGGGGGGGGGGGGGGGGGGGGGOO........",  # 8
    "..........PGGGGGGGGGGGGGGGGOOG..........",  # 9
    "..........PPPPPPPPPPPPPPPPPPPG..........",  # 10
    "..........PPSSSSSSSSSSSSSSSOPG..........",  # 11
    "..........PSSSSSSSSSSSSSSSSOOG..........",  # 12
    "..........PSSSPPPSSSSSSPPPSOOG..........",  # 13
    "..........PSSPSSSSSSSSSSSSPSOG..........",  # 14
    ".........SSSSSKKKKSSSSKKKKSSSOG.........",  # 15
    ".........SSSSSCWKCSSSSCWKCSSSOG.........",  # 16
    ".........SSSSSWPPWSSSSWPPWSSSOG.........",  # 17
    ".........SSSSSSOOSSSSSSOOSSSSOG.........",  # 18
    ".........SSSSSSSSSSSSOSSSSSSOOG.........",  # 19
    "..........SSSSSSSSSSSOSSSSSOOG..........",  # 20
    "..........SSSSSSSSSWSOSSSSOOOG..........",  # 21
    "...........SSSSSSSSOOOSSSSOOG...........",  # 22
    "...........SSSSSSSSSSSSSSSOOG...........",  # 23
    "............SSSSSOSSSSOSSOOG............",  # 24
    "............SSSSSSPPPPSSSOOG............",  # 25
    ".............SSSSSSSSSSSOOG.............",  # 26
    "..............SSSSSSSSSOOG..............",  # 27
    "...............SSSSSSSOOG...............",  # 28
    "................PPPPPPPP................",  # 29
    "................OOOOOOOG................",  # 30
    "...........AAAWWSSSSSOOOWWAAG...........",  # 31
    ".......WAAAAAAAWWSSSSOOWWAAAAAAVG.......",  # 32
    ".....WAAAAAAAAAWWWSSOOWWWAAAAAAAVVG.....",  # 33
    "....WAAAAAAAAAAAAWWPOWWAAAAAAAAAAVVG....",  # 34
    "...WAAAAAAAAAAAAAAACAAAAAAAAAAAAAAVVG...",  # 35
    "..WAAAAAAAAAAAAAAAACAAAAAAAAAAAAAAAVVG..",  # 36
    "..AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVG..",  # 37
    ".AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVG.",  # 38
    ".AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVG.",  # 39
]

# smiling eyes (closed arcs over the lashes and irises) and an open grin
HAPPY = [
    (14, 15, ["SKKSSSSSSKKS",
              "KSSKSSSSKSSK",
              "SSSSSSSSSSSS"]),
    (16, 23, ["O......O",
              "PWWWWWWP",
              ".PHHHHP",
              "..PPPP"]),
]
# brows pulled down at the inner ends, the catchlights kept,
# a tight frown with the corners turned down
CROSS = [
    (13, 13, ["...S......S",
              "S.PPP....PPP.S",
              "",
              "....K....K"]),
    (16, 24, [".S....S",
              ".P....P",
              "P......P"]),
]


def paint():
    assert len(BASE) == 40 and all(len(r) == 40 for r in BASE), [len(r) for r in BASE]
    c = P.Canvas()
    c.stamp(0, 0, BASE)
    return {"base": c, "happy": HAPPY, "cross": CROSS}
