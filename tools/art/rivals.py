"""The rivals' portraits, painted in code, packed for the kit.

    python tools/art/rivals.py            writes libraries/CHBalls/src/RivalArt.cpp
                                          and tools/art/out/rivals.png (8x preview)

Each rival is a 24x24 head-and-shoulders portrait in the Neon palette with
a black outline added automatically round the silhouette. The eyes are
painted into each portrait; the faces share mouth patches (MOUTHS below),
drawn over the portrait at the same spot, so an expression costs a few
bytes instead of a portrait.
"""
from pathlib import Path
from sprite_edits import apply as apply_edit

ROOT = Path(__file__).resolve().parents[2]
OUT_CPP = ROOT / "libraries" / "CHBalls" / "src" / "RivalArt.cpp"
OUT_PNG = Path(__file__).resolve().parent / "out" / "rivals.png"

# Neon slots (Neon.h)
INK, WHITE, CHROME, HOT, PLUM, GOLD, ORANGE, VIOLET, NIGHT, PEACH, AQUA, FXA = 0, 1, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14
RGB = {0: 0x000, 1: 0xFFF, 2: 0x034, 3: 0x077, 4: 0x3CB, 5: 0xBBE, 6: 0xF37, 7: 0x625, 8: 0xFD2, 9: 0xF81,
       10: 0x95F, 11: 0x213, 12: 0xFB8, 13: 0x3FC, 14: 0x95F}
W = H = 24
SKIP = 15


class Canvas:
    def __init__(self, w=W, h=H):
        self.w, self.h = w, h
        self.px = [[None] * w for _ in range(h)]

    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c

    def get(self, x, y):
        return self.px[y][x] if 0 <= x < self.w and 0 <= y < self.h else None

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

    def stamp(self, x0, y0, rows, keys):
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch in keys:
                    self.set(x0 + i, y0 + j, keys[ch])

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


KEYS = {"K": INK, "W": WHITE, "C": CHROME, "H": HOT, "P": PLUM, "G": GOLD, "O": ORANGE, "V": VIOLET, "N": NIGHT,
        "S": PEACH, "A": AQUA, "F": FXA}

# Face geometry shared by every portrait: eyes on row 10, mouth on row 13.
EYE_Y, MOUTH_Y = 10, 13
MOUTHS = {  # 6 wide, placed at (9, MOUTH_Y)
    "flat":  ["KKKK"],
    "smile": ["K..K", ".KK."],
    "grin":  ["KKKK", "KWWK", ".KK."],
    "frown": [".KK.", "K..K"],
    "o":     [".KK.", "K..K", ".KK."],
}


def face(c, skin=PEACH, shade=ORANGE):
    # shoulders first, the head over them
    c.ellipse(12, 25.5, 11.5, 7, NIGHT)
    c.rect(10, 16, 13, 19, skin)                      # neck
    c.ellipse(12, 10.5, 5.6, 6.6, skin)
    # shade the right of the face and under the chin
    c.recolour(lambda x, y, k: shade if k == skin and (x >= 16 or (y >= 16 and x >= 13)) else None)
    c.set(6, 11, skin); c.set(17, 11, shade)         # ears
    c.set(6, 12, skin); c.set(17, 12, shade)


def vex():
    c = Canvas()
    face(c)
    c.ellipse(12, 25.5, 11.5, 7, NIGHT)
    c.rect(10, 17, 13, 19, PEACH)
    # a high collar, violet
    c.stamp(5, 18, ["VV............VV", ".VVV........VVV.", "..VVV......VVV.."], KEYS)
    c.ellipse(12, 10.5, 5.6, 6.6, PEACH, where=lambda x, y: y >= 6)
    # swept-back violet hair with a chrome streak
    c.ellipse(12, 6.5, 6.4, 4.2, VIOLET, where=lambda x, y: y <= 7 or x >= 16 or x <= 7)
    c.stamp(6, 3, ["..VVVVVVVVVV", ".VVVCCVVVVVVV", "VVVCVVVVVVVVVV"], KEYS)
    c.set(17, 8, VIOLET); c.set(17, 9, VIOLET); c.set(6, 8, VIOLET)
    # shades: a black bar with an aqua glint
    c.stamp(7, EYE_Y, ["KKKKKKKKKK", ".KAKK.KAK."], KEYS)
    c.outline()
    return c


