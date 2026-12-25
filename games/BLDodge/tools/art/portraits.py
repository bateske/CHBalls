"""BLDodge's rival portraits: 40 x 40, the biggest faces in the collection.

    python tools/art/portraits.py                writes Portraits.cpp / Portraits.h
                                                 and tools/art/out/portraits.png
    python tools/art/portraits.py --sheet OUT.png   all six, no source written
    python tools/art/portraits.py --one chaz OUT.png
                                                 previews one rival (no source written):
                                                 its three faces at 6x, then at 1x on the
                                                 versus card, the menu and the result
                                                 panel (shown 3x, as the simulator does),
                                                 and prints its bytes against the budget

Each rival is a module in tools/art/portraits/ (vex.py, blaze.py, chip.py,
liam.py, nana.py, chaz.py) with a function paint() returning

    {"base": Canvas,                     # 40 x 40, the CALM face, no outline
     "happy": [(x, y, rows), ...],       # at most 2 patches drawn over the base
     "cross": [(x, y, rows), ...]}       # (rows: strings of KEYS, '.' = leave)

The generator adds the black outline round the base's silhouette. A patch
is drawn over the base at (x, y) for that expression; it holds only the
pixels that change (eyes and brows; the mouth). The style brief is
tools/art/portraits/BRIEF.md.

The game draws them through sprite4 (span4: each row a run count and one
byte per run of up to 16 pixels of one colour), so bytes grow with the
number of colour changes along each row: flat tone areas are cheap,
dithering is expensive. BUDGET is per rival, the base and its patches.
"""
from pathlib import Path
import importlib.util
import sys

HERE = Path(__file__).resolve().parent
GAME = HERE.parents[1]
OUT_CPP = GAME / "Portraits.cpp"
OUT_H = GAME / "Portraits.h"
OUT_PNG = HERE / "out" / "portraits.png"
MODULES = HERE / "portraits"

# The Neon slots (src/kit/Neon.h, CHGame's INK / WHITE / GOLD) and their
# colours under neon::ARENA, the dodgeball's surface (SURF_* are deep purples).
INK, WHITE, SURF_DK, SURF, SURF_LT, CHROME, HOT, PLUM, GOLD, ORANGE, VIOLET, NIGHT, PEACH, AQUA = range(14)
RGB = {INK: 0x000, WHITE: 0xFFF, SURF_DK: 0x102, SURF: 0x325, SURF_LT: 0x649, CHROME: 0xBBE, HOT: 0xF37,
       PLUM: 0x625, GOLD: 0xFD2, ORANGE: 0xF81, VIOLET: 0x95F, NIGHT: 0x213, PEACH: 0xFB8, AQUA: 0x3FC}
KEYS = {"K": INK, "W": WHITE, "D": SURF_DK, "U": SURF, "L": SURF_LT, "C": CHROME, "H": HOT, "P": PLUM,
        "G": GOLD, "O": ORANGE, "V": VIOLET, "N": NIGHT, "S": PEACH, "A": AQUA}
NAMES = {INK: "INK", WHITE: "WHITE", SURF_DK: "SURF_DK", SURF: "SURF", SURF_LT: "SURF_LT", CHROME: "CHROME",
         HOT: "HOT", PLUM: "PLUM", GOLD: "GOLD", ORANGE: "ORANGE", VIOLET: "VIOLET", NIGHT: "NIGHT",
         PEACH: "PEACH", AQUA: "AQUA"}
SKIP = 15
W = H = 40
BUDGET = 460            # bytes per rival: base + patches (each patch 2 bytes of position more)
# rivals::Id order, the module names
ORDER = ["vex", "blaze", "chip", "liam", "nana", "chaz"]
ROSTER = {"vex": ("VEX", VIOLET, AQUA), "blaze": ("BLAZE", ORANGE, HOT), "chip": ("CHIP", AQUA, GOLD),
          "liam": ("LIAM", HOT, VIOLET), "nana": ("NANA", PEACH, CHROME), "chaz": ("CHAZ", GOLD, ORANGE)}


