"""Build a release of the cart in out/release/<version>/.

    python tools/release.py [--no-build]

Makes, from tools/sdcard/balls.json (its "version" names the release):

    CHGame-Balls-<version>.chgame              the cart: every game for Rev 0 and Rev 1
    CHGame-Balls-sdcard-<version>-rev0.zip     a card for a Rev 0 board, to unzip onto FAT32
    CHGame-Balls-sdcard-<version>-rev1.zip     the same for a Rev 1 (or 1.5) board
    SHA256SUMS.txt, NOTES.md                   the checksums; the release's text

and checks them: the cart against every rule of CHGame's spec/chgame.md, that
each game carries a binary for both boards no larger than 50,432 B, and each card's list of files.
It publishes nothing: it prints the `gh` command that would.
"""
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RECIPE = ROOT / "tools" / "sdcard" / "balls.json"
LIMIT = 50432                                  # CLAUDE.md rule 3
BOARDS = {"rev0": "Rev 0", "rev1": "Rev 1 and Rev 1.5"}


def run(*cmd):
    print("+", *cmd, flush=True)
    subprocess.run(cmd, cwd=ROOT, check=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--no-build", action="store_true", help="package the images already in build/<board>/release")
    a = ap.parse_args()
    recipe = json.loads(RECIPE.read_text(encoding="utf-8"))
    version = recipe["version"]
    out = ROOT / "out" / "release" / version
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    cart = out / f"CHGame-Balls-{version}.chgame"
    run("chgame", "cart", "build", str(RECIPE.relative_to(ROOT)), str(cart), *(["--no-build"] if a.no_build else []))
    run("chgame", "cart", "verify", str(cart))

    with zipfile.ZipFile(cart) as z:
        info = json.loads(z.read("info.json"))
        sizes = {i.filename: i.file_size for i in z.infolist()}
    games = info["games"]
    for g in games:
        missing = set(BOARDS) - {b["device"] for b in g["binaries"]}
        if missing:
            sys.exit(f"{g['title']}: no binary for {', '.join(sorted(missing))}")
        for b in g["binaries"]:
            if sizes[b["filename"]] > LIMIT:
                sys.exit(f"{g['title']} {b['device']}: {sizes[b['filename']]} B, over the {LIMIT} B that keep both save pages")
    if len(games) != len(recipe["games"]):
        sys.exit(f"the cart has {len(games)} games, the recipe {len(recipe['games'])}")

    made = [cart]
    for board in BOARDS:
        card = out / f"card-{board}"
        run("chgame", "cart", "prepare", str(cart), str(card), "--device", board)
        files = sorted(p for p in card.rglob("*") if p.is_file())
        path = out / f"CHGame-Balls-sdcard-{version}-{board}.zip"
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for p in files:
                z.write(p, p.relative_to(card).as_posix())
        chg = [p for p in files if p.suffix.upper() == ".CHG"]
        if len(chg) != len(games):
            sys.exit(f"{path.name}: {len(chg)} games on the card, {len(games)} in the cart")
        shutil.rmtree(card)
        made.append(path)

    (out / "SHA256SUMS.txt").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in made),
                                        encoding="utf-8", newline="\n")
    titles = ", ".join(g["title"].title() for g in games)
    (out / "NOTES.md").write_text(
        f"# CHBalls {version}\n\n{len(games)} ball games for the CHGame handheld: {titles}.\n\n"
        "| File | For |\n|---|---|\n"
        f"| `{made[0].name}` | the cart, for CHGame's tools: every game for both boards |\n"
        + "".join(f"| `{p.name}` | a {BOARDS[b]} board: unzip it onto the root of a FAT32 microSD card |\n"
                  for p, b in zip(made[1:], BOARDS)) +
        "\nA card is for one board: take the zip that matches yours. Needs the CHGame bootloader "
        "with the game menu (board package 0.4.1 or newer).\n", encoding="utf-8", newline="\n")
    print()
    for p in made:
        print(f"{p.stat().st_size / 1e6:7.2f} MB  {p.relative_to(ROOT).as_posix()}")
    names = " ".join(f'"{p.relative_to(ROOT).as_posix()}"' for p in [*made, out / "SHA256SUMS.txt"])
    print(f"\nto publish it:\ngh release create v{version} {names} --title \"CHBalls {version}\" "
          f"--notes-file \"{(out / 'NOTES.md').relative_to(ROOT).as_posix()}\"")


if __name__ == "__main__":
    main()