def blaze():
    c = Canvas()
    face(c)
    # a bowling shirt: orange with a hot stripe
    c.ellipse(12, 25.5, 11.5, 7, ORANGE, where=lambda x, y: y >= 19)
    c.recolour(lambda x, y, k: HOT if k == ORANGE and y >= 19 and x in (8, 9, 14, 15) else None)
    c.stamp(10, 19, ["WKKW"], KEYS)
    # flame hair: spikes of hot, orange, gold
    c.stamp(5, 0, ["....G...G.....", "...GO..GO..G..", "..GOHGGOHGGO...", ".GOHHOOHHOOHG.",
                   "GOHHHHHHHHHHOG", "OHHHHHHHHHHHHO", "HH..........HH"], KEYS)
    c.set(6, 7, HOT); c.set(17, 7, HOT)
    c.stamp(7, 8, ["KK....KK"], KEYS)          # heavy brows
    c.outline()
    return c


def birdie():
    c = Canvas()
    face(c)
    # a polo: aqua, white collar
    c.ellipse(12, 25.5, 11.5, 7, AQUA, where=lambda x, y: y >= 19)
    c.stamp(8, 19, ["WW....WW", ".WW..WW."], KEYS)
    # a visor: gold bill, aqua band, hair poking over
    c.stamp(6, 3, ["..PPPPPPPP..", ".PPPPPPPPPPP", "AAAAAAAAAAAA", "AAAAAAAAAAAA", "GGGGGGGGGGGGGG"], KEYS)
    c.set(5, 7, GOLD); c.set(18, 7, GOLD); c.set(19, 7, GOLD)
    c.set(6, 8, PLUM); c.set(17, 8, PLUM)
    c.outline()
    return c


def pixel():
    c = Canvas()
    face(c)
    # a hoodie, hot pink, strings
    c.ellipse(12, 25.5, 11.5, 7, HOT, where=lambda x, y: y >= 18)
    c.stamp(9, 19, ["W....W", "W....W"], KEYS)
    # a backwards cap, violet, and big headphones
    c.ellipse(12, 6.2, 6.2, 3.8, VIOLET, where=lambda x, y: y <= 6)
    c.stamp(6, 6, ["VVVVVVVVVVVV"], KEYS)
    c.stamp(3, 3, ["VVV"], KEYS)
    c.rect(4, 9, 6, 13, AQUA); c.rect(17, 9, 19, 13, AQUA)
    c.set(5, 8, CHROME); c.set(18, 8, CHROME)
    c.stamp(9, 16, ["K.."], KEYS)               # a freckle
    c.outline()
    return c


def nana():
    c = Canvas()
    face(c)
    # a cardigan, peach-plum, pearls
    c.ellipse(12, 25.5, 11.5, 7, PLUM, where=lambda x, y: y >= 18)
    c.stamp(8, 19, ["W.W.W.W.", ".W.W.W.."], KEYS)
    # a silver bun and curls
    c.ellipse(12, 7, 6.6, 4.6, CHROME, where=lambda x, y: y <= 7 or x <= 6 or x >= 17)
    c.ellipse(12, 2.6, 3, 2.4, CHROME)
    c.recolour(lambda x, y, k: WHITE if k == CHROME and (x + y) % 3 == 0 else None)
    # round glasses
    c.stamp(8, EYE_Y - 1, ["KKKK.KKKK", "K..K.K..K", "KKKK.KKKK"], KEYS)
    c.set(12, EYE_Y, INK)
    c.outline()
    return c


