"""Drive BLFoos - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLFoos adds:
    untilgoal [W]   run until the score changes (or 60 s), then W frames
    untilover [W]   run until the result screen (or 15 min), then W frames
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


class FoosDriver(Driver):
    def state(self):
        # STATE scr phase score0 score1 live x y active view slow
        return self.query("H", "STATE").split()

    def op(self, name, args, outdir):
        if name == "untilgoal":
            st = self.state()
            score = (st[3], st[4])
            for _ in range(900):
                self.frames(4)
                st = self.state()
                if (st[3], st[4]) != score or st[1] == "4":
                    break
            self.frames(int(args[0]) if args else 0)
        elif name == "untilover":
            for _ in range(15000):
                if self.state()[1] == "4":
                    break
                self.frames(4)
            self.frames(int(args[0]) if args else 0)
        else:
            return False
        return True


DRIVER, IDENT = FoosDriver, "BLFB"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
