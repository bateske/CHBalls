"""pieces: the solids that stand in more than one picture (solid.py traces
them): the table football man on his rod, an air hockey mallet and its puck.

    import pieces as Q
    man = Q.man()                                   # upright, looking at us; his rod runs along x through (0, 0, 0)
    s = S.trace(R.U(man, Q.rod()), cam)
    Q.paint(a, s, *Q.MAN)                           # each of his materials on its own ramp
    Q.kit(a, s)                                     # what was painted on him

One unit of the man's is half his chest's width and a bit; his soles are at
y = -2.46, the top of his cap at 2.2. The pictures that use him bring skin,
skin0 and lilac among their own colours.
"""
from __future__ import annotations

import numpy as np

import light as L  # noqa: F401
import props as P
import solid as S
import toon as T
from artkit import render3d as R

SKIN, HAIR, SHIRT, SHORTS, SOCK, BOOT, SOLE, ROD, RUBBER, DISC, GOLD, BUSH = range(12)
MAN = (SKIN, HAIR, SHIRT, SHORTS, SOCK, BOOT, SOLE, RUBBER)
PAINT = {SKIN: (["plum", "skin0", "skin", "cream"], [-0.42, 0.24, 0.965]),
         HAIR: (["black", "night", "plum", "violet"], [0.12, 0.62, 0.93]),
         SHIRT: (["night", "plum", "hot", "cream"], [-0.50, 0.04, 0.975]),
         SHORTS: (["night", "plum", "violet", "lilac"], [-0.60, -0.16, 0.66]),
         SOCK: (["night", "plum", "hot"], [-0.50, 0.04]),
         BOOT: (["black", "night", "plum", "violet"], [-0.20, 0.30, 0.84]),
         SOLE: (["plum", "violet", "lilac", "cream"], [-0.40, -0.10, 0.25]),
         RUBBER: (["black", "night", "plum", "violet"], [-0.05, 0.50, 0.90]),
         DISC: (["black", "night", "plum", "violet"], [-0.10, 0.52, 0.93]),
         BUSH: (["black", "plum", "violet"], [-0.30, 0.55]),
         GOLD: (["plum", "gold", "cream"], [-0.20, 0.96])}
NECK = (0, 0.98, 0.0)                               # what his head nods on
NINE = [".###.", "##.##", "##.##", ".####", "...##", "##.##", ".###."]


def man(swing=0.0, nod=0.0):
    """Moulded in one piece: shoulders, arms at his sides, one leg for two, a
    block of a boot. swing: turned about his rod (degrees); nod: his head
    against that."""
    p = R.prim
    chest = R.SU(R.xf(p(R.box((0.60, 0.62, 0.34), 0.20), SHIRT), (0, 0.12, 0)), R.xf(p(R.box((0.74, 0.26, 0.36), 0.20), SHIRT), (0, 0.56, 0)), 0.15)
    arms = []
    for s in (-1, 1):
        arms += [p(R.capsule((s * 0.77, 0.58, 0), (s * 0.79, 0.20, 0.02), 0.23), SHIRT), p(R.capsule((s * 0.79, 0.20, 0.02), (s * 0.70, -0.44, 0.05), 0.17), SKIN),
                 R.xf(p(R.sphere(0.21), SKIN), (s * 0.69, -0.54, 0.07))]                    # fists, on his hips' seams
    neck = R.xf(p(R.cylinder(0.24, 0.2), SKIN), (0, 0.92, 0))
    head = R.SU(R.xf(p(R.sphere(0.60), SKIN), (0, 0.50, 0.02)), R.xf(p(R.sphere(0.44), SKIN), (0, 0.24, 0.12)), 0.12)
    cap = R.Inter(R.xf(p(R.sphere(0.68), HAIR), (0, 0.56, -0.04)), p(lambda q: (0.84 - 1.10 * np.clip(0.34 - q[:, 2], 0, 0.95) - q[:, 1]) * 0.68, HAIR))
    ears = [R.xf(p(R.sphere(0.14), SKIN), (s * 0.60, 0.40, 0.0)) for s in (-1, 1)]
    nose = R.xf(p(R.sphere(0.11), SKIN), (0, 0.38, 0.62))
    top = R.xf(R.U(head, cap, *ears, nose), NECK, R.rot_x(nod))
    shorts = R.xf(p(R.box((0.63, 0.34, 0.39), 0.12), SHORTS), (0, -0.70, 0))
    legs = R.xf(p(R.box((0.50, 0.50, 0.27), 0.12), SKIN), (0, -1.30, 0))
    socks = R.xf(p(R.box((0.50, 0.34, 0.31), 0.10), SOCK), (0, -1.74, 0))
    boot = R.xf(p(R.box((0.48, 0.25, 0.62), 0.12), BOOT), (0, -2.10, 0.26))
    sole = R.xf(p(R.box((0.50, 0.09, 0.65), 0.04), SOLE), (0, -2.37, 0.26))
    return R.xf(R.U(chest, *arms, neck, top, shorts, legs, socks, boot, sole), (0, 0, 0), R.rot_x(swing))


