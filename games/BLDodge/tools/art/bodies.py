"""BLDodge's players, painted in code at the punched-in camera's size.

    python tools/art/bodies.py       writes Bodies.cpp / Bodies.h (game-local)
                                     and tools/art/out/bodies.png (6x preview)

Super Dodge Ball-sized chibis (16 x 24 with the outline, a third of it head)
drawn 1:1, facing right (the game mirrors them). Placeholder slots the game
remaps per player, as tools/art/players.py:
    J (HOT)    jersey and headband   -> the team's colour
    P (PLUM)   jersey shade          -> the team's dark step
    N (NIGHT)  hair                  -> each player's own
    V (VIOLET) shorts                -> the team's shorts
S is skin, O its shade, K the eyes, W the shoes. A black outline goes round
the silhouette. Each pose records where the ball hand is, from the feet.

tools/art/players.py stays as it was: its 13 x 18 poses are the arcade
sports games' (tools/sports.py copies Art.* from here into them).
"""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
GAME = HERE.parents[1]
sys.path.insert(0, str(HERE))
from players import Canvas, encode, preview, team_look, KEYS, INK, PEACH, ORANGE, AQUA, VIOLET, NIGHT, GOLD, PLUM, HOT  # noqa: E402

OUT_CPP = GAME / "Bodies.cpp"
OUT_H = GAME / "Bodies.h"
OUT_PNG = HERE / "out" / "bodies.png"
KEYS = dict(KEYS, O=ORANGE)

HEAD = [
    "....NNNNN.....",
    "..NNNNNNNN....",
    ".NNNNNNNNNN...",
    ".NJJJJJJJJJ...",
    ".NNSSSSSSSS...",
    ".NOSSSSSKSS...",
    ".NSSSSSSKSS...",
    "..SSSSSSSSS...",
    "...SSSSSSO....",
]


def head(dx=0, rows=HEAD):
    return ["." * dx + r[:14 - dx] if dx >= 0 else r[-dx:] + "." * -dx for r in rows]


