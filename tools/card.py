"""Build the CHBalls cart: out/CHGame-Balls.chgame from tools/sdcard/balls.json.

    python tools/card.py [--no-build]

Runs CHGame's `chgame cart build` from this repository's root, where the
recipe's sketch paths (games/<Name>) resolve. Then `chgame cart deploy
out/CHGame-Balls.chgame --card <drive>` puts it on a card.
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

if __name__ == "__main__":
    (ROOT / "out").mkdir(exist_ok=True)
    cmd = ["chgame", "cart", "build", "tools/sdcard/balls.json", "out/CHGame-Balls.chgame", *sys.argv[1:]]
    sys.exit(subprocess.call(cmd, cwd=ROOT))