def rod(half=5.4, stops=((-1.5, 0.40, 0.20), (1.5, 0.40, 0.20)), ends=()):
    """Steel through his chest; stops: (where, radius, half its length),
    rubber rings; ends: the same, the bushings it runs in."""
    ax = R.rot_z(90)
    turned = lambda r, h, x, m, rr=0.06: R.xf(R.prim(R.cylinder(r, h, rr), m), (x, 0, 0), ax)
    return R.U(turned(0.17, half, 0, ROD, 0), *(turned(r, h, x, RUBBER, min(0.14, h * 0.8)) for x, r, h in stops), *(turned(r, h, x, BUSH) for x, r, h in ends))


def mallet(m, r, grip=0.50, top=None):
    """Turned plastic: a dish with a lip, a waist, a round grip (its own
    material `top`, where a line has to go round it)."""
    side = [(0, 0), (1.0, 0), (1.02, 0.10), (0.96, 0.20), (0.86, 0.22), (0.80, 0.14), (0.50, 0.16), (0.42, 0.30), (0.40, 0.46), (0, 0.46)]
    f = R.lathe([(x * r, y * r) for x, y in side])
    return R.U(R.prim(f, m), R.xf(R.prim(R.sphere(grip * r), m if top is None else top), (0, (0.30 + grip) * r, 0)))


def puck(r=0.22, h=0.05, disc=DISC, gold=GOLD):
    top = R.xf(R.prim(R.cylinder(r * 0.80, 0.008), gold), (0, 2 * h, 0))
    dent = R.xf(R.prim(R.cylinder(r * 0.60, 0.02), disc), (0, 2 * h, 0))
    knob = R.xf(R.prim(R.cylinder(r * 0.34, 0.012), gold), (0, 2 * h, 0))
    return R.U(R.xf(R.prim(R.cylinder(r, h, 0.02), disc), (0, h, 0)), top, dent, knob)


# ---- the brush ----------------------------------------------------------------------

def paint(a, s, *kinds, soft=0.10, lift=0.0):
    """Each material on its own ramp. lift: extra light per pixel, or one number."""
    for k in kinds:
        a.tone(s.where(k), s.v + lift, *PAINT[k], soft, least=2)


def steel(a, s):
    """The rod: chrome, a bright top, the dark hall in it, the floor's light below."""
    m, u = s.where(ROD), -s.n[..., 1]
    a.put(m, "violet")
    for c, lo, hi in (("cream", 0.42, 0.90), ("lilac", 0.12, 0.42), ("night", -0.45, -0.10), ("violet", -0.80, -0.45), ("plum", -1.1, -0.80), ("lilac", 0.90, 1.1)):
        a.put(m & (u >= lo) & (u < hi), c)


def kit(a, s, swing=0.0, at=(0, 0, 0), k=1.0, number=NINE):
    """What was painted on him: the collar, the shirt's number, the socks'
    hoops, the part between the legs. at, k: where he stands and his size."""
    q = (s.p - np.asarray(at, float)) / k @ R.rot_x(swing)            # his own frame: x across, y up, z ahead
    x, y, z = q[..., 0], q[..., 1], q[..., 2]
    shirt = s.where(SHIRT)
    a.tone(shirt & (y > 0.80) & (np.abs(x) < 0.42), s.v, *P.WHITE, 0.0)
    i, j = np.floor((x + 0.33) / 0.13).astype(int), np.floor((0.54 - y) / 0.112).astype(int)
    on = shirt & (z > 0.05) & (i >= 0) & (i < 5) & (j >= 0) & (j < 7)
    if number:
        g = np.array([[c == "#" for c in r] for r in number])
        a.tone(on & g[np.clip(j, 0, 6), np.clip(i, 0, 4)], s.v, *P.WHITE, 0.0)
    a.tone(s.where(SOCK) & (np.abs(y + 1.60) < 0.07), s.v, *P.WHITE, 0.0)
    a.put(s.where(SKIN) & (y < -0.9) & (y > -1.5) & (np.abs(x) < 0.035) & (z > 0.1), "skin0")
    a.put(s.where(SHORTS) & (y < -0.72) & (np.abs(x) < 0.03) & (z > 0.1), "plum")


def on_head(cam, swing=0.0, nod=0.0, at=(0, 0, 0), k=1.0):
    """A function: a point of his head's own frame -> the pixel it is at."""
    M, H = R.rot_x(swing), R.rot_x(nod)
    return lambda *p: tuple(int(round(v)) for v in cam.project(np.asarray(at, float) + k * (M @ (np.array(NECK) + H @ np.array(p)))))
