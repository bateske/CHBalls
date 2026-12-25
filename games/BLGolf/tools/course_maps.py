"""Bake source-derived 128x128 arrival maps for Golf's real courses.

Explicit desktop regeneration only: python tools/course_maps.py. Reads the
projected source JSON produced by real_courses.py, needs Pillow but no GIS
packages, and writes committed content/courses/<id>.4bpp and review PNGs.
The normal game pack build consumes those baked images without source data.

Every surface follows supplied local-metre polygon rings. Interior rings
are preserved; coastline lines are drawn as lines, never invented oceans.
The uniform map rotation maximizes the selected 18-hole layout's screen
scale. A north arrow records its orientation. The quiet bottom 24 pixels
remain available for the game's rival and mode overlays.
"""
from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageChops

from sd_art import PALETTE, POST_FONT, NIGHT, PLUM, DARK, GRASS, LIGHT, GOLD, AQUA, VIOLET, PEACH, ORANGE, WHITE, INK

GAME = Path(__file__).resolve().parents[1]
ROOT = GAME.parents[1]
SOURCE = ROOT / "out/golf-real-courses/source"
OUTPUT = GAME / "content/courses"

FONT = dict(POST_FONT)
FONT.update({
    "H": ("11011", "11011", "11011", "11111", "11011", "11011", "11011"),
    "J": ("00111", "00011", "00011", "00011", "11011", "11011", "01110"),
    "Q": ("01110", "11011", "11011", "11011", "11011", "01110", "00011"),
    "V": ("11011", "11011", "11011", "11011", "11011", "01010", "00100"),
    "W": ("10001", "10001", "10001", "10101", "11111", "11011", "10001"),
    "X": ("11011", "11011", "01010", "00100", "01010", "11011", "11011"),
    "Y": ("11011", "11011", "01010", "00100", "00100", "00100", "00100"),
    "Z": ("11111", "00011", "00110", "01100", "11000", "11000", "11111"),
    ".": ("00000", "00000", "00000", "00000", "00000", "01100", "01100"),
    "'": ("01100", "01100", "01000", "00000", "00000", "00000", "00000"),
    "-": ("00000", "00000", "00000", "11111", "00000", "00000", "00000"),
    "2": ("01110", "11011", "00011", "00110", "01100", "11000", "11111"),
})
SMALL = {
    "0": ("111", "101", "101", "101", "111"), "1": ("010", "110", "010", "010", "111"),
    "2": ("110", "001", "010", "100", "111"), "3": ("110", "001", "010", "001", "110"),
    "4": ("101", "101", "111", "001", "001"), "5": ("111", "100", "110", "001", "110"),
    "6": ("011", "100", "111", "101", "111"), "7": ("111", "001", "010", "010", "010"),
    "8": ("111", "101", "111", "101", "111"), "9": ("111", "101", "111", "001", "110"),
    "H": ("101", "101", "111", "101", "101"), "P": ("110", "101", "110", "100", "100"),
    "A": ("010", "101", "111", "101", "101"), "R": ("110", "101", "110", "101", "101"),
    "N": ("101", "111", "111", "101", "101"), "M": ("101", "111", "111", "101", "101"),
}
MATERIAL_ORDER = ("rough", "woods", "fairway", "sand", "water", "tee", "green")
COLORS = {"rough": DARK, "woods": DARK, "fairway": GRASS, "sand": PEACH,
          "water": VIOLET, "tee": GOLD, "green": LIGHT}


def polygons(geometry):
    kind = geometry.get("type")
    if kind == "Polygon":
        yield geometry["coordinates"]
    elif kind == "MultiPolygon":
        yield from geometry["coordinates"]
    elif kind == "GeometryCollection":
        for part in geometry.get("geometries", []):
            yield from polygons(part)


def text(draw, x, y, value, color=WHITE, font=FONT, shadow=False):
    pitch = 4 if font is SMALL else 6
    for i, ch in enumerate(value):
        glyph = font.get(ch)
        if glyph is None:
            continue
        for row, bits in enumerate(glyph):
            for col, bit in enumerate(bits):
                if bit == "1":
                    px, py = x + i * pitch + col, y + row
                    if shadow:
                        draw.point((px + 1, py + 1), fill=INK)
                    draw.point((px, py), fill=color)


