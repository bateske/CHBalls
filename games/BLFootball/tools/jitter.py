"""Frame-to-frame sync of the picture: does everything on the turf move together?

    chgame run tools/scripts/jitter.txt out/jitter
    python tools/jitter.py out/jitter [--detail]

Reads the NAME.trk files the script's `track` lines leave (each frame's raw
framebuffer and the hook's W line, Screens.cpp) and measures, between every
two consecutive frames:

  the field (from the pixels alone). The turf flecks give the field's motion
  (the shift that lines up the most flecks); then every other world-anchored
  layer is tracked on its own and compared with it: the five-yard lines, the
  hashes, the numbers, the sidelines. A static thing on the turf must move by
  exactly the flecks' shift; any other step is a mismatch (it moved a frame
  early or late: "one object moves and then another").

  the men (each man's shadow found in the pixels near where the hook says it
  is), the ball's shadow in the air, the "you" underline under your man.
  A man's motion on the screen, less the field's, is his own motion against
  the turf; it must be his own world motion in whole world pixels (the field
  and the men quantised the same way): `exact` counts the steps where it is
  not; `visible` counts the steps off by a whole pixel or more from his real
  motion (a hop against the field no matter how it is rounded).

  the pops (the hook's last pop scroll against the flecks' shift; frames with
  a screen shake are skipped: the shake moves the finished picture).

  the turned view (the W line's last number, Field.h flip: you defend or
  receive a kick, the picture turned 180 degrees): the field's layers are
  found in the frame turned back, its shift turned again for the men, the
  ball, the cue and the pops; the men's and the ball's world numbers are
  negated (on the screen they move as minus their world pixels). A step
  between a turned frame and an unturned one is not compared.

  cadence: `still` counts frames where the picture scrolled while every man
  stood still in the world (a hitstop or a skipped slow-motion tick): the
  camera sliding under a frozen play (the camera's kick still moves the
  picture in a hitstop: that is the thud, and counts here too); `rocks`
  counts steps on the screen undone the next frame or the one after while
  the man's own run did not turn back (a step that is just the whole
  picture's, the kick's wobble, is not his): the carrier's / everyone else's.
"""
import json
import sys
from pathlib import Path

import numpy as np

INK, WHITE, SURF_DK, SURF, SURF_LT, NIGHT, FX_A = 0, 1, 2, 3, 4, 11, 14
GRASS = (SURF_DK, SURF, SURF_LT, NIGHT)
K = 1638 / 2 ** 20            # screen px a world unit
N = 10


def unpack(hexs):
    b = np.frombuffer(bytes.fromhex(hexs)[:8192], dtype=np.uint8).reshape(128, 64)
    a = np.empty((128, 128), dtype=np.uint8)
    a[:, 0::2] = b & 15
    a[:, 1::2] = b >> 4
    return a


def parse_w(line):
    v = [int(t) for t in line.split()[1:]]
    hdr = dict(zip("scr shake popdx popdy sx0 sy0 hitstop slow human carrier".split(), v[:10]))
    men = []
    for i in range(N):
        f = v[10 + i * 8: 18 + i * 8]
        men.append(dict(zip("act shadow wx wu sx sy x y".split(), f)))
    f = v[10 + N * 8: 18 + N * 8]
    ball = dict(zip("state wx wu sx sy lift x y".split(), f))
    hdr["flip"] = v[18 + N * 8] if len(v) > 18 + N * 8 else 0
    if hdr["flip"]:
        for o in men + [ball]:
            for k in ("wx", "wu", "x", "y"):
                o[k] = -o[k]
    return hdr, men, ball


