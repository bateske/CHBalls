"""Drive BLBowl - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLBowl adds:
    idle [W]        run until it is the human's turn to bowl (or the game
                    is over), then W frames
    game            the computer bowls every human ball (`C`) to the end;
                    prints the frames it took
    trace [N]       for N frames, print the state line (H) each time it
                    changes, with the frame: times the phases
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


class BowlDriver(Driver):
    def state(self):
        # STATE scr phase cur ai frame ball standing total0 total1
        return self.query("H", "STATE").split()

    ticks = 0                               # frames run by idle/game (game prints them)

    def idle(self):
        for _ in range(4000):
            st = self.state()
            if st[1] == "5" or (st[1] == "2" and st[2] in ("0", "1") and st[4] == "0"):
                return st
            self.frames(4)
            self.ticks += 4
        return self.state()

    def op(self, name, args, outdir):
        if name == "idle":
            self.idle()
            self.frames(int(args[0]) if args else 0)
        elif name == "game":
            self.ticks = 0
            for _ in range(60):
                st = self.idle()
                if st[1] == "5":
                    break
                self.cmd("C" + (args[0] if args else ""))
                self.frames(4)
                self.ticks += 4
            print("game: %d frames (%.1f s), the human's balls bowled at once" % (self.ticks, self.ticks / 60))
        elif name == "trace":
            # print the state line each time it changes, with the frame, for N frames
            last, n = None, int(args[0]) if args else 600
            for f in range(n):
                st = self.state()
                key = " ".join(st[1:7])
                if key != last:
                    print("T %5d %s" % (f, " ".join(st[1:])))
                    last = key
                self.frames(1)
        else:
            return False
        return True


DRIVER, IDENT = BowlDriver, "BLBW"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
