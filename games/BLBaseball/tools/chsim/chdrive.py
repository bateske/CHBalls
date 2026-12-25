"""Drive BLBaseball - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLBaseball adds:
    until SCR [W]   run until the screen is SCR (0 title, 1 menu, 2 play,
                    3 pause, 4 result, 5 versus), then W frames
    round [W]       run until the current round is decided (or the match), then W frames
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


class SportsDriver(Driver):
    def op(self, name, args, outdir):
        if name == "until":
            for _ in range(10000):
                st = self.query("H", "STATE").split()
                if st[1] == args[0]:
                    self.frames(int(args[1]) if len(args) > 1 else 0)
                    return True
                self.frames(8)
            raise RuntimeError("screen timeout: " + " ".join(st))
        return False

DRIVER, IDENT = SportsDriver, "BLBB"
if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
