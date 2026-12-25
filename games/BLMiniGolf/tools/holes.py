"""BLMiniGolf's course: the holes drawn as text, packed into Holes.cpp.

    python tools/holes.py          (from the game's folder; rewrites Holes.cpp)

Each hole is a grid of 256 mm tiles, the top line north. Walls are not
drawn: the game puts one wherever two tiles do not join (floor against the
void, a plateau against the flat, the side of a ramp).

    .  void (outside the course)      _  flat green
    :  sand (slows the ball)          ~  water (a stroke penalty)
    ^  plateau (raised)               > < A V  a ramp rising east/west/north/south
    /  \\  a corner cut at 45 degrees (which corner: the side with the void)
    T  the tee (flat)                 O  the cup (flat)   Q  the cup on a plateau

Obstacles, in tiles (fractions allowed), angles in degrees (0 = east, 90 = north):
    wall(x0, y0, x1, y1)                 a thin divider
    mill(cx, cy, arm, speed, blades)     the windmill's blades (speed: degrees a tick, - = clockwise)
    bumper(x0, y0, x1, y1, period)       a neon ball sliding to and fro (period in ticks; 0 = a fixed post)
    tunnel(ex, ey, ox, oy, dir)          in at (ex, ey), out at (ox, oy) heading dir
    boost(x, y, dir, strength)           a speed pad

The packed hole: w | h << 4, par | obstacles << 4, tee x, y and cup x, y in
eighths of a tile, the tiles two to a byte (row by row from the south, low
nibble first), then six bytes per obstacle.
"""
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent / "Holes.cpp"

VOID, FLAT, SAND, WATER, MESA, RAMP_E, RAMP_N, RAMP_W, RAMP_S, CUT_NE, CUT_NW, CUT_SW, CUT_SE = range(13)
CHARS = {".": VOID, "_": FLAT, ":": SAND, "~": WATER, "^": MESA, ">": RAMP_E, "A": RAMP_N, "<": RAMP_W,
         "V": RAMP_S, "T": FLAT, "O": FLAT, "Q": MESA, "t": MESA}


def deg(d):
    return round(d / 360 * 256) & 255


def e8(v):
    n = round(v * 8)
    assert 0 <= n <= 255, v
    return n


def wall(x0, y0, x1, y1):
    return [1, e8(x0), e8(y0), e8(x1), e8(y1), 0]


def mill(cx, cy, arm, speed, blades=4):
    return [2, e8(cx), e8(cy), e8(arm), round(speed * 65536 / 360 / 16) & 255, blades]


