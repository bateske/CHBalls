"""The CHBalls kit's copies in the games.

    python tools/kit.py sync      copy libraries/CHBalls/src into every game's src/kit/
    python tools/kit.py check     fail if any game's copy differs (CI, before a commit)

Arduino compiles a sketch's own folder and its src/ tree, and CHGame's
tools (the simulator, `chgame build`, `chgame export`) pass only the
board package's three libraries. So the kit lives once, in
libraries/CHBalls/src, and each game carries a generated copy in src/kit/.
Edit the library, never a copy; then sync.
"""
import sys
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
KIT = ROOT / "libraries" / "CHBalls" / "src"
GAMES = ROOT / "games"
HEADER = "// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.\n"
KINDS = ('SOLID', 'STRIPE', 'CUE', 'PLAIN', 'BOWLING', 'SOCCER', 'GOLF', 'MARBLE', 'BEACH', 'SEAM')


def shader_config(game):
    """The device's texture budget; unconfigured sketches keep all shaders."""
    path = game / 'config.h'
    config = path.read_text(encoding='utf-8') if path.exists() else ''
    def value(name, default):
        match = re.search(r'^#define\s+' + name + r'\s+(0x[0-9A-Fa-f]+|\d+)\b', config, re.M)
        return int(match[1], 0) if match else default
    return value('CHBALLS_TEXTURE_MASK', 0x3ff), value('CHBALLS_BALL_NUMBERS', 1)


def check_features(game):
    mask, _ = shader_config(game)
    sources = list(game.glob('*.cpp')) + list(game.glob('*.h')) + list(game.glob('*.ino'))
    sources += list((game / 'src/sports').glob('*.cpp'))
    used = set()
    for path in sources:
        used.update(re.findall(r'\bsphere::(' + '|'.join(KINDS) + r')\b', path.read_text(encoding='utf-8')))
    missing = sorted(kind for kind in used if not mask & (1 << KINDS.index(kind)))
    if missing:
        print(f"{game.name}: config.h disables used ball shaders: {', '.join(missing)}")
    return bool(missing)


def games():
    return sorted(d for d in GAMES.iterdir() if (d / f"{d.name}.ino").exists())


def wanted():
    return {p.name: HEADER + p.read_text(encoding="utf-8") for p in sorted(KIT.iterdir())
            if p.suffix in (".h", ".cpp", ".inl")}


def sync():
    files = wanted()
    for g in games():
        dst = g / "src" / "kit"
        dst.mkdir(parents=True, exist_ok=True)
        for name, text in files.items():
            p = dst / name
            if not p.exists() or p.read_text(encoding="utf-8") != text:
                p.write_text(text, encoding="utf-8", newline="\n")
                print(f"{g.name}: {name}")
        for p in dst.iterdir():
            if p.name not in files:
                p.unlink()
                print(f"{g.name}: removed {p.name}")


def check():
    files = wanted()
    bad = 0
    for g in games():
        bad += check_features(g)
        dst = g / "src" / "kit"
        have = {p.name: p.read_text(encoding="utf-8") for p in dst.iterdir()} if dst.exists() else {}
        if have != files:
            print(f"{g.name}: src/kit differs from libraries/CHBalls/src (run `python tools/kit.py sync`)")
            bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "sync"
    if cmd == "sync":
        sync()
    elif cmd == "check":
        sys.exit(check())
    else:
        sys.exit(__doc__)
