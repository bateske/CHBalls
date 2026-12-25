"""BLFootball's players: big-helmet chibi footballers, painted as text.

A player is a POSE: two to four PARTS (a helmet seen from the front, the
back or the side; a body; small overlays such as an arm or the ball) at
signed offsets from his feet, each part maybe mirrored. Left-facing poses
are the right-facing ones mirrored at draw time (SPR_FLIP_H). Characters
are colour ROLES; the game recolours them per team with a sprite4 remap
(field::remap):

    .  transparent        k  ink outline
    H  helmet             h  helmet shade (ramp(helmet).dk)
    L  helmet light       g  glint (WHITE)
    T  helmet stripe / jersey number (trim)
    J  jersey             j  jersey shade
    S  skin               W  pants (WHITE)
    p  pants shade (CHROME)   c  facemask (CHROME)
    b  ball (ORANGE)      w  laces (WHITE)

The light comes from the upper left, so the helmets' glint is top-left
and the bodies are shaded symmetrically (a mirrored body never flickers).

    python tools/sprites.py     writes Sprites.h (the parts and the poses,
                                in flash) and docs/sprites.png (a preview)

Encoding (Sprites.h, namespace fr):
  PART_DATA  every part's sprite4 runs, concatenated (w, h, then per row a
             count and (len-1)<<4|colour bytes, colour 15 = skip)
  PART_AT    uint16 offsets into PART_DATA, by part id
  POSE       per pose: n, then n x {part | flip<<6, dx, dy}, flip as
             CHGame's (SPR_FLIP_V 1, SPR_FLIP_H 2); dx, dy from the feet
             anchor (a standing pose's 12x16 box sits at (sx-6, sy-14))
  POSE_AT    uint8 offsets into POSE, by pose id
  HANDS      by body pose: the pose of the ball he carries (CARRY_*),
             drawn after him with his remap and flip
The ball in flight is poses too (BALL_*, one part each, centred). The
two upside-down tumble frames (RECOIL_RV, FLY_RV) are their own poses,
turned 180 degrees about their own box here (every part flipped H and V),
so the renderer flips only H.
"""
from pathlib import Path

ROLE = {'.': 15, 'k': 0, 'W': 1, 'g': 1, 'w': 1, 'c': 5, 'p': 5, 'H': 6, 'h': 7, 'T': 8, 'b': 9,
        'J': 10, 'j': 11, 'S': 12, 'L': 13}
FLIP_V, FLIP_H = 1, 2


def grid(text):
    rows = text.strip('\n').split('\n')
    w = max(len(r) for r in rows)
    return [r.ljust(w, '.') for r in rows]


# ------------------------------------------------------------------ helmets (12x8)
HELM = {
    'front': """
...kkkkkk...
..kgLHTHHk..
.kgLHHTHHhk.
.kLHHHTHHHhk
.kHkcccccchk
.kHcSkSSkSck
.khkccccckhk
..kkkkkkkkk.
""",
    'back': """
...kkkkkk...
..kgLTTHHk..
.kgLHTTHHhk.
.kLHHTTHHHhk
.kHHHTTHHHhk
.kHHHTTHHhhk
.khHHTTHhhk.
..kkkkkkkk..
""",
    # Facing right: the cage at the front.
    'side': """
...kkkkk....
..kgLHHHkk..
.kgLHHHHHHk.
.kLHHHHHHHhk
.kHHHHHHkkck
.kHHkTHkSkck
.khHHHHkSSck
..kkkkkkkkk.
""",
}