# ------------------------------------------------------------------ field layers
def flecks(a):
    """Top pixels of the 1x2 blades: a pixel unlike its two equal grass neighbours."""
    m = np.zeros_like(a, dtype=bool)
    c, L, R = a[9:126, 1:127], a[9:126, 0:126], a[9:126, 2:128]
    up, dn = a[8:125, 1:127], a[10:127, 1:127]
    ok = (L == R) & (c != L) & (dn == c) & (up != c)
    ok &= ((L == SURF) & ((c == SURF_LT) | (c == SURF_DK))) | ((L == SURF_DK) & ((c == SURF) | (c == NIGHT)))
    m[9:126, 1:127] = ok
    return m


def best_shift(m0, m1, r=12):
    """The shift (dx, dy) that lines up the most of m0's points on m1's."""
    ys, xs = np.nonzero(m0)
    if len(xs) < 12:
        return None, 0, len(xs)
    best, bn = None, -1
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            x, y = xs + dx, ys + dy
            ok = (x >= 0) & (x < 128) & (y >= 0) & (y < 128)
            n = int(m1[y[ok], x[ok]].sum())
            if n > bn:
                best, bn = (dx, dy), n
    return best, bn, len(xs)


def yard_lines(a):
    out = []
    for y in range(9, 126):
        if (a[y] == WHITE).sum() >= 24 and (a[y + 1] == SURF_LT).sum() >= 24:
            out.append(y)
    return out


def white_runs(a, y):
    row = a[y] == WHITE
    runs, x = [], 0
    while x < 128:
        if row[x]:
            s = x
            while x < 128 and row[x]:
                x += 1
            runs.append((s, x - s))
        x += 1
    return runs


def hashes(a):
    out = []
    for y in range(10, 126):
        for s, n in white_runs(a, y):
            if n != 4 or s == 0 or s + 4 >= 128:
                continue
            seg = slice(s - 1, s + 5)
            if all(v in GRASS for v in a[y - 1, seg]) and all(v in GRASS for v in a[y + 1, seg]) \
                    and a[y, s - 1] in GRASS and a[y, s + 4] in GRASS:
                out.append((s, y))
    return out


def numbers(a, lines=()):
    """White blobs 2-10 px each way standing alone on the grass, 14 px over a
    yard line or 2 under it: the yard numbers (Field.cpp digit())."""
    seen = np.zeros_like(a, dtype=bool)
    out = []
    for y in range(10, 126):
        for x in range(1, 127):
            if a[y, x] != WHITE or seen[y, x]:
                continue
            st, pts = [(x, y)], []
            seen[y, x] = True
            while st:
                px, py = st.pop()
                pts.append((px, py))
                for qx, qy in ((px + 1, py), (px - 1, py), (px, py + 1), (px, py - 1)):
                    if 0 <= qx < 128 and 9 <= qy < 128 and not seen[qy, qx] and a[qy, qx] == WHITE:
                        seen[qy, qx] = True
                        st.append((qx, qy))
            xs = [p[0] for p in pts]
            ys = [p[1] for p in pts]
            x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
            if not (2 <= x1 - x0 + 1 <= 10 and 2 <= y1 - y0 + 1 <= 10 and len(pts) >= 10):
                continue
            if x0 < 1 or y0 < 10 or x1 > 126 or y1 > 126:
                continue
            ring = np.concatenate([a[y0 - 1, x0 - 1:x1 + 2], a[y1 + 1, x0 - 1:x1 + 2], a[y0:y1 + 1, x0 - 1], a[y0:y1 + 1, x1 + 1]])
            # On the grass (a fleck's NIGHT at most once: the BOLTS' NIGHT jerseys trimmed white are not numbers).
            if all(v in GRASS for v in ring) and sum(v == NIGHT for v in ring) <= 1                     and any(y0 - r in (-14, -13, 2, 3) for r in lines):
                out.append((x0, y0))
    return out


def sidelines(a):
    col = (a[9:128] == WHITE).sum(axis=0)
    out = []
    for x in range(1, 126):
        if col[x] >= 30 and col[x + 1] >= 30 and col[x + 2] >= 30 and col[x - 1] < 30:
            out.append(x)
    return out


