"""Author and bake Golf's SD courses; the handheld only loads finished holes.

All world measurements are decimetres. A hole occupies one 512-byte sector:
the first 352 bytes encode Course.h's Hole explicitly in little-endian order,
followed by 160 reserved zero bytes. No Python/native struct dump is used.
Wind fields are zero in the file and are replaced by the runtime round seed.

build_courses() is the asset packer's API. Each result has name, skyId,
palette (SURF_DK, SURF, SURF_LT, PLUM, NIGHT, RGB444), pars, and holes.
The original eighteen definitions and integer geometry remain unchanged.
The other courses are individual authored layouts, not shuffled originals.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass, field
from math import isqrt
from pathlib import Path
import struct

HOLES, MAX_BUNKERS, MAX_WATER, MAX_TREES = 18, 5, 3, 44
HOLE_BYTES, SECTOR_BYTES = 352, 512
TEE, FAIRWAY, ROUGH, SAND, WATER, WOODS, GREEN, OUTSIDE = range(8)
NONE, POND_L, POND_R, FRONT, CREEK, ISLAND = range(6)
GL, GR, GF, FL, FR = 1, 2, 4, 8, 16

# par, length/20dm, bend/20dm, bendAt/256, end/20dm, fairway/2dm,
# water type, bunker bitmask, green radius=(90+10*n)dm, slope=(dir*4+strength).
NEON = [
    (4,174,2,150,12,80,NONE,GL|FR,4,9),
    (3,75,0,128,2,70,FRONT,GR,3,22),
    (5,238,-3,130,-24,85,CREEK,GL|GR|FL,4,1),
    (4,187,0,128,3,80,POND_R,GL|GF,3,26),
    (4,160,0,165,-30,75,NONE,GR|FR,3,13),
    (3,89,0,128,-3,70,NONE,GL|GR|GF,4,6),
    (5,249,14,120,-4,85,POND_L,GR|GF|FR,4,29),
    (4,201,0,128,0,65,NONE,GL|GR|FL|FR,3,18),
    (4,181,1,150,16,80,FRONT,GL,4,9),
    (4,169,-2,150,-14,85,NONE,GR|FL,4,2),
    (5,229,0,128,4,90,CREEK,GL|GR,5,21),
    (3,64,0,128,1,70,NONE,GL|GR|GF,1,15),
    (4,194,2,140,18,80,POND_L,GR,4,25),
    (4,151,0,128,-4,75,POND_R,GF|GL,3,5),
    (5,255,-4,140,26,85,NONE,FL|GR|GF,5,17),
    (4,183,0,128,-2,80,CREEK,GL|GR,4,10),
    (3,80,0,128,0,70,ISLAND,0,4,1),
    (4,206,-2,145,-20,80,POND_L,GR|GF|FR,5,30),
]

# A forgiving resort front nine, then a shoreline back nine. Generous greens
# and open rough leave room to recover; water makes club choice matter.
COAST = [
    (4,157,2,140,10,96,NONE,GR,6,9),        # Welcome Bay
    (3,68,0,128,-3,82,POND_L,GR,5,1),      # Tide Pool
    (5,226,-4,126,-19,100,POND_R,GL|FR,6,21), # Longshore
    (4,174,8,138,0,92,POND_L,GR|GF,5,25),  # Sandbar
    (4,166,-6,154,-25,94,NONE,GL|FR,5,13), # Sea Glass
    (3,78,0,128,4,85,FRONT,GL,6,5),        # Blue Crossing
    (5,242,9,116,25,96,CREEK,GR|FL,6,29),  # Estuary
    (4,183,0,140,-12,90,POND_R,GL|GF,5,17),# The Narrows
    (4,171,-3,150,20,94,ISLAND,0,7,9),     # Harbour Light
    (4,177,6,135,23,92,POND_L,GR|FL,5,1),  # Salt Wind
    (5,233,-9,121,-30,98,POND_R,GL|GF,6,21),# Breakwater
    (3,85,0,128,-5,80,FRONT,GR,5,13),      # Gull Rock
    (4,194,-7,143,11,88,CREEK,GL|FR,6,25), # Tidal Reach
    (4,161,3,164,29,92,NONE,GL|GR|GF,4,5), # Shell Beach
    (5,252,12,130,-12,94,POND_L,GR|FL,6,17),# Ocean Drive
    (4,180,-3,134,-21,90,POND_R,GL,5,9),   # Glasswater
    (3,73,0,128,2,83,ISLAND,0,6,1),        # Lighthouse
    (4,201,8,142,30,96,FRONT,GL|GR,7,29), # Sunset Pier
]

# Tight woodland doglegs reward positioning. Larger approaches on the long
# holes balance the reduced landing widths; the short twelfth is a precision
# shot rather than another maximum-power carry.
ALPINE = [
    (4,169,-2,145,-17,78,NONE,GR|FL,4,1),
    (3,77,0,128,4,72,NONE,GL|GR,4,14),
    (5,235,9,128,30,82,CREEK,GL|FR,5,9),
    (4,187,-8,139,-29,74,NONE,GR|GF,4,26),
    (4,158,2,166,31,75,POND_L,GL|FR,4,17),
    (3,92,0,128,-5,70,FRONT,GR,5,5),
    (5,247,-11,119,12,84,NONE,GL|GR|FL,5,29),
    (4,198,5,142,25,72,POND_R,GL|GF,4,18),
    (4,179,-5,155,-28,78,NONE,GR|FR,5,9),
    (4,175,6,140,28,76,NONE,GL|FL,4,2),
    (5,231,-8,130,-29,85,CREEK,GR|FR,5,21),
    (3,66,0,128,-2,72,NONE,GL|GR|GF,3,15),
    (4,190,5,139,-16,76,POND_L,GR|GF,4,25),
    (4,156,-1,160,-30,74,NONE,GL|FR,4,5),
    (5,253,8,132,31,84,NONE,GL|GR|FL|FR,6,17),
    (4,184,-6,138,-23,78,CREEK,GL|GR,5,10),
    (3,83,0,128,3,72,POND_R,GL|GF,4,1),
    (4,207,-3,148,28,82,NONE,GR|GF|FL,6,30),
]

# Wide dry landing areas, imposing cross hazards and more sand. Sparse trees
# expose the volcanic skyline; greens stay generous around mandatory carries.
EMBER = [
    (4,173,4,142,18,91,NONE,GL|FR,5,9),
    (3,81,0,128,-3,80,NONE,GL|GR|GF,5,21),
    (5,244,-6,127,-26,95,CREEK,GR|FL|FR,6,1),
    (4,188,0,139,9,84,POND_R,GL|GR|GF,5,25),
    (4,165,4,158,-24,87,NONE,GR|FL|FR,5,13),
    (3,72,0,128,5,80,ISLAND,0,6,5),
    (5,251,13,119,-8,95,POND_L,GL|GR|FR,6,29),
    (4,200,-4,142,-23,82,NONE,GL|GR|FL|FR,5,17),
    (4,183,6,150,27,89,FRONT,GL|GR,6,9),
    (4,176,-5,151,-27,90,NONE,GR|FL,5,1),
    (5,236,5,126,19,96,CREEK,GL|GR|GF,6,21),
    (3,88,0,128,-4,78,FRONT,GR,6,13),
    (4,197,7,137,-15,86,POND_L,GR|GF|FR,5,25),
    (4,157,-2,161,-22,87,NONE,GL|GR|GF,4,5),
    (5,255,-7,134,25,96,NONE,GL|GR|FL|FR,6,17),
    (4,187,5,140,24,89,CREEK,GL|GR,6,9),
    (3,76,0,128,0,82,ISLAND,0,6,1),
    (4,211,-8,143,-31,94,FRONT,GR|FL|FR,7,29),
]

COURSES = [
    dict(name="NEON LINKS", skyId=0, palette=[0x162,0x3B3,0x9E4,0x625,0x213],
         defs=NEON, rough=160, trees=1, seed=0),
    dict(name="CORAL COAST", skyId=1, palette=[0x175,0x398,0x6DB,0x936,0x224],
         defs=COAST, rough=205, trees=2, seed=0xBADC0A57),
    dict(name="ALPINE RIDGE", skyId=2, palette=[0x245,0x487,0x8BA,0x537,0x123],
         defs=ALPINE, rough=150, trees=1, seed=0xA1719E),
    dict(name="EMBER DUNES", skyId=3, palette=[0x531,0x863,0xCB6,0x823,0x212],
         defs=EMBER, rough=190, trees=3, seed=0xE8BE2),
]

SIN_Q = [0,402,804,1205,1606,2006,2404,2801,3196,3590,3981,4370,4756,5139,
         5520,5897,6270,6639,7005,7366,7723,8076,8423,8765,9102,9434,9760,
         10080,10394,10702,11003,11297,11585,11866,12140,12406,12665,12916,
         13160,13395,13623,13842,14053,14256,14449,14635,14811,14978,15137,
         15286,15426,15557,15679,15791,15893,15986,16069,16143,16207,16261,
         16305,16340,16364,16379,16384]


def div(n, d):
    """C++ signed integer division truncates toward zero."""
    return (abs(n) // abs(d)) * (-1 if (n < 0) != (d < 0) else 1)


def sin16(a):
    a &= 65535
    q, r = a >> 14, a & 16383
    if q & 1:
        r = 16384-r
    i, f = r >> 8, r & 255
    v = 16384 if i >= 64 else SIN_Q[i] + ((SIN_Q[i+1]-SIN_Q[i])*f >> 8)
    return -v if q & 2 else v


class RNG:
    def __init__(self, seed):
        self.state = seed & 0xFFFFFFFF

    def next(self, n):
        self.state = (self.state*1103515245 + 12345) & 0xFFFFFFFF
        return (self.state >> 16) % n


@dataclass
class Hole:
    index: int = 0
    par: int = 4
    px: list = field(default_factory=lambda: [0,0,0])
    py: list = field(default_factory=lambda: [0,0,0])
    seg: list = field(default_factory=lambda: [0,0])
    length: int = 0
    fw: int = 0
    rough: int = 160
    fw_from: int = 0
    gr: int = 0
    cup_x: int = 0
    cup_y: int = 0
    slope_x: int = 0
    slope_y: int = 0
    wind_dir: int = 0
    wind_mph: int = 0
    bunk: list = field(default_factory=list)
    water: list = field(default_factory=list)
    trees: list = field(default_factory=list)


def path_point(h, s, lat):
    i = int(s > h.seg[0])
    if i:
        s -= h.seg[0]
    dx, dy = h.px[i+1]-h.px[i], h.py[i+1]-h.py[i]
    return (h.px[i] + div(dx*s+dy*lat, h.seg[i]),
            h.py[i] + div(dy*s-dx*lat, h.seg[i]))


def path_dist(h, x, y):
    best, along, base = 2**31-1, 0, 0
    for i in range(2):
        ax, ay, length = h.px[i], h.py[i], h.seg[i]
        dx, dy = h.px[i+1]-ax, h.py[i+1]-ay
        t = max(0, min(length, div((x-ax)*dx+(y-ay)*dy, length)))
        qx, qy = x-(ax+div(dx*t,length)), y-(ay+div(dy*t,length))
        dist = isqrt(qx*qx+qy*qy)
        if dist < best:
            best, along = dist, base+t
        base += length
    return best, along


def in_circle(c, x, y):
    return (x-c[0])**2 + (y-c[1])**2 < c[2]**2


def terrain(h, x, y):
    if in_circle((h.px[2],h.py[2],h.gr),x,y):
        return GREEN
    if any(in_circle(c,x,y) for c in h.water):
        return WATER
    if any(in_circle(c,x,y) for c in h.bunk):
        return SAND
    if abs(x-h.px[0]) <= 45 and abs(y-h.py[0]) <= 35:
        return TEE
    if in_circle((h.px[2],h.py[2],h.gr+28),x,y):
        return FAIRWAY
    d, s = path_dist(h,x,y)
    if d <= h.fw and s >= h.fw_from:
        return FAIRWAY
    if d <= h.fw+h.rough:
        return ROUGH
    return WOODS if d <= h.fw+h.rough+260 else OUTSIDE


WATER_FEAT = [(21,60,25,120),(5,60,25,120),(0,-40,0,85),(0,-30,-47,65),
              (0,-30,47,65),(3,-12,-67,78),(3,0,0,78),(3,12,67,78),
              (0,-37,0,95),(10,5,37,90),(26,5,37,90)]
WATER_AT = [0,0,1,2,5,8,11]
BUNKER_FEAT = [(26,-10,21,48),(10,-10,21,48),(0,-23,19,42),
               (21,115,-10,60),(5,115,-10,60)]


def make_hole(course_id, index, wind_seed=None):
    c = COURSES[course_id]
    par, length, bend, bend_at, end, fw, water, bunkers, green, slope = c["defs"][index]
    h = Hole(index=index, par=par, fw=fw*2, rough=c["rough"], gr=90+10*green)
    length *= 20
    h.px[1], h.py[1] = bend*20, length*bend_at//256
    h.seg[0] = isqrt(h.px[1]**2+h.py[1]**2)
    dx = end*20-h.px[1]
    rem = max(length-h.seg[0], abs(dx)+100)
    h.px[2], h.py[2] = end*20, h.py[1]+isqrt(rem*rem-dx*dx)
    h.seg[1] = isqrt(dx*dx+(h.py[2]-h.py[1])**2)
    h.length = sum(h.seg)
    h.fw_from = h.length-h.gr-220 if par == 3 else 1150
    rng = RNG(0x9E3779B9 ^ (index*7919+17) ^ c["seed"])
    angle, radius = rng.next(65536), h.gr*(20+rng.next(36))//100
    h.cup_x = h.px[2] + (sin16(angle+16384)*radius >> 14)
    h.cup_y = h.py[2] + (sin16(angle)*radius >> 14)
    angle, magnitude = (slope >> 2)*8192, (slope & 3)*12
    h.slope_x, h.slope_y = sin16(angle+16384)*magnitude >> 14, sin16(angle)*magnitude >> 14
    sb = [h.length-h.gr, h.length//2 if par == 3 else 2200, h.length,
          h.length*150//256 if par == 5 else h.length-h.gr-620]
    lb = [0,h.fw,h.gr]

    def feature(f):
        mode, s2, lat2, radius = f
        lat = lb[(mode >> 2) & 3] + lat2*2
        x, y = path_point(h,sb[mode & 3]+s2*2,-lat if mode & 16 else lat)
        return (x,y,radius)

    h.water = [feature(f) for f in WATER_FEAT[WATER_AT[water]:WATER_AT[water+1]]]
    h.bunk = [feature(f) for i,f in enumerate(BUNKER_FEAT) if bunkers >> i & 1]

    def tree(s, lat):
        if len(h.trees) >= MAX_TREES:
            return
        x, y = path_point(h,s,lat)
        if terrain(h,x,y) not in (ROUGH,WOODS):
            return
        height = 110+rng.next(90)
        h.trees.append((x,y,height,height//3))

    cross = h.px[1]*(h.py[2]-h.py[1])-h.py[1]*(h.px[2]-h.px[1])
    if abs(cross) > 300000:
        side = -1 if cross > 0 else 1
        for k in range(4):
            tree(h.seg[0]-260+k*120,side*(h.fw+50+rng.next(110)))
    s = 260+rng.next(120)
    while s < h.length+h.gr+120:
        tree(s,-(h.fw+h.rough-50+rng.next(150)))
        s_right = s+rng.next(100)
        tree(s_right,h.fw+h.rough-50+rng.next(150))
        s += 250+rng.next(140)
    # Keep authored strategic dogleg trees. Thin only the background rows.
    if c["trees"] > 1:
        h.trees = [t for i,t in enumerate(h.trees) if i < 4 or i % c["trees"] == 0]
    if wind_seed is not None:
        rng = RNG(wind_seed*2654435761+index*977+1)
        h.wind_mph, h.wind_dir = rng.next(15), rng.next(65536)
    return h


def encode_hole(h):
    """Stable v1 sector format; offsets are asserted against C++ in Course.h."""
    out = bytearray(struct.pack("<BB15hbbH4B",h.index,h.par,*h.px,*h.py,*h.seg,
        h.length,h.fw,h.rough,h.fw_from,h.gr,h.cup_x,h.cup_y,h.slope_x,h.slope_y,
        h.wind_dir,h.wind_mph,len(h.bunk),len(h.water),len(h.trees)))
    for circles, count in ((h.bunk,MAX_BUNKERS),(h.water,MAX_WATER)):
        for i in range(count):
            out += struct.pack("<3h",*(circles[i] if i < len(circles) else (0,0,0)))
    for i in range(MAX_TREES):
        out += struct.pack("<hhBB",*(h.trees[i] if i < len(h.trees) else (0,0,0,0)))
    assert len(out) == HOLE_BYTES
    return bytes(out).ljust(SECTOR_BYTES,b"\0")


def build_courses():
    return [dict(name=c["name"],skyId=c["skyId"],palette=list(c["palette"]),
                 pars=[d[0] for d in c["defs"]],
                 holes=[encode_hole(make_hole(ci,i)) for i in range(HOLES)])
            for ci,c in enumerate(COURSES)]


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out",type=Path,help="write concatenated hole sectors (test fixture)")
    args = ap.parse_args()
    courses = build_courses()
    if args.out:
        args.out.parent.mkdir(parents=True,exist_ok=True)
        args.out.write_bytes(b"".join(h for c in courses for h in c["holes"]))
    for c in courses:
        print(f'{c["name"]:15s}  18 holes  par {sum(c["pars"])}  {len(c["holes"])*512:,} bytes')