# ------------------------------------------------------------------ bodies
# Shoulder pads wider than the helmet; WHITE pants with a CHROME shade,
# jersey-coloured socks, ink shoes; the number is TT.
BODY = {
    'stand_front': """
kJJJJJJJJJJk
kjJJJTTJJJjk
kSkJJTTJJkSk
kSkjJJJJjkSk
.kkkWWWWkkk.
..kWWppWWk..
..kJJkkJJk..
..kkk..kkk..
""",
    'run_front': """
kJJJJJJJJJJk
kjJJJTTJJJjk
kSkJJTTJJkSk
.kkjJJJJjkSk
..kWWWWWWkk.
..kWWpkWWk..
..kJJk.kJJk.
..kkk..kkk..
""",
    'stand_back': """
kJJJJJJJJJJk
kjJJJTTJJJjk
kSkJJTTJJkSk
kSkJJJJJJkSk
.kkkWWWWkkk.
..kWWppWWk..
..kJJkkJJk..
..kkk..kkk..
""",
    'run_back': """
kJJJJJJJJJJk
kjJJJTTJJJjk
kSkJJTTJJkSk
kSkJJJJJJkk.
.kkWWWWWWk..
..kWWkpWWk..
.kJJk.kJJk..
.kkk..kkk...
""",
    'stand_side': """
..kJJJJJJk..
..kjJJJJJk..
...kjJJSSk..
...kjJJJkk..
...kWWWWk...
...kWWpWk...
...kJJJJk...
...kkkkkkk..
""",
    'run1_side': """
..kJJJJJJk..
.kSjJJJJJk..
.kSkjJJJJSk.
..kkjJJJkSk.
..kWWWWWkk..
.kWWkkpWWk..
kJJk..kJJk..
kkk....kkkk.
""",
    'run2_side': """
..kJJJJJJk..
..kjJJJJJk..
...kjJJSSk..
...kjJJJkk..
...kWWWWk...
...kWWpWWk..
...kJJkJJk..
...kkk.kkk..
""",
    'kick': """
kJJJJJJJJJJk
kjJJJTTJJJjk
kSkJJTTJJkSk
SkkjJJJJjkkS
.kkWWWWWWkk.
..kWWkpWWk..
..kJJk.kk...
..kkk.......
""",
    # The telegraph crouch; also the three-point stance and the block.
    'load_front': """
kJJJJJJJJJJk
SkjJJTTJJjkS
kSkJJTTJJkSk
.kkWWWWWWkk.
kWWWkppkWWWk
kJJk....kJJk
kkk......kkk
""",
    # The crouch from the side (the juke's lean).
    'load_side': """
...kJJJJJJk.
..kjJJJJJJk.
.kSkjJJJJk..
.kSSkWWWWk..
..kkWWkpWWk.
..kJJk..kJJk
.kkkk...kkkk
""",
    # The dive, laid out and the belly slide (facing right).
    'fly_side': """
.kk..kkkkkk....
kWWkkJJJJJJk...
kWpWWkjJJTJJkk.
.kkkkWkjJJJkSSk
...kJJkkkkkkSSk
...kkk......kk.
""",
    # Diving away from the camera; also the flex.
    'fly_back': """
kSk........kSk
kSk........kSk
kJk........kJk
kJJk......kJJk
.kJJJJJJJJJJk.
.kjJJJTTJJJjk.
..kjJJJJJJjk..
...kWWWWWWk...
...kWWkpWWk...
...kJJk.kJJk..
....kk...kk...
""",
    # Diving at the camera: legs far (the top), arms reaching either side.
    'fly_front': """
....kk..kk....
....kJk.kJk...
....kWkkWWk...
...kWWWWWWk...
..kjJJJJJJjk..
.kJJJJTTJJJJk.
kJJJJJTTJJJJJk
kSk........kSk
kSk........kSk
kSk........kSk
kWk........kWk
.k..........k.
""",
    # Hit: arms flung, feet up.
    'recoil_back': """
Sk........kS
kSkJJJJJJkSk
.kJJJJJJJJk.
.kjJJTTJJjk.
..kjJJJJjk..
..kWWWWWWk..
.kWWk..kWWk.
.kJk....kJk.
.kk......kk.
""",
    # Hit from the side: snapped back, legs forward (facing right).
    'recoil_side': """
..........kSk
.kkk......kSk
kJJJJkkk.kSSk
kjJJJJJJJJkk.
.kjJJJJJJJk..
..kkjJJJWWWk.
....kkWWWWpWk
......kWWkkJJk
.......kk..kkk
""",
}

# ------------------------------------------------------------------ overlays (the flight ball too)
OVER = {
    'arm_up': """
kSk
kSk
kJk
.k.
""",
    'arm_fwd': """
kkkk
SSSk
kkkk
""",
    'ball_h': """
.kkkk.
kbwbbk
kbbbbk
.kkkk.
""",
    'ball_h2': """
.kkkk.
kbbbbk
kbbwbk
.kkkk.
""",
    'ball_v': """
.kk.
kbbk
kwbk
kbbk
kbbk
.kk.
""",
    # The end-on spiral's other frame: the lace round the other side.
    'ball_v2': """
.kk.
kbbk
kbwk
kbbk
kbbk
.kk.
""",
    # The target marker over a man (gold, inked; the strobe draws it solid white).
    'mark': """
kkkkkkk
kTTTTTk
.kTTTk.
..kTk..
...k...
""",
    'ball_d': """
..kk.
.kbbk
kbwbk
kbbk.
.kk..
""",
}

