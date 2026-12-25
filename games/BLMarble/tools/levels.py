"""BLMarble's courses -> Levels.cpp (packed slabs, routes, hazards in flash).

    python tools/levels.py [--guide PATH] [--preview DIR]     (from the game's folder)

The six courses follow the layouts of the original game's six races, read
from the reconstruction guide's terrain grids and object tables
(`out/game guides/*_All_Levels.json`: not part of the repository; the
generated Levels.cpp is). Nothing of the original's pictures
or names is used: the grids give a surface height and a few flags per 8 x 8
cell and the tables give where things are, and this script turns them into
the game's own vocabulary.

The world is in native units: a cell is 8 x 8, x runs down-right on screen,
y down-left, height up. The screen shows a band 256 units wide (|x - y| <
128), the whole width of a course, at half scale. Heights are contact
heights: where a marble resting there is (objects use the same).

1. Every cell in the band becomes void or a plane: its height at the cell's
   (x0, y0) corner (2-unit steps), its rise per cell along x and y (0, 2, 4,
   8 either way, or -16), and a material: plain, slick (no grip), goal,
   sticky, grooved, drift, piston, or special (a pipe's mouth, the catapult,
   a panel, a retracting floor segment: the side table).
2. Coplanar cells of one material merge into rectangles: slabs. Off screen
   (past the band) a slab may run over anything, so the band's diagonal edge
   does not cut flat ground into staircases.
3. The slabs are sorted for painting (a slab is drawn before any slab it
   can hide behind) and packed five bytes each.
4. The route: a safe centre line from the start through the original's
   respawn points to the goal (path-found over the cells: no climbing a
   step, no long drop, wide berths), simplified to waypoints. The autopilot
   follows it; a lost marble comes back on its points.
5. The hazards: the original's spawn tables (where each one is, its patrol
   script, its timing selector) and the controllers' tables (pistons, the
   wave, the catapult, birds, minis, the retracting floor).

`--preview DIR` paints every course the way the game will (a PNG a course,
the route and the hazards marked).
"""
import argparse
import heapq
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
GUIDE = next((ROOT / "out" / "game guides").glob("*_All_Levels.json"), "")
GAME = Path(__file__).resolve().parents[1]

STAGES = ["practice", "beginner", "intermediate", "aerial", "silly", "ultimate"]
# (name, seconds, flags): the clock is SET for the first two courses, then added to
NAMES = ["WARM UP", "INK ALLEY", "GOO GARDEN", "SKY WIRES", "TOPSY TURVY", "LAST ROLL"]
TIMES = [60, 65, 35, 30, 20, 20]
F_SET, F_REVERSE, F_UP = 1, 2, 4
FLAGS = [F_SET, F_SET, 0, 0, F_REVERSE | F_UP, 0]
# Launch edges (the original's A-sensitive launch windows; the guide gives no
# coordinates, so these are placed where its routes need them): leaving the
# ground inside one of these cell rectangles spares the landing, and with A
# held turbo keeps working in the air. (x0, y0, x1, y1, the cell the route
# lands on, or None where the route simply rolls off)
# Route hints, where a rolling marble needs what a path-finder cannot see:
# cells the route must pass through (a run-up) and cells to take flat out.
VIA = {4: [(26, 16)]}                    # topsy turvy: a straight run at the last steep descent
FAST = {4: {(26, 16), (26, 17), (26, 18), (26, 19), (26, 20), (26, 21)}}
LAUNCHES = {3: [(18, 21, 18, 23, None), (19, 18, 21, 18, None)],     # the high wire's two chutes
            5: [(20, 17, 20, 18, (25, 17))]}                         # the last roll's first gap (off the ridge)

HIBIT_FLOOR = {0x80, 0x81, 0x82, 0x84, 0x87, 0x88, 0x93}   # high-bit surfaces that are floor nonetheless
BAND = 16                        # cells: |gx - gy| < BAND is on screen
MARGIN = 10                      # cells past the band a slab may run
HQ = 2                           # height step
SLOPES = [0, -2, -4, -8, 2, 4, 8, -16]          # rise per cell, by code

M_PLAIN, M_SLICK, M_GOAL, M_STICKY, M_GROOVE, M_DRIFT, M_PISTON, M_SPECIAL = range(8)
SP_PIPE, SP_CATAPULT, SP_PANEL, SP_RETRACT = range(4)

# enemy types (Course.h: EntType)
E_INKY, E_ZIG, E_GOO, E_VACUUM, E_HAMMER, E_BIRD, E_MINI, E_FLAG = range(8)


def load_guide(path):
    with open(path) as f:
        return json.load(f)


def snap_slope(v):
    return min(SLOPES, key=lambda s: abs(s - v))