# 14 x 22 each before the outline, facing right; the feet on the bottom row.
# (x, y) of the ball hand in the pose's own grid.
POSES = {
    "stand": ((11, 13), head() + [
        ".....SSS......",
        "...JJJJJJJ....",
        "..JJJJJJJJJ...",
        "..SJJJJJJJS...",
        "..SJJJJJJJS...",
        "..SPJJJJJPS...",
        "...VVVVVVV....",
        "...VVV.VVV....",
        "....SS..SS....",
        "....SS..SS....",
        "....SS..SS....",
        "...WWW..WWW...",
        "...WWWW.WWWW..",
    ]),
    "run1": ((12, 11), head(1) + [
        "......SSS.....",
        "....JJJJJJJ...",
        "...JJJJJJJJSS.",
        "..SJJJJJJJ.SS.",
        ".SS.JJJJJP....",
        "....PJJJJP....",
        "....VVVVVVV...",
        "...VVV..VVVV..",
        "..SS.....SSS..",
        ".SS.......SS..",
        "SS.........SS.",
        "WW.........WWW",
        "W...........WW",
    ]),
    "run2": ((11, 13), head(1) + [
        "......SSS.....",
        "....JJJJJJJ...",
        "...JJJJJJJJ...",
        "...SJJJJJJS...",
        "...SJJJJJJS...",
        "....PJJJJPS...",
        "....VVVVVVV...",
        "....VVVVVV....",
        ".....SSSSS....",
        "......SS.SS...",
        ".....SS...SS..",
        "....WWW..WWW..",
        "....WW....WW..",
    ]),
    "wind": ((1, 4), [
        "..............",
        ".......NNNNN..",
        ".....NNNNNNNN.",
        "....NNNNNNNNNN",
        ".SS.NJJJJJJJJJ",
        ".SS.NNSSSSSSSS",
        "..SSNOSSSSSKSS",
        "...SNSSSSSSKSS",
        "....JSSSSSSSSS",
        "....JJSSSSSSO.",
        "....JJJJSSS...",
        "....JJJJJJJJ..",
        "....JJJJJJJJSS",
        ".....JJJJJJ.SS",
        ".....PJJJJP...",
        ".....VVVVVV...",
        "....VVV.VVVV..",
        "...SSS....SS..",
        "..SS.......SS.",
        ".SS.........SS",
        ".WW........WWW",
        ".W.........WW.",
    ]),
    "throw": ((13, 11), [
        "..............",
        "......NNNNN...",
        "....NNNNNNNN..",
        "...NNNNNNNNNN.",
        "...NJJJJJJJJJ.",
        "...NNSSSSSSSS.",
        "...NOSSSSSKSS.",
        "...NSSSSSSKSS.",
        "....SSSSSSSSS.",
        ".....SSSSSSO..",
        "....JJJSSS....",
        "...JJJJJJJJSSS",
        "..SJJJJJJJJ.SS",
        ".SS.JJJJJJ....",
        "....PJJJJP....",
        "....VVVVVV....",
        "...VVVV.VVV...",
        "..SSS....SS...",
        ".SS.......SS..",
        "SS.........SS.",
        "WW.........WWW",
        "W..........WW.",
    ]),
    "catch": ((12, 13), ["." * 14] * 2 + head() + [
        "....JJJSSS....",
        "...JJJJJJJSSS.",
        "..JJJJJJJJSSS.",
        "..JJJJJJJJ.SS.",
        "..PJJJJJJP....",
        "..VVVVVVVV....",
        "..VVV..VVV....",
        ".SSS....SSS...",
        ".SS......SS...",
        "WWW.....WWW...",
        "WWW.....WWWW..",
    ]),
    "duck": ((12, 16), ["." * 14] * 8 + head() + [
        "..JJJJJJJJSSS.",
        ".JJJJJJJJJJSS.",
        ".PVVVVVVVVV...",
        "SSS.....SSSS..",
        "WWWW....WWWWW.",
    ]),
    "jump": ((12, 9), head() + [
        ".....SSS...SS.",
        "...JJJJJJJSSS.",
        "..JJJJJJJJSS..",
        "..JJJJJJJJ....",
        "..PJJJJJJP....",
        "..VVVVVVVVV...",
        ".VVVVVVVVVVV..",
        ".SSSS...SSSS..",
        "..SSS....SSS..",
        "..WWW....WWW..",
        "..WW......WW..",
        "..............",
        "..............",
    ]),
    "hurt": ((10, 9), [
        "..............",
        "..NNNNN.......",
        ".NNNNNNNN.....",
        "NNNNNNNNNN....",
        "NJJJJJJJJJ..S.",
        "NNSSSSSSSS.SS.",
        "NOSSSSSKSKSS..",
        "NSSSSSSSKSSJ..",
        ".SSSSSSKSKJJ..",
        "..SSSSSSOJJJ..",
        ".....JJJJJJJ..",
        "....JJJJJJJ...",
        "...SJJJJJJP...",
        "..SS.JJJJP....",
        "..S..VVVVVV...",
        ".....VVVVVVV..",
        "......SS..SSS.",
        ".....SS....SS.",
        "....SS......SS",
        "...SS.......SS",
        "..WWW......WWW",
        "..WW.......WW.",
    ]),
    "cheer": ((12, 1), [
        ".SS........SS.",
        ".SS........SS.",
        "..SS.NNNNNSS..",
        "...SSNNNNNS...",
        "...NNNNNNNNNN.",
        "...NJJJJJJJJJ.",
        "...NNSSSSSSSS.",
        "...NOSSSSKSKS.",
        "...NSSSSSSSSS.",
        "....SSSKKKSSS.",
        ".....SSSSSSO..",
        "....JJJSSSJ...",
        "....JJJJJJJ...",
        "....JJJJJJJ...",
        "....PJJJJJP...",
        "....VVVVVVV...",
        "....VVV.VVV...",
        ".....SS.SS....",
        ".....SS.SS....",
        ".....SS.SS....",
        "....WWW.WWW...",
        "....WWWW.WWWW.",
    ]),
}
ORDER = ["stand", "run1", "run2", "wind", "throw", "catch", "duck", "jump", "hurt", "cheer"]
W, H = 16, 24          # with the outline


# Extra per-player slots for the shading (the game's remap gives each its
# colour; Screens.cpp buildLooks): the jersey's light step, the hair's light
# step, the shorts' dark step.
JERSEY_LT, HAIR_LT, SHORTS_DK = 4, 3, 2      # SURF_LT, SURF, SURF_DK: unused by the sprites otherwise
WHITE, CHROME = 1, 5


