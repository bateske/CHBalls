"""Drive BLPachinko - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLPachinko adds:
    untilover [W]   run until the result screen, then W frames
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


class PachinkoDriver(Driver):
    def op(self, name, args, outdir):
        if name == "untilover":
            for _ in range(20000):
                st = self.query("H", "STATE").split()
                # STATE scr stash live pending rounds secs score won: scr 4 is the result
                if st[1] == "4":
                    break
                self.frames(10)
            self.frames(int(args[0]) if args else 0)
        else:
            return False
        return True


DRIVER, IDENT = PachinkoDriver, "BLPC"

if __name__ == "__main__":
    os.environ.setdefault("CHSD_CARD", str(Path(__file__).resolve().parents[2] / "sdcard/PACHINKO.DAT"))
    main(DRIVER, ident=IDENT)