# ------------------------------------------------------------------ loose parts
# Drawn on their own by part id (sprite4 straight from PART_DATA, no pose: the
# pose table is at its 255-byte cap), centred by the renderer.
LOOSE = {
    # The ball near the top of its flight (nearest the camera): twice the
    # small one, drawn from 2x its scale at half that, so the swap is seamless
    # and the ball gains detail as it zooms at us. Its spiral: flipped (the
    # laces roll a pixel round); its noses darker, the same under any flip.
    'ball_big_h': """
...kkkkkk...
.kkbbbbbbkk.
khbbwbwbwbhk
khbbwwwwwbhk
khbbwbwbwbhk
khbbbbbbbbhk
.kkbbbbbbkk.
...kkkkkk...
""",
    'ball_big_v': """
..kkkk..
.khbbhk.
kbbbbbbk
kbwwwbbk
kbbwbbbk
kbwwwbbk
kbbwbbbk
kbwwwbbk
kbbbbbbk
kbbbbbbk
.khbbhk.
..kkkk..
""",
    # The pass read's DOWN key (the back is a choice too): a dark D-pad, its
    # down arm a row longer (the renderer paints it: gold when the back is
    # the pick, else flashing white and chrome).
    'dpad_down': """
.....kkkkk.....
.....kwcck.....
.....kccck.....
.....kccck.....
.....kkkkk.....
kkkkk.....kkkkk
kwcck.kkk.kwcck
kccck.kjk.kccck
kccck.kkk.kccck
kkkkk.....kkkkk
.....kkkkk.....
.....kTTTk.....
.....kTTTk.....
.....kTTTk.....
.....kkkkk.....
""",
}

PARTS = [('h:' + k, grid(v)) for k, v in HELM.items()] + \
        [('b:' + k, grid(v)) for k, v in BODY.items()] + \
        [('o:' + k, grid(v)) for k, v in OVER.items()] + \
        [('o:' + k, grid(v)) for k, v in LOOSE.items()]
PART_ID = {n: i for i, (n, _) in enumerate(PARTS)}
PART_GRID = dict(PARTS)

# ------------------------------------------------------------------ poses
# (part, dx, dy, flip) from the feet anchor, in draw order (later on top).
H = FLIP_H
POSES = [
    ('STAND_D', [('b:stand_front', -6, -6), ('h:front', -6, -14)]),
    ('RUN_D', [('b:run_front', -6, -6), ('h:front', -6, -13)]),
    ('RUN_D2', [('b:run_front', -6, -6, H), ('h:front', -6, -13)]),
    ('STAND_U', [('b:stand_back', -6, -6), ('h:back', -6, -14)]),
    ('RUN_U', [('b:run_back', -6, -6), ('h:back', -6, -13)]),
    ('RUN_U2', [('b:run_back', -6, -6, H), ('h:back', -6, -13)]),
    ('STAND_R', [('b:stand_side', -6, -6), ('h:side', -6, -14)]),
    ('RUN1_R', [('b:run1_side', -6, -6), ('h:side', -6, -13)]),
    ('RUN2_R', [('b:run2_side', -6, -6), ('h:side', -6, -14)]),
    ('STANCE_U', [('b:load_front', -6, -5), ('h:back', -6, -11)]),
    ('LOAD_D', [('b:load_front', -6, -5), ('h:front', -6, -12)]),
    ('LOAD_R', [('b:load_side', -7, -5), ('h:side', -6, -11)]),
    ('FLY_R', [('b:fly_side', -10, -4), ('h:side', -1, -9)]),
    ('FLY_U', [('b:fly_back', -7, -9), ('h:back', -6, -12)]),
    ('FLY_D', [('b:fly_front', -7, -11), ('h:front', -6, -6)]),
    ('RECOIL_U', [('b:recoil_back', -6, -7), ('h:back', -6, -12)]),
    ('RECOIL_D', [('b:recoil_back', -6, -7), ('h:front', -6, -12)]),
    ('RECOIL_R', [('b:recoil_side', -6, -7), ('h:side', -9, -13)]),
    ('THROW', [('b:stand_back', -6, -6), ('h:back', -6, -14), ('o:arm_up', 4, -10)]),   # the follow-through: the ball is gone
    ('CATCH', [('b:stand_front', -6, -6), ('o:arm_up', -7, -10), ('o:arm_up', 4, -10), ('h:front', -6, -13)]),
    ('KICK', [('b:kick', -6, -6), ('h:back', -6, -14)]),
    ('FLEX', [('b:fly_back', -7, -9), ('h:front', -6, -12)]),
    ('STIFF_R', [('b:run1_side', -6, -6), ('h:side', -6, -13), ('o:arm_fwd', 4, -5)]),
]
# The tumble's upside-down frames: RECOIL_R and FLY_R turned 180 degrees
# about their own box (so the box stays put). The cycle RECOIL_R, FLY_R,
# RECOIL_RV, FLY_RV carries the helmet top, right, bottom, left: head over
# heels to the right (drawn mirrored, to the left).
TURNED = [('RECOIL_RV', 'RECOIL_R'), ('FLY_RV', 'FLY_R')]
ALIASES = [('STANCE_D', 'LOAD_D'), ('BLOCK_D', 'LOAD_D'), ('LOAD_U', 'STANCE_U'), ('BLOCK_U', 'STANCE_U'),
           ('CHEER', 'FLEX'), ('JUKE_R', 'LOAD_R')]

