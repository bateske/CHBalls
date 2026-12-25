"""Drive BLLawn - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLLawn adds:
    idle [W]        run until the balls stop and it is the human's turn to aim
                    (or the match is over), then W frames
    over [W]        run until the result screen (autoplay matches), then W frames
    phase P [W]     run until the play phase is P (4: an end being scored), then W frames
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


class LawnDriver(Driver):
    def op(self, name, args, outdir):
        if name in ("idle", "over"):
            for _ in range(20000):
                st = self.query("H", "STATE").split()
                # STATE scr phase turn rolling s0 s1 end mode
                if st[1] == "4":
                    break
                if name == "idle" and st[1] == "2" and st[2] == "0" and st[4] == "0":
                    break
                self.frames(8)
            self.frames(int(args[0]) if args else 0)
        elif name == "phase":
            for _ in range(20000):
                st = self.query("H", "STATE").split()
                if st[1] == "4" or (st[1] == "2" and st[2] == args[0]):
                    break
                self.frames(4)
            self.frames(int(args[1]) if len(args) > 1 else 0)
        else:
            return False
        return True


DRIVER, IDENT = LawnDriver, "BLLW"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