def title_lines(name):
    name = name.upper().replace("(OLD COURSE)", "OLD").replace("(WEST COURSE)", "WEST")
    name = name.replace("(NORTH COURSE)", "NORTH").replace("(NO. 2)", "NO. 2").replace("(EAST COURSE)", "EAST")
    name = name.replace("(AILSA)", "AILSA").replace("(", "").replace(")", "")
    name = name.replace("’", "'")
    words = name.split()
    if len(name) <= 20:
        return [name]
    candidates = [(" ".join(words[:i]), " ".join(words[i:])) for i in range(1, len(words))]
    fit = [p for p in candidates if max(map(len, p)) <= 20]
    if not fit:
        raise ValueError("Course title needs an explicit shortened display name: " + name)
    return list(min(fit, key=lambda p: abs(len(p[0]) - len(p[1]))))


def transform(course):
    points = [p for hole in course["holes"] for p in hole["route_xy"]]
    best = None
    for deg in range(0, 180, 3):
        theta = math.radians(deg)
        cs, sn = math.cos(theta), math.sin(theta)
        turned = [(x * cs - y * sn, x * sn + y * cs) for x, y in points]
        bounds = [min(p[0] for p in turned)-70, min(p[1] for p in turned)-70,
                  max(p[0] for p in turned)+70, max(p[1] for p in turned)+70]
        scale = min(114 / (bounds[2]-bounds[0]), 72 / (bounds[3]-bounds[1]))
        # Equal scores prefer north-up over needlessly turning a square map.
        if best is None or scale > best[0] * 1.002:
            best = (scale, theta, bounds)
    scale, theta, bounds = best
    cx, cy = (bounds[0]+bounds[2])/2, (bounds[1]+bounds[3])/2
    cs, sn = math.cos(theta), math.sin(theta)

    def project(point):
        x, y = point[:2]
        return (round(63.5 + (x*cs-y*sn-cx)*scale),
                round(60 - (x*sn+y*cs-cy)*scale))
    return project, theta, scale


def polygon_mask(geometry, project):
    merged = Image.new("L", (128, 128))
    for rings in polygons(geometry):
        if not rings or len(rings[0]) < 3:
            continue
        part = Image.new("L", (128, 128))
        draw = ImageDraw.Draw(part)
        draw.polygon([project(p) for p in rings[0]], fill=255)
        for ring in rings[1:]:
            if len(ring) >= 3:
                draw.polygon([project(p) for p in ring], fill=0)
        merged = ImageChops.lighter(merged, part)
    return merged


def palette(meta=None):
    values = list(PALETTE)
    if meta:
        for slot, value in zip((2, 3, 4, 7, 11, 10, 13, 12, 9), meta["palette"]):
            values[slot] = value
    return [channel*17 for value in values for channel in ((value>>8)&15, (value>>4)&15, value&15)]


