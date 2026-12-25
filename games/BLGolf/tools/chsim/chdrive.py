"""Drive BLGolf - in the simulator or on the device - with a script.

    chgame run <script> <outdir>        (from the game's folder)

The CHGame repository's tools/chsim/chdrivelib.py does the driving (its
header lists the script commands). BLGolf adds:
    idle [W]        run until it is a human's turn to aim (or a scorecard /
                    the result), then W frames
    round [N]       play on: the computer plays the human's shots (`C`) and
                    the scorecards are passed, until the result screen (or N holes)
    phases [N]      the same for N holes, printing the frames spent per phase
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

# STATE scr phase turn hole s0 s1 moving t0 t1 ai
PLAY, OVER, CARD = "2", "4", "6"
AIM, INTRO = "1", "0"


class GolfDriver(Driver):
    def state(self):
        return self.query("H", "STATE").split()

    def advance_notice(self, st):
        ui=self.query("U","UI").split()
        if st[1]=="5" or (st[1]==PLAY and (st[2] in ("4","7","5") or ui[-1]=="1")):
            self.frames(45)
            self.buttons(1); self.frames(1); self.buttons(0); self.frames(1)

    def flowcheck(self):
        def ui(): return list(map(int,self.query("U","UI").split()[1:]))
        def tap(mask=1):
            self.buttons(mask); self.frames(1); self.buttons(0); self.frames(1)
        def command(cmd): self.query(cmd,"NONE")
        command("JG14"); command("JPS6"); self.frames(250)
        assert self.state()[2]==AIM and ui()[0]==0, "flyover must finish in overhead aim"
        tap(); self.frames(6)
        assert ui()[1]>0 and ui()[2]==0, "fade must not consume meter timing"
        self.frames(25)
        assert ui()[0]==1 and self.state()[2]=="2", "aim confirmation opens 3D meter"
        tap(128); self.frames(28)
        assert ui()[0]==0 and self.state()[2]=="2", "SELECT remains available during swing"
        tap(2); self.frames(30)
        assert self.state()[2]==AIM, "B cancels without a stroke"
        command("I 40"); self.frames(30); tap(); self.frames(24)
        for _ in range(100):
            values=ui()
            if abs(values[2]+15-values[3])<=10: break
            self.frames(1)
        else: raise AssertionError("putt target was never reachable")
        self.buttons(1); self.frames(90)
        assert self.state()[2]=="7", "perfect button putt must hole"
        self.frames(400)
        assert self.state()[2]=="7", "held A must not dismiss the hole result"
        self.buttons(0); self.frames(1); tap(); self.frames(45)
        assert self.state()[1]==CARD, "hole result opens scorecard"
        self.frames(400)
        assert self.state()[1]==CARD, "scorecard must wait indefinitely"
        tap(); self.frames(250)
        assert self.state()[2]==AIM and ui()[0]==0, "next hole repeats overhead flow"
        command("JP2"); self.frames(400)
        assert self.state()[1]=="5", "arrival card must wait"
        tap(); self.frames(250)
        command("A 0 0 1100 0")
        for _ in range(2000):
            st=self.state()
            if st[2]=="4": break
            if ui()[-1]:
                frozen=self.state(); self.frames(180)
                assert self.state()==frozen, "flight event must wait"
                tap()
            self.frames(4)
        else: raise AssertionError("hazard shot did not finish")
        assert int(self.state()[5])==2, "hazard must add exactly one penalty"
        frozen=self.state(); self.frames(400)
        assert self.state()==frozen, "lie/penalty must wait"
        tap(); self.frames(30)
        for _ in range(2000):
            st=self.state()
            if st[2]=="5": break
            if st[2]==AIM: command("C")
            elif st[2] in ("4","7") or ui()[-1]:
                self.frames(45); tap()
            self.frames(4)
        else: raise AssertionError("rival never got a turn")
        self.frames(200)
        assert self.state()[2]=="5", "rival waits for A before swinging"
        tap(); self.frames(10)
        assert self.state()[2]=="6", "rival starts after acknowledgement"
        print("PASS flow: automatic cameras, paused fade, SELECT, cancellation, perfect putt, held input, cards, hazards, rival")

    def op(self, name, args, outdir):
        if name == "flowcheck":
            self.flowcheck(); return True
        if name == "idle":
            for _ in range(4000):
                st = self.state()
                self.advance_notice(st)
                if st[1] in (OVER, CARD) or (st[1] == PLAY and st[2] == AIM and st[10] == "0"):
                    break
                self.frames(4)
            self.frames(int(args[0]) if args else 0)
        elif name == "round":
            holes = int(args[0]) if args else 99
            done = 0
            for _ in range(60000):
                st = self.state()
                self.advance_notice(st)
                if st[1] == OVER:
                    break
                if st[1] == CARD:
                    done += 1
                    print(f"hole {int(st[4]) + 1}: totals {st[8]} {st[9]}")
                    if done >= holes:
                        break
                    self.frames(32)
                    self.buttons(1)
                    self.frames(3)
                    self.buttons(0)
                    self.frames(4)
                elif st[1] == PLAY and st[2] in (AIM, INTRO) and st[10] == "0":
                    self.query("C 200", "NONE")
                    self.frames(2)
                else:
                    self.frames(6)
            self.frames(int(args[1]) if len(args) > 1 else 0)
        elif name == "phases":
            # like `round`, tallying the frames spent per screen/phase (dead-time audit)
            holes = int(args[0]) if args else 9
            names = {"0": "intro", "1": "aim", "2": "swing", "3": "flight", "4": "lie", "5": "ai_think",
                     "6": "ai_swing", "7": "holed"}
            tally, done, total = {}, 0, 0
            for _ in range(60000):
                st = self.state()
                self.advance_notice(st)
                if st[1] == OVER:
                    break
                key = ("card" if st[1] == CARD else names.get(st[2], st[2]) if st[1] == PLAY else "scr" + st[1])
                if st[1] == CARD:
                    done += 1
                    if done >= holes:
                        break
                    self.frames(31)
                    self.buttons(1); self.frames(3); self.buttons(0); self.frames(4)
                    n = 38
                elif st[1] == PLAY and st[2] in (AIM, INTRO) and st[10] == "0":
                    self.query("C 200", "NONE")
                    self.frames(2)
                    n = 2
                else:
                    self.frames(2)
                    n = 2
                tally[key] = tally.get(key, 0) + n
                total += n
            print("frames per phase over %d holes: %s  total %d (%.1f s/hole)" % (done, tally, total, total / 60 / max(done, 1)))
        else:
            return False
        return True


DRIVER, IDENT = GolfDriver, "BLGF"

if __name__ == "__main__":
    # The shipped game requires this same pack on a FAT card. An explicitly
    # empty or different CHSD_CARD still exercises a missing/corrupt card.
    os.environ.setdefault("CHSD_CARD", str(Path(__file__).resolve().parents[2] / "sdcard" / "GOLF.DAT"))
    main(DRIVER, ident=IDENT)
