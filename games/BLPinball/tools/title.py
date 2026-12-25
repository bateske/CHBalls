"""Silver Circuit's title picture, painted into its card.

    python tools/title.py [--check] [out.png]     tools/art/scene.png + the lettering -> sdcard/PNSILVER.DAT

The title is one picture on the SD card, not a scene the game draws: sixteen
sectors of raw 4-bit pixels, the same in each of the nineteen table records.
This paints it: the scene (tools/art/scene.png, in the picture's own sixteen
slots), then the cover's lettering (tools/art/title.txt, title2.txt) as every
title has it (logos.draw(), in the repository's tools/). INK is what
Marquee.h's titleInk[] holds, slots 2 to 13. Nothing else on the card changes
but the picture's sectors, their hashes in each record's art sector and that
sector's own.

Run it again after bringing over a new card from the Pinball project.
"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
GAME = HERE.parent
sys.path.insert(0, str(GAME.parents[1] / "tools"))
import logos  # noqa: E402

CARD = GAME / "sdcard" / "PNSILVER.DAT"
#      night  dusk   far    steel  sky    ice    mint   hot    orange gold   cream  violet
INK = (0x102, 0x214, 0x337, 0x37C, 0x5CF, 0xBFF, 0x3FC, 0xE25, 0xF64, 0xFB3, 0xFE9, 0x95F)
MINT, VIOLET = 8, 13
WORDS = (("title.txt", 49), ("title2.txt", 71))          # their tubes share the line between them


def picture():
    a = np.array(Image.open(HERE / "art" / "scene.png"))
    for name, y in WORDS:
        logos.draw(a, logos.load(HERE / "art" / name), y, fill=(1, MINT, VIOLET))
    return a


def fnv(data):
    h = 2166136261
    for b in data:
        h = (h ^ b) * 16777619 & 0xFFFFFFFF
    return h


def painted(card, a):
    """The card with `a` for its title: a record is 191 sectors, its art
    sector the sixth, the picture 73 behind that (Card.cpp, SD10)."""
    card = bytearray(card)
    raw = (a[:, 0::2] | a[:, 1::2] << 4).astype(np.uint8).tobytes()
    sums = struct.pack("<16I", *(fnv(raw[i:i + 512]) for i in range(0, 8192, 512)))
    if card[:6] != b"BLPIN:" or len(card) != (16 + 191 * card[10]) * 512:
        raise SystemExit("not the SD10 card this knows")
    for i in range(card[10]):
        art = (16 + 191 * i + 5) * 512
        card[art + 512 * 73:art + 512 * 73 + 8192] = raw
        card[art + 204:art + 268] = sums
        card[art + 508:art + 512] = struct.pack("<I", fnv(card[art:art + 508]))
    return bytes(card)


def main():
    args = [x for x in sys.argv[1:] if x != "--check"]
    a = picture()
    if args:
        rgb = [(0, 0, 0), (255, 255, 255)] + [tuple((c >> s & 15) * 17 for s in (8, 4, 0)) for c in INK] + [(255, 51, 119), (255, 221, 34)]
        Image.fromarray(np.array(rgb, np.uint8)[a]).save(args[0])
        return 0
    old = CARD.read_bytes()
    new = painted(old, a)
    ink = "static const uint16_t titleInk[]={" + ",".join(map(str, INK)) + "};"
    bad = (new != old) + (ink not in (GAME / "Marquee.h").read_text(encoding="utf-8"))
    if "--check" in sys.argv:
        print("the card's title is", "out of date" if bad else "up to date")
        return int(bad > 0)
    if new != old:
        CARD.write_bytes(new)
        print(f"{CARD.name}: the title painted into {old[10]} records")
    lines = (GAME / "Marquee.h").read_text(encoding="utf-8").split("\n")
    lines[0] = ink
    (GAME / "Marquee.h").write_text("\n".join(lines), encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
