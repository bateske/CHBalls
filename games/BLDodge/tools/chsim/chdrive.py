"""Drive BLDodge - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLDodge adds:
    until SCR [W]   run until the screen is SCR (0 title, 1 menu, 2 play,
                    3 pause, 4 result, 5 versus), then W frames
    decided [W]     run until the match is decided (the last knock-out), then W frames
    holding [W]     run until your selected player holds the ball, then W frames
    cinema [W]      wait for an automatic cinematic, then W frames
    orbitcheck      assert quarter-speed time and eventual return during READY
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
from chdrivelib import Driver, main, BUTTONS  # noqa: E402


class DodgeDriver(Driver):
    # H: STATE scr phase alive0 alive1 sel holder ballstate orbit t hp0 hp1 hp2 hp6 hp7 hp8
    def state(self):
        return self.query("H", "STATE").split()

    def op(self, name, args, outdir):
        if name not in ("orbitcheck", "cinema", "until", "decided", "holding"):
            return False
        wait = int(args[-1]) if args and name != "until" else 0
        if name == "orbitcheck":
            # READY has no collisions or hitstop, so its timer is an exact probe
            # of the presentation clock. Debug JV starts the normal cinematic.
            self.cmd("JV")
            before = self.state()
            self.frames(40)
            after = self.state()
            assert int(before[8]) - int(after[8]) == 40, (before, after)
            assert int(after[9]) - int(before[9]) == 10, (before, after)
            self.buttons(BUTTONS['START']); self.frames(1)
            self.buttons(0); self.frames(20)
            paused = self.state()
            assert paused[1] == '3' and paused[8:10] == after[8:10], (after, paused)
            self.buttons(BUTTONS['START']); self.frames(1)
            self.buttons(0)
            self.frames(150)        # the rest of the turn (180 frames) and the whip back
            assert int(self.state()[8]) == 0
        elif name == "cinema":
            for _ in range(3000):
                if int(self.state()[8]) > 90:
                    break
                self.frames(2)
            else:
                raise RuntimeError("No automatic cinematic triggered")
            self.frames(wait)
        elif name == "until":
            for _ in range(4000):
                if self.state()[1] == args[0]:
                    break
                self.frames(8)
            self.frames(int(args[1]) if len(args) > 1 else 0)
        elif name == "decided":
            for _ in range(4000):
                st = self.state()
                if st[1] != "2" or st[2] in ("2", "3"):
                    break
                self.frames(4)
            self.frames(wait)
        elif name == "holding":
            for _ in range(2000):
                st = self.state()
                if st[6] == st[5]:
                    break
                self.frames(2)
            self.frames(wait)
        else:
            return False
        return True


DRIVER, IDENT = DodgeDriver, "BLDG"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