def bumper(x0, y0, x1, y1, period=0):
    return [3, e8(x0), e8(y0), e8(x1), e8(y1), period // 8]


def tunnel(ex, ey, ox, oy, d):
    return [4, e8(ex), e8(ey), e8(ox), e8(oy), deg(d)]


def boost(x, y, d, strength=100):
    return [5, e8(x), e8(y), deg(d), strength, 0]


HOLES = [
    dict(name="FIRST TEE", par=2, art=r"""
___
_O_
___
___
:__
__:
___
_T_
___
""", obs=[bumper(1.5, 4.6, 1.5, 4.6)]),

    dict(name="DOGLEG", par=2, art=r"""
/___\
____O
___/.
___..
___..
_T_..
___..
""", cup=(3.9, 5.6)),

    dict(name="THE RAMP", par=3, art=r"""
^^^^^.
^^^^Q.
^^^^^.
AA....
______
______
___::_
______
____T_
______
""", obs=[wall(3.0, 7.0, 3.0, 8.4)]),

    dict(name="WINDMILL", par=3, art=r"""
.__O__.
_______
_______
\_____/
._____.
._____.
._____.
/_____\
___T___
_______
""", obs=[mill(3.5, 4.5, 2.3, 1.5, 4)]),

    dict(name="THE CREEK", par=3, art=r"""
._____.
____O__
_______
_~~~~~~
_~~~~~~
_______
_______
._:_:_.
.____T.
._____.
"""),

    dict(name="BUMPER ALLEY", par=3, art=r"""
______
__O___
______
______
______
______
______
\____/
.____.
.__T_.
.____.
""", obs=[bumper(0.7, 7.5, 5.3, 7.5, 200), bumper(5.3, 5.0, 0.7, 5.0, 136), bumper(2.5, 8.5, 2.5, 8.5)]),

    dict(name="THE TUNNEL", par=3, art=r"""
_O_____
::_____
_______
\_____/
.......
..___..
._____.
._____.
.__T__.
._____.
""", obs=[tunnel(3.5, 4.55, 5.5, 6.4, 90), bumper(1.6, 3.5, 5.4, 3.5, 160)]),

    dict(name="SAND TRAP", par=3, art=r"""
________
_O:::___
::::____
....____
....____
....____
....__T_
....____
""", obs=[boost(5.5, 6.5, 180, 90)]),

    dict(name="VOLCANO", par=3, art=r"""
/_______\
_________
_~~_V_~~_
___^^^___
__>^Q^<__
___^^^___
_~~_A_~~_
_________
____T____
\_______/
""", obs=[bumper(4.5, 4.3, 4.5, 4.3)]),
]


def parse(h):
    rows = [r for r in h["art"].strip("\n").split("\n")]
    hgt = len(rows)
    w = max(len(r) for r in rows)
    rows = [r.ljust(w, ".") for r in rows]
    grid = [[VOID] * w for _ in range(hgt)]
    tee = cup = None

    def ch(x, y):
        if x < 0 or y < 0 or x >= w or y >= hgt:
            return "."
        return rows[hgt - 1 - y][x]

    for y in range(hgt):
        for x in range(w):
            c = ch(x, y)
            if c in "/\\":
                vN, vS, vE, vW = ch(x, y + 1) == ".", ch(x, y - 1) == ".", ch(x + 1, y) == ".", ch(x - 1, y) == "."
                if c == "/":
                    t = CUT_NW if (vN and vW) else CUT_SE if (vS and vE) else None
                else:
                    t = CUT_NE if (vN and vE) else CUT_SW if (vS and vW) else None
                assert t is not None, f"{h['name']}: can't tell the cut at {x},{y}"
                grid[y][x] = t
            else:
                grid[y][x] = CHARS[c]
            if c in "Tt":
                tee = (x + 0.5, y + 0.5)
            if c in "OQ":
                cup = (x + 0.5, y + 0.5)
    tee = h.get("tee", tee)
    cup = h.get("cup", cup)
    assert tee and cup, h["name"]
    assert w <= 14 and hgt <= 11, f"{h['name']}: {w}x{hgt} too big"
    return w, hgt, grid, tee, cup


def pack(h):
    w, hgt, grid, tee, cup = parse(h)
    obs = h.get("obs", [])
    out = [w | hgt << 4, h["par"] | len(obs) << 4, e8(tee[0]), e8(tee[1]), e8(cup[0]), e8(cup[1])]
    flat = [grid[y][x] for y in range(hgt) for x in range(w)]
    if len(flat) & 1:
        flat.append(0)
    out += [flat[i] | flat[i + 1] << 4 for i in range(0, len(flat), 2)]
    for o in obs:
        out += o
    return out


def main():
    data, lines = [], []
    for i, h in enumerate(HOLES):
        b = pack(h)
        lines.append(f"    // {i + 1}: {h['name']}, par {h['par']}\n    " + ", ".join(str(v) for v in b) + ",")
        data += b
    names = ", ".join(f'"{h["name"]}"' for h in HOLES)
    OUT.write_text(f"""// GENERATED by tools/holes.py: edit the holes there, then `python tools/holes.py`.
#include "Golf.h"

namespace golf {{

const uint8_t COURSE[] = {{
{chr(10).join(lines)}
}};
const char *const NAMES[{len(HOLES)}] = {{{names}}};

}}  // namespace golf
""", newline="\n")
    (HERE.parent / "Holes.h").write_text(f"""// GENERATED by tools/holes.py: how many holes the course has.
#pragma once
#define BLMG_NHOLES {len(HOLES)}
""", newline="\n")
    print(f"{len(HOLES)} holes, {len(data)} bytes -> {OUT.name}")


if __name__ == "__main__":
    main()