class Canvas:
    """A grid of palette slots (None = transparent)."""

    def __init__(self, w=W, h=H):
        self.w, self.h = w, h
        self.px = [[None] * w for _ in range(h)]

    def copy(self):
        c = Canvas(self.w, self.h)
        c.px = [row[:] for row in self.px]
        return c

    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c

    def get(self, x, y):
        return self.px[y][x] if 0 <= x < self.w and 0 <= y < self.h else None

    def stamp(self, x0, y0, rows, keys=KEYS):
        """Rows of KEYS letters; '.' (or any other) leaves the pixel."""
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch in keys:
                    self.set(x0 + i, y0 + j, keys[ch])

    def rect(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.set(x, y, c)

    def ellipse(self, cx, cy, rx, ry, c, where=None):
        for y in range(self.h):
            for x in range(self.w):
                dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
                if dx * dx + dy * dy <= 1.0 and (where is None or where(x, y)):
                    self.set(x, y, c)

    def line(self, x0, y0, x1, y1, c):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for k in range(n + 1):
            self.set(round(x0 + (x1 - x0) * k / n), round(y0 + (y1 - y0) * k / n), c)

    def recolour(self, f):
        """f(x, y, colour) -> new colour or None (keep), for every painted pixel."""
        for y in range(self.h):
            for x in range(self.w):
                c = self.px[y][x]
                if c is not None:
                    n = f(x, y, c)
                    if n is not None:
                        self.px[y][x] = n

    def bevel(self, colour, lit=None, shade=None, deep=None, light=(-1, -1)):
        """Shade one colour's region as a soft solid lit from `light` (dx, dy):
        a pixel whose neighbour toward the light is outside the region gets
        `lit`, toward the dark side `shade`, two pixels in from the dark edge
        `deep` goes on the very edge and `shade` behind it."""
        lx, ly = light
        src = self.copy()

        def inside(x, y):
            return src.get(x, y) == colour

        for y in range(self.h):
            for x in range(self.w):
                if src.get(x, y) != colour:
                    continue
                dark1 = not inside(x - lx, y) or not inside(x, y - ly)
                dark2 = not inside(x - 2 * lx, y) or not inside(x, y - 2 * ly)
                bright = not inside(x + lx, y) or not inside(x, y + ly)
                if deep is not None and dark1:
                    self.px[y][x] = deep
                elif shade is not None and (dark1 or (deep is not None and dark2)):
                    self.px[y][x] = shade
                elif lit is not None and bright:
                    self.px[y][x] = lit

    def outline(self, c=INK):
        add = []
        for y in range(self.h):
            for x in range(self.w):
                if self.px[y][x] is None and any(
                        self.get(x + dx, y + dy) not in (None, c) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    add.append((x, y))
        for x, y in add:
            self.set(x, y, c)


def rows_canvas(rows):
    c = Canvas(max(len(r) for r in rows), len(rows))
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            if ch in KEYS:
                c.px[j][i] = KEYS[ch]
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


def load(name):
    spec = importlib.util.spec_from_file_location("portrait_" + name, MODULES / f"{name}.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    art = mod.paint()
    base = art["base"]
    assert base.w == W and base.h == H, f"{name}: the base must be {W} x {H}"
    for face in ("happy", "cross"):
        assert len(art.get(face, [])) <= 2, f"{name}: at most two {face} patches"
    base = base.copy()
    base.outline()
    return base, art.get("happy", []), art.get("cross", [])


def faces(base, happy, cross):
    out = [base]
    for patches in (happy, cross):
        f = base.copy()
        for x, y, rows in patches:
            f.stamp(x, y, rows)
        out.append(f)
    return out


def sizes(base, happy, cross):
    b = len(encode(base))
    p = [len(encode(rows_canvas(rows))) + 2 for _, _, rows in happy + cross]
    return b, p


# ------------------------------------------------------------------ previews

def to_rgb(v):
    return (((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17)


def blit(im, c, x0, y0, scale):
    for y in range(c.h):
        for x in range(c.w):
            v = c.px[y][x]
            if v is None:
                continue
            col = to_rgb(RGB[v])
            for yy in range(scale):
                for xx in range(scale):
                    px, py = (x0 + x) * scale + xx, (y0 + y) * scale + yy
                    if 0 <= px < im.width and 0 <= py < im.height:
                        im.putpixel((px, py), col)


def backdrop(kind):
    """The 128 x 128 screens a portrait sits on (no text): versus, menu, result."""
    c = Canvas(128, 128)
    for y in range(128):
        for x in range(128):
            if kind == "versus":
                split = 70 - y // 4
                c.px[y][x] = NIGHT if x < split else (VIOLET if x == split else (PLUM if (y >> 2) & 1 else NIGHT))
            elif kind == "menu":
                c.px[y][x] = INK if (y % 8) < 4 and y % 4 == 0 else NIGHT
            else:
                c.px[y][x] = SURF_DK if (x < 6 or x > 121 or y < 48 or y > 117) else NIGHT
    return c


def context(face, kind):
    c = backdrop(kind)
    x, y = {"versus": (78, 20), "menu": (44, 44), "result": (10, 54)}[kind]
    for j in range(H):
        for i in range(W):
            v = face.px[j][i]
            if v is not None:
                c.set(x + i, y + j, v)
    return c


def preview_one(name, path):
    from PIL import Image
    base, happy, cross = load(name)
    fs = faces(base, happy, cross)
    s6 = 6
    im = Image.new("RGB", (3 * (128 * 3 + 8), (H + 4) * s6 + 128 * 3 + 12), (40, 30, 50))
    for k, f in enumerate(fs):
        blit(im, f, 2 + k * (W + 4), 2, s6)
    # the device's pixels, shown 3x as the simulator does: versus (CALM),
    # menu (CALM), result panel (CROSS)
    y0 = (H + 4) * s6 + 12
    for k, (kind, f) in enumerate((("versus", fs[0]), ("menu", fs[0]), ("result", fs[2]))):
        sub = Image.new("RGB", (128 * 3, 128 * 3))
        blit(sub, context(f, kind), 0, 0, 3)
        im.paste(sub, (k * (128 * 3 + 8), y0))
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    im.save(path)
    b, p = sizes(base, happy, cross)
    total = b + sum(p)
    used = sorted({v for f in fs for row in f.px for v in row if v is not None})
    print(f"{name}: base {b} B, patches {p} -> {total} B of {BUDGET} {'OK' if total <= BUDGET else 'OVER BUDGET'}")
    print("colours:", ", ".join(NAMES[v] for v in used))
    print("preview:", path)
    return total


def main():
    from PIL import Image
    if len(sys.argv) > 1 and sys.argv[1] == "--one":
        total = preview_one(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else HERE / "out" / f"portrait_{sys.argv[2]}.png")
        sys.exit(0 if total <= BUDGET else 1)
    arts = [load(n) for n in ORDER]
    # the sheet: each rival's three faces at 4x, then all six CALM at 1x and
    # 2x on the versus card's stripes (how they meet the player)
    s = 4
    im = Image.new("RGB", (3 * (W + 4) * s + 2 * (W + 4) * 3, len(ORDER) * (H + 4) * s), (40, 30, 50))
    vs = backdrop("versus")
    for r, (base, happy, cross) in enumerate(arts):
        fs = faces(base, happy, cross)
        for k, f in enumerate(fs):
            blit(im, f, 2 + k * (W + 4), 2 + r * (H + 4), s)
        for k, sc in enumerate((1, 2)):
            tile = Canvas(W + 4, H + 4)
            for j in range(H + 4):
                for i in range(W + 4):
                    tile.px[j][i] = vs.get(90 + i, 16 + j)
            for j in range(H):
                for i in range(W):
                    if fs[0].px[j][i] is not None:
                        tile.px[j + 2][i + 2] = fs[0].px[j][i]
            sub = Image.new("RGB", ((W + 4) * sc, (H + 4) * sc))
            blit(sub, tile, 0, 0, sc)
            im.paste(sub, (3 * (W + 4) * s + k * (W + 4) * 3 + 4, r * (H + 4) * s + 4))
    if len(sys.argv) > 1 and sys.argv[1] == "--sheet":
        out = Path(sys.argv[2]) if len(sys.argv) > 2 else OUT_PNG
        out.parent.mkdir(parents=True, exist_ok=True)
        im.save(out)
        for n, (base, happy, cross) in zip(ORDER, arts):
            b, p = sizes(base, happy, cross)
            print(f"  {n:6s} base {b:4d} B  patches {p}  = {b + sum(p)} B")
        print("sheet:", out)
        return
    OUT_PNG.parent.mkdir(parents=True, exist_ok=True)
    im.save(OUT_PNG)

    cpp = ["// GENERATED by tools/art/portraits.py from tools/art/portraits/*.py: the rivals' 40 x 40 faces.",
           "#include \"Portraits.h\"", "", "namespace portraits {", ""]
    total = 0
    bases, patches = [], []
    for n, (base, happy, cross) in zip(ORDER, arts):
        data = encode(base)
        total += len(data)
        sym = f"B_{n.upper()}"
        bases.append(sym)
        cpp.append(f"static const uint8_t {sym}[{len(data)}] = {{")
        for i in range(0, len(data), 24):
            cpp.append("    " + ", ".join(str(v) for v in data[i:i + 24]) + ",")
        cpp.append("};")
        row = []
        for face, ps in (("HAPPY", happy), ("CROSS", cross)):
            for k in range(2):
                if k < len(ps):
                    x, y, rows = ps[k]
                    d = [x, y] + encode(rows_canvas(rows))
                    total += len(d)
                    psym = f"P_{n.upper()}_{face}{k}"
                    cpp.append(f"static const uint8_t {psym}[{len(d)}] = {{{', '.join(str(v) for v in d)}}};")
                    row.append(psym)
                else:
                    row.append("nullptr")
        patches.append(row)
    cpp.append(f"const uint8_t *const BASE[6] = {{{', '.join(bases)}}};")
    cpp.append("const uint8_t *const PATCH[6][4] = {")
    for row in patches:
        cpp.append("    {" + ", ".join(row) + "},")
    cpp += ["};", "", "}  // namespace portraits", ""]
    OUT_CPP.write_text("\n".join(cpp), encoding="utf-8", newline="\n")
    OUT_H.write_text("""// GENERATED by tools/art/portraits.py: the rivals' 40 x 40 faces.
#pragma once
#include <stdint.h>

namespace portraits {

static const int8_t W = 40, H = 40;
extern const uint8_t *const BASE[6];        // sprite4, by rivals::Id: the CALM face
// Per rival: HAPPY's two patches, then CROSS's (nullptr: none). Each is
// x, y (over the base) and then sprite4 data.
extern const uint8_t *const PATCH[6][4];

}  // namespace portraits
""", encoding="utf-8", newline="\n")
    for n, (base, happy, cross) in zip(ORDER, arts):
        b, p = sizes(base, happy, cross)
        print(f"  {n:6s} base {b:4d} B  patches {p}  = {b + sum(p)} B")
    print(f"Portraits.cpp: {total} B; preview {OUT_PNG}")


if __name__ == "__main__":
    main()
