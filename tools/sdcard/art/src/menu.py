"""tools/sdcard/menu.png and art/list-<folder>.png: the CHBalls card's LIST
MENU pictures, the background the list-menu bootloader draws its list over (CHGame
docs/menu-image.md). `python tools/sdcard/covers.py` redraws it; edit this,
not the PNG.

The neon ball hall, in a list. The top level says CHBALLS; each folder has a
picture of its own, with its word and its ball (draw("table"), ...)
(docs/style-guide.md, "Covers and the game menu").

  Layout (fixed by the menu):
    rows 0-19    THE MARQUEE: the word in the hall's lettering, small, on a
                 plain night board; a small ball of the folder's kind at each
                 side; under it one solid neon tube (index 15: it turns with
                 the menu's selection bar) and a black row, so the bar never
                 touches it.
    rows 20-119  THE LIST, dark and plain: at the lower right the same ball
                 as a giant asleep on the floor, painted as on the covers but
                 in three tones barely above black (none brighter than night). Cream titles, grey
                 ones, the red chip and the rainbow bar all read on it. On
                 the top level he is the splash's 8 ball, snoring.
    rows 120-127 THE KEYS, on black: A (hot) PLAY, B (violet) BACK, the
                 words in grey (RotorCap Neue Bold, CHGame's
                 tools/art/fonts/casino-menu-rotorcap.json: 100% free).

  Lettering: TWO HUNDRED AND FOURTY SEVEN (bmf, freeware), the smaller
  sibling of the folders' face, at its own size (menu_<word>.txt).
"""
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import arcade  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402
import artkit as ak  # noqa: E402

KEYS = T.TOOLS / "art" / "fonts" / "casino-menu-rotorcap.json"

BUTTON = {
    "A": ["..hhb..",
          ".hbcbb.",
          "hbcbcbd",
          "hbcccbd",
          "bbcbcbd",
          ".bcbcd.",
          "..ddd.."],
    "B": ["..hhb..",
          ".hccbb.",
          "hbcbcbd",
          "hbccbbd",
          "bbcbcbd",
          ".bccbd.",
          "..ddd.."],
}
BUTTON_COLS = {"A": {"h": "gold", "b": "hot", "d": "plum", "c": "cream"},
               "B": {"h": "lilac", "b": "violet", "d": "night", "c": "cream"}}

# Each folder's list has its own word on the marquee and its own ball: the two
# at the sign's sides, and the giant one asleep in the dark behind the titles.
FOLDERS = {
    None: ("chballs", "eight"),
    "table": ("table", "nine"),
    "arcade": ("arcade", "steel"),
    "lanes": ("lanes", "bowling"),
    "golf": ("golf", "golf"),
    "sports": ("sports", "soccer"),
}

# The marquee's balls, placed by hand: 13 pixels across, lit from the upper left.
SMALL = {
    "eight": ["....vvvvv....",
              "..vvkkkkkvv..",
              ".vkkkkkkkkkv.",
              ".vkkccccckkv.",
              "vkkcckkkcckkv",
              "vkkcckckcckkv",
              "vkkcckkkcckkv",
              "vkkcckckcckkv",
              "vkkcckkkcckkv",
              ".vkkccccckkv.",
              ".vkkkkkkkkkv.",
              "..vvkkkkkvv..",
              "....vvvvv...."],
    "nine": ["....ccccc....",
             "..ccccccccc..",
             ".cccccccccll.",
             ".gggcccccgoo.",
             "gggcckkkccgoo",
             "gggcckckccgoo",
             "gggcckkkccgoo",
             "gggcccckccgoo",
             "gggcckkkccooo",
             ".gggcccccooo.",
             ".cclllllllll.",
             "..lllllllll..",
             "....lllll...."],
    "steel": ["....lllll....",
              "..lllllllll..",
              ".llccclllllv.",
              ".lcccllllllv.",
              "llccllllllpvv",
              "llllllllllpvv",
              "llllllllllpvv",
              "lllllllllppvv",
              "vllllllllppvv",
              ".vlllllpppvv.",
              ".vvppppppvvv.",
              "..vvvvvvvvv..",
              "....vvvvv...."],
    "bowling": ["....vvvvv....",
                "..vvvvvvvvv..",
                ".vvccvvvvvvp.",
                ".vcccvvvvvvp.",
                "vvccvvkkvkkpp",
                "vvvvvvkkvkkpp",
                "vvvvvvvvvvvpp",
                "vvvvvvvkkvvpp",
                "vvvvvvvkkvppp",
                ".vvvvvvvvppp.",
                ".pvvvvvppppp.",
                "..ppppppppp..",
                "....ppppp...."],
    "golf": ["....ccccc....",
             "..ccccccccc..",
             ".ccccccccccl.",
             ".ccccccllccl.",
             "cccccccllccll",
             "ccccccccccccl",
             "ccccllccclccl".replace("ccccllccclccl", "ccccllcccllcl"),
             "ccccllcccllcl",
             "ccccccccccccl",
             ".cccccllcccl.",
             ".lccccllclll.",
             "..lllllllll..",
             "....lllll...."],
    "soccer": ["....ckkkc....",
               "..ccckkkccc..",
               ".ccccccccccc.",
               ".kccccccccck.",
               "kkccccccccckk",
               "kkccckkkccckk",
               "kccckkkkkccck",
               "cccckkkkkccll",
               "ccccckkkcccll",
               ".cccccccccll.",
               ".ckkccccckkl.",
               "..kkkccckkk..",
               "....lllll...."],
}
SMALL_COLS = {"k": "black", "c": "cream", "l": "lilac", "v": "violet", "p": "plum", "g": "gold", "o": "orange"}
EIGHT = ["..######..",
         ".########.",
         "###....###",
         "##......##",
         "##......##",
         "###....###",
         ".########.",
         ".########.",
         "###....###",
         "##......##",
         "##......##",
         "###....###",
         ".########.",
         "..######.."]


