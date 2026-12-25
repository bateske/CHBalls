"""Drive BLFootball - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLFootball adds:
    state [LABEL]   print the H line (Screens.cpp's debugCommand lists its fields:
                    ... sound, charge boost turbo, the victim's act z x y gx gy ...)
    track NAME N    (simulator) N frames one at a time; after each, the raw
                    framebuffer and the hook's W line (world and screen px) go
                    to NAME.trk, which tools/jitter.py reads (the same NAME
                    again in a run appends: hold and release between)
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


class GridDriver(Driver):
    def op(self, name, args, outdir):
        if name == "state":
            print((args[0] + " " if args else "") + self.query("H", "STATE"), flush=True)
        elif name == "track":
            # One JSON object a line: the 8,224-byte dump (hex) and the W line.
            import json
            seen = self.__dict__.setdefault("tracks", set())
            mode = "a" if args[0] in seen else "w"          # a name used again in a run appends
            seen.add(args[0])
            with open(Path(outdir) / f"{args[0]}.trk", mode) as f:
                for _ in range(int(args[1])):
                    self.frames(1)
                    fb = self.shot()
                    w = self.query("W", "WORLD")
                    f.write(json.dumps({"fb": fb.hex(), "w": w}) + "\n")
        else:
            return False
        return True


DRIVER, IDENT = GridDriver, "BLFT"

if __name__ == "__main__":
    main(DRIVER, ident=IDENT)