def render(course, meta=None):
    project, theta, scale = transform(course)
    im = Image.new("P", (128, 128), NIGHT)
    rgb = palette(meta); im.putpalette(rgb + [0]*(768-len(rgb)))
    draw = ImageDraw.Draw(im)
    # A restrained chart grid belongs to the UI, outside the actual land.
    for y in range(26, 101, 12):
        for x in range(7, 123, 12):
            draw.point((x, y), fill=PLUM)
    panel = Image.new("L", (128, 128)); ImageDraw.Draw(panel).rectangle((4, 23, 123, 97), fill=255)
    facility = Image.new("L", (128, 128))
    for geometry in course["boundary"]:
        facility = ImageChops.lighter(facility, polygon_mask(geometry, project))
    im.paste(DARK, mask=ImageChops.multiply(facility, panel))
    for material in MATERIAL_ORDER:
        for feature in course["features"]:
            if feature.get("material") != material:
                continue
            mask = ImageChops.multiply(polygon_mask(feature["geometry"], project), panel)
            im.paste(COLORS[material], mask=mask)
    # Known coastlines remain strokes: they are not enough evidence to
    # decide which side of an arbitrary clipped line should become ocean.
    draw = ImageDraw.Draw(im)
    for feature in course["features"]:
        if feature["kind"] != "natural:coastline":
            continue
        geometry = feature["geometry"]
        lines = [geometry["coordinates"]] if geometry["type"] == "LineString" else geometry.get("coordinates", [])
        for line in lines:
            for a, b in zip(line, line[1:]):
                pa, pb = project(a), project(b)
                if all(4 <= x <= 123 and 23 <= y <= 97 for x, y in (pa, pb)):
                    draw.line((pa, pb), fill=AQUA)
    # Every active green has one legible target dot. The first tee has a
    # small gold marker, but numbering all 18 would bury narrow fairways.
    for hole in course["holes"]:
        x, y = project(hole["cup_xy"])
        if 4 <= x <= 123 and 23 <= y <= 97:
            draw.point((x, y), fill=AQUA)
    x, y = project(course["holes"][0]["tee_xy"])
    draw.rectangle((x-1, y-1, x+1, y+1), fill=INK)
    draw.point((x, y), fill=GOLD)
    # Restore all reserved chrome after geographic geometry is rasterized.
    draw.rectangle((0, 0, 127, 21), fill=NIGHT)
    draw.rectangle((0, 98, 127, 127), fill=NIGHT)
    lines = title_lines(course["name"])
    for i, value in enumerate(lines):
        text(draw, (129 - len(value)*6)//2, 4 + i*9 if len(lines)>1 else 8, value, WHITE if i == 0 else AQUA)
    draw.line((9, 21, 118, 21), fill=PLUM)
    draw.line((46, 21, 81, 21), fill=AQUA)
    # A tiny oriented north arrow and scale bar make map framing explicit.
    nx, ny = -math.sin(theta), -math.cos(theta)
    x0, y0 = 10, 32
    draw.rectangle((3, 23, 17, 40), fill=NIGHT)
    draw.line((x0, y0, round(x0+nx*6), round(y0+ny*6)), fill=CHROME_COLOR)
    draw.point((round(x0+nx*6), round(y0+ny*6)), fill=WHITE)
    text(draw, 8, 35, "N", AQUA, SMALL)
    total = sum(h["par"] for h in course["holes"])
    text(draw, 7, 99, f"18H PAR{total}", AQUA, SMALL)
    bar_m = 200 if scale*200 < 24 else 100
    length = max(3, round(bar_m*scale))
    draw.line((92-length, 101, 92, 101), fill=PEACH)
    draw.line((92-length, 99, 92-length, 102), fill=PEACH)
    draw.line((92, 99, 92, 102), fill=PEACH)
    text(draw, 97, 99, f"{bar_m}M", PEACH, SMALL)
    # Footer untouched by any labels; runtime rival starts at y100 and
    # covers a small part of the separator, as in the authored postcards.
    return im, {"rotation_degrees": round(math.degrees(theta), 3), "metres_per_pixel": round(1/scale, 3),
                "map_source": "projected source polygons and selected 18 routes", "aerial_imagery_used": False}


CHROME_COLOR = 5


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=SOURCE)
    parser.add_argument("--out", type=Path, default=OUTPUT)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    metadata = {}
    meta_file = GAME / "content/courses/index.json"
    if meta_file.exists():
        loaded = json.loads(meta_file.read_text())
        for c in loaded if isinstance(loaded,list) else loaded.get("courses", []):
            metadata[c["id"]] = c
    courses = [json.loads(gzip.decompress(path.read_bytes())) for path in args.source.glob("*.json.gz")]
    courses.sort(key=lambda c: c["rank"])
    if len(courses) != 25:
        raise ValueError(f"Expected 25 projected source courses, found {len(courses)}")
    sheet = Image.new("RGB", (5*268, 5*282), (20, 12, 28))
    draw = ImageDraw.Draw(sheet)
    manifest = {"generator": "tools/course_maps.py", "format": "128x128 raw4bpp, even x low nibble", "courses": []}
    for index, course in enumerate(courses):
        im, info = render(course, metadata.get(course["id"]))
        values = list(im.tobytes())
        raw = bytes(values[i] | values[i+1] << 4 for i in range(0, len(values), 2))
        assert len(raw) == 8192
        assert all(v == NIGHT for v in values[104*128:])
        (args.out / (course["id"] + ".4bpp")).write_bytes(raw)
        im.save(args.out / (course["id"] + ".png"))
        x, y = (index%5)*268+6, (index//5)*282+5
        draw.text((x, y), f'{course["rank"]:02d}  {course["name"]}', fill="white")
        sheet.paste(im.resize((256, 256), Image.Resampling.NEAREST).convert("RGB"), (x, y+17))
        manifest["courses"].append(dict(id=course["id"],name=course["name"],
            source_database_sha256=course["source_database_sha256"],
            pixel_sha256=hashlib.sha256(raw).hexdigest(), **info))
    sheet.save(args.out / "maps-preview.png")
    (args.out / "maps-manifest.json").write_text(json.dumps(manifest, indent=2)+"\n", encoding="utf-8")
    print(f"Baked 25 actual course maps, {25*8192:,} bytes, to {args.out}")


if __name__ == "__main__":
    main()