def match(p0, p1, d, tol=3):
    """Each point of p0 with its nearest in p1 about d away: the steps taken."""
    steps = []
    for p in p0:
        best = None
        for q in p1:
            e = tuple(qi - pi - di for qi, pi, di in zip(q, p, d))
            if all(abs(v) <= tol for v in e) and (best is None or sum(map(abs, e)) < sum(map(abs, best))):
                best = e
        if best is not None:
            steps.append(best)
    return steps


# ------------------------------------------------------------------ men, ball, cue
def shadow(a, x, y, w=9, dx0=-4, rows=(1, 2)):
    """The man's shadow (9x2 NIGHT under his feet) near the hook's (x, y): its (x, y)."""
    best, bs = None, -1
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            X, Y = x + dx, y + dy
            if X + dx0 - 1 < 0 or X + dx0 + w + 1 > 128 or Y + rows[-1] + 1 >= 128 or Y + rows[0] < 9:
                continue
            n = sum(int((a[Y + r, X + dx0:X + dx0 + w] == NIGHT).sum()) for r in rows)
            side = sum(int(a[Y + r, X + dx0 - 1] != NIGHT) + int(a[Y + r, X + dx0 + w] != NIGHT) for r in rows)
            s = n * 4 + side - abs(dx) - abs(dy)
            if n >= w * len(rows) * 2 // 3 and side >= 2 and s > bs:
                best, bs = (X, Y), s
    return best


def cue(a, x, y):
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            X, Y = x - 6 + dx, y + 3 + dy
            if 0 <= X and X + 13 <= 128 and 9 <= Y < 128 and all(v in (WHITE, FX_A) for v in a[Y, X:X + 13]):
                return (X + 6, Y - 3)
    return None