def brick():
    c = Canvas()
    face(c, PEACH, ORANGE)
    # a tank top, gold, big shoulders
    c.ellipse(12, 26, 12, 7.5, PEACH, where=lambda x, y: y >= 18)
    c.recolour(lambda x, y, k: ORANGE if k == PEACH and y >= 18 and x >= 16 else None)
    c.rect(8, 19, 15, 23, GOLD)
    c.stamp(9, 20, ["K....K"], KEYS)
    # a buzz cut and a sweatband
    c.ellipse(12, 6.5, 6, 3.6, NIGHT, where=lambda x, y: y <= 6)
    c.rect(6, 7, 17, 8, HOT)
    c.stamp(6, 7, ["WWWWWWWWWWWW"], KEYS)
    c.outline()
    return c


RIVALS = [("VEX", vex), ("BLAZE", blaze), ("BIRDIE", birdie), ("PIXEL", pixel), ("NANA", nana), ("BRICK", brick)]


def patch(rows):
    c = Canvas(max(len(r) for r in rows), len(rows))
    c.stamp(0, 0, rows, KEYS)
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


def preview(cs, path, scale=8):
    from PIL import Image
    im = Image.new("RGB", (len(cs) * (W + 2) * scale, (H + 2) * scale), (40, 30, 50))
    for k, c in enumerate(cs):
        for y in range(c.h):
            for x in range(c.w):
                v = c.px[y][x]
                if v is None:
                    continue
                r = RGB[v]
                col = (((r >> 8) & 15) * 17, ((r >> 4) & 15) * 17, (r & 15) * 17)
                for yy in range(scale):
                    for xx in range(scale):
                        im.putpixel(((k * (W + 2) + 1 + x) * scale + xx, (1 + y) * scale + yy), col)
    path.parent.mkdir(parents=True, exist_ok=True)
    im.save(path)


def main():
    portraits = []
    for name, fn in RIVALS:
        c = fn()
        apply_edit(c, 'libraries/CHBalls/src/RivalArt.cpp', 'P_' + name)
        portraits.append(c)
    # previews with each expression stamped on
    shown = []
    for c in portraits:
        for mouth in ("smile", "grin", "frown"):
            d = Canvas()
            d.px = [row[:] for row in c.px]
            d.stamp(10, MOUTH_Y, MOUTHS[mouth], KEYS)
            shown.append(d)
    preview(shown, OUT_PNG, 6)
    lines = ["// GENERATED by tools/art/rivals.py: the rivals' portraits (sprite4) and expression patches.",
             "#include \"RivalArt.h\"", "", "namespace rivals {", ""]
    for (name, _), c in zip(RIVALS, portraits):
        data = encode(c)
        lines.append(f"static const uint8_t P_{name}[{len(data)}] = {{")
        for i in range(0, len(data), 20):
            lines.append("    " + ", ".join(str(v) for v in data[i:i + 20]) + ",")
        lines.append("};")
    lines.append("const uint8_t *const PORTRAIT[6] = {" + ", ".join(f"P_{n}" for n, _ in RIVALS) + "};")
    lines.append("")
    order = ["flat", "smile", "grin", "frown", "o"]
    names = []
    for key in order:
        nm = f"MOUTH_{key.upper()}"
        data = encode(apply_edit(patch(MOUTHS[key]), 'libraries/CHBalls/src/RivalArt.cpp', nm))
        names.append(nm)
        lines.append(f"static const uint8_t {nm}[{len(data)}] = {{{', '.join(str(v) for v in data)}}};")
    lines.append(f"const uint8_t *const MOUTHS[{len(order)}] = {{{', '.join(names)}}};")
    lines += ["", "}  // namespace rivals", ""]
    OUT_CPP.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    total = sum(len(encode(c)) for c in portraits)
    print(f"{OUT_CPP.relative_to(ROOT)}: portraits {total} B; preview {OUT_PNG}")


if __name__ == "__main__":
    main()
