"""The six courses played with the NES TAS's inputs (nudged where BLMarble
differs), as driver scripts for GIFs.

    python tools/tas/runs.py [FM2]

FM2 defaults to out/tas/fm2/*.fm2 at the repository root (Aglar & LeKukie's
2:42.07 run, tasvideos.org/4349M; not in this repository). Builds tasfix and
tasplay (zig c++, as the host tests do), repairs each course's slice of the
movie (STARTS: the frame its race begins, found by search: NOTES.md), and
writes out/tas/runs.txt for `chgame run out/tas/runs.txt out/runs` from the
game's folder. Each run's camera switches between the views (close up while
the marble is slow, the original's framing while it is fast; about even).
"""
import glob
import os
import re
import subprocess
import sys

GAME = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ROOT = os.path.dirname(os.path.dirname(GAME))
OUT = os.path.join(ROOT, "out", "tas")
NAMES = ["warm_up", "ink_alley", "goo_garden", "sky_wires", "topsy_turvy", "last_roll"]
STARTS = [426, 1488, 2839, 4960, 6332, 8100]    # each race's first frame in the movie
MIN = 240            # ticks: the shortest stretch in one view
SMOOTH = 60          # ticks: the speed's running average


def pads_from_fm2(path):
    """One byte a frame: R1 L2 D4 U8 Start16 Select32 B64 A128."""
    out = bytearray()
    for line in open(path):
        if not line.startswith("|"):
            continue
        b = line.split("|")[2]
        out.append(sum(bit for ch, bit in zip(b, (1, 2, 4, 8, 16, 32, 64, 128)) if ch != "."))
    return out


def build(name):
    exe = os.path.join(OUT, name + ".exe")
    src = [os.path.join(GAME, "tools", "tas", name + ".cpp")] + [os.path.join(GAME, f) for f in
                                                                   ("Course.cpp", "Levels.cpp", "src/kit/Fix.cpp")]
    subprocess.run([sys.executable, "-m", "ziglang", "c++", "-std=gnu++17", "-O2", "-I", GAME, *src, "-o", exe],
                   check=True)
    return exe


def plan(sp, start_near):
    """The ticks at which to switch views: close up below the median speed."""
    n = len(sp)
    avg, acc = [], 0
    for i in range(n):
        acc += sp[i]
        if i >= SMOOTH:
            acc -= sp[i - SMOOTH]
        avg.append(acc / min(i + 1, SMOOTH))
    thr = sorted(avg)[n // 2]
    segs = []
    for i, a in enumerate(avg):
        w = a < thr
        if segs and segs[-1][0] == w:
            segs[-1][2] = i + 1
        else:
            segs.append([w, i, i + 1])
    while len(segs) > 1:
        k = min(range(len(segs)), key=lambda j: segs[j][2] - segs[j][1])
        if segs[k][2] - segs[k][1] >= MIN:
            break
        segs[k][0] = not segs[k][0]
        merged = []
        for s in segs:
            if merged and merged[-1][0] == s[0]:
                merged[-1][2] = s[2]
            else:
                merged.append(s)
        segs = merged
    toggles, near = [], start_near
    for s in segs:
        if s[0] != near:
            toggles.append(s[1])
            near = s[0]
    return toggles, near, sum(s[2] - s[1] for s in segs if s[0]) / max(1, n)


def main():
    fm2 = sys.argv[1] if len(sys.argv) > 1 else (glob.glob(os.path.join(OUT, "fm2", "*.fm2")) or [None])[0]
    if not fm2:
        sys.exit("no .fm2: give its path")
    os.makedirs(OUT, exist_ok=True)
    pads = os.path.join(OUT, "pads.bin")
    open(pads, "wb").write(pads_from_fm2(fm2))
    fix, play = build("tasfix"), build("tasplay")
    lines = ["# The six courses with the NES TAS's inputs, nudged where BLMarble differs",
             "# (tools/tas/runs.py writes this): each its own GIF, the camera switching views."]
    near, total, same = False, 0, 0
    for c, (name, start) in enumerate(zip(NAMES, STARTS)):
        out = os.path.join(OUT, f"p{c}.bin")
        r = subprocess.run([fix, str(c), pads, str(start), out, "7000"], cwd=GAME, capture_output=True, text=True,
                           env=dict(os.environ, QUIET="1", MAXFIX="150")).stdout.strip().splitlines()[-1]
        print(r)
        m = re.search(r"(\d+) of (\d+) ticks", r)
        same, total = same + int(m.group(1)), total + int(m.group(2))
        data = bytearray(open(out, "rb").read())
        tr = subprocess.run([play, str(c), out, "0", str(len(data)), "trace"], cwd=GAME, capture_output=True,
                            text=True, env=dict(os.environ, ENGINE="1")).stdout
        sp = []
        for line in tr.splitlines():
            if line[:5].strip().isdigit():
                mx, my = re.search(r"vx\s*(-?\d+)", line), re.search(r"vy\s*(-?\d+)", line)
                sp.append(max(abs(int(mx.group(1))), abs(int(my.group(1)))))
        toggles, near, frac = plan(sp[:len(data)], near)
        for t in toggles:
            data[t] |= 32
        print(f"  {len(toggles)} view changes, close up {frac * 100:.0f}%")
        hexs = data.hex()
        lines += [f"say JR{c + 1}", "say R C"]
        lines += [f"say R A {hexs[i:i + 88]}" for i in range(0, len(hexs), 88)]
        lines += ["say R G", "rec start 4", "until 4", f"until 5 {len(data) + 3000}", "wait 140",
                  f"rec stop {c + 1}_{name}", "say R S", "state"]
    open(os.path.join(OUT, "runs.txt"), "w", newline="\n").write("\n".join(lines) + "\n")
    print(f"all six: {same} of {total} ticks the TAS's ({100 * same / total:.1f}%); out/tas/runs.txt written")


main()