def shade(c):
    """Subtle form shading, the light from above and the front (the sprite
    faces right): the back and the underside of each part go a step darker,
    the top of the front shoulder and of the hair catch a light step, the
    shoes get a sole."""
    src = [row[:] for row in c.px]

    def at(x, y):
        return src[y][x] if 0 <= x < c.w and 0 <= y < c.h else None

    for y in range(c.h):
        for x in range(c.w):
            v = src[y][x]
            l, r, u, d = at(x - 1, y), at(x + 1, y), at(x, y - 1), at(x, y + 1)
            if v == HOT and not (u == NIGHT or d == NIGHT or (u == PEACH and d == PEACH)):
                # the jersey (not the headband, which sits in the hair or across the face)
                if (l != HOT and l != PLUM) or d is None:
                    c.px[y][x] = PLUM
                elif u not in (HOT, PLUM) and r == HOT and l == HOT and x >= 9:
                    c.px[y][x] = JERSEY_LT
            elif v == NIGHT:                # the hair
                if u is None and l == NIGHT and r == NIGHT and x >= 6:
                    c.px[y][x] = HAIR_LT
            elif v == PEACH and y >= 10:    # arms and legs: the back edge
                if l is None and r == PEACH:
                    c.px[y][x] = ORANGE
            elif v == VIOLET:               # the shorts: the underside
                if d not in (VIOLET, SHORTS_DK) and (l == VIOLET or r == VIOLET):
                    c.px[y][x] = SHORTS_DK
            elif v == WHITE and d is None:  # the shoes: a sole
                c.px[y][x] = CHROME


def pose(rows):
    assert len(rows) == 22 and all(len(r) == 14 for r in rows), [len(r) for r in rows]
    c = Canvas(W, H)
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            if ch in KEYS:
                c.set(i + 1, j + 1, KEYS[ch])
    shade(c)
    c.outline()
    return c


def rot90(c):
    """A quarter turn clockwise (lossless): the blasted body, flat out."""
    d = Canvas(c.h, c.w)
    for y in range(c.h):
        for x in range(c.w):
            d.px[x][c.h - 1 - y] = c.px[y][x]
    return d


def main():
    canv, hands = [], []
    for name in ORDER:
        hand, rows = POSES[name]
        canv.append(pose(rows))
        hands.append((hand[0] + 1 - W // 2, hand[1] + 1 - (H - 1)))
    fly = rot90(canv[ORDER.index("hurt")])          # the preview only: the game turns HURT (spriteRot)
    def look(c, jersey, shade_, hair, shorts, jersey_lt, hair_lt, shorts_dk):
        d = team_look(c, jersey, shade_, hair, shorts)
        m = {JERSEY_LT: jersey_lt, HAIR_LT: hair_lt, SHORTS_DK: shorts_dk}
        d.px = [[m.get(v, v) if v is not None else None for v in row] for row in d.px]
        return d
    shown = [[look(c, AQUA, VIOLET, NIGHT, NIGHT, WHITE, PLUM, INK) for c in canv + [fly]],
             [look(c, GOLD, ORANGE, ORANGE, PLUM, WHITE, GOLD, NIGHT) for c in canv + [fly]]]
    preview(shown, OUT_PNG, 6)

    cpp = ["// GENERATED by tools/art/bodies.py: the players at the punched-in size (sprite4, 1:1).",
           "#include \"Bodies.h\"", "", "namespace bodies {", ""]
    total = 0
    names = ORDER
    for name, c in zip(names, canv):
        data = encode(c)
        total += len(data)
        cpp.append(f"static const uint8_t P_{name.upper()}[{len(data)}] = {{{', '.join(str(v) for v in data)}}};")
    cpp.append(f"const uint8_t *const POSE[{len(names)}] = {{{', '.join('P_' + n.upper() for n in names)}}};")
    cpp.append(f"const int8_t HAND[{len(ORDER)}][2] = {{{', '.join('{%d, %d}' % h for h in hands)}}};")
    cpp += ["", "}  // namespace bodies", ""]
    OUT_CPP.write_text("\n".join(cpp), encoding="utf-8", newline="\n")
    enum = ", ".join(n.upper() for n in names)
    OUT_H.write_text(f"""// GENERATED by tools/art/bodies.py: the players at the punched-in size.
#pragma once
#include <stdint.h>

namespace bodies {{

enum Pose : uint8_t {{ {enum}, POSES }};
static const int8_t W = {W}, H = {H};     // the feet at (W / 2, H - 1)
extern const uint8_t *const POSE[POSES];  // sprite4, facing right (flat out: HURT turned a quarter)
extern const int8_t HAND[POSES][2];       // the ball hand, from the feet

}}  // namespace bodies
""", encoding="utf-8", newline="\n")
    print(f"Bodies.cpp: {len(names)} poses, {total} B; preview {OUT_PNG}")


if __name__ == "__main__":
    main()