# The ball on its own, centred on its anchor (the renderer lifts it). In this
# order: BALL_H2, BALL_H the pass's spiral (frame BALL_H - (t/3 & 1)); from
# BALL_H the kick's tumble end over end (BALL_H + (t/4 & 3)); BALL_V a pass
# flying end on, spiralling with BALL_V2 (after MARK: the tumble's four stay in a row).
FLIGHT = [('BALL_H2', [('o:ball_h2', -3, -2)]), ('BALL_H', [('o:ball_h', -3, -2)]),
          ('BALL_D', [('o:ball_d', -2, -2)]), ('BALL_V', [('o:ball_v', -2, -3)]),
          ('BALL_DH', [('o:ball_d', -3, -2, FLIP_H)]), ('MARK', [('o:mark', -3, -4)]),
          ('BALL_V2', [('o:ball_v2', -2, -3)])]
# The carried ball at his hands: by the way he faces (U, R, D; left is R
# mirrored with the body), out ahead of a man diving or lying (FR, FU, FD),
# held up in the catch and the cheer. None in the throw's follow-through
# and the kick (he no longer has it). The renderer draws HANDS[pose] after
# the body, through the same remap and flip.
CARRY = {'U': (3, -9), 'R': (3, -8), 'D': (2, -7), 'FR': (9, -3), 'FU': (-3, -16), 'FD': (-3, 0)}
HANDS = {'STAND_D': 'D', 'RUN_D': 'D', 'RUN_D2': 'D', 'STAND_U': 'U', 'RUN_U': 'U', 'RUN_U2': 'U',
         'STAND_R': 'R', 'RUN1_R': 'R', 'RUN2_R': 'R', 'STANCE_U': 'U', 'LOAD_D': 'D', 'LOAD_R': 'R',
         'FLY_R': 'FR', 'FLY_U': 'FU', 'FLY_D': 'FD', 'RECOIL_U': 'U', 'RECOIL_D': 'D', 'RECOIL_R': 'R',
         'THROW': None, 'CATCH': 'FU', 'KICK': None, 'FLEX': 'FU', 'STIFF_R': 'R'}


def norm(parts):
    return [(p[0], p[1], p[2], p[3] if len(p) > 3 else 0) for p in parts]


def turned(parts, these=None):
    """Turned 180 degrees about the pose's own box: each part's box mirrored
    both ways about the box's centre, and the part flipped H and V. `these`
    (default: the parts themselves) are turned about the parts' box."""
    left = min(dx for _, dx, _, _ in parts)
    right = max(dx + len(PART_GRID[n][0]) for n, dx, _, _ in parts)
    top = min(dy for _, _, dy, _ in parts)
    bot = max(dy + len(PART_GRID[n]) for n, _, dy, _ in parts)
    return [(n, left + right - dx - len(PART_GRID[n][0]), top + bot - dy - len(PART_GRID[n]), f ^ (FLIP_V | FLIP_H))
            for n, dx, dy, f in (parts if these is None else these)]


