"""Drive BLAirHockey - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLAirHockey adds:
    idle [W]        run until the match is over (the result screen), then W frames
    goal [W]        run until the next goal goes in, then W frames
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


class HockeyDriver(Driver):
    def op(self, name, args, outdir):
        if name in ("idle", "goal"):
            # STATE scr phase s0 s1 x y: scr 4 = OVER, phase 2 = GOAL
            if name == "goal":
                # out of the last goal's celebration first
                for _ in range(200):
                    if self.query("H", "STATE").split()[2] != "2":
                        break
                    self.frames(4)
            for _ in range(20000):
                st = self.query("H", "STATE").split()
                if st[1] == "4" or (name == "goal" and st[2] == "2"):
                    break
                self.frames(4)
            self.frames(int(args[0]) if args else 0)
        else:
            return False
        return True


DRIVER, IDENT = HockeyDriver, "BLAH"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
