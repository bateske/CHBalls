"""Drive BLSkee - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLSkee adds:
    idle [W]        run until the ball is home and a human is up (or the game
                    is over), then W frames
"""
import os
import sys
from pathlib import Path


def _chgame_tools():
    """CHGame's tools/: $CHGAME_REPO, else a CHGame checkout beside CHBalls."""
    env = os.environ.get("CHGAME_REPO")
    cands = [Path(env)] if env else []
    root = Path(__file__).resolve().parents[4]          # CHBalls/
    cands += [root.parent / "CHGame"]
    for c in cands:
        if (c / "tools" / "chsim" / "chdrivelib.py").exists():
            return c / "tools"
    raise SystemExit("CHGame's tools/ not found: set CHGAME_REPO to a CHGame checkout")


sys.path.insert(0, str(_chgame_tools() / "chsim"))
from chdrivelib import Driver, main  # noqa: E402


class SkeeDriver(Driver):
    def op(self, name, args, outdir):
        if name == "idle":
            for _ in range(3000):
                st = self.query("H", "STATE").split()
                # STATE scr phase turn ready thrown0 thrown1 score0 score1
                if st[4] == "1":
                    break
                self.frames(4)
            self.frames(int(args[0]) if args else 0)
        else:
            return False
        return True


DRIVER, IDENT = SkeeDriver, "BLSK"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
