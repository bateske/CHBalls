"""The README's pictures of the game menu, from the cart's own art.

    python tools/menu_shots.py

docs/menu.gif     the visual menu paging through the cart: the splash, each
                  folder's cover and its games, the rainbow turning as it does
                  on the board
docs/covers.png   every game's cover, in the cart's order
docs/screens.png  the menu's own screens: how it works, installed, a folder
                  without a cover, a game without a picture, two errors
"""
import colorsys
import json
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SD = ROOT / "tools" / "sdcard"
BACK = (17, 12, 26)
RAINBOW = (255, 0, 255)                       # index 15 in a menu picture: the menu turns it


def picture(path, hue):
    im = Image.open(path).convert("RGB")
    colour = tuple(int(v * 255) for v in colorsys.hsv_to_rgb(hue, 0.68, 1.0))
    px = im.load()
    for y in range(128):
        for x in range(128):
            if px[x, y] == RAINBOW:
                px[x, y] = colour
    return im


def sheet(paths, cols, scale, gap):
    s = 128 * scale
    rows = (len(paths) + cols - 1) // cols
    out = Image.new("RGB", (cols * (s + gap) + gap, rows * (s + gap) + gap), BACK)
    for i, p in enumerate(paths):
        im = picture(p, (0.45 + 0.13 * i) % 1.0).resize((s, s), Image.NEAREST)
        out.paste(im, (gap + (i % cols) * (s + gap), gap + (i // cols) * (s + gap)))
    return out


def main():
    recipe = json.loads((SD / "balls.json").read_text(encoding="utf-8"))
    menu = recipe["menu"]
    pages = [SD / menu["cover"]]
    covers = []
    order = [g["folder"] for g in recipe["games"]]          # as the menu lists them: by their first game
    for f in sorted(menu["folders"], key=lambda f: order.index(f["name"])):
        pages.append(SD / f["cover"])
        games = [ROOT / g["sketch"] / "docs" / "cart.png" for g in recipe["games"] if g["folder"] == f["name"]]
        pages += games
        covers += games
    frames = []
    for i, p in enumerate(pages):
        for k in range(6):
            frames.append(picture(p, ((i * 6 + k) / 24) % 1.0).resize((256, 256), Image.NEAREST)
                          .quantize(32, dither=Image.Dither.NONE))
    gif = ROOT / "docs" / "menu.gif"
    frames[0].save(gif, save_all=True, append_images=frames[1:], duration=150, loop=0, disposal=1)
    sheet(covers, 6, 2, 8).save(ROOT / "docs" / "covers.png", optimize=True)
    system = SD / "art" / "system"
    sheet([system / f"{n}.png" for n in ("about", "installed", "game", "folder", "error-3", "error-5")], 6, 2, 8).save(
        ROOT / "docs" / "screens.png", optimize=True)
    for n in ("menu.gif", "covers.png", "screens.png"):
        print(f"docs/{n}: {(ROOT / 'docs' / n).stat().st_size / 1000:.0f} kB")


if __name__ == "__main__":
    main()
