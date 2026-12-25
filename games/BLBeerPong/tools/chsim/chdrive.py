"""Drive BLBeerPong - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLBeerPong adds:
    idle [W]        run until the human may aim again (or the game is over), then W frames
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


class CupsDriver(Driver):
    def op(self, name, args, outdir):
        if name == "idle":
            for _ in range(3000):
                st = self.query("H", "STATE").split()
                # STATE scr phase turn ...: wait for the human's AIM (phase 0), or OVER (scr 4)
                if st[1] == "4" or (st[1] == "2" and st[2] == "0" and st[8] == "1"):
                    break
                self.frames(4)
            self.frames(int(args[0]) if args else 0)
        else:
            return False
        return True


DRIVER, IDENT = CupsDriver, "BLBP"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
