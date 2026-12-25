"""BLDodge's art, painted in code: the players' poses and the rivals' big portraits.

    python tools/art/players.py       writes Art.cpp / Art.h (game-local)
                                      and tools/art/out/players.png (8x preview)

The players are small side-view sprites facing right (the game mirrors
them), painted in placeholder slots that the game remaps per player:
    J (HOT)    jersey          -> the team's colour
    P (PLUM)   jersey shade    -> the team's dark step
    N (NIGHT)  hair            -> each player's own
    V (VIOLET) shorts          -> the team's shorts
A black outline is added round the silhouette. Each pose also records
where the hand is (for the ball), relative to the feet.

The big portraits (40x40) are the kit's 24x24 rivals redrawn larger for
the versus card and the result screen, with their own expression patches.
"""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
GAME = HERE.parents[1]
sys.path.insert(0, str(GAME.parents[1] / 'tools/art'))
from sprite_edits import apply as apply_edit
OUT_CPP = GAME / "Art.cpp"
OUT_H = GAME / "Art.h"
OUT_PNG = HERE / "out" / "players.png"

INK, WHITE, CHROME, HOT, PLUM, GOLD, ORANGE, VIOLET, NIGHT, PEACH, AQUA = 0, 1, 5, 6, 7, 8, 9, 10, 11, 12, 13
RGB = {0: 0x000, 1: 0xFFF, 2: 0x102, 3: 0x325, 4: 0x649, 5: 0xBBE, 6: 0xF37, 7: 0x625, 8: 0xFD2, 9: 0xF81,
       10: 0x95F, 11: 0x213, 12: 0xFB8, 13: 0x3FC, 14: 0x95F}
SKIP = 15
KEYS = {"K": INK, "W": WHITE, "C": CHROME, "J": HOT, "H": HOT, "P": PLUM, "G": GOLD, "O": ORANGE, "V": VIOLET,
        "N": NIGHT, "S": PEACH, "A": AQUA}