# ------------------------------------------------------------------ one track
def analyse(path, detail=False):
    fr = []
    for line in open(path):
        o = json.loads(line)
        h, men, ball = parse_w(o["w"])
        a = unpack(o["fb"])
        b = a[::-1, ::-1] if h["flip"] else a        # the field's layers: in the frame turned back
        fr.append(dict(a=a, h=h, men=men, ball=ball, fl=flecks(b), yl=yard_lines(b), ha=hashes(b),
                       nu=numbers(b, yard_lines(b)), sl=sidelines(b)))
    for f in fr:
        # Only a man standing clear of the others (his shadow is not theirs; the
        # BOLTS' jerseys are NIGHT too).
        ms = f["men"]
        clear = [all(j == i or abs(ms[j]["sx"] - m["sx"]) >= 14 or abs(ms[j]["sy"] - m["sy"]) >= 26 for j in range(N))
                 for i, m in enumerate(ms)]
        f["shadow"] = [shadow(f["a"], m["sx"], m["sy"]) if m["shadow"] and clear[i] else None for i, m in enumerate(ms)]
        b = f["ball"]
        f["bshadow"] = None
        if b["state"] in (1, 2):
            hi = 1 if b["lift"] > 12 else 0
            f["bshadow"] = shadow(f["a"], b["sx"], b["sy"], w=5 - 2 * hi, dx0=-2 + hi, rows=(0, 1))
        hm = f["h"]["human"]
        f["cue"] = cue(f["a"], *f["shadow"][hm]) if hm >= 0 and f["shadow"][hm] else None

    R = {k: [0, 0] for k in ("lines", "hashes", "numbers", "sidelines", "pops", "cue")}
    R.update({k: [0, 0, 0] for k in ("men", "ball")})
    R["field"] = [0, 0]
    still, rocks, others, hookoff, hookn = 0, 0, 0, 0, 0
    notes = []
    last = {}
    for t in range(1, len(fr)):
        f0, f1 = fr[t - 1], fr[t]
        if f0["h"]["flip"] != f1["h"]["flip"]:
            continue
        d, n, tot = best_shift(f0["fl"], f1["fl"])
        R["field"][1] += 1
        if d is None or n < tot * 0.5:
            continue
        R["field"][0] += 1
        dx, dy = d
        for key, pts0, pts1, dd in (("lines", [(y,) for y in f0["yl"]], [(y,) for y in f1["yl"]], (dy,)),
                                    ("hashes", f0["ha"], f1["ha"], d), ("numbers", f0["nu"], f1["nu"], d),
                                    ("sidelines", [(x,) for x in f0["sl"]], [(x,) for x in f1["sl"]], (dx,))):
            for e in match(pts0, pts1, dd):
                R[key][0] += 1
                if any(e):
                    R[key][1] += 1
                    if detail:
                        notes.append(f"  t{t} {key}: stepped {e} off the field's {d}")
        if f1["h"]["flip"]:                      # the field's shift on the turned screen
            d = (-dx, -dy)
            dx, dy = d
        # The men: against the field, their own world motion. Their screen
        # place is the hook's (what draw() used), checked against the shadow
        # in the pixels wherever a man stands clear (`hook` below); not across
        # a shake (it moves the finished picture, not the hook's numbers).
        moving = False
        shake = f0["h"]["shake"] or f1["h"]["shake"]
        for i in range(N):
            m0, m1 = f0["men"][i], f1["men"][i]
            if m0["x"] != m1["x"] or m0["y"] != m1["y"]:
                moving = True
            s1 = f1["shadow"][i]
            if s1:
                hookn += 1
                if (s1[0] != m1["sx"] or s1[1] != m1["sy"]) and not f1["h"]["shake"]:
                    hookoff += 1
            if shake or not all(0 <= m[k] < 128 for m in (m0, m1) for k in ("sx", "sy")):
                continue
            rel = (m1["sx"] - m0["sx"] - dx, m1["sy"] - m0["sy"] - dy)
            w = (m1["wx"] - m0["wx"], m1["wu"] - m0["wu"])
            real = ((m1["x"] - m0["x"]) * K, -(m1["y"] - m0["y"]) * K)
            R["men"][0] += 1
            if rel != w:
                R["men"][1] += 1
            if abs(rel[0] - real[0]) >= 1 or abs(rel[1] - real[1]) >= 1:
                R["men"][2] += 1
                if detail:
                    notes.append(f"  t{t} man {i}: moved {rel} on the field, really ({real[0]:.2f}, {real[1]:.2f})")
        B0, B1 = f0["ball"], f1["ball"]
        if B0["state"] in (1, 2) and B1["state"] in (1, 2) and not shake                 and all(0 <= B[k] < 128 for B in (B0, B1) for k in ("sx", "sy")):
            rel = (B1["sx"] - B0["sx"] - dx, B1["sy"] - B0["sy"] - dy)
            w = (B1["wx"] - B0["wx"], B1["wu"] - B0["wu"])
            real = ((B1["x"] - B0["x"]) * K, -(B1["y"] - B0["y"]) * K)
            R["ball"][0] += 1
            R["ball"][1] += rel != w
            R["ball"][2] += abs(rel[0] - real[0]) >= 1 or abs(rel[1] - real[1]) >= 1
        b1 = f1["bshadow"]
        if b1:
            hookn += 1
            hookoff += b1 != (B1["sx"], B1["sy"]) and not f1["h"]["shake"]
        hm = f1["h"]["human"]
        if hm >= 0 and f0["cue"] and f1["cue"] and f0["shadow"][hm] and f1["shadow"][hm]:
            R["cue"][0] += 1
            c = (f1["cue"][0] - f0["cue"][0], f1["cue"][1] - f0["cue"][1])
            s = (f1["shadow"][hm][0] - f0["shadow"][hm][0], f1["shadow"][hm][1] - f0["shadow"][hm][1])
            R["cue"][1] += c != s
        if not f0["h"]["shake"] and not f1["h"]["shake"]:
            R["pops"][0] += 1
            if (f1["h"]["popdx"], f1["h"]["popdy"]) != d:
                R["pops"][1] += 1
                if detail:
                    notes.append(f"  t{t} pops: scrolled ({f1['h']['popdx']}, {f1['h']['popdy']}), the field {d}")
        if not moving and d != (0, 0):
            still += 1
        # Rocks on the screen: the carrier's, and every other man's on the screen.
        c = f1["h"]["carrier"]
        for i in range(N):
            m0, m1 = f0["men"][i], f1["men"][i]
            if shake or not all(0 <= m[k] < 128 for m in (m0, m1) for k in ("sx", "sy")):
                continue
            car = i == c and f0["h"]["carrier"] == c
            s0, s1 = (m0["sx"], m0["sy"]), (m1["sx"], m1["sy"])
            for ax, (k, sgn) in enumerate((("x", 1), ("y", -1))):
                st = s1[ax] - s0[ax]
                run = (m1[k] - m0[k]) * sgn
                if st == d[ax]:
                    continue        # he rode the whole picture (the camera's kick, a pan): not his rock
                prev = last.get((i, ax))
                if st and prev and prev[0] * st < 0 and t - prev[1] <= 2 and prev[2] * run >= 0:
                    if car:
                        rocks += 1
                    else:
                        others += 1
                    if detail:
                        notes.append(f"  t{t} {'carrier' if car else 'man'} {i}: rocked {'xy'[ax]} {prev[0]:+d} then {st:+d}")
                if st:
                    last[(i, ax)] = (st, t, run)
    return len(fr), R, still, (rocks, others), (hookoff, hookn), notes


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    detail = "--detail" in sys.argv
    d = Path(args[0] if args else "out/jitter")
    tracks = sorted(d.glob("*.trk"))
    if not tracks:
        raise SystemExit(f"no .trk files in {d}: run tools/scripts/jitter.txt first")
    cols = ("lines", "hashes", "numbers", "sidelines", "pops", "cue")
    print("mismatches / steps compared (field layers: a step unlike the flecks'; men and ball: exact / visible)")
    print(f"{'track':8} {'frames':>6} " + " ".join(f"{c:>10}" for c in cols) + f" {'men':>14} {'ball':>11} {'still':>6} {'rocks':>6}")
    total = None
    for p in tracks:
        n, R, still, rocks, hookoff, notes = analyse(p, detail)
        row = [n] + [R[c] for c in cols] + [R["men"], R["ball"], still, list(rocks)]
        print(f"{p.stem:8} {n:6d} " + " ".join(f"{R[c][1]:>4}/{R[c][0]:<5}" for c in cols)
              + f" {R['men'][1]:>3}/{R['men'][2]:>3}/{R['men'][0]:<6} {R['ball'][1]:>2}/{R['ball'][2]:>2}/{R['ball'][0]:<5}"
              + f" {still:6d} {rocks[0]:>3}/{rocks[1]:<5}" + (f"  (field found {R['field'][0]}/{R['field'][1]}; hook off the pixels {hookoff[0]}/{hookoff[1]})"))
        if total is None:
            total = [0] * len(row)
            total = [[0] * len(r) if isinstance(r, list) else 0 for r in row]
        for i, r in enumerate(row):
            if isinstance(r, list):
                total[i] = [a + b for a, b in zip(total[i], r)]
            else:
                total[i] += r
        for s in notes:
            print(s)
    T = dict(zip(["n"] + list(cols) + ["men", "ball", "still", "rocks"], total))
    print(f"{'all':8} {T['n']:6d} " + " ".join(f"{T[c][1]:>4}/{T[c][0]:<5}" for c in cols)
          + f" {T['men'][1]:>3}/{T['men'][2]:>3}/{T['men'][0]:<6} {T['ball'][1]:>2}/{T['ball'][2]:>2}/{T['ball'][0]:<5}"
          + f" {T['still']:6d} {T['rocks'][0]:>3}/{T['rocks'][1]:<5}")


if __name__ == "__main__":
    main()