class Stage:
    def __init__(self, guide, sid):
        self.sid = sid
        self.T = guide["terrain_levels"][STAGES[sid]]
        self.P = guide["terrain_primitives"]["primitives"]
        self.O = guide["objects_checkpoints_transports"]["levels"][sid]
        self.fields = self.T["cell_fields"]
        self.W, self.H = self.T["grid_width"], self.T["grid_height"]

    def raw(self, gx, gy):
        if gx < 0 or gy < 0 or gx >= self.W or gy >= self.H:
            return None
        return dict(zip(self.fields, self.T["cell_templates"][self.T["grid"][gy][gx]]))

    def cell(self, gx, gy):
        """(plane key, material, special) or None for the void."""
        if abs(gx - gy) >= BAND:
            return None
        c = self.raw(gx, gy)
        if c is None:
            return None
        s = c["surface_code"]
        sp = None
        if s in (0xA8, 0xB6, 0xB7):
            sp = (SP_PIPE, (0xA8, 0xB6, 0xB7).index(s))
            s = 0x03                     # the mouth is flat; the pipe takes the marble
        elif s & 0x80:
            # the high bit stops the floor snap; on the flat (0x83) that is
            # the void around a course, but some high-bit cells are floor the
            # original rolls over (the TAS crosses WARM UP's 0x80 squares)
            if s not in HIBIT_FLOOR:
                return None
            s &= 0x7F
        rows = self.P[s & 0x7F]["height_offset_rows"]
        if rows is None:
            return None
        top = 0x8000 - c["base_z_u16"] + 8              # the contact height
        z00, z70, z07, z77 = rows[0][0], rows[0][7], rows[7][0], rows[7][7]
        sx = snap_slope((z70 - z00 + z77 - z07) / 2 * 8 / 7)
        sy = snap_slope((z07 - z00 + z77 - z70) / 2 * 8 / 7)
        centre = top + (z00 + z70 + z07 + z77) / 4
        h0 = centre - sx * 3.5 / 8 - sy * 3.5 / 8          # at the cell's (0, 0) corner
        mat = M_PLAIN
        if c["traction_flag"] == 0:
            mat = M_SLICK
        if s == 0x1C:
            mat = M_GOAL
        elif s == 0x3C:
            mat = M_STICKY
        elif s == 0x3D:
            mat = M_GROOVE
        elif s == 0x3E:
            mat = M_DRIFT
        elif s == 0x3B and c["parameter"] is not None and c["parameter"] >= 128:
            mat = M_PISTON
        if sp is None:
            if s == 0x13: sp = (SP_CATAPULT, 0)
            elif s == 0x11: sp = (SP_PANEL, 0)
        if c["phase_group"] < 128:
            sp = (SP_RETRACT, c["phase_group"])
        if sp:
            mat = M_SPECIAL
        hq = round(h0 / HQ)
        key = (hq * HQ - sx * gx - sy * gy, sx, sy)     # the plane's height at cell (0, 0)
        return key, mat, sp


def cells_of(stage):
    out = {}
    for gy in range(stage.H):
        for gx in range(max(0, gy - BAND + 1), min(stage.W, gy + BAND)):
            c = stage.cell(gx, gy)
            if c:
                out[(gx, gy)] = c
    return denoise(out)


def denoise(cells):
    """Neighbouring cells of one slope and material whose planes differ by a
    single height step are one surface: give them the plane most of them have."""
    parent = {p: p for p in cells}

    def find(p):
        while parent[p] != p:
            parent[p] = parent[parent[p]]
            p = parent[p]
        return p
    for (x, y), k in cells.items():
        for n in ((x + 1, y), (x, y + 1)):
            m = cells.get(n)
            if m and m[1:] == k[1:] and m[0][1:] == k[0][1:] and abs(m[0][0] - k[0][0]) <= HQ:
                parent[find(n)] = find((x, y))
    groups = {}
    for p in cells:
        groups.setdefault(find(p), []).append(p)
    out = {}
    for ps in groups.values():
        votes = {}
        for p in ps:
            votes[cells[p][0]] = votes.get(cells[p][0], 0) + 1
        key = max(votes, key=votes.get)
        for p in ps:
            out[p] = (key,) + cells[p][1:]
    return out


def height(cells, x, y):
    """The surface height at world point (x, y), None over the void."""
    c = cells.get((int(x) >> 3, int(y) >> 3))
    if not c:
        return None
    base, sx, sy = c[0]
    return base + sx * x / 8 + sy * y / 8


# ------------------------------------------------------------------ slabs

class Slab:
    def __init__(self, x0, y0, x1, y1, k):
        self.x0, self.y0, self.x1, self.y1 = x0, y0, x1, y1
        (base, self.sx, self.sy), self.mat, self.sp = k
        self.h0 = base + self.sx * x0 + self.sy * y0         # at (x0, y0)

    def z(self, x, y):
        return self.h0 + self.sx * (x - self.x0 * 8) / 8 + self.sy * (y - self.y0 * 8) / 8