def all_poses():
    """Every pose in id order: the bodies, the tumble's turned frames, the
    flight balls, then the carried balls; and HANDS, each body pose's carried
    ball (a pose id; one with no parts where he holds none)."""
    ps = [(n, norm(p)) for n, p in POSES]
    d = dict(ps)
    ps += [(n, turned(d[src])) for n, src in TURNED]
    ps += [(n, norm(p)) for n, p in FLIGHT]
    carry = {}                                          # parts -> name, in first-use order
    def carried(name, parts):
        return carry.setdefault(tuple(parts), name)
    def ball(k):
        return ('o:ball_h', CARRY[k][0], CARRY[k][1], 0)
    hands = [carried('CARRY_' + str(HANDS[n]).upper(), [] if HANDS[n] is None else [ball(HANDS[n])]) for n, _ in POSES]
    hands += [carried('CARRY_' + HANDS[src] + 'V', turned(d[src], [ball(HANDS[src])])) for _, src in TURNED]
    ps += [(n, list(parts)) for parts, n in carry.items()]
    ids = {n: i for i, (n, _) in enumerate(ps)}
    return ps, [ids[n] for n in hands]


def rle(g):
    """sprite4 runs: w, h, then per row n and n runs ((len-1)<<4 | colour);
    colour 15 is a skip and trailing skips are left out."""
    w, h = len(g[0]), len(g)
    out = bytearray([w, h])
    for row in g:
        cols = [ROLE[ch] for ch in row]
        while cols and cols[-1] == 15:
            cols.pop()
        runs = []
        i = 0
        while i < len(cols):
            j = i
            while j < len(cols) and cols[j] == cols[i] and j - i < 16:
                j += 1
            runs.append(((j - i - 1) << 4) | cols[i])
            i = j
        out.append(len(runs))
        out += bytes(runs)
    return bytes(out)


def ident(n):
    kind, key = n.split(':')
    return ('HELM_' if kind == 'h' else '') + key.upper()


def arr(name, ctype, vals, per=24):
    lines = [f"static const {ctype} {name}[] = {{"]
    for i in range(0, len(vals), per):
        lines.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
    lines.append("};")
    return lines


def header(poses, hands):
    data, at = bytearray(), []
    for _, g in PARTS:
        at.append(len(data))
        data += rle(g)
    table, pat = bytearray(), []
    for _, parts in poses:
        pat.append(len(table))
        table.append(len(parts))
        for n, dx, dy, f in parts:
            assert -128 <= dx < 128 and -128 <= dy < 128
            table += bytes([PART_ID[n] | f << 6, dx & 255, dy & 255])
    assert len(PARTS) <= 64 and len(table) < 256
    L = ["// GENERATED by tools/sprites.py: the players as parts and poses (sprite4 runs, role colours).",
         "#pragma once", "#include <stdint.h>", "", "namespace fr {",
         "// Parts: helmets, bodies, overlays (the balls are drawn on their own too).",
         "enum : uint8_t { " + ", ".join(f"PT_{ident(n)} = {i}" for i, (n, _) in enumerate(PARTS)) +
         f", PART_COUNT = {len(PARTS)} }};",
         "// Poses; a left-facing pose is the _R one drawn with SPR_FLIP_H.",
         "enum : uint8_t { " + ", ".join(f"{n} = {i}" for i, (n, _) in enumerate(poses)) +
         f", POSE_COUNT = {len(poses)},",
         "                 " + ", ".join(f"{a} = {b}" for a, b in ALIASES) + " };"]
    L += arr("PART_DATA", "uint8_t", list(data))
    L += arr("PART_AT", "uint16_t", at, 16)
    L += ["// n, then n x {part | flip << 6, dx, dy} (dx, dy as int8_t)."]
    L += arr("POSE", "uint8_t", list(table))
    L += arr("POSE_AT", "uint8_t", pat)
    L += ["// By body pose (STAND_D .. FLY_RV): the pose of the ball he carries, drawn after him."]
    L += arr("HANDS", "uint8_t", hands)
    L.append(f"// {len(data)} bytes of runs, {len(at) * 2} of part offsets, {len(table) + len(pat)} of poses, "
             f"{len(hands)} of hands")
    L.append("}")
    return "\n".join(L) + "\n", len(data) + len(at) * 2 + len(table) + len(pat) + len(hands)


