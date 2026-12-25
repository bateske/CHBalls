"""The CHBalls card's own pictures (tools/sdcard/balls.json): the cart's
cover, which is the splash at power-on, one cover per folder, and the list
menu's picture.

    python tools/sdcard/covers.py [--sheet OUT.png] [--only NAME ...]
        -> tools/sdcard/art/*.png, tools/sdcard/menu.png

Each is painted by its recipe in tools/sdcard/art/src/<name>.py, whose
draw() returns the image (CHGame docs/cover-art.md): cover, the folders
table, arcade, lanes, golf and sports, and menu (the list menu's picture,
written to tools/sdcard/menu.png; CHGame docs/menu-image.md), which also
draws each folder's own list picture (list-<folder>). system.py draws the
menu's own screens (system/<screen>: how it works, a program not on the
card, no picture, no cover, errors 1-5). How they are drawn: toon.py (the
family's colours, shapes, a dark line, the lettering), light.py (one lamp:
form, shade and seams), props.py (the balls, their trails, the faces),
solid.py and pieces.py (things with corners, traced), boss.py (the 8 ball
with the gold tooth); toon finds CHGame's artkit (beside this repository, or
$CHGAME_REPO). Edit a recipe and run this; the PNGs are never edited by hand.
Then `python tools/card.py`.
"""
from __future__ import annotations

import importlib.util
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ART = HERE / "art"
SRC = ART / "src"
sys.path.insert(0, str(SRC))
import toon  # noqa: E402,F401   (puts CHGame's tools/ on sys.path)
import boxart as bx  # noqa: E402

ORDER = ["cover", "table", "arcade", "lanes", "golf", "sports", "menu"]
FOLDERS = ["table", "arcade", "lanes", "golf", "sports"]
SYSTEM = ["about", "installed", "game", "folder", *(f"error-{n}" for n in range(1, 6))]
ORDER += [f"list-{f}" for f in FOLDERS] + [f"system/{s}" for s in SYSTEM]


def target(name):
    return HERE / "menu.png" if name == "menu" else ART / f"{name}.png"


def from_recipe(name):
    """The picture art/src/<name>.py draws; list-<folder> is menu.py's for that
    folder, system/<screen> one of system.py's."""
    kind, _, what = name.partition("/" if "/" in name else "-")
    recipe = "menu" if kind == "list" else kind
    f = SRC / f"{recipe}.py"
    spec = importlib.util.spec_from_file_location(f"chballs_cover_{name}", f)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    a = mod.PAGES[what]() if kind == "system" else mod.draw(what) if kind == "list" else mod.draw()
    return a.image()


def main(argv):
    names = ORDER
    if "--only" in argv:
        i = argv.index("--only")
        names = [a for a in argv[i + 1:] if not a.startswith("--")]
    (ART / "system").mkdir(parents=True, exist_ok=True)
    out = [bx.save(from_recipe(name), target(name)) for name in names]
    for p in out:
        print(p)
    if "--sheet" in argv:
        print(bx.sheet(out, argv[argv.index("--sheet") + 1], scale=3, cols=3))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
