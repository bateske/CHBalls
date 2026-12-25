"""Drive BLMarble - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLMarble adds:
    until SCR [MAX]     run until the screen is SCR (Screens.cpp: 3 intro,
                        4 play, 5 goal, 7 result), at most MAX frames
    state               print the STATE line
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


class MarbleDriver(Driver):
    def op(self, name, args, outdir):
        if name == "until":
            want = args[0]
            limit = int(args[1]) if len(args) > 1 else 20000
            n = 0
            while n < limit:
                st = self.query("H", "STATE").split()
                if st[1] == want:
                    break
                self.frames(4)
                n += 4
        elif name == "state":
            print(self.query("H", "STATE"))
        else:
            return False
        return True


DRIVER, IDENT = MarbleDriver, "BLMB"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
