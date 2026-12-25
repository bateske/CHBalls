"""Drive BLMiniGolf - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLMiniGolf adds:
    idle [W]        run until it is a human's putt (or the scorecard, or the
                    result), the rival's turns included, then W frames
    round           the computer plays the human's putts (debug `C`) and A
                    turns the scorecards, until the result screen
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

# STATE scr phase turn rolling hole strokes0 strokes1 total0 total1
PLAY, CARD, OVER = "3", "5", "6"
AIM = "1"


class GolfDriver(Driver):
    def state(self):
        return self.query("H", "STATE").split()

    def idle(self):
        for _ in range(4000):
            st = self.state()
            if st[1] in (CARD, OVER) or (st[1] == PLAY and st[2] == AIM):
                return st
            self.frames(4)
        return self.state()

    def op(self, name, args, outdir):
        if name == "idle":
            self.idle()
            self.frames(int(args[0]) if args else 0)
        elif name == "round":
            for _ in range(400):
                st = self.idle()
                if st[1] == OVER:
                    break
                if st[1] == CARD:
                    self.frames(40)
                    self.buttons(1)
                    self.frames(3)
                    self.buttons(0)
                    self.frames(4)
                    continue
                self.cmd("C")
                self.frames(8)
            self.frames(int(args[0]) if args else 0)
        else:
            return False
        return True


DRIVER, IDENT = GolfDriver, "BLMG"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
