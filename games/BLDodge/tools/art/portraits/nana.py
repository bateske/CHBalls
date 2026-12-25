"""NANA, the lawn-games grandma (PEACH / CHROME): a deadly soft touch.

A curly white perm in a bun, round silver glasses with her eyes behind them,
rosy cheeks, a plum cardigan with a white collar and a brooch, a warm smile.
Light from the upper left; a chrome rim down her right (shadow) side.
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import portraits as P  # noqa: E402

BASE = [
    "........................................",  # 0
    ".................WWWCCC.................",
    "................WWWWCCCL................",
    "...............WWWWCCCLLL...............",
    "...............CCCCCCLLLL...............",
    "..........WWWWWLLLLLLLLLCCCCCC..........",  # 5
    "........WWWWWWWWCCCCCCCCCCCCCLLC........",
    "........WWWWWWCCCCCCCCCCCCCCCLLC........",
    "......WWWWWWWCCCCCCCCCCCCCCCCLLLLC......",
    ".....WWWWWWLLCCCCCCCCCCCCCCCCLLLLLC.....",
    "......WWWLLWWWWWCCCCCCCCCCCCCLLLLC......",  # 10
    "....WWWWWLLCCCCCCCCCCCCCCCLLLLLLLLLC....",
    "....WWWCCCLLLLLLLLLLLLLLLLLLLLLLLLLC....",
    ".....WWCCCLSSSSSSSSSSSSSSSOOLLLLLLC.....",
    ".....WWCCCLSSSSLLLSSSSLLLSSOOLLLLLC.....",
    "....WWCCCLSSSSLSSSSSSSSSSLSOOLLLLLLC....",  # 15
    "......CCCLSSSSCCCCSSSSCCCCSOOLLLLLC.....",
    ".....CCCLLSSSCKKKKCSSCKKKKCOOLLLLLC.....",
    "..........LLLLCWKCLLLLCWKCLLLC..........",
    "..........SSSLWUUWLSSLWUUWLOOC..........",
    "..........SSOLSOOSLSSLSOOSLOOC..........",  # 20
    "..........SSSSLLLLSSSSLLLLSSOC..........",
    "..........SSHHHSSSSSSOSSSHHOOC..........",
    "...........SSSSSSSSOOOSSSSSOC...........",
    "...........SSSSOSSSSSSSSOSSOC...........",
    "............SSSSPSSSSSSPSSOC............",  # 25
    "............SSSSSPPPPPPSSSOC............",
    ".............SSSSSHHHHSSSOC.............",
    "..............SSSSOOOOSOOC..............",
    "...............SSSSSSSOOC...............",
    "................PPPPPPPP................",  # 30
    "............WWWWWOOOOOOCCCCC............",
    ".........LLWWWWWWWOOOOCCCCCCCCC.........",
    ".......LLLWWWWWWWWWGGCCCCCCCCPPPC.......",
    ".....LLLPPPPPPPPPPPPPPPPPPPPPPPPPPC.....",
    "....LLPPPPPPPPPPPPPPPPPPPPPPPPPPPPPC....",  # 35
    "...LLLPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPC...",
    "..LLLPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPC..",
    ".PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPC.",
    ".PPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPC.",
]

# HAPPY: the eyes close into smiling arcs; a wide open grin with teeth.
HAPPY = [
    (14, 18, ["KSSK....KSSK",
              "SSSS....SSSS"]),
    (16, 25, ["PWWWWWWP",
              "SPPPPPPS"]),
]

# CROSS: brows down hard into a V, the lids drop over the eyes; pursed lips.
CROSS = [
    (14, 14, [".UUSSSSSSUU",
              "...UU..UU",
              "....U..U",
              "SSSS....SSSS",
              "KKKK....KKKK"]),
    (16, 25, ["SSSSSSSS",
              "SSPPPPSS",
              "SPHHHHPS"]),
]


def paint():
    assert len(BASE) == 40 and all(len(r) == 40 for r in BASE), [len(r) for r in BASE]
    c = P.Canvas()
    c.stamp(0, 0, BASE)
    return {"base": c, "happy": HAPPY, "cross": CROSS}