# ------------------------------------------------------------------ preview
RGB = {0: 0x000, 1: 0xFFF, 2: 0x153, 3: 0x275, 4: 0x5A7, 5: 0xBBE, 6: 0xF37, 7: 0x625, 8: 0xFD2,
       9: 0xF81, 10: 0x95F, 11: 0x213, 12: 0xFB8, 13: 0x3FC}
RAMP = {13: (10, 1), 9: (6, 8), 6: (7, 12)}            # helmet: (dk, lt) as neon::ramp
JDK = {10: 7, 6: 7}


def team(helm, jersey, trim=1, skin=12):
    r = list(range(16))
    r[6], r[7], r[13] = helm, RAMP[helm][0], RAMP[helm][1]
    r[10], r[11], r[8], r[12] = jersey, JDK[jersey], trim, skin
    return r


def draw_pose(img, parts, ax, ay, tm, flip, scale):
    """The renderer's own rules (field::pose): flip H about the anchor."""
    W, Hh = img.size
    px = img.load()
    for n, dx, dy, f in parts:
        g = PART_GRID[n]
        w = len(g[0])
        if flip & FLIP_H:
            dx = -dx - w
        f ^= flip
        if f & FLIP_V:
            g = list(reversed(g))
        if f & FLIP_H:
            g = [r[::-1] for r in g]
        for y, row in enumerate(g):
            for x, ch in enumerate(row):
                c = ROLE[ch]
                if c == 15:
                    continue
                v = RGB[tm[c]]
                col = ((v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17)
                for yy in range(scale):
                    for xx in range(scale):
                        X, Y = (ax + dx + x) * scale + xx, (ay + dy + y) * scale + yy
                        if 0 <= X < W and 0 <= Y < Hh:
                            px[X, Y] = col


def preview(path, poses, hands, scale=4):
    """The body poses (and the R ones mirrored): the first team as they are,
    the second carrying the ball; then the flight poses (the balls and the
    marker) and the loose parts, unremapped as the game draws them."""
    from PIL import Image
    cw, ch = 26, 24
    d = dict(poses)
    body = [n for n, _ in poses[:len(hands)]]
    hand = {n: poses[h][1] for n, h in zip(body, hands)}
    rights = [n for n in body if n.endswith('_R') or n.endswith('_RV')]
    loose = ['o:' + k for k in LOOSE]
    d.update({n: [(n, -len(PART_GRID[n][0]) // 2, -len(PART_GRID[n]) // 2 - 4, 0)] for n in loose})
    cells = [(n, 0) for n in body] + [(n, FLIP_H) for n in rights] + [(n, 0) for n, _ in FLIGHT] + [(n, 0) for n in loose]
    cols = 13
    rows = (len(cells) + cols - 1) // cols
    teams = [team(13, 10), team(9, 6)]
    img = Image.new('RGB', (cols * cw * scale, rows * ch * scale * len(teams)))
    for t, tm in enumerate(teams):
        for k in range(rows * cols):
            cx, cy = k % cols, k // cols + t * rows
            band = (0x27, 0x77, 0x55) if (cy & 1) == 0 else (0x11, 0x55, 0x33)
            for y in range(ch * scale):
                for x in range(cw * scale):
                    img.putpixel((cx * cw * scale + x, cy * ch * scale + y), band)
            if k >= len(cells):
                continue
            n, flip = cells[k]
            ax, ay = cx * cw + cw // 2, cy * ch + 19
            for x in range(-4, 5):                      # the feet anchor's shadow line
                for yy in range(scale):
                    for xx in range(scale):
                        img.putpixel(((ax + x) * scale + xx, (ay + 1) * scale + yy), (0x22, 0x11, 0x33))
            flight = k >= len(cells) - len(FLIGHT) - len(loose)
            draw_pose(img, d[n] + (hand.get(n, []) if t else []), ax, ay, list(range(16)) if flight else tm, flip, scale)
    img.save(path)


if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    poses, hands = all_poses()
    text, total = header(poses, hands)
    (root / 'Sprites.h').write_text(text, encoding='utf-8')
    (root / 'docs').mkdir(exist_ok=True)
    preview(root / 'docs' / 'sprites.png', poses, hands)
    print(f"{len(PARTS)} parts, {len(poses)} poses, {total} bytes")