def decompose(cells):
    """Greedy rectangles of identical (plane, material, special) cells."""
    best = None
    orders = [lambda p: (p[1], p[0]), lambda p: (p[0], p[1]), lambda p: (p[0] + p[1], p[0]),
              lambda p: (p[0] + p[1], p[1]), lambda p: (p[1] // 4, p[0], p[1]), lambda p: (p[0] // 4, p[1], p[0])]
    for order in orders:
        used, rects = set(), []
        keys = sorted(cells, key=order)
        for (gx, gy) in keys:
            if (gx, gy) in used:
                continue
            k = cells[(gx, gy)]

            def ok(x, y):
                if (x, y) in used or x < 0 or y < 0 or x > 127 or y > 127:
                    return False
                if abs(x - y) >= BAND:
                    return abs(x - y) < BAND + MARGIN
                return (x, y) in cells and cells[(x, y)] == k
            cands = []
            for first in (0, 1):
                x1, y1 = gx, gy
                if first == 0:
                    while x1 - gx < 31 and ok(x1 + 1, gy): x1 += 1
                    while y1 - gy < 31 and all(ok(x, y1 + 1) for x in range(gx, x1 + 1)): y1 += 1
                else:
                    while y1 - gy < 31 and ok(gx, y1 + 1): y1 += 1
                    while x1 - gx < 31 and all(ok(x1 + 1, y) for y in range(gy, y1 + 1)): x1 += 1
                inside = sum(1 for y in range(gy, y1 + 1) for x in range(gx, x1 + 1) if (x, y) in cells)
                cands.append((inside, -(x1 - gx + 1) * (y1 - gy + 1), x1, y1))
            _, _, x1, y1 = max(cands)
            for y in range(gy, y1 + 1):
                for x in range(gx, x1 + 1):
                    used.add((x, y))
            rects.append(Slab(gx, gy, x1, y1, k))
        if best is None or len(rects) < len(best):
            best = rects
    return best


def behind(a, b):
    """Must a be painted before b?"""
    return (a.x1 < b.x0 and a.y0 <= b.y1) or (a.y1 < b.y0 and a.x0 <= b.x1)


def paint_order(slabs):
    n = len(slabs)
    after = [[] for _ in range(n)]
    deg = [0] * n
    for i in range(n):
        for j in range(n):
            if i != j and behind(slabs[i], slabs[j]):
                after[i].append(j)
                deg[j] += 1
    key = lambda i: (slabs[i].x0 + slabs[i].y0, slabs[i].x0)
    ready = sorted((i for i in range(n) if deg[i] == 0), key=key)
    out = []
    while ready:
        i = ready.pop(0)
        out.append(slabs[i])
        for j in after[i]:
            deg[j] -= 1
            if deg[j] == 0:
                ready.append(j)
        ready.sort(key=key)
    assert len(out) == n, "the slabs have no painting order"
    return out


# ------------------------------------------------------------------ the route

def transition(cells, a, b, reverse):
    """Can a marble roll from cell a to its 4-neighbour b? (cost factor or None)"""
    ca, cb = cells.get(a), cells.get(b)
    if not ca or not cb:
        return None
    dx, dy = b[0] - a[0], b[1] - a[1]
    # the shared edge's midpoint
    ex = (max(a[0], b[0]) * 8) if dx else a[0] * 8 + 4
    ey = (max(a[1], b[1]) * 8) if dy else a[1] * 8 + 4
    ha = ca[0][0] + ca[0][1] * ex / 8 + ca[0][2] * ey / 8
    hb = cb[0][0] + cb[0][1] * ex / 8 + cb[0][2] * ey / 8
    d = hb - ha
    if d > 4 or d < -24:
        return None
    if cb[1] in (M_PISTON,):
        return 6.0
    if cb[2] and cb[2][0] in (SP_CATAPULT, SP_RETRACT):
        return 2.0 if cb[2][0] == SP_CATAPULT else 3.0
    rise = cb[0][1] * dx + cb[0][2] * dy          # per cell along the move
    if reverse:
        rise = -rise
    f = 1.0
    if rise >= 8:
        if not reverse:
            return None                           # a full slope: no climbing it
        f = 48.0                                  # (topsy turvy: down against the slope only flat out)
    if rise >= 4:
        f = 3.0
    if d < -3:
        f += 3.0 if d >= -10 else 40.0            # a hop down (a long one only where there is no other way)
    if cb[1] == M_SLICK:
        f += 1.0
    if abs(cb[0][2] * dx + cb[0][1] * dy) >= 8:
        f += 6.0                                  # across a steep bank: it slides you off the line
    return f


def step(cells, a, b):
    """The height jump at the edge between 4-neighbours a and b (None: void)."""
    ca, cb = cells.get(a), cells.get(b)
    if not ca or not cb:
        return None
    dx, dy = b[0] - a[0], b[1] - a[1]
    ex = (max(a[0], b[0]) * 8) if dx else a[0] * 8 + 4
    ey = (max(a[1], b[1]) * 8) if dy else a[1] * 8 + 4
    return (cb[0][0] + cb[0][1] * ex / 8 + cb[0][2] * ey / 8) - (ca[0][0] + ca[0][1] * ex / 8 + ca[0][2] * ey / 8)


def clearance(cells, reverse):
    """Cells to the nearest edge (the void, a step up or down; a smooth bank
    is no edge)."""
    INF = 99
    cl = {p: INF for p in cells}
    front = []
    for p in cells:
        for d in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            q = (p[0] + d[0], p[1] + d[1])
            d = step(cells, p, q)
            if d is None or abs(d) > 4:
                cl[p] = 0
                front.append(p)
                break
    while front:
        nxt = []
        for p in front:
            for d in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (p[0] + d[0], p[1] + d[1])
                if q in cl and cl[q] > cl[p] + 1:
                    cl[q] = cl[p] + 1
                    nxt.append(q)
        front = nxt
    return cl


def pathfind(cells, cl, src, dst, reverse, jumps):
    """Dijkstra over cells, 8-neighbours, preferring the middle of the way."""
    dist = {src: 0}
    prev = {}
    pq = [(0, src)]
    while pq:
        d, p = heapq.heappop(pq)
        if p == dst:
            break
        if d > dist.get(p, 1e18):
            continue
        steps = []
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            q = (p[0] + dx, p[1] + dy)
            f = transition(cells, p, q, reverse)
            if f is not None:
                steps.append((q, f))
        for dx, dy in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
            q = (p[0] + dx, p[1] + dy)
            a, b = (p[0] + dx, p[1]), (p[0], p[1] + dy)
            fa = transition(cells, p, a, reverse)
            fb = transition(cells, p, b, reverse)
            fc = transition(cells, a, q, reverse) if fa is not None else None
            fd = transition(cells, b, q, reverse) if fb is not None else None
            if None not in (fa, fb, fc, fd):
                steps.append((q, 1.414 * max(fa, fb, fc, fd)))
        if p in jumps:
            steps.append((jumps[p], 1.0))
        for q, f in steps:
            c = cl.get(q, 0)
            nd = d + f * (1 + 8.0 / (c + 0.5) ** 2)
            if nd < dist.get(q, 1e18):
                dist[q] = nd
                prev[q] = p
                heapq.heappush(pq, (nd, q))
    if dst not in dist:
        return None
    path = [dst]
    while path[-1] != src:
        path.append(prev[path[-1]])
    return path[::-1]


def legal_leg(cells, a, b, reverse):
    """Can a marble roll straight from cell a's centre to cell b's, with a
    little wobble either side, never crossing a wall or a drop?"""
    ax, ay, bx, by = a[0] * 8 + 4, a[1] * 8 + 4, b[0] * 8 + 4, b[1] * 8 + 4
    L = math.hypot(bx - ax, by - ay)
    if L == 0:
        return True
    px_, py_ = -(by - ay) / L, (bx - ax) / L
    n = int(L / 2) + 1
    for off in (-3, 0, 3):
        prev = None
        for k in range(n + 1):
            x = ax + (bx - ax) * k / n + px_ * off
            y = ay + (by - ay) * k / n + py_ * off
            q = (int(x) >> 3, int(y) >> 3)
            if q not in cells:
                return False
            c = cells[q][0]
            across = abs(c[1] * (by - ay) - c[2] * (bx - ax)) / L
            up = (c[1] * (bx - ax) + c[2] * (by - ay)) / L * (-1 if reverse else 1)
            if across >= 6 or up >= 6:
                return False                      # a steep bank across the way, or up it
            if prev and q != prev:
                dx, dy = q[0] - prev[0], q[1] - prev[1]
                if abs(dx) + abs(dy) == 1:
                    if transition(cells, prev, q, reverse) is None or step(cells, prev, q) < -6:
                        return False
                else:
                    m1, m2 = (prev[0] + dx, prev[1]), (prev[0], prev[1] + dy)
                    def fine(u, v):
                        return transition(cells, u, v, reverse) is not None and step(cells, u, v) >= -6
                    ok1 = fine(prev, m1) and fine(m1, q)
                    ok2 = fine(prev, m2) and fine(m2, q)
                    if not (ok1 and ok2):
                        return False
            prev = q
    return True


def simplify(cells, cl, path, jumps, reverse):
    """Waypoints along the path: a new one where a straight roll (with some
    wobble) would cross a wall or a drop, or after 64 units."""
    pts = [path[0]]
    i = 0
    while i < len(path) - 1:
        j = i + 1
        while j + 1 < len(path):
            if path[j] in jumps and jumps[path[j]] == path[j + 1]:
                break
            a, b = path[i], path[j + 1]
            if math.hypot(b[0] - a[0], b[1] - a[1]) * 8 > 64:
                break
            if not legal_leg(cells, a, b, reverse):
                break
            j += 1
        pts.append(path[j])
        if path[j] in jumps and j + 1 < len(path) and jumps[path[j]] == path[j + 1]:
            pts.append(path[j + 1])
            j += 1
        i = j
    return pts


def transports(guide, sid, slot):
    """Pipe mouth -> exit record for a player slot (the original's selection)."""
    T = guide["objects_checkpoints_transports"]["transport_records"]
    base = [0, 0, 24, 32, 32, 48][sid]
    out = {}
    for k in range(3):
        off = base + (slot * 8 if sid >= 4 else k * 8)
        rec = off // 8
        if rec < len(T):
            out[k] = rec
    return out


def catapult_landing(guide, cells):
    """Where the catapult's throw comes down: its release pose and velocity,
    then the game's own flight (rising slows 25 a tick, the apex snaps to 240
    falling, falling gains 10 a tick up to 768; Q8 units)."""
    C = guide["hazard_tables"]["aerial_catapult"]
    x = C["pose_native_x"][2] * 256
    y = C["pose_native_y"] * 256
    h = (0x8000 - C["pose_native_z_biased"][2]) * 256
    vx, vz = C["velocity_x_u8_8"], -C["velocity_z_u8_8"]      # vz > 0 rising
    if not any(c[2] and c[2][0] == SP_CATAPULT for c in cells.values()):
        return None
    for _ in range(400):
        if vz > 0:
            vz -= 25
            if vz <= 0:
                vz = -240
        else:
            vz = max(vz - 10, -768)
        h += vz
        x += vx
        f = height(cells, x / 256, y / 256)
        if vz < 0 and f is not None and h / 256 <= f and h / 256 > f - 4:
            return (int(x / 256) >> 3, int(y / 256) >> 3)
    return None


def route(guide, st, cells, cl, slot):
    reverse = bool(FLAGS[st.sid] & F_REVERSE)
    O = st.O
    cps = {c["id"]: c for c in O["checkpoints"]}
    start = O["player_initial_spawns"][slot]
    sx, sy = start["position"]["native_x"] >> 3, start["position"]["native_y"] >> 3
    # the original's catch-up chain from this start, cut where it turns back
    chain, i = [], start["initial_checkpoint_id"]
    while i in cps and i not in chain:
        chain.append(i)
        i = cps[i]["next_checkpoint_id"]
    goals = [p for p, c in cells.items() if c[1] == M_GOAL]
    gx = sum(p[0] for p in goals) / len(goals)
    gy = sum(p[1] for p in goals) / len(goals)
    goal = min(goals, key=lambda p: (p[0] - gx) ** 2 + (p[1] - gy) ** 2)
    # pipes: a mouth cell leads to its exit
    jumps = {}
    T = guide["objects_checkpoints_transports"]["transport_records"]
    recs = transports(guide, st.sid, slot)
    for p, c in cells.items():
        if c[2] and c[2][0] == SP_PIPE and c[2][1] in recs:
            e = T[recs[c[2][1]]]["exit_position"]
            q = (e["native_x"] >> 3, e["native_y"] >> 3)
            if q in cells:
                jumps[p] = q
    for (x0, y0, x1, y1, to) in LAUNCHES.get(st.sid, []):
        if to is None:
            continue
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if (x, y) in cells:
                    jumps[(x, y)] = to
    # the catapult: its cells fling the marble to where its arc lands
    land = catapult_landing(guide, cells)
    for p, c in cells.items():
        if c[2] and c[2][0] == SP_CATAPULT and land:
            jumps[p] = land
    # cells the goal can be reached from (anchors elsewhere are dead ends)
    back = {goal}
    front = [goal]
    rj = {}
    for a, b in jumps.items():
        rj.setdefault(b, []).append(a)
    while front:
        nxt = []
        for p in front:
            for d in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (p[0] + d[0], p[1] + d[1])
                if q not in back and transition(cells, q, p, reverse) is not None:
                    back.add(q)
                    nxt.append(q)
            for q in rj.get(p, []):
                if q not in back:
                    back.add(q)
                    nxt.append(q)
        front = nxt
    assert (sx, sy) in back, (STAGES[st.sid], "the goal cannot be reached from the start")
    anchors = [(sx, sy)]
    for c in chain[1:]:
        p = (cps[c]["position"]["native_x"] >> 3, cps[c]["position"]["native_y"] >> 3)
        if p in back and abs(p[0] - p[1]) < BAND - 1:
            anchors.append(p)
    anchors.append(goal)
    for v in VIA.get(st.sid, []):
        # in where it lengthens the way least
        best = min(range(1, len(anchors)), key=lambda i: math.dist(anchors[i - 1], v) + math.dist(v, anchors[i])
                   - math.dist(anchors[i - 1], anchors[i]))
        anchors.insert(best, v)
    path = [anchors[0]]
    for a in anchors[1:]:
        seg = pathfind(cells, cl, path[-1], a, reverse, jumps)
        if seg is None:
            continue                 # an anchor the marble cannot reach from here (skip it)
        path += seg[1:]
    # the anchors can double back (the chain jumps about near the goal): cut loops
    seen, clean = {}, []
    for p in path:
        if p in seen:
            clean = clean[:seen[p] + 1]
            seen = {q: k for k, q in enumerate(clean)}
            continue
        seen[p] = len(clean)
        clean.append(p)
    assert clean[-1] == goal, (STAGES[st.sid], "the route does not reach the goal")
    pts = simplify(cells, cl, clean, jumps, reverse)
    out = []
    for k, p in enumerate(pts):
        # speed class: how much room there is on the way to the next point
        nxt = pts[k + 1] if k + 1 < len(pts) else p
        room = min(cl.get(p, 0), cl.get(nxt, 0))
        jump = p in jumps and jumps[p] == nxt
        # speed class 0-2 by the room; 3: the marble jumps from here (a pipe,
        # the catapult, a launch edge) to the next point
        fast = p in FAST.get(st.sid, ())
        out.append((p[0], p[1], 3 if jump else 2 if room >= 3 or fast else 1 if room >= 1 else 0, jump))
    return out


# ------------------------------------------------------------------ the hazards

def ents_of(guide, st):
    out = []
    for r in st.O["spawn_table"]["records"]:
        p = r["initial_position"]
        x, y = p["native_x"], p["native_y"]
        z = -p["native_z_depth_from_bias"]
        k = r["kind"]
        ex = r["extra_bytes"]
        if k in ("acid", "muncher"):
            x += 4
            y += 4
        if k == "steelie":
            t, prm = E_INKY, ex[0]                 # the anchor selector (ex[1] is the steering mode)
            prm |= (ex[1] << 4)
        elif k == "muncher":
            t, prm = E_ZIG, ex[0]                  # its patrol script; ex[1] the schedule selector
        elif k == "acid":
            t, prm = E_GOO, ex[0]
        elif k == "vacuum":
            t, prm = E_VACUUM, ex[0]
        elif k == "hammer":
            t, prm = E_HAMMER, ((((x | 4) & 255) - 0xE4) & 255) >> 4
        elif k == "bird":
            t, prm = E_BIRD, ex[0]
        elif k.startswith("mini_"):
            t, prm = E_MINI, ex[0] | (["mini_steelie", "mini_acid", "mini_muncher"].index(k) << 4)
        elif k == "goal_flag":
            t, prm = E_FLAG, 0
        else:
            continue                               # railings, lettering, the piston controllers (tables below)
        sel = ex[1] if k in ("muncher", "acid") else 0
        out.append((t | (sel << 4), x >> 2, y >> 2, (z + 512) >> 2, prm))
    return out


def scripts(guide):
    """The patrol scripts, one byte a step: 1 -x, 2 -y, 3 +y, 4 +x; 0x80 | n
    loops back n bytes."""
    S = guide["objects_checkpoints_transports"]["movement_scripts"]
    raw = {}
    for m in S:
        off = m["entry_offset"]
        for s in m["steps"]:
            o = s["script_offset"]
            if s["op"] == "direction":
                raw[o] = s["direction_code"]
            else:
                raw[o] = ("jump", s["target_offset"])
    n = max(raw) + 1
    out = []
    for o in range(n):
        v = raw.get(o, 0)
        if isinstance(v, tuple):
            back = o - v[1]
            assert 0 < back < 128
            out.append(0x80 | back)
        else:
            out.append(v)
    return out


def pistons(guide):
    T = guide["terrain_levels"]["aerial"]
    F = T["cell_fields"]
    cellxy = [None] * 36
    for gy in range(T["grid_height"]):
        for gx in range(T["grid_width"]):
            c = dict(zip(F, T["cell_templates"][T["grid"][gy][gx]]))
            if c["surface_code"] == 0x3B and c["parameter"] is not None and c["parameter"] >= 128:
                cellxy[c["parameter"] & 0x3F] = (gx, gy)
    H = guide["hazard_tables"]["aerial_pegs"]
    progs, rects = [], []
    for g in H["groups"]:
        # one byte a command: 0-35 raise that piston; 0x40|n wait n service
        # ticks; 0x80|n repeat n times from here; 0xC0 end of a repeat; 0xFF restart
        p = []
        for c in g["commands"]:
            if c["op"] == "activate_cell":
                p.append(c["phase_cell_index"])
            elif c["op"] == "wait":
                assert c["service_ticks"] < 64
                p.append(0x40 | c["service_ticks"])
            elif c["op"] == "begin_repeat":
                p.append(0x80 | c["count"])
            elif c["op"] == "end_repeat":
                p.append(0xC0)
            elif c["op"] == "restart_script":
                p.append(0xFF)
        progs.append(p)
        t = g["trigger_region"]
        rects.append((t["x_min_inclusive"] >> 3, t["x_max_exclusive"] >> 3, t["y_min_inclusive"] >> 3,
                      t["y_max_exclusive"] >> 3))
    return cellxy, progs, rects, H["height_offset_by_phase"]["values"]


# ------------------------------------------------------------------ packing

def pack(slabs, specials_out):
    hbase = min(s.h0 for s in slabs)
    hbase -= hbase % 2
    out = []
    for i, s in enumerate(slabs):
        w, h = s.x1 - s.x0 + 1, s.y1 - s.y0 + 1
        assert 1 <= w <= 32 and 1 <= h <= 32, (w, h)
        d = s.x0 - s.y0 + 32
        assert 0 <= d < 64 and 0 <= s.y0 < 128
        lv = (s.h0 - hbase) // 2
        assert 0 <= lv < 256, lv
        m = s.mat
        out += [s.y0 | (m & 1) << 7, d | (m >> 1) << 6, (w - 1) | SLOPES.index(s.sx) << 5,
                (h - 1) | SLOPES.index(s.sy) << 5, lv]
        if s.sp:
            assert i < 256
            specials_out += [i, s.sp[0] << 5 | s.sp[1]]
    return out, hbase


def carr(name, vals, typ="uint8_t", per=20, fmt="0x%02X"):
    lines = [f"static const {typ} {name}[] = {{"]
    for k in range(0, len(vals), per):
        lines.append("    " + ", ".join(fmt % v for v in vals[k:k + per]) + ",")
    lines.append("};")
    return lines


def emit(guide, courses):
    lines = [
        "// GENERATED by tools/levels.py from the reconstruction guide's terrain and",
        "// object tables: edit the script and run it again.",
        "#pragma GCC optimize(\"Os\")",
        "#include \"Course.h\"",
        "",
        "namespace course {",
        "",
    ]
    total = 0
    for sid, c in enumerate(courses):
        p, hbase = c["packed"], c["hbase"]
        lines += carr(f"S{sid}", p)
        lines += carr(f"X{sid}", c["specials"] or [0])
        r = []
        for (x, y, spd, jump) in c["route"]:
            r += [x | (spd & 1) << 7, y | (spd >> 1) << 7]
        lines += carr(f"R{sid}", r)
        e = [v for ent in c["ents"] for v in ent]
        lines += carr(f"E{sid}", e or [0])
        total += len(p) + len(c["specials"]) + len(r) + len(e)
        c["hb"] = hbase
    lines.append("")
    lines.append("const Level LEVELS[] = {")
    for sid, c in enumerate(courses):
        lines.append(f"    {{S{sid}, X{sid}, R{sid}, E{sid}, {c['hb']}, {len(c['packed']) // 5}, "
                     f"{len(c['specials']) // 2}, {len(c['route'])}, {len(c['ents'])}, {TIMES[sid]}, "
                     f"{FLAGS[sid]}, {c['start2'][0]}, {c['start2'][1]}, \"{NAMES[sid]}\"}},")
    lines.append("};")
    lines.append(f"const uint8_t NLEVELS = {len(courses)};")
    lines.append("")
    # shared tables
    sc = scripts(guide)
    lines += carr("SCRIPT_", sc)
    lines.append("const uint8_t *const SCRIPTS = SCRIPT_;")
    T = guide["objects_checkpoints_transports"]["transport_records"]
    tr = []
    for t in T:
        e = t["exit_position"]
        vx = t["initial_velocity_x_magnitude_u16"] * (-1 if t["velocity_x_negative"] else 1)
        vy = t["initial_velocity_y_magnitude_u16"] * (-1 if t["velocity_y_negative"] else 1)
        tr.append(f"    {{{e['native_x'] >> 2}, {e['native_y'] >> 2}, {-e['native_z_depth_from_bias']}, "
                  f"{vx >> 1}, {vy >> 1}, {t['hold_counter_updates']}, {t['checkpoint_after_exit']}}},")
    lines.append("const Pipe PIPES[] = {")
    lines += tr
    lines.append("};")
    cellxy, progs, rects, heights = pistons(guide)
    lines += carr("PISTON_XY_", [v for xy in cellxy for v in (xy or (255, 255))])   # (one piston has no cell)
    lines.append("const uint8_t *const PISTON_XY = PISTON_XY_;")
    for k, pr in enumerate(progs):
        lines += carr(f"PROG{k}", pr)
    lines.append("const uint8_t *const PISTON_PROG[3] = {PROG0, PROG1, PROG2};")
    lines += carr("PISTON_RECT_", [v for r in rects for v in r])
    lines.append("const uint8_t *const PISTON_RECT = PISTON_RECT_;")
    lines += carr("PISTON_H_", heights)
    lines.append("const uint8_t *const PISTON_H = PISTON_H_;")
    H = guide["hazard_tables"]
    lines += carr("RETRACT_", [v for g in guide["terrain_primitives"]["phase_groups"]
                              for v in (g["fallback_start_inclusive"], g["fallback_end_exclusive"])])
    lines.append("const uint8_t *const RETRACT = RETRACT_;")
    w = H["intermediate_wave"]
    lines += carr("WAVE_CREST_", w["crest_profile"]["values"])
    lines.append("const uint8_t *const WAVE_CREST = WAVE_CREST_;")
    lines += carr("WAVE_AMP_", w["height_amplitude_lookup"]["values"])
    lines.append("const uint8_t *const WAVE_AMP = WAVE_AMP_;")
    b = H["birds"]
    lines += carr("BIRD_END_", [lo | hi << 8 for lo, hi in zip(b["native_x_end_low"]["values"],
                                                             b["native_x_end_high"]["values"])], "uint16_t", fmt="%d")
    lines.append("const uint16_t *const BIRD_END = BIRD_END_;")
    lines += carr("BIRD_MASK_", b["rng_masks"]["values"])
    lines.append("const uint8_t *const BIRD_MASK = BIRD_MASK_;")
    mh = H["mini_hazards"]
    lines += carr("MINI_HOME_", [v for xy in zip(mh["home_x_low"]["values"], mh["home_y_low"]["values"]) for v in xy])
    lines.append("const uint8_t *const MINI_HOME = MINI_HOME_;")
    lines += carr("MINI_MASK_", mh["occupancy_columns_two_bytes_each"]["values"])
    lines.append("const uint8_t *const MINI_MASK = MINI_MASK_;")
    s = H["steelie"]
    anchors = []
    for k in range(4):
        anchors += [s["home_x_low"]["values"][k] | s["home_x_high"]["values"][k] << 8,
                    s["home_y_low"]["values"][k] | s["home_y_high"]["values"][k] << 8]
    lines += carr("INKY_HOME_", anchors, "uint16_t", fmt="%d")
    lines.append("const uint16_t *const INKY_HOME = INKY_HOME_;")
    lines += carr("HAMMER_AT_", H["hammer"]["schedule"]["values"])
    lines.append("const uint8_t *const HAMMER_AT = HAMMER_AT_;")
    lines += carr("CONTACT_DIR_", H["shared_actor_collision"]["normal_direction_lookup_8x8_row_major"]["values"])
    lines.append("const uint8_t *const CONTACT_DIR = CONTACT_DIR_;")
    lv = []
    for sid, rects in LAUNCHES.items():
        for (x0, y0, x1, y1, _) in rects:
            lv += [sid, x0, y0, x1, y1]
    lines += carr("LAUNCH_", lv + [0xFF])
    lines.append("const uint8_t *const LAUNCH = LAUNCH_;")
    lines.append("")
    lines.append("}  // namespace course")
    (GAME / "Levels.cpp").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return total


# ------------------------------------------------------------------ preview

def preview(st, slabs, rt, ents, path):
    """The course as the game paints it: half scale, the whole band wide."""
    from PIL import Image, ImageDraw
    ys = []
    for s in slabs:
        for (x, y) in ((s.x0 * 8, s.y0 * 8), ((s.x1 + 1) * 8, (s.y1 + 1) * 8)):
            ys.append((x + y) / 4 - s.z(x, y) / 2)
    top, bot = min(ys) - 20, max(ys) + 40
    S = 2
    img = Image.new("RGB", (128 * S, int((bot - top) * S)), (16, 8, 40))
    d = ImageDraw.Draw(img)

    def P(x, y, z):
        return ((x - y) / 2 + 64) * S, ((x + y) / 4 - z / 2 - top) * S
    for s in slabs:
        X0, Y0, X1, Y1 = s.x0 * 8, s.y0 * 8, (s.x1 + 1) * 8, (s.y1 + 1) * 8
        c = [(X0, Y0), (X1, Y0), (X1, Y1), (X0, Y1)]
        zs = [s.z(x, y) for x, y in c]
        deep = 24
        d.polygon([P(X1, Y0, zs[1]), P(X1, Y1, zs[2]), P(X1, Y1, zs[2] - deep), P(X1, Y0, zs[1] - deep)], fill=(80, 40, 110))
        d.polygon([P(X0, Y1, zs[3]), P(X1, Y1, zs[2]), P(X1, Y1, zs[2] - deep), P(X0, Y1, zs[3] - deep)], fill=(110, 60, 150))
        g = max(50, min(230, int(150 + s.sx * 6 - s.sy * 6)))
        col = {M_PLAIN: (g // 3, g, g // 2), M_SLICK: (g, g // 3, g // 3), M_GOAL: (240, 240, 240),
               M_STICKY: (g, g // 2, g), M_GROOVE: (g // 2, g // 2, g), M_DRIFT: (g // 3, g, g),
               M_PISTON: (g, g, g // 4), M_SPECIAL: (g, g // 2, 0)}[s.mat]
        d.polygon([P(x, y, z) for (x, y), z in zip(c, zs)], fill=col)
        dark = tuple(v * 3 // 4 for v in col)
        for gx in range(s.x0 + 1, s.x1 + 1):
            if gx % 2 == 0:
                d.line([P(gx * 8, Y0, s.z(gx * 8, Y0)), P(gx * 8, Y1, s.z(gx * 8, Y1))], fill=dark)
        for gy in range(s.y0 + 1, s.y1 + 1):
            if gy % 2 == 0:
                d.line([P(X0, gy * 8, s.z(X0, gy * 8)), P(X1, gy * 8, s.z(X1, gy * 8))], fill=dark)

    def hz(x, y):
        for s in slabs:
            if s.x0 * 8 <= x < (s.x1 + 1) * 8 and s.y0 * 8 <= y < (s.y1 + 1) * 8:
                return s.z(x, y)
        return 0
    prev = None
    for (x, y, spd, jump) in rt:
        X, Y = x * 8 + 4, y * 8 + 4
        q = P(X, Y, hz(X, Y))
        if prev:
            d.line([prev, q], fill=(255, 220, 0) if not prev_jump else (255, 0, 255), width=1)
        r = 1 + spd
        d.ellipse([q[0] - r, q[1] - r, q[0] + r, q[1] + r], outline=(255, 255, 255))
        prev, prev_jump = q, jump
    for (t, x4, y4, z4, prm) in ents:
        X, Y, Z = x4 * 4, y4 * 4, z4 * 4 - 512
        q = P(X, Y, Z)
        col = [(0, 0, 0), (0, 255, 0), (120, 255, 60), (0, 200, 255), (255, 120, 0), (255, 255, 255),
               (255, 0, 200), (255, 0, 0)][t & 15]
        d.rectangle([q[0] - 3, q[1] - 6, q[0] + 3, q[1]], fill=col, outline=(255, 255, 255))
    img.save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--guide", default=str(GUIDE))
    ap.add_argument("--preview")
    a = ap.parse_args()
    guide = load_guide(a.guide)
    courses = []
    for sid in range(6):
        st = Stage(guide, sid)
        cells = cells_of(st)
        slabs = paint_order(decompose(cells))
        specials = []
        packed, hbase = pack(slabs, specials)
        reverse = bool(FLAGS[sid] & F_REVERSE)
        cl = clearance(cells, reverse)
        rt = route(guide, st, cells, cl, 0)
        ents = ents_of(guide, st)
        s2 = st.O["player_initial_spawns"][1]["position"]
        c = dict(packed=packed, hbase=hbase, specials=specials, route=rt, ents=ents,
                 start2=(s2["native_x"] >> 3, s2["native_y"] >> 3))
        courses.append(c)
        print(f"{STAGES[sid]:13s} cells {len(cells):5d} slabs {len(slabs):4d} special {len(specials) // 2:3d} "
              f"route {len(rt):3d} ents {len(ents):2d}")
        if a.preview:
            Path(a.preview).mkdir(parents=True, exist_ok=True)
            preview(st, slabs, rt, ents, Path(a.preview) / f"{sid + 1}_{STAGES[sid]}.png")
    total = emit(guide, courses)
    print(f"Levels.cpp: {total} bytes of courses")


if __name__ == "__main__":
    main()