class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = [[None] * w for _ in range(h)]

    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c

    def get(self, x, y):
        return self.px[y][x] if 0 <= x < self.w and 0 <= y < self.h else None

    def stamp(self, x0, y0, rows, keys=KEYS):
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch in keys:
                    self.set(x0 + i, y0 + j, keys[ch])

    def ellipse(self, cx, cy, rx, ry, c, where=None):
        for y in range(self.h):
            for x in range(self.w):
                dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
                if dx * dx + dy * dy <= 1.0 and (where is None or where(x, y)):
                    self.set(x, y, c)

    def rect(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.set(x, y, c)

    def recolour(self, f):
        for y in range(self.h):
            for x in range(self.w):
                c = self.px[y][x]
                if c is not None:
                    n = f(x, y, c)
                    if n is not None:
                        self.px[y][x] = n

    def outline(self, c=INK):
        add = []
        for y in range(self.h):
            for x in range(self.w):
                if self.px[y][x] is None and any(
                        self.get(x + dx, y + dy) not in (None, c) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    add.append((x, y))
        for x, y in add:
            self.set(x, y, c)


# ------------------------------------------------------------------ the poses
# 11 x 16 each, facing right; '*' marks the hand that carries the ball (it is
# painted as skin). The feet stand on the bottom row.

POSES = {
    "stand": [
        "....NNN....",
        "...NNNNN...",
        "...NSSSS...",
        "...NSSKS...",
        "....SSSS...",
        ".....SS....",
        "...JJJJJ...",
        "..JJJJJJJ..",
        "..SJJJJJS..",
        "..SJJJJP*..",
        "...JJJJP...",
        "...VVVVV...",
        "...VV.VV...",
        "...SS.SS...",
        "...SS.SS...",
        "...WW.WWW..",
    ],
    "run1": [
        ".....NNN...",
        "....NNNNN..",
        "....NSSSS..",
        "....NSSKS..",
        ".....SSSS..",
        "......SS...",
        "....JJJJJ..",
        "...JJJJJJS.",
        "..SJJJJJ.*.",
        ".S.JJJJP...",
        "....JJJP...",
        "....VVVV...",
        "...VV..VV..",
        "..SS....SS.",
        ".SS......S.",
        ".WW......WW",
    ],
    "run2": [
        ".....NNN...",
        "....NNNNN..",
        "....NSSSS..",
        "....NSSKS..",
        ".....SSSS..",
        "......SS...",
        "....JJJJJ..",
        "...JJJJJJ..",
        "...SJJJJS..",
        "...SJJJP*..",
        "....JJJP...",
        "....VVVV...",
        "....VVVV...",
        ".....SSS...",
        "....SS.S...",
        "....WW.WW..",
    ],
    "wind": [
        "*S...NNN...",
        ".SS.NNNNN..",
        "..SSNSSSS..",
        "...SNSSKS..",
        "...JJSSSS..",
        "...JJJSS...",
        "...JJJJJJ..",
        "...JJJJJJSS",
        "....JJJJ...",
        "....JJJP...",
        "....JJJP...",
        "....VVVV...",
        "...VV..VV..",
        "..SS....SS.",
        "..SS.....SS",
        ".WW......WW",
    ],
    "throw": [
        "...........",
        "......NNN..",
        ".....NNNNN.",
        ".....NSSSS.",
        ".....NSSKS.",
        "......SSSS.",
        "....JJJSS..",
        "...JJJJJJSS",
        "..SJJJJJJ.*",
        ".S.JJJJJP..",
        "....JJJP...",
        "....VVVV...",
        "...VV.VV...",
        "..SS...SS..",
        ".SS.....SS.",
        "WW.......WW",
    ],
    "catch": [
        "...........",
        "...........",
        "....NNN....",
        "...NNNNN...",
        "...NSSSS...",
        "...NSSKS...",
        "....SSSS...",
        "...JJSSS.S.",
        "..JJJJJJSS*",
        "..JJJJJJJS.",
        "..JJJJJP...",
        "..VVVVVV...",
        "..VV..VV...",
        ".SS....SS..",
        ".SS....SS..",
        "WWW....WWW.",
    ],
    "dodge": [
        "...........",
        "...........",
        "...........",
        "...........",
        ".NNN.......",
        "NNNNN......",
        "NSSSSJJJ...",
        "NSSKSJJJJ..",
        ".SSSJJJJJS.",
        "..SJJJJJP*.",
        "...JJJJP...",
        "...VVVVVV..",
        "..VV...VV..",
        ".SS.....SS.",
        "SS......SS.",
        "WW......WWW",
    ],
    "hit": [
        "S.......S..",
        ".S..NNN.S..",
        "..SNNNNNS..",
        "...NSSSS...",
        "...NSKSS...",
        "...NSSSS...",
        "...JJSS....",
        "..JJJJJJ...",
        "..JJJJJJ...",
        "..JJJJJP...",
        "...JJJP....",
        "...VVVVV...",
        "....VV.VV..",
        "....SS..SS.",
        "...SS....SS",
        "..WW.....WW",
    ],
    "cheer": [
        "..S.....S..",
        "..S.NNN.S..",
        "..SNNNNNS..",
        "..SNSSSSS..",
        "..SNSSKS...",
        "...JSSSS...",
        "...JJSSJ...",
        "...JJJJJ...",
        "..JJJJJJJ..",
        "...JJJJP...",
        "...JJJJP...",
        "...VVVVV...",
        "...VV.VV...",
        "...SS.SS...",
        "...SS.SS...",
        "...WW.WWW..",
    ],
    "sit": [
        "...........",
        "...........",
        "...........",
        "....NNN....",
        "...NNNNN...",
        "...NSSSS...",
        "...NSSKS...",
        "....SSSS...",
        ".....SS....",
        "...JJJJJ...",
        "..SJJJJJS..",
        "..SJJJJP*..",
        "...VVVVVVV.",
        "...VVVVVVV.",
        "........SS.",
        "........WWW",
    ],
}
ORDER = ["stand", "run1", "run2", "wind", "throw", "catch", "dodge", "hit", "cheer", "sit"]
PW, PH = 13, 18          # with the outline


def pose(rows):
    c = Canvas(PW, PH)
    hand = None
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            if ch == "*":
                hand = (i + 1, j + 1)
                c.set(i + 1, j + 1, PEACH)
            elif ch in KEYS:
                c.set(i + 1, j + 1, KEYS[ch])
    # shade: the back (left) column of the jersey goes dark, the face's back too
    c.outline()
    # hand relative to the feet: the sprite's bottom centre (x 6, y 17)
    hand = hand or (PW // 2 + 2, 9)
    return c, (hand[0] - PW // 2, hand[1] - (PH - 1))


def named_pose(name):
    c, hand = pose(POSES[name])
    apply_edit(c, 'games/BLDodge/Art.cpp', 'P_' + name.upper())
    return c, hand


# ------------------------------------------------------------------ big portraits (40x40)

BW = BH = 40
EYE_Y, MOUTH_Y = 17, 24
BIG_EYES = {  # placed at (15, EYE_Y)
    "open":  ["KKK...KKK...", "KWK...KWK...", "KKK...KKK..."],
    "happy": [".KK....KK...", "K..K..K..K.."],
    "angry": ["KK.....KK...", ".KKK.KKK....", ".KWK.KWK....", ".KKK.KKK...."],
}
BIG_MOUTHS = {  # placed at (16, MOUTH_Y)
    "smile": ["K....K", ".KKKK."],
    "grin":  ["KKKKKK", "KWWWWK", ".KKKK."],
    "frown": [".KKKK.", "K....K"],
}


def big_face(c, skin=PEACH, shade=ORANGE):
    c.ellipse(20, 43, 19.5, 11, NIGHT)                      # shoulders
    c.rect(17, 27, 22, 33, skin)                            # neck
    c.recolour(lambda x, y, k: shade if k == skin and x >= 21 else None)
    c.ellipse(20, 18, 9.4, 11, skin)                        # head
    c.recolour(lambda x, y, k: shade if k == skin and (x >= 26 or (y >= 26 and x >= 21)) else None)
    for y in (17, 18, 19, 20):                              # ears
        c.set(10, y, skin)
        c.set(29, y, shade)
    c.set(19, 21, shade); c.set(20, 22, shade)              # nose


def big_vex():
    c = Canvas(BW, BH)
    big_face(c)
    c.stamp(8, 31, ["VV....................VV", ".VVV................VVV.", "..VVVV............VVVV..",
                    "...VVVV..........VVVV..."])
    c.ellipse(20, 10, 10.5, 7, VIOLET, where=lambda x, y: y <= 11 or x >= 27 or x <= 12)
    c.stamp(10, 4, ["...VVVVVVVVVVVVVV", "..VVVVCCVVVVVVVVVV", ".VVVVCCVVVVVVVVVVVV", "VVVVCVVVVVVVVVVVVVV"])
    c.stamp(11, EYE_Y - 1, ["KKKKKKKKKKKKKKKKK", "KKKKKKKKK.KKKKKKK", ".KAAKKKK...KAAKK.", "..KKKK......KKK.."])
    c.outline()
    return c, True


def big_blaze():
    c = Canvas(BW, BH)
    big_face(c)
    c.ellipse(20, 43, 19.5, 11, ORANGE, where=lambda x, y: y >= 31)
    c.recolour(lambda x, y, k: HOT if k == ORANGE and y >= 31 and x in (12, 13, 14, 25, 26, 27) else None)
    c.stamp(16, 31, ["WKKKKW", ".WKKW."])
    c.stamp(8, 0, ["......G....G.....G...", ".....GO...GO....GO...", "....GOHG.GOHGG.GOHG..",
                   "...GOHHOGOHHOOGOHHOG.", "..GOHHHHOHHHHHOHHHHOG", ".GOHHHHHHHHHHHHHHHHHO",
                   "GOHHHHHHHHHHHHHHHHHHO", "OHHHHHHHHHHHHHHHHHHHH", "HHH...............HHH",
                   "HH.................HH"])
    c.stamp(14, EYE_Y - 2, ["KKKK..KKKK"])
    c.outline()
    return c, False


def big_birdie():
    c = Canvas(BW, BH)
    big_face(c)
    c.ellipse(20, 43, 19.5, 11, AQUA, where=lambda x, y: y >= 31)
    c.stamp(12, 31, ["WWW..........WWW", ".WWW........WWW.", "..WWW......WWW.."])
    c.stamp(10, 5, ["...PPPPPPPPPPPP...", "..PPPPPPPPPPPPPP..", ".PPPPPPPPPPPPPPPP.", "AAAAAAAAAAAAAAAAAA",
                    "AAAAAAAAAAAAAAAAAA", "AAAAAWWAAAAAAAAAAA", "GGGGGGGGGGGGGGGGGGGGGG",
                    "GGGGGGGGGGGGGGGGGGGGGGG"])
    c.stamp(10, 13, ["PP................PP"])
    c.outline()
    return c, False


def big_pixel():
    c = Canvas(BW, BH)
    big_face(c)
    c.ellipse(20, 43, 19.5, 11, HOT, where=lambda x, y: y >= 30)
    c.stamp(15, 31, ["W........W", "W........W", "W........W"])
    c.ellipse(20, 10, 10, 6.4, VIOLET, where=lambda x, y: y <= 10)
    c.stamp(10, 10, ["VVVVVVVVVVVVVVVVVVVV"])
    c.stamp(5, 6, ["VVVVV", ".VVVVV"])
    c.rect(6, 14, 10, 23, AQUA); c.rect(29, 14, 33, 23, AQUA)
    c.rect(7, 12, 9, 13, CHROME); c.rect(30, 12, 32, 13, CHROME)
    c.recolour(lambda x, y, k: WHITE if k == AQUA and x in (7, 30) and y in (15, 16) else None)
    c.stamp(15, 26, ["K....."])
    c.outline()
    return c, False


def big_nana():
    c = Canvas(BW, BH)
    big_face(c)
    c.ellipse(20, 43, 19.5, 11, PLUM, where=lambda x, y: y >= 30)
    c.stamp(13, 32, ["W.W.W.W.W.W.W.", ".W.W.W.W.W.W.."])
    c.ellipse(20, 11, 11, 7.6, CHROME, where=lambda x, y: y <= 12 or x <= 11 or x >= 28)
    c.ellipse(20, 3.6, 5, 3.8, CHROME)
    c.recolour(lambda x, y, k: WHITE if k == CHROME and (x + y) % 3 == 0 else None)
    c.stamp(14, EYE_Y - 1, ["KKKKK.KKKKK", "K...KKK...K", "K...K.K...K", "K...K.K...K", "KKKKK.KKKKK"])
    c.outline()
    return c, "round"


def big_brick():
    c = Canvas(BW, BH)
    big_face(c, PEACH, ORANGE)
    c.ellipse(20, 44, 20, 12.5, PEACH, where=lambda x, y: y >= 30)
    c.recolour(lambda x, y, k: ORANGE if k == PEACH and y >= 30 and x >= 27 else None)
    c.rect(13, 31, 26, 39, GOLD)
    c.recolour(lambda x, y, k: ORANGE if k == GOLD and x >= 24 else None)
    c.stamp(15, 33, ["K........K"])
    c.ellipse(20, 10, 10, 6, NIGHT, where=lambda x, y: y <= 10)
    c.recolour(lambda x, y, k: PLUM if k == NIGHT and y <= 10 and (x + y) % 2 == 0 and y > 4 else None)
    c.rect(10, 11, 29, 13, HOT)
    c.stamp(10, 11, ["WWWWWWWWWWWWWWWWWWWW"])
    c.stamp(14, EYE_Y - 2, ["KKKK..KKKK"])
    c.outline()
    return c, False


BIGS = [big_vex, big_blaze, big_birdie, big_pixel, big_nana, big_brick]


def patch(rows):
    c = Canvas(max(len(r) for r in rows), len(rows))
    c.stamp(0, 0, rows)
    return c


def encode(c):
    """sprite4: w, h, then per row: n, n x ((len - 1) << 4 | colour); 15 = skip, trailing skips dropped."""
    out = [c.w, c.h]
    for y in range(c.h):
        row = [SKIP if v is None else v for v in c.px[y]]
        while row and row[-1] == SKIP:
            row.pop()
        runs = []
        i = 0
        while i < len(row):
            j = i
            while j < len(row) and row[j] == row[i] and j - i < 16:
                j += 1
            runs.append(((j - i - 1) << 4) | row[i])
            i = j
        out.append(len(runs))
        out += runs
    return out


def preview(rows_of_canvases, path, scale=6):
    from PIL import Image
    wmax = max(sum(c.w + 2 for c in row) for row in rows_of_canvases)
    hs = [max(c.h for c in row) + 2 for row in rows_of_canvases]
    im = Image.new("RGB", (wmax * scale, sum(hs) * scale), (40, 30, 50))
    y0 = 0
    for row, hh in zip(rows_of_canvases, hs):
        x0 = 0
        for c in row:
            for y in range(c.h):
                for x in range(c.w):
                    v = c.px[y][x]
                    if v is None:
                        continue
                    r = RGB[v]
                    col = (((r >> 8) & 15) * 17, ((r >> 4) & 15) * 17, (r & 15) * 17)
                    for yy in range(scale):
                        for xx in range(scale):
                            im.putpixel(((x0 + 1 + x) * scale + xx, (y0 + 1 + y) * scale + yy), col)
            x0 += c.w + 2
        y0 += hh
    path.parent.mkdir(parents=True, exist_ok=True)
    im.save(path)


def team_look(c, jersey, shade, hair, shorts):
    d = Canvas(c.w, c.h)
    m = {HOT: jersey, PLUM: shade, NIGHT: hair, VIOLET: shorts}
    d.px = [[m.get(v, v) if v is not None else None for v in row] for row in c.px]
    return d


def main():
    poses, hands = [], []
    for name in ORDER:
        c, h = named_pose(name)
        poses.append(c)
        hands.append(h)
    bigs = [f() for f in BIGS]
    # previews: both teams, then the portraits with each face
    shown = [[team_look(c, AQUA, VIOLET, NIGHT, NIGHT) for c in poses],
             [team_look(c, GOLD, ORANGE, ORANGE, PLUM) for c in poses]]
    faces = []
    for c, glasses in bigs:
        for eyes, mouth in (("open", "smile"), ("happy", "grin"), ("angry", "frown")):
            d = Canvas(BW, BH)
            d.px = [row[:] for row in c.px]
            if glasses is not True:
                d.stamp(15, EYE_Y, BIG_EYES[eyes])
            d.stamp(17, MOUTH_Y, BIG_MOUTHS[mouth])
            faces.append(d)
    shown += [faces[:9], faces[9:]]
    preview(shown, OUT_PNG, 5)

    cpp = ["// GENERATED by tools/art/players.py: the players' poses and the rivals' big portraits (sprite4).",
           "#include \"Art.h\"", "", "namespace art {", ""]
    total = 0
    for name, c in zip(ORDER, poses):
        data = encode(c)
        total += len(data)
        cpp.append(f"static const uint8_t P_{name.upper()}[{len(data)}] = {{{', '.join(str(v) for v in data)}}};")
    cpp.append(f"const uint8_t *const POSE[{len(ORDER)}] = {{{', '.join('P_' + n.upper() for n in ORDER)}}};")
    cpp.append(f"const int8_t HAND[{len(ORDER)}][2] = {{{', '.join('{%d, %d}' % h for h in hands)}}};")
    cpp.append("")
    names = ["VEX", "BLAZE", "BIRDIE", "PIXEL", "NANA", "BRICK"]
    bigtotal = 0
    for n, (c, _) in zip(names, bigs):
        data = encode(c)
        bigtotal += len(data)
        cpp.append(f"static const uint8_t B_{n}[{len(data)}] = {{")
        for i in range(0, len(data), 24):
            cpp.append("    " + ", ".join(str(v) for v in data[i:i + 24]) + ",")
        cpp.append("};")
    cpp.append(f"const uint8_t *const BIG[6] = {{{', '.join('B_' + n for n in names)}}};")
    cpp.append("const uint8_t BIG_GLASSES = " + str(sum(1 << i for i, (_, g) in enumerate(bigs) if g is True)) + ";")
    for kind, table, order in (("EYE", BIG_EYES, ["open", "happy", "angry"]),
                               ("MOUTH", BIG_MOUTHS, ["smile", "grin", "frown"])):
        ns = []
        for key in order:
            data = encode(patch(table[key]))
            nm = f"BIG_{kind}_{key.upper()}"
            ns.append(nm)
            cpp.append(f"static const uint8_t {nm}[{len(data)}] = {{{', '.join(str(v) for v in data)}}};")
        cpp.append(f"const uint8_t *const BIG_{kind}S[3] = {{{', '.join(ns)}}};")
    cpp += ["", "}  // namespace art", ""]
    OUT_CPP.write_text("\n".join(cpp), encoding="utf-8", newline="\n")

    enum = ", ".join(n.upper() for n in ORDER)
    h = f"""// GENERATED by tools/art/players.py: the players' poses and the rivals' big portraits.
#pragma once
#include <stdint.h>

namespace art {{

enum Pose : uint8_t {{ {enum}, POSES }};
static const int8_t POSE_W = {PW}, POSE_H = {PH};    // the feet at (POSE_W / 2, POSE_H - 1)
extern const uint8_t *const POSE[POSES];            // sprite4, facing right
extern const int8_t HAND[POSES][2];                 // the ball hand, from the feet

static const int8_t BIG_W = {BW}, BIG_H = {BH};
static const int8_t BIG_EYE_X = 15, BIG_EYE_Y = {EYE_Y}, BIG_MOUTH_X = 17, BIG_MOUTH_Y = {MOUTH_Y};
extern const uint8_t *const BIG[6];                 // by rivals::Id
extern const uint8_t BIG_GLASSES;                   // bit per rival: eyes hidden
extern const uint8_t *const BIG_EYES[3];            // CALM, HAPPY, CROSS
extern const uint8_t *const BIG_MOUTHS[3];

}}  // namespace art
"""
    OUT_H.write_text(h, encoding="utf-8", newline="\n")
    print(f"Art.cpp: poses {total} B, portraits {bigtotal} B; preview {OUT_PNG}")


if __name__ == "__main__":
    main()
