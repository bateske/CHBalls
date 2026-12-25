"""Paint Golf's SD artwork on the final device pixel grid.

The pack API is build_art(): title (128x128), six portraits (CALM, HAPPY,
CROSS, each 24x24), four panoramas (128x16), four postcards (128x128).
Every image is raw 4bpp,
even x in the low nibble. No sprite headers, compression or transparency.

Run this file to export the raw assets and lossless review images to
content/art. Drawing uses broad light/shadow clusters, narrow checker seams,
one-pixel contours and restrained material detail, following CHProcGen's
pixel-art rules. No runtime artwork is baked into the game's executable.
"""
from __future__ import annotations

import argparse
import math
from pathlib import Path

INK, WHITE, DARK, GRASS, LIGHT, CHROME, HOT, PLUM = range(8)
GOLD, ORANGE, VIOLET, NIGHT, PEACH, AQUA, FXA, FXB = range(8, 16)
PALETTE = (0x000, 0xFFF, 0x162, 0x3B3, 0x9E4, 0xBBE, 0xF37, 0x625,
           0xFD2, 0xF81, 0x95F, 0x213, 0xFB8, 0x3FC, 0x95F, 0xFD2)
NAMES = ("VEX", "BLAZE", "BIRDIE", "PIXEL", "NANA", "BRICK")
THEMES = ("NEON LINKS", "CORAL COAST", "ALPINE RIDGE", "EMBER DUNES")
THEME_PALETTES = ((0x162, 0x3B3, 0x9E4, 0x625, 0x213),
                  (0x175, 0x398, 0x6DB, 0x936, 0x224),
                  (0x245, 0x487, 0x8BA, 0x537, 0x123),
                  (0x531, 0x863, 0xCB6, 0x823, 0x212))
CHECKER = (0, 2, 3, 1)


class Canvas:
    def __init__(self, w=128, h=128, color=NIGHT):
        self.w, self.h = w, h
        self.pixels = [color] * (w * h)

    def pixel(self, x, y, color):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.pixels[y * self.w + x] = color

    def get(self, x, y):
        return self.pixels[y * self.w + x] if 0 <= x < self.w and 0 <= y < self.h else INK

    def rect(self, x, y, w, h, color):
        for j in range(max(0, y), min(self.h, y + h)):
            for i in range(max(0, x), min(self.w, x + w)):
                self.pixel(i, j, color)

    def line(self, x, y, x1, y1, color):
        dx, dy = abs(x1 - x), -abs(y1 - y)
        sx, sy = (1 if x < x1 else -1), (1 if y < y1 else -1)
        err = dx + dy
        while True:
            self.pixel(x, y, color)
            if x == x1 and y == y1:
                break
            e = 2 * err
            if e >= dy:
                err += dy
                x += sx
            if e <= dx:
                err += dx
                y += sy

    def poly(self, points, color):
        for y in range(max(0, min(p[1] for p in points)), min(self.h, max(p[1] for p in points) + 1)):
            cuts = []
            for i, (x0, y0) in enumerate(points):
                x1, y1 = points[(i + 1) % len(points)]
                if (y0 <= y + 0.5 < y1) or (y1 <= y + 0.5 < y0):
                    cuts.append(x0 + (y + 0.5 - y0) * (x1 - x0) / (y1 - y0))
            cuts.sort()
            for lo, hi in zip(cuts[::2], cuts[1::2]):
                for x in range(max(0, math.ceil(lo - .5)), min(self.w, math.ceil(hi - .5))):
                    self.pixel(x, y, color)

    def ellipse(self, cx, cy, rx, ry, color):
        # Pixel-centre sampling and trimmed cardinal tips match CHProcGen's
        # circle construction. The same mask drives both outline and fill.
        mask = set()
        for y in range(math.floor(cy - ry), math.ceil(cy + ry)):
            for x in range(math.floor(cx - rx), math.ceil(cx + rx)):
                if ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2 < 1:
                    mask.add((x, y))
        if len(mask) > 4:
            for axis in (0, 1):
                for edge in (min(p[axis] for p in mask), max(p[axis] for p in mask)):
                    pts = [p for p in mask if p[axis] == edge]
                    if len(pts) == 1:
                        mask.remove(pts[0])
        for x, y in mask:
            self.pixel(x, y, color(x, y, mask) if callable(color) else color)

    def stamp(self, x, y, rows, keys):
        for j, row in enumerate(rows):
            for i, key in enumerate(row):
                if key in keys:
                    self.pixel(x + i, y + j, keys[key])

    def packed(self):
        assert self.w % 2 == 0
        assert all(0 <= v < 16 for v in self.pixels)
        return bytes(self.pixels[i] | self.pixels[i + 1] << 4 for i in range(0, len(self.pixels), 2))


FONT = {
    "G": ("01110", "11000", "11000", "11011", "11001", "11001", "01110"),
    "O": ("01110", "11011", "11011", "11011", "11011", "11011", "01110"),
    "L": ("11000", "11000", "11000", "11000", "11000", "11000", "11111"),
    "F": ("11111", "11000", "11000", "11110", "11000", "11000", "11000"),
}