def small(a, x, y, kind):
    """A ball on the marquee, middle at (x, y). The two that are black at
    their own edge would melt into the night: they wear a ring."""
    rows = SMALL[kind]
    a.put(T.rim(sum(T.text(rows, x - 6, y - 6, c) for c in SMALL_COLS) > 0), "lilac" if kind == "soccer" else "black")
    a.stamp(x - 6, y - 6, rows, SMALL_COLS)


# The giants are painted as on the covers, then every colour goes to its own
# dark: none of them brighter than night.
DARK = {"cream": "night", "mint2": "night", "lilac": "deep1", "violet": "deep0", "gold": "deep1", "orange": "deep0", "hot": "deep1", "plum": "deep0",
        "night": "black", "rust": "black", "black": "black"}
DARKS = {"eight": {**DARK, "plum": "night", "night": "deep1", "black": "deep0", "violet": "deep1", "hot": "black"}, "steel": {**DARK, "blue": "deep0", "board": "deep0", "violet": "deep1"},
         "nine": {**DARK, "rust": "deep0"}, "soccer": {**DARK, "black": "deep0", "night": "deep0"}}


def giant(a, kind, x=83, y=76, r=40):
    """The same ball asleep on the floor of the dark hall."""
    a.put(T.box(0, 100, 128, 20), "deep0")
    a.put(T.ell(x + 14, y + r - 3, 28, 5), "black")
    b = L.Art({"lilac": "#B9A4E8", "orange": "#FF8A1F", **({"blue": "#6E7CE0", "board": "#4527A0"} if kind == "steel" else {"rust": "#A83A1C"})})
    b.fill("rainbow")
    if kind == "eight":
        boss_asleep(b, x, y, r)
    if kind == "nine":
        P.pool(b, x, y, r, ("rust", "orange", "gold"), (-0.60, -0.10), "stripe", axis=(0.10, -0.97, 0.22), w=2)
        b.tone(T.ell(x + 4, y + 2, 17), L.lit(L.ball(x, y, r)), *P.WHITE, 0.12)
        u, v = x + 5, y + 2
        b.put(T.ell(u, v - 4, 7, 6.5) & ~T.ell(u, v - 4, 3, 2.5) | T.stroke([(u + 5.5, v - 3), (u + 4.5, v + 4), (u - 1, v + 9)], 3.4), "violet")
    if kind == "steel":
        arcade.steel(b, x, y, r)
        b.put(P.disc(x, y, r) & ~P.disc(x, y, r - 1), "board")
    if kind == "bowling":
        P.bowling(b, x, y, r, w=2)
    if kind == "golf":
        P.golf(b, x, y, r, w=2)
    if kind == "soccer":
        P.soccer(b, x, y, r, turn=(20, -12, 6), w=2)
    for c, d in DARKS.get(kind, DARK).items():
        if c in b.pic.pal.index:
            a.put(b.pic.where(c), d)
    a.patterns |= b.patterns
    a.glints |= b.glints


def boss_asleep(b, x, y, r):
    """The top level's 8 ball is the one with the gold tooth who runs the hall
    (boss.py): lids down, mouth open, the tooth still showing."""
    P.orb(b, x, y, r, ["black", "night", "plum"], [-0.20, 0.72], glint=None, rim=("violet", 3.0, 46, 70), w=2)
    b.put(T.ell(x + 1, y - 24, 12, 11), "plum")
    b.stamp(x - 4, y - 31, EIGHT, {"#": "black"})
    for s in (-1, 1):
        b.put(T.ell(x + s * 15, y - 2, 10, 8) & (T.YY < y), "plum")
        b.put(T.stroke(T.curve([(x + s * 26, y - 2), (x + s * 16, y + 3), (x + s * 5, y)]), 2.6, smooth=False), "hot")
    b.put(T.ell(x + 2, y + 19, 7, 6), "hot")
    b.put(T.box(x + 1, y + 13, 4, 2), "plum")


def hints(a):
    """The keys: each word is stamped with the black round it, holes and all."""
    F = ak.Font(KEYS)
    items = [("A", F.mask("PLAY")), ("B", F.mask("BACK"))]
    bw = 7
    x = (128 - sum(bw + 3 + m.shape[1] for _, m in items) - 12 * (len(items) - 1)) // 2
    for key, m in items:
        a.stamp(x, 120, BUTTON[key], BUTTON_COLS[key])
        x += bw + 3
        a.stamp(x, 120, ["".join("#" if v else "o" for v in row) for row in np.pad(m, ((1, 1), (0, 0)))], {"#": "grey", "o": "black"})
        x += m.shape[1] + 12


def draw(folder=None):
    word, kind = FOLDERS[folder]
    a = L.Art({"lilac": "#B9A4E8", "orange": "#E8701C", "deep0": "#0C0418", "deep1": "#140A24"})
    a.fill("black")
    giant(a, kind)
    a.put((T.YY < 20) | (T.YY > 119) | (T.XX < 1) | (T.XX > 126), "black")
    a.put(T.box(1, 1, 126, 16), "night")
    for x in (9, 118):
        small(a, x, 9, kind)
    a.title(HERE / f"menu_{word}.txt", y=2, depth=2)
    a.put(T.box(1, 18, 126, 1), "rainbow")
    a.tidy()
    hints(a)
    return a


if __name__ == "__main__":
    print(T.save(draw(), HERE.parents[1] / "menu.png"))
