"""Drive BLPool - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLPool adds:
    idle [W]        run until the balls stop and the turn settles, then W frames
    state [LABEL]   print the H line (STATE screen phase turn rolling down frames shots)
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


class PoolDriver(Driver):
    def op(self, name, args, outdir):
        if name == "idle":
            for _ in range(3000):
                st = self.query("H", "STATE").split()
                # STATE scr phase turn rolling down: wait for the human's AIM/PLACE, or OVER
                if st[1] == "4" or (st[1] == "2" and st[2] in ("0", "1") and st[4] == "0"):
                    break
                self.frames(4)
            self.frames(int(args[0]) if args else 0)
        elif name == "state":
            print((args[0] + " " if args else "") + self.query("H", "STATE"), flush=True)
        else:
            return False
        return True


DRIVER, IDENT = PoolDriver, "BLPL"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