def logo(c):
    mask = set()
    for i, letter in enumerate("GOLF"):
        for y, row in enumerate(FONT[letter]):
            for x, bit in enumerate(row):
                if bit == "1":
                    for yy in range(3):
                        for xx in range(4):
                            # A two-pixel italic lean is intentional, in
                            # regular three-row steps; straight stems stay clean.
                            mask.add((19 + i * 24 + x * 4 + xx + (6 - y) // 3, 8 + y * 3 + yy))
    for dx, dy, color in ((2, 4, INK), (1, 3, PLUM), (0, 2, HOT)):
        for x, y in mask:
            c.pixel(x + dx, y + dy, color)
    for x, y in mask:
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if (x + dx, y + dy) not in mask:
                c.pixel(x + dx, y + dy, INK)
    for x, y in mask:
        c.pixel(x, y, WHITE if y < 12 else PEACH if y < 16 else GOLD if y < 24 else ORANGE)


def palm(c, x, y, h, color=INK):
    c.line(x, y, x - 2, y - h, color)
    c.line(x + 1, y, x - 1, y - h, color)
    for dx, dy in ((-8, 1), (-6, -3), (-1, -5), (6, -4), (8, 0)):
        c.poly(((x - 2, y - h), (x + dx, y - h + dy), (x + dx - 1, y - h + dy + 2)), color)


def pine(c, x, y, h, color, light=None):
    c.rect(x, y - h, 1, h + 1, color)
    for part in (.45, .68, .9):
        yy = y - h + int(h * part)
        half = max(2, int(h * part * .35))
        c.poly(((x, y - h), (x - half, yy), (x + half + 1, yy)), color)
        if light is not None:
            c.line(x - half + 1, yy - 1, x, y - h, light)


def procedural_title():
    c = Canvas()
    # Sunset is formed from broad terraces, separated by narrow checker seams.
    for y in range(128):
        for x in range(128):
            color = NIGHT if y < 35 else PLUM if y < 49 else HOT if y < 56 else ORANGE
            if y in (33, 34, 47, 48, 54, 55) and ((x + y) & 1) == 0:
                color = {33: PLUM, 34: PLUM, 47: HOT, 48: HOT, 54: ORANGE, 55: ORANGE}[y]
            c.pixel(x, y, color)
    # A quiet crescent, long wisps and few placed stars leave lettering clear.
    for x, y in ((7, 11), (121, 16), (5, 32), (118, 35), (12, 44)):
        c.pixel(x, y, CHROME)
    c.ellipse(75, 49, 13, 13, GOLD)
    c.rect(58, 45, 35, 1, ORANGE)
    c.rect(61, 51, 31, 1, ORANGE)
    c.rect(60, 57, 32, 2, ORANGE)
    c.poly(((0, 53), (17, 50), (31, 56), (45, 54), (63, 63), (0, 64)), PLUM)
    c.poly(((69, 63), (91, 49), (101, 52), (111, 46), (128, 52), (128, 67)), PLUM)
    c.poly(((85, 64), (100, 58), (112, 60), (128, 55), (128, 74)), NIGHT)
    # Reflecting water on the left, then foreground cliffs and the fairway.
    c.rect(0, 63, 128, 65, VIOLET)
    for y in range(64, 110, 3):
        x = 56 - (y - 64) // 2
        width = 21 - (y - 64) // 4
        c.rect(x, y, width, 1, PEACH if y < 79 else CHROME)
        if y < 90:
            c.rect(3 + (y * 7 % 19), y + 1, 13, 1, PLUM)
    # Cliff silhouette, sunlit rim, and its clear receding switchback.
    cliff = ((128, 63), (95, 64), (72, 72), (54, 82), (65, 91), (52, 102), (29, 112), (128, 128))
    c.poly(cliff, INK)
    c.poly(((128, 67), (95, 69), (77, 75), (63, 83), (76, 93), (64, 106), (51, 114), (128, 128)), PLUM)
    for pts in (((67, 85), (75, 91), (71, 103), (66, 100)), ((94, 73), (101, 76), (102, 91), (95, 86)),
                ((80, 101), (87, 98), (96, 119), (86, 117)), ((108, 80), (116, 75), (119, 109), (110, 102))):
        c.poly(pts, NIGHT)
    coast = ((128, 60), (96, 61), (71, 69), (53, 79), (53, 85), (67, 92), (50, 101), (17, 112), (0, 118), (0, 128), (128, 128))
    c.poly(coast, DARK)
    c.poly(((128, 64), (94, 65), (73, 72), (62, 80), (71, 86), (89, 94), (78, 108), (59, 128), (104, 128), (111, 107), (109, 92), (95, 81), (89, 77), (101, 71), (128, 70)), GRASS)
    # Mowing bands follow the fairway's plane; no scattered pixel noise.
    for y in range(74, 128):
        for x in range(128):
            if c.get(x, y) == GRASS and ((y // (3 if y < 90 else 6)) & 1):
                c.pixel(x, y, LIGHT if (x + y) % 2 else GRASS)
    c.line(55, 80, 66, 72, LIGHT)
    c.line(18, 112, 50, 102, GRASS)
    # Bunker inset and putting green. The upper lip stays one pixel wide.
    c.ellipse(99, 91, 9, 4, INK)
    c.ellipse(98, 90, 8, 3, ORANGE)
    c.ellipse(97, 89, 7, 2, PEACH)
    c.ellipse(87, 72, 14, 5, DARK)
    c.ellipse(86, 71, 13, 4, LIGHT)
    c.ellipse(85, 71, 10, 3, GRASS)
    c.ellipse(87, 72, 3, 1.5, INK)
    c.line(86, 71, 92, 72, DARK)
    c.line(87, 70, 87, 45, INK)
    c.line(88, 70, 88, 44, WHITE)
    c.poly(((89, 44), (104, 48), (89, 53)), HOT)
    c.line(90, 45, 100, 48, PEACH)
    c.line(90, 51, 97, 49, PLUM)
    palm(c, 119, 65, 17, NIGHT)
    palm(c, 110, 66, 10, NIGHT)
    # Foreground rough shapes frame the ball without competing with it.
    for x, y, h in ((3, 105, 8), (8, 110, 6), (118, 111, 8), (124, 109, 12), (113, 117, 5)):
        c.line(x, y, x - 2, y - h, DARK)
        c.line(x, y, x + 3, y - h + 3, GRASS)
    c.ellipse(32, 110, 22, 5, INK)
    # A true shaded golf ball. One final-grid disk and one inner contour;
    # dimples are attached shadow/light pairs sampled in projected latitude.
    cx, cy, r = 29, 94, 15
    def ball_color(x, y, mask):
        if any((x + dx, y + dy) not in mask for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
            return INK
        nx, ny = (x + .5 - cx) / r, (y + .5 - cy) / r
        nz = math.sqrt(max(0, 1 - nx * nx - ny * ny))
        lambert = -.55 * nx - .65 * ny + .52 * nz
        threshold = .39 + (.06 if ((x + y) & 1) else -.06)
        return WHITE if lambert > threshold else CHROME if lambert > -.08 else VIOLET
    c.ellipse(cx, cy, r, r, ball_color)
    for yy in range(-9, 11, 5):
        for xx in range(-10, 12, 5):
            xx += (yy // 5 & 1) * 2
            if xx * xx + yy * yy < 135:
                x, y = cx + xx, cy + yy
                c.pixel(x, y, CHROME if c.get(x, y) == WHITE else VIOLET)
                if yy < 7 and xx < 5:
                    c.pixel(x + 1, y + 1, WHITE)
    c.rect(0, 115, 128, 13, NIGHT)
    c.line(12, 115, 115, 115, PLUM)
    c.rect(31, 114, 66, 1, ORANGE)
    logo(c)
    return c


def title():
    """Load the finished indexed painting; preserve its animated palette slot.

    The explicit authoring tool is build_title.py. SD packaging intentionally
    consumes its baked bytes without image libraries or requantizing colors.
    """
    raw=(Path(__file__).resolve().parents[1]/"content/art/title.4bpp").read_bytes()
    if len(raw)!=8192:raise ValueError("Golf title must be 128x128 packed 4bpp")
    c=Canvas()
    c.pixels=[v for byte in raw for v in (byte&15,byte>>4)]
    return c


def portrait(id, expression):
    c = Canvas(24, 24)
    accent = (VIOLET, ORANGE, AQUA, HOT, PEACH, GOLD)[id]
    # Opaque vignette; the art can be copied directly from its SD cache.
    c.poly(((0, 0), (24, 0), (24, 11), (0, 23)), PLUM)
    c.line(1, 3, 8, 0, accent)
    c.line(20, 23, 23, 20, accent)
    # Shoulder silhouette, asymmetrical lit folds and a shaded neck.
    c.ellipse(12, 27, 13, 10, INK)
    c.ellipse(12, 27, 12, 9, accent)
    c.poly(((16, 19), (20, 20), (23, 24), (15, 24)), PLUM if id != 0 else NIGHT)
    c.line(3, 22, 6, 20, WHITE if id in (2, 4) else PEACH)
    c.rect(9, 16, 6, 4, INK)
    c.rect(10, 16, 4, 4, ORANGE)
    c.rect(10, 17, 2, 2, PEACH)
    c.ellipse(12, 11, 7, 8, INK)
    c.ellipse(12, 11, 6, 7, PEACH)
    c.rect(5, 10, 2, 4, ORANGE)
    c.rect(17, 10, 2, 4, ORANGE)
    c.rect(6, 10, 1, 2, PEACH)
    for y in range(8, 17):
        for x in range(7, 18):
            if c.get(x, y) == PEACH and (x >= 15 or (y >= 15 and x >= 12)):
                c.pixel(x, y, ORANGE)
    c.pixel(13, 13, ORANGE)
    c.pixel(12, 12, WHITE)
    if id == 0:  # VEX: a broad, sculpted sweep and reflective narrow shades.
        c.poly(((5, 8), (5, 4), (8, 1), (15, 1), (19, 4), (18, 10), (16, 7), (8, 6), (7, 9)), INK)
        c.poly(((6, 5), (9, 2), (15, 2), (18, 5), (17, 7), (9, 5)), VIOLET)
        c.line(8, 4, 13, 3, CHROME)
        c.line(13, 3, 16, 4, CHROME)
        c.line(7, 6, 15, 6, PLUM)
        c.rect(7, 10, 10, 2, INK)
        c.rect(8, 10, 3, 1, AQUA)
        c.rect(13, 10, 3, 1, AQUA)
        c.pixel(8, 10, WHITE)
        c.pixel(13, 10, WHITE)
        c.poly(((6, 18), (9, 18), (11, 23), (9, 22)), CHROME)
        c.poly(((15, 18), (18, 18), (15, 22), (13, 23)), VIOLET)
        c.rect(11, 20, 2, 4, NIGHT)
    elif id == 1:  # BLAZE: clustered flame quiff, shaded bowling-shirt panels.
        c.poly(((5, 9), (4, 5), (8, 1), (8, 4), (13, 0), (13, 3), (17, 1), (18, 5), (19, 8), (16, 9)), INK)
        c.poly(((6, 7), (6, 5), (9, 2), (9, 5), (13, 2), (14, 5), (17, 3), (17, 7)), HOT)
        c.poly(((6, 5), (9, 2), (9, 4), (13, 2), (12, 5), (8, 7)), ORANGE)
        c.line(8, 4, 9, 3, GOLD)
        c.line(12, 4, 13, 3, GOLD)
        c.rect(6, 7, 2, 2, HOT)
        c.rect(16, 7, 2, 3, PLUM)
        c.rect(7, 20, 3, 4, HOT)
        c.rect(15, 20, 3, 4, HOT)
        c.poly(((9, 18), (12, 21), (10, 21), (8, 19)), WHITE)
        c.poly(((15, 18), (12, 21), (14, 21), (16, 19)), PEACH)
    elif id == 2:  # BIRDIE: fine visor piping, sun-shadow and polo placket.
        c.ellipse(12, 6, 7, 4, INK)
        c.ellipse(12, 5, 6, 3, PLUM)
        c.line(9, 3, 13, 3, ORANGE)
        c.rect(6, 5, 12, 3, AQUA)
        c.rect(6, 5, 12, 1, WHITE)
        c.rect(5, 8, 15, 2, INK)
        c.rect(6, 8, 14, 1, GOLD)
        c.rect(7, 9, 10, 1, ORANGE)
        c.poly(((9, 18), (12, 21), (10, 21), (8, 19)), WHITE)
        c.poly(((15, 18), (12, 21), (14, 21), (16, 19)), CHROME)
        c.rect(12, 21, 1, 3, DARK)
        c.pixel(12, 22, WHITE)
        c.rect(17, 22, 2, 1, GOLD)
    elif id == 3:  # PIXEL: backwards cap, headphone pads and hoodie cords.
        c.ellipse(12, 5, 7, 4, INK)
        c.ellipse(12, 5, 6, 3, VIOLET)
        c.rect(4, 6, 14, 2, INK)
        c.rect(3, 6, 14, 1, VIOLET)
        c.rect(9, 5, 5, 2, PLUM)
        c.pixel(11, 6, CHROME)
        c.line(7, 3, 10, 2, CHROME)
        c.rect(3, 9, 4, 6, INK)
        c.rect(17, 9, 4, 6, INK)
        c.rect(4, 10, 2, 4, AQUA)
        c.rect(18, 10, 2, 4, AQUA)
        c.pixel(4, 10, WHITE)
        c.pixel(18, 10, WHITE)
        c.poly(((8, 18), (11, 21), (9, 23), (5, 20)), PLUM)
        c.poly(((16, 18), (13, 21), (15, 23), (19, 20)), PLUM)
        c.rect(9, 20, 1, 3, WHITE)
        c.rect(14, 20, 1, 3, CHROME)
    elif id == 4:  # NANA: sculpted silver bun, curls, spectacles and pearls.
        c.ellipse(12, 3, 4, 3, INK)
        c.ellipse(12, 3, 3, 2, CHROME)
        c.ellipse(12, 7, 7, 5, INK)
        c.ellipse(12, 7, 6, 4, CHROME)
        c.poly(((6, 6), (9, 3), (14, 3), (10, 5), (8, 9), (6, 10)), WHITE)
        c.poly(((10, 7), (13, 5), (16, 8), (17, 11), (16, 14), (15, 9), (8, 9), (7, 13), (6, 11), (7, 8)), PEACH)
        c.line(14, 5, 16, 7, VIOLET)
        c.line(6, 8, 6, 10, CHROME)
        c.rect(7, 10, 5, 3, INK)
        c.rect(13, 10, 5, 3, INK)
        c.rect(8, 10, 3, 2, PEACH)
        c.rect(14, 10, 3, 2, PEACH)
        c.pixel(8, 10, WHITE)
        c.pixel(14, 10, WHITE)
        c.pixel(9, 11, INK)
        c.pixel(15, 11, INK)
        c.pixel(12, 11, INK)
        c.rect(4, 20, 16, 4, PLUM)
        for x, y in ((8, 19), (10, 20), (12, 21), (14, 20), (16, 19)):
            c.pixel(x, y, WHITE)
        c.pixel(18, 15, GOLD)
    else:  # BRICK: square jaw, buzz-cut planes, headband and huge shoulders.
        c.rect(7, 13, 10, 3, PEACH)
        c.rect(16, 12, 1, 4, ORANGE)
        c.ellipse(12, 6, 7, 4, INK)
        c.ellipse(12, 5, 6, 3, NIGHT)
        c.line(8, 3, 14, 3, PLUM)
        c.rect(6, 6, 12, 3, HOT)
        c.rect(6, 6, 12, 1, WHITE)
        c.rect(6, 8, 12, 1, PLUM)
        c.poly(((4, 20), (8, 18), (8, 24), (1, 24)), PEACH)
        c.poly(((16, 18), (20, 20), (23, 24), (16, 24)), ORANGE)
        c.line(6, 20, 6, 23, ORANGE)
        c.rect(9, 20, 6, 4, GOLD)
        c.rect(9, 20, 6, 1, WHITE)
    # The expression is authored as complete pixels, not a noisy overlay.
    if id not in (0, 4):
        if expression == 1:
            for x in (8, 14):
                c.stamp(x, 10, (".K.", "K.K"), {"K": INK})
        else:
            c.rect(8, 11, 2, 1, INK)
            c.rect(14, 11, 2, 1, INK)
            c.pixel(8, 10, WHITE)
            c.pixel(14, 10, WHITE)
            if expression == 2:
                c.line(8, 9, 10, 10, INK)
                c.line(13, 10, 15, 9, INK)
    if expression == 1:
        c.stamp(10, 14, ("KKKK", "KWWK", ".KK."), {"K": INK, "W": WHITE})
    elif expression == 2:
        c.stamp(10, 14, (".KK.", "K..K"), {"K": INK})
    else:
        c.stamp(10, 14, ("K..K", ".KK."), {"K": INK})
    return c


def sky(theme):
    c = Canvas(128, 16)
    for y in range(16):
        for x in range(128):
            base = NIGHT if y < 7 else PLUM
            if y in (5, 6) and ((x + y) & 1) == 0:
                base = PLUM
            c.pixel(x, y, base)
    if theme == 0:
        c.ellipse(91, 4, 4, 4, CHROME)
        c.ellipse(93, 3, 3, 3, NIGHT)
        for x, y in ((6, 2), (18, 5), (37, 1), (58, 3), (113, 2), (124, 5)):
            c.pixel(x, y, CHROME)
        c.poly(((0, 12), (13, 7), (23, 10), (40, 5), (55, 9), (70, 7), (85, 11), (109, 7), (128, 10), (128, 16), (0, 16)), VIOLET)
        c.poly(((0, 12), (14, 10), (27, 13), (50, 10), (70, 14), (87, 12), (111, 11), (128, 14), (128, 16), (0, 16)), NIGHT)
        for x, h in ((6, 5), (17, 3), (42, 4), (104, 3), (118, 5)):
            pine(c, x, 15, h, DARK)
    elif theme == 1:
        c.ellipse(79, 7, 7, 7, GOLD)
        c.rect(68, 7, 22, 1, ORANGE)
        c.rect(68, 10, 22, 1, ORANGE)
        c.poly(((0, 10), (12, 9), (22, 6), (33, 6), (38, 10), (49, 12), (60, 13), (60, 16), (0, 16)), PLUM)
        c.rect(50, 13, 78, 3, VIOLET)
        c.rect(71, 13, 18, 1, PEACH)
        c.rect(76, 15, 8, 1, GOLD)
        c.poly(((0, 11), (10, 10), (17, 13), (27, 13), (35, 16), (0, 16)), NIGHT)
        c.poly(((105, 15), (110, 12), (128, 9), (128, 16)), NIGHT)
        palm(c, 16, 14, 7, NIGHT)
        palm(c, 120, 12, 5, NIGHT)
    elif theme == 2:
        c.poly(((0, 12), (12, 5), (21, 10), (34, 0), (46, 10), (62, 2), (76, 10), (91, 3), (110, 12), (124, 4), (128, 8), (128, 16), (0, 16)), VIOLET)
        for x, y in ((34, 0), (62, 2), (91, 3), (124, 4), (12, 5)):
            c.poly(((x, y), (x - 5, y + 5), (x - 2, y + 4), (x, y + 5), (x + 2, y + 4), (x + 5, y + 6)), CHROME)
            c.line(x, y, x - 4, y + 4, WHITE)
        c.poly(((0, 14), (17, 10), (33, 14), (47, 9), (65, 14), (83, 10), (105, 14), (128, 11), (128, 16), (0, 16)), PLUM)
        for x, h in ((3, 6), (9, 4), (29, 3), (76, 4), (109, 5), (117, 4), (125, 7)):
            pine(c, x, 16, h, DARK)
    else:
        c.ellipse(91, 5, 6, 5, HOT)
        c.poly(((0, 14), (10, 11), (21, 10), (34, 3), (46, 3), (62, 13), (79, 9), (93, 12), (106, 6), (128, 14), (128, 16), (0, 16)), PLUM)
        c.line(35, 3, 43, 3, ORANGE)
        c.line(34, 4, 29, 9, HOT)
        c.line(42, 4, 48, 10, HOT)
        c.poly(((0, 14), (15, 12), (28, 15), (47, 11), (64, 15), (87, 13), (110, 15), (122, 11), (128, 12), (128, 16), (0, 16)), NIGHT)
        c.line(46, 12, 49, 14, ORANGE)
        c.line(49, 14, 57, 15, HOT)
        c.rect(31, 1, 10, 1, PLUM)
        c.rect(27, 0, 13, 1, PLUM)
    return c


POST_FONT = {
    "A": ("01110", "11011", "11011", "11111", "11011", "11011", "11011"),
    "B": ("11110", "11011", "11011", "11110", "11011", "11011", "11110"),
    "C": ("01111", "11000", "11000", "11000", "11000", "11000", "01111"),
    "D": ("11110", "11011", "11011", "11011", "11011", "11011", "11110"),
    "E": ("11111", "11000", "11000", "11110", "11000", "11000", "11111"),
    "I": ("11111", "00100", "00100", "00100", "00100", "00100", "11111"),
    "K": ("11011", "11011", "11110", "11100", "11110", "11011", "11011"),
    "M": ("10001", "11011", "11111", "10101", "10001", "10001", "10001"),
    "N": ("10001", "11001", "11001", "10101", "10011", "10011", "10001"),
    "P": ("11110", "11011", "11011", "11110", "11000", "11000", "11000"),
    "R": ("11110", "11011", "11011", "11110", "11100", "11010", "11011"),
    "S": ("01111", "11000", "11000", "01110", "00011", "00011", "11110"),
    "T": ("11111", "00100", "00100", "00100", "00100", "00100", "00100"),
    "U": ("11011", "11011", "11011", "11011", "11011", "11011", "01110"),
}
POST_FONT.update(FONT)


def postcard_lettering(c, theme):
    # Two lines of large, fully authored pixel lettering. The light-facing
    # edge and deep extrusion are sampled from the same glyph mask.
    for line, word in enumerate(THEMES[theme].split()):
        x0, y0 = (128 - (len(word) * 12 - 2)) // 2, 5 + line * 17
        mask = set()
        for i, char in enumerate(word):
            for y, row in enumerate(POST_FONT[char]):
                for x, bit in enumerate(row):
                    if bit == "1":
                        for dx in (0, 1):
                            for dy in (0, 1):
                                mask.add((x0 + i * 12 + x * 2 + dx, y0 + y * 2 + dy))
        for x, y in mask:
            c.pixel(x + 1, y + 2, INK)
            c.pixel(x, y + 1, PLUM)
        for x, y in mask:
            for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                if (x + dx, y + dy) not in mask:
                    c.pixel(x + dx, y + dy, INK)
        for x, y in mask:
            c.pixel(x, y, WHITE if (x, y - 1) not in mask else
                    (AQUA, GOLD, CHROME, ORANGE)[theme] if y - y0 < 9 else
                    (VIOLET, ORANGE, VIOLET, HOT)[theme])
    c.line(45, 40, 57, 40, PLUM)
    c.line(71, 40, 83, 40, PLUM)
    c.poly(((63, 38), (66, 40), (63, 42), (60, 40)), (AQUA, GOLD, CHROME, HOT)[theme])


def flag(c, x, y, h, color=HOT):
    c.ellipse(x + 2, y, 6, 2, DARK)
    c.ellipse(x, y, 2, 1.5, INK)
    c.line(x - 1, y - h, x - 1, y - 1, INK)
    c.line(x, y - h, x, y - 1, WHITE)
    c.poly(((x + 1, y - h), (x + 11, y - h + 3), (x + 1, y - h + 7)), color)
    c.line(x + 2, y - h + 1, x + 8, y - h + 3, PEACH)


def grass_texture(c, start, end, contour=0):
    # Dither only where the lit mowing planes meet, on a fixed phase.
    for y in range(start, end):
        band = (y - start) // (3 if y < start + 14 else 5)
        for x in range(128):
            if c.get(x, y) == GRASS:
                if ((band + contour) & 1) == 0:
                    c.pixel(x, y, LIGHT if (x + y) & 1 else GRASS)


def postcard(theme):
    c = Canvas()
    for y in range(45, 104):
        for x in range(128):
            base = NIGHT if y < 52 else PLUM
            if 49 <= y < 53 and CHECKER[(y & 1) * 2 + (x & 1)] < y - 49:
                base = PLUM
            c.pixel(x, y, base)
    if theme == 0:
        # Moonlit links: lake reflections, a tiny lit clubhouse and pine
        # layers, then a sweeping raised fairway with a vivid aqua pin.
        c.ellipse(109, 47, 9, 9, CHROME)
        c.ellipse(112, 44, 7, 7, NIGHT)
        for x, y in ((9, 40), (20, 49), (48, 46), (79, 43), (124, 34), (114, 23), (10, 19)):
            c.pixel(x, y, CHROME)
        c.poly(((0, 65), (13, 58), (25, 59), (35, 52), (49, 58), (63, 54), (82, 64), (104, 59), (128, 63), (128, 91), (0, 91)), VIOLET)
        c.poly(((0, 71), (19, 64), (37, 69), (60, 62), (80, 68), (100, 63), (128, 68), (128, 91), (0, 91)), PLUM)
        c.rect(0, 77, 128, 27, VIOLET)
        for x, y, w in ((3, 80, 19), (11, 84, 11), (0, 90, 14), (8, 97, 21), (96, 82, 19), (104, 86, 15), (116, 91, 12), (101, 97, 24)):
            c.rect(x, y, w, 1, PLUM)
        # The clubhouse is recessed far behind the green, with warm windows.
        c.rect(12, 64, 18, 10, NIGHT)
        c.poly(((9, 64), (21, 57), (33, 64)), INK)
        c.line(10, 63, 21, 57, VIOLET)
        for x in (15, 20, 25):
            c.rect(x, 66, 2, 3, GOLD)
        c.rect(20, 71, 3, 4, PLUM)
        for x, y, h in ((3, 76, 13), (36, 73, 10), (96, 75, 13), (104, 77, 9), (121, 77, 17)):
            pine(c, x, y, h, NIGHT)
        c.poly(((38, 104), (48, 95), (34, 86), (40, 78), (62, 72), (84, 74), (96, 81), (86, 89), (73, 92), (90, 104)), INK)
        c.poly(((33, 104), (47, 94), (34, 83), (41, 77), (61, 71), (83, 73), (92, 79), (84, 86), (66, 91), (86, 104)), DARK)
        c.poly(((42, 104), (59, 95), (46, 84), (49, 79), (63, 75), (78, 76), (84, 79), (77, 83), (57, 86), (66, 95), (77, 104)), GRASS)
        grass_texture(c, 75, 104)
        c.ellipse(67, 79, 17, 5, LIGHT)
        c.ellipse(67, 79, 14, 4, GRASS)
        c.line(35, 83, 42, 78, AQUA)
        c.line(36, 84, 45, 89, AQUA)
        c.ellipse(77, 85, 7, 2.5, INK)
        c.ellipse(77, 84, 6, 2, GOLD)
        flag(c, 68, 79, 17, AQUA)
        pine(c, 9, 108, 20, INK, DARK)
        pine(c, 120, 108, 26, INK, DARK)
    elif theme == 1:
        # Resort coast: pink atmosphere, low sun, layered wave crests and
        # an elevated green beyond a curving strip of pale bunker sand.
        c.ellipse(31, 57, 13, 13, GOLD)
        c.rect(15, 57, 31, 1, ORANGE)
        c.rect(15, 63, 31, 2, ORANGE)
        c.poly(((0, 69), (14, 65), (26, 68), (40, 61), (54, 65), (67, 69), (0, 79)), PLUM)
        c.rect(0, 73, 128, 31, VIOLET)
        for y in range(74, 100, 4):
            c.rect(18 - (y - 74) // 5, y, 26 - (y - 74) // 3, 1, PEACH)
        for pts in (((0, 80), (13, 79), (27, 81), (46, 78), (57, 78)),
                    ((0, 89), (13, 87), (29, 89), (41, 87)),
                    ((0, 99), (13, 96), (24, 97), (35, 95))):
            for a, b in zip(pts, pts[1:]):
                c.line(*a, *b, AQUA)
        c.poly(((128, 72), (111, 72), (96, 66), (76, 68), (66, 75), (54, 83), (52, 90), (64, 99), (52, 104), (128, 104)), INK)
        c.poly(((128, 76), (108, 75), (93, 71), (77, 73), (64, 82), (61, 88), (73, 99), (66, 104), (128, 104)), ORANGE)
        c.poly(((128, 78), (108, 77), (94, 75), (85, 80), (83, 93), (92, 104), (128, 104)), PLUM)
        c.poly(((128, 67), (106, 68), (93, 64), (75, 67), (64, 75), (55, 82), (54, 87), (67, 97), (59, 104), (128, 104)), DARK)
        c.poly(((128, 73), (106, 73), (92, 68), (79, 70), (69, 77), (62, 83), (63, 86), (83, 96), (78, 104), (109, 104), (104, 90), (81, 83), (87, 76), (103, 80), (128, 79)), GRASS)
        grass_texture(c, 75, 104, 1)
        c.ellipse(85, 72, 13, 4, LIGHT)
        c.ellipse(84, 72, 10, 3, GRASS)
        c.ellipse(70, 82, 8, 4, INK)
        c.ellipse(69, 81, 7, 3, ORANGE)
        c.ellipse(68, 80, 6, 2, PEACH)
        flag(c, 84, 72, 17)
        palm(c, 117, 102, 33, INK)
        c.line(116, 101, 113, 79, ORANGE)
        palm(c, 103, 69, 11, NIGHT)
        c.line(52, 88, 63, 98, PEACH)
        c.line(51, 90, 61, 99, AQUA)
        c.poly(((0, 102), (13, 99), (21, 101), (24, 104), (0, 104)), NIGHT)
    elif theme == 2:
        # Alpine amphitheatre: angular lit snowcaps over wooded foothills.
        # The course rests on a rock shelf above a falling glacial stream.
        c.poly(((0, 68), (18, 49), (28, 58), (47, 35), (64, 53), (73, 43), (90, 64), (111, 42), (128, 61), (128, 85), (0, 85)), VIOLET)
        for x, y, w in ((18, 49, 11), (47, 35, 17), (73, 43, 12), (111, 42, 17)):
            c.poly(((x, y), (x - w, y + w + 1), (x - 5, y + w - 5), (x - 1, y + w - 2), (x + 4, y + w - 6), (x + w, y + w + 2)), CHROME)
            c.poly(((x, y), (x - w, y + w + 1), (x - 4, y + w - 7), (x - 1, y + w - 4), (x + 2, y + w - 7)), WHITE)
            c.poly(((x, y + 2), (x + 1, y + 10), (x + 8, y + 14)), PLUM)
        c.poly(((0, 71), (17, 65), (34, 71), (50, 63), (75, 70), (93, 63), (111, 71), (128, 65), (128, 99), (0, 99)), PLUM)
        for x, h in ((0, 17), (9, 14), (18, 21), (28, 11), (89, 16), (99, 13), (113, 19), (125, 23)):
            pine(c, x, 85, h, NIGHT)
        c.poly(((0, 93), (34, 84), (67, 80), (101, 89), (109, 104), (0, 104)), INK)
        c.poly(((0, 95), (33, 88), (66, 84), (102, 92), (105, 104), (0, 104)), CHROME)
        for pts in (((11, 93), (22, 91), (25, 104), (16, 104)),
                    ((40, 88), (49, 87), (54, 104), (45, 104)),
                    ((74, 86), (83, 88), (89, 104), (78, 104))):
            c.poly(pts, VIOLET)
        c.poly(((0, 88), (32, 79), (41, 73), (58, 71), (79, 75), (96, 86), (94, 91), (76, 94), (67, 103), (0, 104)), DARK)
        c.poly(((0, 95), (29, 84), (45, 80), (50, 75), (61, 75), (72, 79), (77, 85), (67, 89), (50, 91), (45, 104), (21, 104), (36, 90), (16, 101)), GRASS)
        grass_texture(c, 79, 104)
        c.ellipse(57, 77, 14, 4, LIGHT)
        c.ellipse(56, 77, 10, 3, GRASS)
        c.ellipse(71, 83, 7, 3, INK)
        c.ellipse(71, 82, 6, 2, PEACH)
        c.poly(((107, 77), (111, 78), (109, 91), (116, 104), (112, 104), (105, 91)), AQUA)
        c.line(108, 79, 107, 90, WHITE)
        c.line(107, 90, 114, 103, CHROME)
        c.line(118, 103, 127, 103, VIOLET)
        flag(c, 58, 77, 17, GOLD)
        pine(c, 7, 108, 27, INK, DARK)
        pine(c, 123, 107, 19, INK, DARK)
    else:
        # Ember dunes: the fairway is an amber island between two luminous
        # lava channels. Huge basalt planes carry restrained hot fractures.
        c.ellipse(21, 50, 9, 9, HOT)
        c.rect(9, 51, 24, 1, PLUM)
        c.poly(((0, 73), (13, 65), (32, 69), (47, 59), (62, 66), (77, 48), (94, 48), (113, 67), (128, 62), (128, 88), (0, 88)), PLUM)
        c.line(78, 48, 93, 48, ORANGE)
        c.line(80, 49, 74, 55, HOT)
        c.line(92, 49, 96, 54, HOT)
        c.line(96, 54, 102, 57, HOT)
        c.poly(((83, 48), (82, 44), (71, 41), (72, 38), (91, 41), (93, 47)), PLUM)
        c.line(81, 46, 86, 46, HOT)
        c.poly(((0, 79), (15, 73), (26, 76), (39, 69), (49, 72), (67, 65), (84, 73), (102, 68), (120, 77), (128, 75), (128, 104), (0, 104)), NIGHT)
        c.poly(((17, 104), (35, 92), (22, 85), (25, 81), (57, 73), (67, 74), (36, 84), (47, 89), (44, 96), (34, 104)), HOT)
        c.poly(((23, 104), (37, 92), (27, 85), (29, 82), (54, 75), (59, 75), (32, 84), (42, 91), (40, 96), (30, 104)), ORANGE)
        c.line(33, 98, 38, 94, GOLD)
        c.line(29, 84, 36, 89, GOLD)
        c.poly(((106, 104), (101, 97), (111, 87), (99, 81), (83, 76), (83, 73), (103, 78), (118, 86), (110, 96), (120, 104)), HOT)
        c.line(113, 87, 105, 96, ORANGE)
        c.line(106, 97, 114, 103, GOLD)
        c.poly(((47, 104), (55, 94), (44, 85), (49, 78), (62, 73), (81, 75), (94, 83), (96, 93), (81, 104)), INK)
        c.poly(((44, 104), (52, 93), (43, 84), (48, 77), (62, 71), (80, 73), (91, 81), (91, 91), (78, 104)), DARK)
        c.poly(((51, 104), (65, 92), (54, 84), (56, 77), (65, 75), (75, 77), (81, 83), (76, 87), (68, 88), (79, 93), (66, 104)), GRASS)
        grass_texture(c, 77, 104, 1)
        c.ellipse(65, 79, 13, 4, LIGHT)
        c.ellipse(64, 79, 10, 3, GRASS)
        c.ellipse(82, 87, 7, 3, INK)
        c.ellipse(81, 86, 6, 2, ORANGE)
        flag(c, 64, 79, 16, HOT)
        for pts in (((0, 96), (9, 88), (17, 91), (22, 104), (0, 104)),
                    ((117, 104), (121, 85), (127, 82), (128, 104))):
            c.poly(pts, INK)
        c.line(8, 90, 15, 93, PLUM)
        c.line(124, 89, 122, 99, PLUM)
        for x, y in ((5, 55), (46, 57), (118, 49), (105, 40), (122, 66)):
            c.pixel(x, y, ORANGE)
    # The footer is deliberately quiet. Runtime composites the selected
    # rival at (4,100), so this also covers the lower edge of the artwork.
    c.rect(0, 104, 128, 24, NIGHT)
    c.line(0, 104, 127, 104, PLUM)
    c.line(38, 104, 111, 104, (AQUA, GOLD, CHROME, HOT)[theme])
    postcard_lettering(c, theme)
    return c


def scenery(theme, variant):
    """16x32 upright scenery. Zero is transparent; ground anchor is (8,31).

    Crown masks get one inner outline using NIGHT, since INK is the sprite
    transparency key. Tree trunks and lighting are authored as connected
    planes so nearest-neighbour scaling keeps the objects legible.
    """
    c = Canvas(16, 32, INK)
    if theme == 0 and variant == 1:
        c.poly(((7, 17), (10, 17), (10, 26), (12, 31), (6, 31), (7, 25)), NIGHT)
        c.rect(7, 23, 1, 8, ORANGE)
        c.line(8, 23, 4, 19, PLUM)
        c.line(9, 23, 13, 18, PLUM)
        # Broadleaf crown: the silhouettes overlap before a single outline.
        crown = Canvas(16, 32, INK)
        for x, y, rx, ry in ((8, 8, 5, 6), (4, 13, 4, 6), (12, 13, 4, 6), (8, 17, 6, 6)):
            crown.ellipse(x, y, rx, ry, DARK)
        mask = {i for i, p in enumerate(crown.pixels) if p}
        for i in mask:
            x, y = i % 16, i // 16
            edge = any((y + dy) * 16 + x + dx not in mask or not 0 <= x + dx < 16 for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            color = NIGHT if edge else DARK
            if not edge and x + (y // 4 & 1) < 10 and y < 19:
                color = GRASS if x >= 4 or y > 7 else LIGHT
            c.pixel(x, y, color)
        for x, y, w in ((5, 5, 3), (3, 10, 3), (8, 10, 3), (2, 15, 3), (6, 16, 4), (5, 20, 3)):
            for dx in range(w):
                if c.get(x + dx, y) in (GRASS, LIGHT):
                    c.pixel(x + dx, y, LIGHT)
        c.line(8, 12, 10, 14, DARK)
        c.line(4, 17, 5, 19, DARK)
    elif theme in (0, 2):
        c.poly(((7, 19), (10, 19), (10, 30), (12, 31), (5, 31), (7, 29)), NIGHT)
        c.rect(7, 24, 1, 7, ORANGE if theme == 0 else CHROME)
        crown = Canvas(16, 32, INK)
        peak = 1 if variant == 0 else 3
        for top, bottom, half in ((peak, 13, 4), (peak + 4, 20, 6), (peak + 10, 27, 8)):
            crown.poly(((7, top), (9, top), (8 + half, bottom), (0 if half == 8 else 8 - half, bottom)), DARK)
        mask = {i for i, p in enumerate(crown.pixels) if p}
        for i in mask:
            x, y = i % 16, i // 16
            edge = any((y + dy) * 16 + x + dx not in mask or not 0 <= x + dx < 16 for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            color = NIGHT if edge else DARK if x > 9 else GRASS
            if not edge and x < 7 and (y % 7 < 3):
                color = LIGHT if theme == 0 else CHROME
            c.pixel(x, y, color)
        for y, x, w in ((8, 6, 3), (13, 4, 5), (19, 3, 5), (25, 2, 6)):
            for dx in range(w):
                if c.get(x + dx, y) != INK:
                    c.pixel(x + dx, y, LIGHT if theme == 0 else CHROME)
                    if theme == 2 and dx < 2:
                        c.pixel(x + dx, y - 1, WHITE)
        if theme == 2 and variant == 1:
            c.line(10, 15, 12, 18, CHROME)
            c.line(12, 23, 14, 25, CHROME)
    elif theme == 1:
        # A slim curved trunk plus separately shaped sweeping fronds.
        bend = -1 if variant == 0 else 1
        for y in range(9, 32):
            x = 8 + bend * ((31 - y) // 8)
            c.rect(x - 1, y, 3, 1, NIGHT)
            c.pixel(x - 1, y, ORANGE if y % 5 else PEACH)
            if y % 5 == 1:
                c.pixel(x, y, PLUM)
        topx = 8 + bend * 2
        for pts in (((topx, 8), (2, 5), (0, 7), (1, 12), (3, 8)),
                    ((topx, 8), (3, 2), (1, 2), (2, 5), (5, 9)),
                    ((topx, 8), (topx + 1, 1), (topx + 3, 0), (topx + 3, 5)),
                    ((topx, 8), (12, 3), (15, 5), (15, 8), (12, 6)),
                    ((topx, 8), (13, 8), (16, 12), (15, 16), (12, 11)),
                    ((topx, 8), (topx + 3, 12), (topx + 2, 17), (topx, 12))):
            c.poly(pts, NIGHT)
        c.line(topx, 7, 3, 5, GRASS)
        c.line(topx, 7, 3, 3, LIGHT)
        c.line(topx + 1, 6, topx + 2, 2, LIGHT)
        c.line(topx + 1, 8, 12, 5, GRASS)
        c.line(12, 5, 14, 6, LIGHT)
        c.line(topx + 1, 9, 12, 9, GRASS)
        c.line(12, 9, 15, 13, GRASS)
        c.line(topx + 1, 10, topx + 2, 14, DARK)
        c.rect(topx, 9, 2, 2, ORANGE)
        c.rect(7, 31, 3, 1, NIGHT)
    else:
        # Charred, angular trunks use plum reflections from the lava; the
        # sparse orange fissures are attached to wood rather than sparks.
        if variant == 0:
            shape = ((7, 31), (6, 23), (6, 18), (1, 13), (0, 8), (2, 9), (3, 13),
                     (7, 15), (7, 8), (4, 4), (4, 0), (6, 1), (6, 4), (10, 7),
                     (10, 15), (12, 12), (13, 6), (15, 4), (15, 11), (13, 16),
                     (10, 20), (10, 26), (12, 31))
        else:
            shape = ((6, 31), (8, 25), (7, 19), (2, 17), (1, 13), (0, 10), (2, 11),
                     (4, 15), (7, 15), (6, 9), (8, 6), (9, 0), (11, 2), (10, 9),
                     (9, 13), (11, 16), (12, 11), (14, 9), (15, 10), (14, 18),
                     (11, 21), (11, 26), (13, 31))
        c.poly(shape, NIGHT)
        c.line(8, 29, 8, 23, PLUM)
        c.line(8, 22, 8, 15, ORANGE)
        c.line(8, 15, 8, 9, PLUM)
        if variant == 0:
            c.line(3, 13, 6, 16, PLUM)
            c.line(11, 17, 13, 14, HOT)
            c.pixel(5, 3, ORANGE)
        else:
            c.line(10, 19, 13, 17, PLUM)
            c.line(8, 11, 9, 8, HOT)
            c.line(3, 16, 5, 16, PLUM)
        c.pixel(8, 31, NIGHT)
    c.rect(7, 31, 3, 1, NIGHT)
    assert c.get(8, 31) != INK
    return c


def build_art():
    """Return pack-ready raw pixels, with no filesystem side effects."""
    result = {"title": title().packed(),
              "portraits": [b"".join(portrait(i, e).packed() for e in range(3)) for i in range(6)],
              "skies": [sky(i).packed() for i in range(4)],
              "postcards": [postcard(i).packed() for i in range(4)],
              "scenery": [b"".join(scenery(i, v).packed() for v in range(2)) for i in range(4)]}
    assert len(result["title"]) == 8192
    assert all(len(p) == 864 for p in result["portraits"])
    assert all(len(s) == 1024 for s in result["skies"])
    assert all(len(p) == 8192 for p in result["postcards"])
    assert all(len(p) == 512 for p in result["scenery"])
    return result


def real_sky(theme):
    """Atmospheric scenery banks without fictional mountains or landmarks."""
    c=Canvas(128,16)
    for y in range(7,16):
        for x in range(128):
            c.pixel(x,y,PLUM if y>8 or (x+y)&1 else NIGHT)
    # Long cloud masses, never random single-pixel noise.
    c.rect(16,3,18,1,PLUM);c.rect(10,4,28,1,PLUM)
    c.rect(91,1,16,1,PLUM);c.rect(85,2,28,1,PLUM)
    if theme==0:
        c.poly(((0,13),(12,10),(24,12),(39,8),(54,11),(69,9),(82,12),(105,8),(128,12),(128,16),(0,16)),NIGHT)
        for x,y,r in ((2,13,4),(9,14,3),(17,12,4),(28,14,3),(39,11,4),(49,13,5),
                      (62,12,4),(72,14,3),(85,13,5),(96,12,3),(107,11,4),(121,13,6)):
            c.ellipse(x,y,r,max(2,r-1),DARK)
        c.rect(0,15,128,1,DARK)
    elif theme==1:
        c.poly(((0,10),(10,9),(22,10),(34,12),(49,12),(55,14),(0,16)),NIGHT)
        c.rect(50,14,78,2,VIOLET)
        c.rect(59,14,18,1,CHROME);c.rect(93,15,15,1,PLUM)
        c.poly(((97,16),(103,13),(112,12),(122,10),(128,11),(128,16)),DARK)
        for x in (5,14,29,112,121):
            c.line(x,15,x-1,12,DARK)
        c.line(70,6,72,7,CHROME);c.line(72,7,74,6,CHROME)
    elif theme==2:
        c.poly(((0,12),(18,9),(35,10),(51,8),(75,11),(96,8),(128,11),(128,16),(0,16)),NIGHT)
        for x,h in ((0,6),(6,8),(13,6),(22,10),(31,7),(37,8),(45,5),(54,9),(64,11),
                    (73,7),(82,9),(94,6),(103,11),(112,8),(121,10),(128,7)):
            pine(c,x,17,h,DARK)
        c.rect(0,15,128,1,DARK)
    else:
        c.poly(((0,12),(14,10),(28,7),(42,8),(57,12),(76,9),(91,8),(112,12),(128,10),(128,16),(0,16)),PLUM)
        c.line(17,10,28,7,ORANGE);c.line(28,7,39,8,ORANGE)
        c.line(78,9,91,8,ORANGE)
        c.poly(((0,15),(18,13),(34,14),(46,11),(61,12),(76,15),(96,12),(113,13),(128,15),(128,16),(0,16)),NIGHT)
        for x,h in ((5,3),(40,3),(52,5),(88,2),(115,4)):
            c.line(x,16,x-1,16-h,DARK);c.line(x,16,x+2,17-h,DARK)
    return c


def real_scenery(theme,variant):
    if theme==0:
        return scenery(0,variant)
    if theme==2:
        c=scenery(0,0)
        if variant:
            for y in range(4,25):
                for x in range(16):
                    if c.get(x,y)==LIGHT:c.pixel(x,y,GRASS)
            c.line(5,12,8,11,LIGHT);c.line(3,24,7,23,LIGHT)
        return c
    c=Canvas(16,32,INK)
    if theme==1:
        # Wind-pruned coastal trees. These remain tree silhouettes, so the
        # existing obstacle height never turns a small grass tuft gigantic.
        c.poly(((7,31),(9,31),(10,23),(8,15),(5,11),(4,11),(6,18),(8,24)),NIGHT)
        c.line(7,30,8,24,ORANGE);c.line(8,23,6,17,PLUM)
        layers=((6,8,6,4),(10,11,6,4),(5,14,5,3)) if variant==0 else ((8,7,7,4),(5,12,5,3),(11,14,5,4))
        for x,y,rx,ry in layers:
            c.ellipse(x,y,rx,ry,NIGHT)
            c.ellipse(x-1,y-1,max(2,rx-1),max(1,ry-1),DARK)
            c.line(max(0,x-rx+2),y-2,min(15,x+1),y-2,GRASS)
        c.line(4,6,8,6,LIGHT)
    else:
        c.poly(((7,31),(10,31),(10,23),(12,18),(11,17),(8,21),(7,17),(5,16),(7,24)),NIGHT)
        c.line(8,30,8,24,ORANGE)
        layers=((5,18,5,6),(11,16,5,7),(7,9,4,5)) if variant==0 else ((7,13,6,8),(3,20,3,4),(12,20,4,5))
        for x,y,rx,ry in layers:
            c.ellipse(x,y,rx,ry,NIGHT)
            c.ellipse(x-1,y-1,max(2,rx-1),max(2,ry-1),DARK)
            c.line(max(0,x-rx+2),y-2,min(15,x+1),y-2,GRASS)
        for x,y in ((5,8),(9,13),(3,18),(10,20)):
            if c.get(x,y)!=INK:c.pixel(x,y,PEACH)
    c.rect(7,31,3,1,NIGHT)
    return c


def build_real_art():
    """Keep the title/rival craft; supply believable real-course scenery."""
    art=build_art()
    art["skies"]=[real_sky(i).packed() for i in range(4)]
    art["scenery"]=[b"".join(real_scenery(i,v).packed() for v in range(2)) for i in range(4)]
    return art


def export_real(output):
    from PIL import Image,ImageDraw
    output.mkdir(parents=True,exist_ok=True)
    names=("PARKLAND","COAST / LINKS","PINE FOREST","DUNES / SCRUB")
    sheet=Image.new("RGB",(544,236),(35,25,40));draw=ImageDraw.Draw(sheet)
    for i in range(4):
        x=8+i*136;draw.text((x,8),names[i],fill="white")
        for v in range(2):
            sprite=real_scenery(i,v)
            image(sprite).save(output/f"real-scenery-{i}-{v}.png")
            sheet.paste(image(sprite,4).convert("RGB"),(x+v*66,32))
        image(real_sky(i)).save(output/f"real-sky-{i}.png")
        sheet.paste(image(real_sky(i)).convert("RGB"),(x,180))
        sheet.paste(image(real_sky(i)).convert("RGB"),(x,212))
    sheet.save(output/"real-environments-preview.png")


def image(c, scale=1, theme=None):
    from PIL import Image
    im = Image.new("P", (c.w, c.h))
    palette = list(PALETTE)
    if theme is not None:
        for slot, color in zip((DARK, GRASS, LIGHT, PLUM, NIGHT), THEME_PALETTES[theme]):
            palette[slot] = color
    colors = [component * 17 for rgb in palette for component in ((rgb >> 8) & 15, (rgb >> 4) & 15, rgb & 15)]
    im.putpalette(colors + [0] * (768 - len(colors)))
    im.putdata(c.pixels)
    return im.resize((c.w * scale, c.h * scale), Image.Resampling.NEAREST) if scale != 1 else im


def export(output):
    from PIL import Image, ImageDraw
    output.mkdir(parents=True, exist_ok=True)
    art = build_art()
    (output / "title.4bpp").write_bytes(art["title"])
    image(title()).save(output / "title.png")
    image(title(), 4).save(output / "title-preview.png")
    for i, raw in enumerate(art["portraits"]):
        (output / (NAMES[i].lower() + ".4bpp")).write_bytes(raw)
        for face in range(3):
            image(portrait(i, face)).save(output / f"{NAMES[i].lower()}-{face}.png")
    for i, raw in enumerate(art["skies"]):
        (output / f"sky-{i}.4bpp").write_bytes(raw)
        image(sky(i), theme=i).save(output / f"sky-{i}.png")
    for i, raw in enumerate(art["postcards"]):
        (output / f"postcard-{i}.4bpp").write_bytes(raw)
        image(postcard(i), theme=i).save(output / f"postcard-{i}.png")
        image(postcard(i), 4, theme=i).save(output / f"postcard-{i}-preview.png")
    for i, raw in enumerate(art["scenery"]):
        (output / f"scenery-{i}.4bpp").write_bytes(raw)
        for v in range(2):
            image(scenery(i, v), theme=i).save(output / f"scenery-{i}-{v}.png")
    sheet = Image.new("RGB", (768, 840), (20, 12, 28))
    draw = ImageDraw.Draw(sheet)
    sheet.paste(image(title(), 4).convert("RGB"), (8, 24))
    draw.text((8, 6), "GOLF / SD WORLD TOUR - NATIVE 128 x 128 ART", fill="white")
    for i in range(6):
        x, y = 528 + (i % 2) * 120, 24 + (i // 2) * 164
        draw.text((x, y), {"BIRDIE":"CHIP", "PIXEL":"LIAM", "BRICK":"CHAZ"}.get(NAMES[i], NAMES[i]), fill="white")
        sheet.paste(image(portrait(i, 0), 4).convert("RGB"), (x, y + 18))
        for face in (1, 2):
            sheet.paste(image(portrait(i, face), 2).convert("RGB"), (x + (face - 1) * 50, y + 116))
    for i in range(4):
        y = 552 + i * 70
        draw.text((8, y), THEMES[i], fill="white")
        sheet.paste(image(sky(i), 3, theme=i).convert("RGB"), (8, y + 15))
    sheet.save(output / "contact-sheet.png")
    cards = Image.new("RGB", (1040, 1072), (20, 12, 28))
    draw = ImageDraw.Draw(cards)
    for i in range(4):
        x, y = 8 + (i % 2) * 520, 8 + (i // 2) * 536
        draw.text((x, y), THEMES[i] + " / SD ARRIVAL POSTCARD", fill="white")
        cards.paste(image(postcard(i), 4, theme=i).convert("RGB"), (x, y + 16))
    cards.save(output / "postcards-preview.png")
    trees = Image.new("RGB", (544, 320), (35, 25, 40))
    draw = ImageDraw.Draw(trees)
    for i in range(4):
        x = 8 + i * 136
        draw.text((x, 8), THEMES[i], fill="white")
        for v in range(2):
            trees.paste(image(scenery(i, v), 4, theme=i).convert("RGB"), (x + v * 66, 32))
        trees.paste(image(sky(i), theme=i).convert("RGB"), (x, 174))
        trees.paste(image(postcard(i), theme=i).convert("RGB"), (x, 192))
    trees.save(output / "scenery-preview.png")
    print(f"Wrote title, 18 expressions, four skies, four postcards, eight scenery sprites and contact sheets to {output}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=Path(__file__).resolve().parents[1] / "content" / "art")
    parser.add_argument("--real",action="store_true",help="export real-course sky/scenery previews")
    args=parser.parse_args()
    if args.real:export_real(args.out)
    else:export(args.out)
