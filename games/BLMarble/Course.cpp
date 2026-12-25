// BLMarble's rules (Course.h). The numbers are the reconstruction guide's
// (out/game guides): its sections are named where they apply.
#pragma GCC optimize("Os")
#include "Course.h"

namespace course {

using fix::iabs;

static const int8_t SLOPE[8] = {0, -2, -4, -8, 2, 4, 8, -16};

// ------------------------------------------------------------------ the field

void slab(const Game &g, uint8_t i, Slab &s) {
    const uint8_t *p = g.L->slab + i * 5;
    s.y0 = p[0] & 127;
    s.x0 = (uint8_t)(s.y0 + (p[1] & 63) - 32);
    s.x1 = (uint8_t)(s.x0 + (p[2] & 31));
    s.y1 = (uint8_t)(s.y0 + (p[3] & 31));
    s.mat = (uint8_t)((p[0] >> 7) | (p[1] >> 6) << 1);
    s.sx = SLOPE[p[2] >> 5];
    s.sy = SLOPE[p[3] >> 5];
    s.h0 = (int16_t)(g.L->hbase + p[4] * 2);
}

uint8_t specialOf(const Game &g, uint8_t i) {
    const uint8_t *p = g.L->special;
    for (uint8_t k = 0; k < g.L->nspecial; k++, p += 2)
        if (p[0] == i) return p[1];
    return 0xFF;
}

int8_t pistonAt(int32_t x, int32_t y) {
    uint8_t cx = (uint8_t)(x >> 3), cy = (uint8_t)(y >> 3);
    for (uint8_t k = 0; k < NPISTON; k++)
        if (PISTON_XY[k * 2] == cx && PISTON_XY[k * 2 + 1] == cy) return (int8_t)k;
    return -1;
}


static bool retractDown(const Game &g, uint8_t grp) {
    uint8_t a = RETRACT[grp * 2], b = RETRACT[grp * 2 + 1], p = g.retract;
    return a <= b ? p >= a && p < b : p >= a || p < b;
}

int16_t specialLift(const Game &g, uint8_t i, int32_t x, int32_t y) {
    Slab s;
    slab(g, i, s);
    if (s.mat == MT_PISTON) {
        int8_t k = pistonAt(x, y);
        return k < 0 ? 0 : PISTON_H[g.piston[k]];
    }
    if (s.mat != MT_SPECIAL) return 0;
    uint8_t sp = specialOf(g, i);
    switch (sp >> 5) {
    case SP_CATAPULT: return g.catapult ? 8 : 0;             // busy: its cells stand 8 up (a wall)
    case SP_PANEL: return (g.ticks >> 8) & 1 ? 8 : 0;        // the guide's $9D bit $40
    case SP_RETRACT: return retractDown(g, sp & 31) ? (int16_t)(RETRACT_LOW - s.h0) : 0;
    }
    return 0;
}

bool floorAt(const Game &g, int32_t x, int32_t y, Floor &f, uint8_t hint) {
    if (x < 0 || y < 0 || x >= (1024 << 8) || y >= (1024 << 8)) return false;
    uint8_t cx = (uint8_t)(x >> 11), cy = (uint8_t)(y >> 11);
    for (int16_t k = -1; k < g.nslab; k++) {
        uint8_t i = k < 0 ? hint : (uint8_t)k;
        if (i >= g.nslab) continue;
        const uint8_t *p = g.L->slab + i * 5;
        uint8_t y0 = p[0] & 127;
        if (cy < y0 || cy > y0 + (p[3] & 31)) continue;
        int16_t x0 = (int16_t)(y0 + (p[1] & 63) - 32);
        if (cx < x0 || cx > x0 + (p[2] & 31)) continue;
        Slab s;
        slab(g, i, s);
        f.slab = i;
        f.mat = s.mat;
        f.sx = s.sx;
        f.sy = s.sy;
        f.sp = s.mat == MT_SPECIAL ? specialOf(g, i) : 0xFF;
        f.h = (int32_t)s.h0 * 256 + ((s.sx * (x - ((int32_t)x0 << 11)) + s.sy * (y - ((int32_t)y0 << 11))) >> 3);
        if (s.mat >= MT_PISTON) {
            int16_t lift = specialLift(g, i, x >> 8, y >> 8);
            if (f.sp >> 5 == SP_RETRACT && lift) {
                f.h = (int32_t)RETRACT_LOW * 256;
                f.sx = f.sy = 0;
            } else {
                f.h += (int32_t)lift * 256;
            }
        }
        return true;
    }
    return false;
}

// ------------------------------------------------------------------ setup

uint8_t rnd(Game &g) {
    uint32_t v = g.rng;
    v ^= v << 13; v ^= v >> 17; v ^= v << 5;
    g.rng = v;
    return (uint8_t)(v >> 7);
}

__attribute__((noinline)) static void event(Game &g, uint8_t type, uint8_t who, uint8_t arg, int32_t x, int32_t y, int32_t h) {
    if (g.nev >= MAX_EV) return;
    Ev &e = g.ev[g.nev++];
    e.type = type; e.who = who; e.arg = arg;
    e.x = (int16_t)x; e.y = (int16_t)y; e.h = (int16_t)h;
}

__attribute__((noinline)) static void stop(Marble &m) {
    m.vx = m.vy = 0;
    m.vz = 0;
    m.neg = 0;
}

// Put a marble at rest on the floor at x, y (units).
static void place(Game &g, uint8_t who, int32_t x, int32_t y) {
    Marble &m = g.m[who];
    m.x = x << 8;
    m.y = y << 8;
    Floor f;
    m.h = floorAt(g, m.x, m.y, f) ? f.h : 0;
    m.slab = f.slab;
    stop(m);
    m.ground = 1;
    m.air = 0;
    m.daze = 0;
    m.grip = 1;
    m.launch = 0;
    m.spared = 0;
    m.state = M_PLAY;
}

// The route point nearest a marble (after a pipe or a throw it picks up the route there).
static uint8_t nearestPoint(const Game &g, int32_t x, int32_t y, uint8_t from) {
    uint8_t best = from;
    int32_t bd = 0x7FFFFFFF;
    for (uint8_t i = from; i < g.L->nroute; i++) {
        int32_t d = iabs(routeX(g, i) - x) + iabs(routeY(g, i) - y);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void edges(Game &g) {
    // per slab: which edges have the void past them, whether it gets the neon
    // rim (only round the start and the goal), and how deep its two near
    // walls go (to the lowest neighbour - a retracting segment's lowered
    // plane - or deep over the void), sampled cell by cell outside each edge
    uint8_t n = g.L->nroute;
    int32_t ends[4] = {routeX(g, 0) >> 3, routeY(g, 0) >> 3, routeX(g, n - 1) >> 3, routeY(g, n - 1) >> 3};
    for (uint8_t i = 0; i < g.nslab; i++) {
        Slab s;
        slab(g, i, s);
        uint8_t e = 0;
        for (uint8_t k = 0; k < 4; k += 2) {
            int32_t dx = ends[k] < s.x0 ? s.x0 - ends[k] : ends[k] > s.x1 ? ends[k] - s.x1 : 0;
            int32_t dy = ends[k + 1] < s.y0 ? s.y0 - ends[k + 1] : ends[k + 1] > s.y1 ? ends[k + 1] - s.y1 : 0;
            if (dx + dy <= 4) e = 16;
        }
        for (uint8_t side = 0; side < 4; side++) {
            bool alongY = side == 0 || side == 2;       // the +x and -x edges run along y
            uint8_t a = alongY ? s.y0 : s.x0, b = alongY ? s.y1 : s.x1;
            int32_t depth = 0;
            for (uint8_t c = a; c <= b; c++) {
                int32_t cx = alongY ? (side == 0 ? s.x1 + 1 : s.x0 - 1) : c;
                int32_t cy = alongY ? c : (side == 1 ? s.y1 + 1 : s.y0 - 1);
                // this slab's height at its edge there
                int32_t ex = alongY ? (side == 0 ? (s.x1 + 1) * 8 : s.x0 * 8) : c * 8 + 4;
                int32_t ey = alongY ? c * 8 + 4 : (side == 1 ? (s.y1 + 1) * 8 : s.y0 * 8);
                int32_t mine = s.h0 + (s.sx * (ex - s.x0 * 8) + s.sy * (ey - s.y0 * 8)) / 8;
                // the neighbour's height at the edge itself (a sloped one is
                // not its centre's there: the wall would stop short of it)
                int32_t nx = alongY && side == 2 ? ex - 1 : ex, ny = !alongY && side == 3 ? ey - 1 : ey;
                Floor f;
                if (cx < 0 || cy < 0 || !floorAt(g, nx * 256, ny * 256, f)) {
                    e |= (uint8_t)(1 << side);
                    depth = 510;
                } else {
                    // its lowest along this cell of the edge (a steep ramp falls half a slope by its end)
                    int32_t nh = f.sp != 0xFF && f.sp >> 5 == SP_RETRACT ? RETRACT_LOW : (f.h >> 8) - iabs(alongY ? f.sy : f.sx) / 2;
                    if (mine - nh > depth) depth = mine - nh;
                }
            }
            if (side < 2) g.wall[side][i] = (uint8_t)(depth > 510 ? 255 : (depth + 1) / 2);
        }
        g.edge[i] = e;
    }
}

static void follow(Game &g, bool snap);

void load(Game &g, uint8_t level) {
    const Level &L = LEVELS[level];
    g.level = level;
    g.L = &L;
    g.nslab = L.nslab;
    g.lowH = 32767; g.topH = -32768;
    for (uint8_t i = 0; i < g.nslab; i++) {
        Slab s;
        slab(g, i, s);
        int16_t lo = s.h0, hi = s.h0;
        int16_t c[3] = {(int16_t)(s.h0 + s.sx * (s.x1 - s.x0 + 1)), (int16_t)(s.h0 + s.sy * (s.y1 - s.y0 + 1)),
                        (int16_t)(s.h0 + s.sx * (s.x1 - s.x0 + 1) + s.sy * (s.y1 - s.y0 + 1))};
        for (uint8_t k = 0; k < 3; k++) { if (c[k] < lo) lo = c[k]; if (c[k] > hi) hi = c[k]; }
        if (lo < g.lowH) g.lowH = lo;
        if (hi > g.topH) g.topH = hi;
    }
    for (uint8_t k = 0; k < NPISTON; k++) g.piston[k] = 0;
    for (uint8_t k = 0; k < 3; k++) { g.pgPc[k] = g.pgWait[k] = g.pgRep[k] = g.pgBody[k] = 0; g.pgOff[k] = 0; }
    g.catapult = 0;
    g.retract = 16;             // the guide: the controller starts at phase 16
    g.wave = g.wave2 = 0;
    g.hammerPhase = 0;
    g.star = 0;
    g.starHere = 0;
    g.waveOff = 0;
    edges(g);
    for (uint8_t w = 0; w < NMARBLES; w++) {
        Marble &m = g.m[w];
        m.state = M_OFF;
        m.rot.identity();
        m.cp = 0;
        m.steer = 0;
        m.hit = 0;
        m.fails = 0;
    }
    place(g, YOU, routeX(g, 0), routeY(g, 0));
    follow(g, true);
    g.inky = false;
    g.nents = 0;
    for (uint8_t k = 0; k < L.nents && g.nents < NENTS; k++) {
        const uint8_t *p = L.ents + k * 5;
        uint8_t t = p[0] & 15;
        int16_t x = (int16_t)(p[1] * 4), y = (int16_t)(p[2] * 4), h = (int16_t)(p[3] * 4 - 512);
        if (t == T_INKY) {
            g.inky = true;
            place(g, INKY, x, y);
            g.m[INKY].steer = 0;
            g.m[INKY].timer2 = p[4];        // its anchor (low nibble) and steering mode
            continue;
        }
        Ent &e = g.ents[g.nents++];
        e.type = t;
        e.sel = p[0] >> 4;
        e.prm = p[4];
        e.state = 0;
        e.x = e.hx = x;
        e.y = e.hy = y;
        e.h = h;
        e.t = e.t2 = 0;
        e.pc = t == T_ZIG || t == T_GOO ? e.prm : 0;
        e.dx = e.dy = 0;
        e.who = 0xFF;
        e.vx = 0x100;
        if (t == T_MINI) e.sel = e.prm & 15;
    }
    g.ticks = 0;
    g.rng = 0x9E3779B9u ^ ((uint32_t)level << 8);
    g.nev = 0;
}

uint8_t courseTime(uint8_t level, uint8_t difficulty) {
    return (uint8_t)(LEVELS[level].time + (difficulty == 0 ? 10 : 0));
}

// ------------------------------------------------------------------ the marble's arithmetic (guide §5)

// Change one axis's speed toward a direction: the same direction adds (to
// the growth limit: 256, or 383 with no grip; a magnitude beyond 511 set by
// something else is left alone), the other way subtracts, and a reversal
// discards what is left over and flips the sign.
static void axisAcc(Marble &m, uint8_t axis, bool wantNeg, uint16_t amt) {
    uint16_t &v = axis ? m.vy : m.vx;
    uint8_t bit = (uint8_t)(1 << axis);
    if (wantNeg != ((m.neg & bit) != 0)) {
        if (v < amt) { v = 0; m.neg ^= bit; }
        else v = (uint16_t)(v - amt);
        return;
    }
    uint32_t n = (uint32_t)v + amt;
    if ((n >> 8) == 1) n = 0x100 | (m.grip ? 0 : (n & 0xFF) < 0x7F ? (n & 0xFF) : 0x7F);
    v = (uint16_t)(n > 0xFFFF ? 0xFFFF : n);
}

static inline void drag(uint16_t &v, uint16_t d) { v = v > d ? (uint16_t)(v - d) : 0; }

static void integrate(Marble &m) {
    m.x += m.neg & 1 ? -(int32_t)m.vx : (int32_t)m.vx;
    m.y += m.neg & 2 ? -(int32_t)m.vy : (int32_t)m.vy;
}

// A wall (guide §5): the move is undone, and the axis whose cell boundary it
// crossed reverses (a corner: the faster axis); the speeds are kept.
static void wall(Game &g, uint8_t who, int32_t ox, int32_t oy) {
    Marble &m = g.m[who];
    bool cx = (m.x >> 11) != (ox >> 11), cy = (m.y >> 11) != (oy >> 11);
    if (cx && cy) {
        if (m.vx > m.vy) cy = false;
        else if (m.vy > m.vx) cx = false;
    }
    if (cx) m.neg ^= 1;
    if (cy) m.neg ^= 2;
    m.x = ox;
    m.y = oy;
    uint16_t sp = m.vx > m.vy ? m.vx : m.vy;
    if (sp > 96 && who != INKY) event(g, E_WALL, who, (uint8_t)(sp >> 2), ox >> 8, oy >> 8, m.h >> 8);
}

static void lose(Game &g, uint8_t who, uint8_t why) {
    Marble &m = g.m[who];
    m.fails++;
    event(g, E_LOST, who, why, m.x >> 8, m.y >> 8, m.h >> 8);
    m.why = why;
    m.timer = 0;
    m.ground = 0;
    static const uint8_t ST[5] = {M_SHATTER, M_FALL, M_EATEN, M_SUCKED, M_PECKED};
    m.state = ST[why];
    if (who == INKY) {
        // knocked off: the guide's score selector 0 to whoever is racing
        m.state = M_GONE;
        event(g, E_INKY_OFF, YOU, 0, m.x >> 8, m.y >> 8, m.h >> 8);
    }
}

static void reform(Game &g, uint8_t who) {
    Marble &m = g.m[who];
    m.state = M_REFORM;
    m.timer = 0;
    m.timer2 = (uint8_t)(48 + (rnd(g) & 31) + 8);     // guide §5: 48 + (RNG & 31), and eight more
}

// Landing (guide §5): 24 ticks or more in the air breaks the marble, less
// dazes it; a launch's landing is spared (a long one dazes 95).
static void land(Game &g, uint8_t who) {
    Marble &m = g.m[who];
    uint8_t air = m.air;
    m.ground = 1;
    m.vz = 0;
    m.air = 0;
    if (m.spared) {
        m.spared = 0;
        m.launch = 0;
        m.daze = air >= 24 ? 95 : (uint8_t)(70 + air);
    } else if (air >= 24) {
        lose(g, who, L_SHATTER);
        return;
    } else {
        m.daze = (uint8_t)(70 + air);
    }
    if (air > 6 && who != INKY) event(g, E_LAND, who, air, m.x >> 8, m.y >> 8, m.h >> 8);
}

static bool inLaunch(const Game &g, int32_t x, int32_t y) {
    uint8_t cx = (uint8_t)(x >> 11), cy = (uint8_t)(y >> 11);
    for (const uint8_t *p = LAUNCH; *p != 0xFF; p += 5)
        if (*p == g.level && cx >= p[1] && cy >= p[2] && cx <= p[3] && cy <= p[4]) return true;
    return false;
}

static void pipeIn(Game &g, uint8_t who, uint8_t kind) {
    Marble &m = g.m[who];
    // which pipe (guide §7): the course's base plus the mouth's kind; on the
    // last two courses the player's slot picks it (one player: the first)
    static const uint8_t BASE[6] = {0, 0, 3, 4, 4, 6};
    uint8_t k = (uint8_t)(BASE[g.level] + (g.level >= 4 ? 0 : kind));
    m.state = M_PIPE;
    m.timer = 0;
    m.timer2 = k;
    m.ground = 0;
    event(g, E_PIPE, who, 0, m.x >> 8, m.y >> 8, m.h >> 8);
}

static void pipeOut(Game &g, uint8_t who) {
    Marble &m = g.m[who];
    const Pipe &p = PIPES[m.timer2];
    m.x = (int32_t)p.x4 << 10;
    m.y = (int32_t)p.y4 << 10;
    m.h = (int32_t)p.h * 256;
    m.vx = (uint16_t)iabs(p.vx2 * 2);
    m.vy = (uint16_t)iabs(p.vy2 * 2);
    m.neg = (uint8_t)((p.vx2 < 0 ? 1 : 0) | (p.vy2 < 0 ? 2 : 0));
    m.state = M_PLAY;
    m.ground = 1;
    m.daze = 0;
    m.cp = nearestPoint(g, m.x >> 8, m.y >> 8, m.cp);
    m.steer = (uint8_t)(m.cp + 1);
    event(g, E_PIPE, who, 1, m.x >> 8, m.y >> 8, m.h >> 8);
}

// The rolling, for the drawing: about the axis across the move, by distance / radius.
static void spin(Marble &m, int32_t dx, int32_t dy) {
    // dx, dy Q4 units; the kit's frame: x east, y north (the course's y runs
    // the other way); the angle (Q14) is the distance over the radius (7)
    int32_t s = fix::hypot(dx, dy);
    if (!s) return;
    int32_t ax = (dy * 16384) / s, ay = (dx * 16384) / s, ang = s * 146;
    for (; ang > 0; ang -= 4096) fix::roll(m.rot, ax, ay, ang > 4096 ? 4096 : ang);
}

// One tick of a marble in play (guide §4: the pad, depth, the move, turbo,
// the screen's edge, the floor, the surface).
static void roll(Game &g, uint8_t who, uint8_t pad) {
    Marble &m = g.m[who];
    if (m.ground && m.grip && m.daze < 80) {
        uint16_t a = who == INKY ? (uint16_t)(12 + g.level) : 9;
        if (pad & P_PY) axisAcc(m, 1, false, a);
        if (pad & P_PX) axisAcc(m, 0, false, a);
        if (pad & P_NY) axisAcc(m, 1, true, a);
        if (pad & P_NX) axisAcc(m, 0, true, a);
    }
    if (m.ground) {
        m.vz = -4 * 256;                                // the probe
    } else if (m.vz > 0) {
        m.vz = (int16_t)(m.vz - 25);
        if (m.vz <= 0) m.vz = -240;                     // the apex snaps
    } else {
        m.vz = (int16_t)(m.vz - 10);
        if (m.vz < -768) m.vz = -768;
    }
    int32_t ox = m.x, oy = m.y, oh = m.h;
    m.h += m.vz;
    integrate(m);
    if ((pad & P_TURBO) && !(g.ticks & 1) && m.grip && (m.ground || m.launch)) integrate(m);
    if (m.launch) m.launch--;
    // the screen's edge: the move undone, the speeds swapped and halved, turned back in
    int32_t d = (m.x - m.y) >> 8;
    if (d < -121 || d > 120) {
        m.x = ox; m.y = oy;
        uint16_t t = m.vx;
        m.vx = (uint16_t)(m.vy >> 1);
        m.vy = (uint16_t)(t >> 1);
        m.neg = d < 0 ? 2 : 1;
    }
    Floor f;
    bool on = floorAt(g, m.x, m.y, f, m.slab);
    if (on) m.slab = f.slab;
    if (m.ground) {
        int32_t dz = on ? f.h - m.h : -1;
        if (dz > 8 * 256) {
            m.h = oh;
            wall(g, who, ox, oy);
            on = floorAt(g, m.x, m.y, f, m.slab);
            if (!on) return;
            m.h = f.h;
        } else if (dz < 256) {
            // the floor fell away (guide §5: up 3, a 0.5 fall begins)
            if (who == INKY && !m.hit) {
                // INKY never rolls off an edge, unless just knocked (guide §7)
                m.x = ox; m.y = oy; m.h = oh;
                m.vx = m.vy = 0;
                return;
            }
            m.ground = 0;
            m.air = 0;
            bool edge = inLaunch(g, ox, oy);
            if (edge) m.spared = 1;                     // a launch edge spares the landing
            if (m.launch || (edge && (pad & P_TURBO))) {
                // ... and with A, no drop at first and turbo keeps working
                m.h = oh;
                m.vz = 0;
                m.launch = 32;
            } else {
                m.h += 3 * 256;
                m.vz = -128;
            }
        } else {
            m.h = f.h;
        }
    } else {
        if (on && f.sp != 0xFF && f.sp >> 5 == SP_RETRACT && f.h - m.h > 3 * 256) {
            // under a retracting segment (it came back up over the marble):
            // its lower plane catches it (guide §5)
            f.h = (int32_t)RETRACT_LOW * 256;
        }
        int32_t dz = on ? f.h - m.h : -1;
        if (dz > 3 * 256) {
            wall(g, who, ox, oy);                       // into the side of something
        } else if (dz >= 256 && m.vz <= 0) {
            m.h = f.h;
            land(g, who);
            if (m.state != M_PLAY) return;
        } else if (!on && m.air >= 30 && !m.spared) {
            lose(g, who, L_FALL);                       // off the course: gone into the void
            return;
        }
    }
    spin(m, (m.x - ox) >> 4, (m.y - oy) >> 4);
    if ((g.ticks & 63) == who) fix::orthonormalise(m.rot);     // the rolling's rounding, now and then
    if (!m.ground) {
        if (m.air < 255) m.air++;
        return;
    }
    // the surface (guide §6): the grip of this floor counts from now on
    m.grip = f.mat != MT_SLICK;
    if (f.sp != 0xFF) {
        uint8_t kind = f.sp >> 5;
        if (kind == SP_PIPE && who != INKY) { pipeIn(g, who, f.sp & 31); return; }
        if (kind == SP_CATAPULT && !g.catapult && who != INKY) {
            g.catapult = 1;
            g.catWho = who;
            m.state = M_THROWN;
            stop(m);
            return;
        }
    }
    if (f.mat == MT_PISTON && who != INKY) {
        int8_t k = pistonAt(m.x >> 8, m.y >> 8);
        if (k >= 0 && g.piston[k] == 1) {
            // a rising piston throws the marble up (guide §5: 832 up)
            m.ground = 0;
            m.vz = 832;
            m.air = 0;
            m.spared = 1;
            axisAcc(m, 0, ((m.x >> 8) & 7) < 4, 32);
            axisAcc(m, 1, ((m.y >> 8) & 7) < 4, 32);
            event(g, E_POP, who, 0, m.x >> 8, m.y >> 8, m.h >> 8);
            return;
        }
    }
    if (f.sx || f.sy) {
        // slopes push downhill (uphill on topsy turvy), a quarter as hard once
        // you already roll their way; a one-way slope rubs the other axis
        bool rev = g.L->flags & LF_REVERSE;
        for (uint8_t axis = 0; axis < 2; axis++) {
            int8_t s = axis ? f.sy : f.sx;
            if (!s) {
                drag(axis ? m.vy : m.vx, 1);
                continue;
            }
            bool down = (s > 0) != rev;                 // the push is toward -axis
            uint16_t amt = (uint16_t)(2 * iabs(s));
            if (g.level == 3 && !m.grip && !down) amt *= 4;   // the high wire's slick chutes
            if ((((m.neg >> axis) & 1) != 0) == down) amt >>= 2;
            axisAcc(m, axis, down, amt);
        }
    } else if (m.grip) {
        uint16_t dx = 2, dy = 2;
        if (f.mat == MT_STICKY) dx = dy = 4;
        else if (f.mat == MT_GROOVE) dy = 4;
        drag(m.vx, dx);
        drag(m.vy, dy);
        if (f.mat == MT_DRIFT) {
            if (!m.vx) m.vx = 8;
            if (!m.vy) m.vy = 8;
        }
    }
    if (f.mat == MT_GOAL && who != INKY) {
        m.state = M_DONE;
        event(g, E_GOAL, who, 0, m.x >> 8, m.y >> 8, m.h >> 8);
    }
    if (m.daze) m.daze--;
}

// ------------------------------------------------------------------ contacts (guide §7)

// The shared contact shape: integer |dx| < 8, |dy| < 4 (8 for a vacuum's
// mouth), |dz| < 12.
static bool touch(const Marble &m, int32_t x, int32_t y, int32_t h, uint8_t wy) {
    return iabs((m.x >> 8) - x) < 8 && iabs((m.y >> 8) - y) < wy && iabs((m.h >> 8) - h) < 12;
}

// The knock: a direction from the table, its weights to each axis, the
// marble pushed away from x, y (`times` times: INKY's doubles).
static void push(Marble &m, int32_t x, int32_t y, uint8_t times) {
    int32_t dx = (m.x >> 8) - x, dy = (m.y >> 8) - y;
    uint8_t col = (uint8_t)(iabs(dx) > 7 ? 7 : iabs(dx)), row = (uint8_t)(iabs(dy) * 2 > 7 ? 7 : iabs(dy) * 2);
    uint16_t wx = (uint16_t)(4 * CONTACT_DIR[row * 8 + col] + 3), wy = (uint16_t)(255 - wx);
    while (times--) {
        axisAcc(m, 0, dx < 0, wx);
        axisAcc(m, 1, dy < 0, wy);
    }
}

// The contact checks look at the player on ticks 1 mod 4 (the second
// player had ticks 3 mod 4: guide §7), while it is in play.
static int8_t victim(const Game &g) {
    return (g.ticks & 3) == 1 && playing(g.m[YOU]) && !g.star ? (int8_t)YOU : (int8_t)-1;
}

static void marbleKnocks(Game &g) {
    if (!g.inky || g.m[INKY].state != M_PLAY) return;
    int8_t w = victim(g);
    if (w < 0) return;
    Marble &v = g.m[w], &k = g.m[INKY];
    if (!touch(v, k.x >> 8, k.y >> 8, k.h >> 8, 4)) return;
    int32_t vx = v.x >> 8, vy = v.y >> 8;
    push(v, k.x >> 8, k.y >> 8, 2);                     // INKY hits twice as hard
    push(k, vx, vy, 1);
    k.hit = 16;                                         // ... and can now be knocked off an edge
    event(g, E_KNOCK, (uint8_t)w, 2, vx, vy, v.h >> 8);
}

// INKY steers every 8 ticks: at the racer nearest its anchor when one is
// within 48 of it and at its height, else back to the anchor (guide §7).
static uint8_t inkyPad(Game &g) {
    Marble &k = g.m[INKY];
    if ((g.ticks & 7) == 0) {
        uint8_t sel = k.timer2 & 15, mode = k.timer2 >> 4;
        int32_t ax = INKY_HOME[sel * 2], ay = INKY_HOME[sel * 2 + 1];
        int32_t tx = ax, ty = ay, best = 48;
        const Marble &p = g.m[YOU];
        if (playing(p) && p.ground) {
            int32_t d = iabs((p.x >> 8) - ax) + iabs((p.y >> 8) - ay);
            int32_t dz = (k.h >> 8) - (p.h >> 8);
            if (d < best && dz >= 0 && dz <= 8) { tx = p.x >> 8; ty = p.y >> 8; }
        }
        int32_t dx = tx - (k.x >> 8), dy = ty - (k.y >> 8);
        uint8_t s = 0;
        if (mode != 2) s |= dx > 1 ? P_PX : dx < -1 ? P_NX : 0;
        s |= dy > 1 ? P_PY : dy < -1 ? P_NY : 0;
        k.steer = s;
    }
    if (k.hit) k.hit--;
    return k.steer;
}

// ------------------------------------------------------------------ the hazards

static const int8_t DIRX[5] = {0, -1, 0, 0, 1}, DIRY[5] = {0, 0, -1, 1, 0};

// The patrol script: the next step (loops jump back).
static uint8_t scriptStep(Ent &e) {
    uint8_t c = SCRIPTS[e.pc];
    if (c & 0x80) { e.pc = (uint8_t)(e.pc - (c & 127)); c = SCRIPTS[e.pc]; }
    e.pc++;
    return c;
}

// Take the next patrol step: its direction, over `services` services.
static void nextStep(Ent &e, uint8_t services) {
    uint8_t c = scriptStep(e) & 7;
    if (c > 4) c = 0;
    e.dx = DIRX[c];
    e.dy = DIRY[c];
    e.t2 = services;
    e.tx = e.x; e.ty = e.y;
}

static void stunBy(Game &g, uint8_t w, Ent &e) {
    Marble &m = g.m[w];
    m.vx = m.vy = 0;
    m.daze = 120;
    e.who = w;
    e.state = 1;                    // settle, then charge
    e.t = 0;
    event(g, E_STUN, w, 0, e.x, e.y, e.h);
}

// ZIG (the hopping coil): patrols its script a unit a service (every 4
// ticks, 8 a step); touching it stops the marble dead and dazes it 120; it
// then charges 24, hops (4 up, 1/8 down a tick) to where the marble was,
// lands 23 and walks home. Near a marble it may attack on its own.
static void zig(Game &g, Ent &e, uint8_t idx) {
    int8_t w = victim(g);
    switch (e.state) {
    case 0:     // patrol
        if (w >= 0 && touch(g.m[w], e.x, e.y, e.h, 4)) { stunBy(g, (uint8_t)w, e); break; }
        if ((g.ticks & 3) != (e.sel & 3)) break;
        {
            const Marble &m = g.m[YOU];
            if (playing(m) && m.ground && iabs(px(g, YOU) - e.x) + iabs(py(g, YOU) - e.y) < 36 && (rnd(g) & 0x30) == 0) {
                e.who = YOU;
                e.state = 1;
                e.t = 0;
                return;
            }
        }
        if (!e.t2) nextStep(e, 8);
        e.x = (int16_t)(e.x + e.dx);
        e.y = (int16_t)(e.y + e.dy);
        e.t2--;
        break;
    case 1:     // charge
        if (++e.t >= 24) {
            // hop at where the marble is now; a target over the void: hop in place
            Floor f;
            const Marble &m = g.m[e.who];
            int32_t tx = m.x >> 8, ty = m.y >> 8;
            if (!floorAt(g, tx * 256, ty * 256, f) || iabs((f.h >> 8) - e.h) > 24) { tx = e.x; ty = e.y; }
            e.tx = (int16_t)tx;
            e.ty = (int16_t)ty;
            e.state = 2;
            e.t = 0;
        }
        break;
    case 2:     // the hop: 64 ticks (4 up, an eighth down a tick)
        if (++e.t == 64) {
            e.x = e.tx; e.y = e.ty;
            Floor f;
            if (floorAt(g, (int32_t)e.x * 256, (int32_t)e.y * 256, f)) e.h = (int16_t)(f.h >> 8);
            e.state = 3;
            e.t = 0;
        }
        break;
    case 3:     // land
        if (++e.t >= 23) { e.state = 4; e.t = 0; }
        break;
    case 4: {   // walk home, twice as fast, then pick up the script again
        if (g.ticks & 1) break;
        if (e.x != e.hx) e.x = (int16_t)(e.x + (e.hx > e.x ? 1 : -1));
        else if (e.y != e.hy) e.y = (int16_t)(e.y + (e.hy > e.y ? 1 : -1));
        else { e.state = 0; e.pc = e.prm; e.t2 = 0; }
        Floor f;
        if (floorAt(g, (int32_t)e.x * 256, (int32_t)e.y * 256, f)) e.h = (int16_t)(f.h >> 8);
        break;
    }
    }
}

// GOO (the acid pool): slides along its script 8 units every 12 ticks;
// touching it is the end: the marble dissolves into it (40 ticks), and the
// pool waits until it is gone.
static void goo(Game &g, Ent &e) {
    if (e.state == 1) {
        if (g.m[e.who].state != M_EATEN) e.state = 0;
        return;
    }
    int8_t w = victim(g);
    if (w >= 0 && touch(g.m[w], e.x, e.y, e.h, 4)) {
        Marble &m = g.m[w];
        lose(g, (uint8_t)w, L_EATEN);
        m.ax = e.x; m.ay = e.y;
        stop(m);
        e.state = 1;
        e.who = (uint8_t)w;
        return;
    }
    if (g.ticks & 1) return;
    if (!e.t2) nextStep(e, 6);
    e.t2--;
    // 8 units over 6 services (the guide's six fractional probe samples)
    e.x = (int16_t)(e.tx + e.dx * (8 * (6 - e.t2)) / 6);
    e.y = (int16_t)(e.ty + e.dy * (8 * (6 - e.t2)) / 6);
}

// A VACUUM (guide §7): wakes for a grounded marble within 28 (checked every
// 4 ticks), opens (1-19), sucks (20-27, again and again) and closes (28-47)
// after 16 ticks without one. Sucking, it pulls a marble within 16 along y
// toward it and along x by the original's slip (it compares the x of the
// marble whose slot the victim's old y sign names: for the player, itself,
// so +x); a marble in its mouth's middle is swallowed (6 x 16 ticks).
static void vacuum(Game &g, Ent &e) {
    uint8_t sel = e.sel;
    if (e.t) {
        e.t++;
        if (e.t == 28 && e.t2 < 16) e.t = 20;           // still someone there: keep sucking
        if (e.t >= 48) e.t = 0;
    }
    if (e.t2 < 255) e.t2++;                             // ticks without a detection
    if ((g.ticks & 3) == (sel & 3)) {
        const Marble &m = g.m[YOU];
        if (playing(m) && m.ground && iabs(px(g, YOU) - e.x) + iabs(py(g, YOU) - e.y) < 28) {
            e.t2 = 0;
            if (!e.t) e.t = 1;
        }
    }
    if (e.t < 20 || e.t > 27) return;
    {
        Marble &m = g.m[YOU];
        int32_t d = iabs(px(g, YOU) - e.x) + iabs(py(g, YOU) - e.y);
        if (playing(m) && m.ground && !g.star && d < 16) {
            uint16_t amt = sel >= 4 ? 8 : 2;
            // the slip: x is compared with the x of the player slot the old y
            // sign names: its own (so +x), or the idle second player's start
            int32_t srcX = (m.neg & 2) ? g.L->sx2 * 8 + 4 : m.x >> 8;
            axisAcc(m, 1, e.y < py(g, YOU), amt);
            axisAcc(m, 0, srcX < (m.x >> 8), amt);
        }
    }
    // the mouth: three probes across it
    int8_t w = victim(g);
    if (w < 0) return;
    Marble &m = g.m[w];
    int32_t qx = e.x + (sel < 4 ? 16 : 0), qy = e.y + (sel < 4 ? 0 : 16);
    for (uint8_t k = 0; k < 3; k++) {
        if (touch(m, qx, qy, e.h, 8)) {
            if (k == 1) {
                lose(g, (uint8_t)w, L_SUCKED);
                m.ax = (int16_t)qx; m.ay = (int16_t)qy;
                stop(m);
            } else {
                push(m, qx, qy, 1);
            }
            return;
        }
        if (sel < 4) qy -= 8; else qx -= 8;
    }
}

// A HAMMER (guide §7): starts when the frame clock's low 7 bits meet its
// slot in a pattern that shifts every 256 ticks, swings for 55 ticks, and
// strikes at its foot (and 8 further back mid-swing): a knock and a daze 30.
static void hammer(Game &g, Ent &e, uint8_t idx, int32_t camTop) {
    if (!e.t) {
        int32_t sy = (e.x + e.y) / 4 - e.h / 2;
        if (sy > camTop && sy < camTop + 128 && (g.ticks & 127) == HAMMER_AT[(e.prm & 3) | g.hammerPhase]) e.t = 1;
        return;
    }
    if (++e.t >= 56) { e.t = 0; return; }
    int8_t w = victim(g);
    if (w < 0) return;
    Marble &m = g.m[w];
    bool hit = touch(m, e.x, e.y, e.h, 4) || (e.t >= 20 && e.t <= 35 && touch(m, e.x, e.y - 8, e.h, 4));
    if (!hit) return;
    push(m, e.x, e.y, 1);
    m.daze = 30;
    event(g, E_STRUCK, (uint8_t)w, 0, m.x >> 8, m.y >> 8, m.h >> 8);
    (void)idx;
}

// A BIRD (guide §7): appears (24), flies along -x at 256 or 496 (it may
// switch at every 32nd tick of flight), turns at its end (32), vanishes
// (24) and comes again. Its touch is the end of the marble (a death of its
// own, 35-67 ticks).
static void bird(Game &g, Ent &e) {
    switch (e.state) {
    case 0:     // waiting off stage
        if (++e.t >= 40) { e.state = 1; e.t = 0; e.x = e.hx; e.y = e.hy; e.vx = 0x100; e.t2 = 0; }
        return;
    case 1:     // appearing
        if (++e.t >= 24) { e.state = 2; e.t = 0; }
        return;
    case 2: {   // flying
        e.t2++;
        if (!(e.t2 & 31) && (rnd(g) & BIRD_MASK[e.prm % 6]) == 0) e.vx ^= 0xF0;
        e.t = (uint8_t)(e.t + (e.vx & 0xFF));
        e.x = (int16_t)(e.x - 1 - (e.t < (e.vx & 0xFF) ? 1 : 0));
        if (e.x <= (int16_t)BIRD_END[e.prm % 6]) { e.state = 3; e.t = 0; }
        int8_t w = victim(g);
        if (w >= 0 && touch(g.m[w], e.x, e.y, e.h, 4)) {
            Marble &m = g.m[w];
            lose(g, (uint8_t)w, L_PECKED);
            stop(m);
            m.timer2 = (uint8_t)(35 + (rnd(g) & 31));
        }
        return;
    }
    case 3:     // turning
        if (++e.t >= 32) { e.state = 4; e.t = 0; }
        return;
    default:    // vanishing
        if (++e.t >= 24) { e.state = 0; e.t = 0; }
        return;
    }
}

// MINIS (guide §7): little copies of the hazards in a walled yard; they run
// from a marble within 24 (the steel one on both axes, the others on one),
// sliding along the yard's walls; catching one adds 3 seconds. Every other
// one never moves (the original's slot quirk).
static bool miniFree(int32_t x, int32_t y) {
    int32_t cx = (x - 624) >> 3, cy = (y - 624) >> 3;
    if (cx < 0 || cy < 0 || cx > 15 || cy > 15) return false;
    uint8_t b = MINI_MASK[cx * 2 + (cy >> 3)];
    return !((b >> (cy & 7)) & 1);
}

static void mini(Game &g, Ent &e, uint8_t idx) {
    if (e.state) { if (e.t < 255) e.t++; return; }      // caught: its remains linger
    int8_t w = victim(g);
    if ((((g.ticks >> 2) & 1) == (idx & 1)) && w >= 0 && touch(g.m[w], e.x, e.y, e.h, 4)) {
        e.state = 1;
        e.t = 0;
        event(g, E_BONUS, (uint8_t)w, 3, e.x, e.y, e.h);
        return;
    }
    if (!(g.ticks & 1) || !(idx & 1)) return;
    uint8_t kind = e.prm >> 4;
    int32_t hx = 512 + MINI_HOME[e.sel % 6 * 2], hy = 512 + MINI_HOME[e.sel % 6 * 2 + 1];
    int32_t tx = hx - e.x, ty = hy - e.y;
    if (playing(g.m[YOU])) {
        int32_t dx = px(g, YOU) - e.x, dy = py(g, YOU) - e.y;
        if (iabs(dx) + iabs(dy) < 24) { tx = -dx; ty = -dy; }
    }
    if ((g.ticks & 63) == (idx & 63) && kind) e.dx = (int8_t)(rnd(g) & 1);   // one axis at a time
    int8_t sx = (int8_t)(tx > 0 ? 1 : tx < 0 ? -1 : 0), sy = (int8_t)(ty > 0 ? 1 : ty < 0 ? -1 : 0);
    if (kind) { if (e.dx) sy = 0; else sx = 0; }
    if (kind == 2 && (g.ticks & 2)) return;             // the little coil is half as quick
    if (sx && miniFree(e.x + sx * 4, e.y)) e.x = (int16_t)(e.x + sx);
    if (sy && miniFree(e.x, e.y + sy * 4)) e.y = (int16_t)(e.y + sy);
}

// ------------------------------------------------------------------ the course's machines

static void pistons(Game &g) {
    if (!(g.ticks & 1)) return;
    for (uint8_t k = 0; k < NPISTON; k++)
        if (g.piston[k]) g.piston[k] = (uint8_t)((g.piston[k] + 1) & 15);
    // a group runs while a marble is in its rectangle
    for (uint8_t k = 0; k < 3; k++) {
        const uint8_t *r = PISTON_RECT + k * 4;
        int32_t cx = px(g, YOU) >> 3, cy = py(g, YOU) >> 3;
        g.pgOff[k] = !(playing(g.m[YOU]) && cx >= r[0] && cx < r[1] && cy >= r[2] && cy < r[3]);
    }
    // only the first running group in the order [0,1,2] or [2,1,2] (guide §7)
    static const uint8_t ORDER[6] = {0, 1, 2, 2, 1, 2};
    const uint8_t *o = ORDER + ((g.ticks & 2) ? 3 : 0);
    for (uint8_t j = 0; j < 3; j++) {
        uint8_t k = o[j];
        if (g.pgOff[k]) { g.pgWait[k] = 0; continue; }
        if (g.pgWait[k]) { g.pgWait[k]--; return; }
        const uint8_t *p = PISTON_PROG[k];
        for (uint8_t guard = 0; guard < 64; guard++) {
            uint8_t c = p[g.pgPc[k]];
            if (c == 0xFF) { g.pgPc[k] = 0; continue; }
            g.pgPc[k]++;
            if (c < NPISTON) g.piston[c] = 1;
            else if ((c & 0xC0) == 0x40) { g.pgWait[k] = (uint8_t)((c & 63) - 1); break; }
            else if (c == 0xC0) { if (--g.pgRep[k]) g.pgPc[k] = g.pgBody[k]; }
            else if (c & 0x80) { g.pgRep[k] = c & 63; g.pgBody[k] = g.pgPc[k]; }
        }
        return;
    }
}

// The catapult's arm (guide §7): three poses, then the throw.
static const int16_t CAT_X[3] = {488, 479, 468}, CAT_H[3] = {-108, -96, -82};

static void catapult(Game &g) {
    if (!g.catapult) return;
    uint8_t &c = g.catapult;
    if (c < 6) { if (!(g.ticks & 3)) c++; }
    else c = (uint8_t)((c + 1) & 31);
    Marble &m = g.m[g.catWho];
    if (m.state != M_THROWN) return;
    uint8_t pose = c >> 3;
    if (pose >= 2 || !c) {
        m.x = (int32_t)CAT_X[2] << 8;
        m.y = 447 << 8;
        m.h = (int32_t)CAT_H[2] * 256;
        m.state = M_PLAY;
        m.ground = 0;
        m.air = 0;
        m.vx = 384;
        m.vy = 0;
        m.neg = 1;
        m.vz = 896;
        m.spared = 1;
        event(g, E_THROW, g.catWho, 0, m.x >> 8, m.y >> 8, m.h >> 8);
        return;
    }
    m.x = (int32_t)CAT_X[pose] << 8;
    m.y = 447 << 8;
    m.h = (int32_t)CAT_H[pose] * 256;
}

// The retracting floor (guide §7): 23 phases, holding at 5, 11, 16 and 22
// until the clock's 32-tick boundary.
static void retract(Game &g) {
    uint8_t p = g.retract;
    if ((p == 5 || p == 11 || p == 16 || p == 22) && (g.ticks & 31)) return;
    g.retract = (uint8_t)(p >= 22 ? 0 : p + 1);
}

// The wave (guide §7): a crest (two, once the first is half way) runs along
// +x over the strip x 552-727, y 600-631; on its back the marble is pushed
// back, on its face forward, and always a little along -y.
static void wave(Game &g) {
    if (!(g.ticks & 3)) {
        g.wave = (uint8_t)(g.wave + 1 >= 46 ? 0 : g.wave + 1);
    }
    if (!g.wave2 && (g.ticks & 1) && g.wave == 22) { g.wave2 = 22; g.wave = 0; }
    g.waveOff = 0;
    Marble &m = g.m[YOU];
    if (!playing(m) || g.star) return;
    int32_t x = m.x >> 8, y = m.y >> 8;
    if (x < 552 || x >= 728 || y < 600 || y >= 632) return;
    for (uint8_t c = 0; c < (g.wave2 ? 2 : 1); c++) {
        uint8_t ph = c ? (uint8_t)((g.wave + 22) % 46) : g.wave;
        int32_t start = 548 + 4 * (ph < 3 ? 3 : ph) + (ph >= 3 ? (int32_t)(g.ticks & 3) : 0);
        int32_t k = x - start;
        if (k < 0 || k >= 32) continue;
        uint8_t p = WAVE_CREST[k];
        if (p == 255) {
            if (!(g.ticks & 3)) m.x += 256;             // the ridge carries it over, a unit a step
            m.neg &= (uint8_t)~1;
            g.waveOff = 23;
            continue;
        }
        uint8_t amp = ph < 16 ? WAVE_AMP[ph] : 0;
        if (p <= amp) continue;
        uint8_t o = (uint8_t)(p - amp);
        g.waveOff = (int8_t)o;
        // the shove: four times the lift (the guide), every fourth step of
        // the wave (so a marble can still turn off it); a little toward -y
        if (!(g.ticks & 15)) axisAcc(m, 0, k < 15, (uint16_t)(o * 4));
        if (!(g.ticks & 1)) axisAcc(m, 1, true, 3);
    }
}

// ------------------------------------------------------------------ the tick

// Where a marble is along the route's leg into point w: 0..256 (past the
// leg's end beyond 256), and how far it is from the leg's line.
static int32_t along(const Game &g, uint8_t w, int32_t x, int32_t y, int32_t *off) {
    int32_t ax = routeX(g, w - 1), ay = routeY(g, w - 1), bx = routeX(g, w), by = routeY(g, w);
    int32_t abx = bx - ax, aby = by - ay, len2 = abx * abx + aby * aby;
    if (!len2) { if (off) *off = 0; return 256; }
    int32_t t = ((x - ax) * abx + (y - ay) * aby) * 256 / len2;
    if (off) *off = iabs((x - ax) * aby - (y - ay) * abx) / (fix::hypot(abx, aby) | 1);
    return t;
}

// A route point the marble leaves by a jump (a pipe, the catapult, a launch edge).
static bool jumpPoint(const Game &g, uint8_t w) {
    return (g.L->route[w * 2] & g.L->route[w * 2 + 1]) >> 7;
}

// A route point a marble can come back on: not on the wave's strip, not on
// a segment of floor that comes and goes.
static bool safePoint(const Game &g, uint8_t i) {
    int32_t x = routeX(g, i), y = routeY(g, i);
    if (g.level == 2 && x >= 552 && x < 728 && y >= 600 && y < 632) return false;
    Floor f;
    return !floorAt(g, x * 256, y * 256, f) || f.sp == 0xFF || f.sp >> 5 != SP_RETRACT;
}

static void track(Game &g, uint8_t who) {
    // follow the route: a point reached (or its leg run past) becomes the
    // marble's respawn point and the next one its target; a marble far off
    // every leg (thrown, piped) picks up the nearest point ahead
    Marble &m = g.m[who];
    if (!playing(m) || !m.ground) return;
    // how long it has crawled (the driver backs off and tries again)
    if (m.vx + m.vy < 24) { if (++m.timer > 140) m.timer = 0; }
    else if (m.timer < 100) m.timer = 0;
    uint8_t n = g.L->nroute;
    int32_t x = m.x >> 8, y = m.y >> 8;
    if (m.steer == 0) m.steer = 1;
    for (uint8_t guard = 0; guard < 4 && m.steer < n; guard++) {
        int32_t off, t = along(g, m.steer, x, y, &off);
        int32_t d = iabs(routeX(g, m.steer) - x) + iabs(routeY(g, m.steer) - y);
        if (off > 48 && ((g.ticks + who) & 15) == 0) {
            uint8_t k = nearestPoint(g, x, y, m.cp);
            m.cp = k;
            m.steer = (uint8_t)(k + 1);
            continue;
        }
        if ((d > 10 && t < 256) || jumpPoint(g, m.steer)) break;
        if (safePoint(g, m.steer)) { m.cp = m.steer; m.fails = 0; }
        m.steer++;
        m.timer2 = 0;
    }
}

static void states(Game &g, uint8_t who) {
    Marble &m = g.m[who];
    m.timer++;
    switch (m.state) {
    case M_SHATTER: if (m.timer >= 40) { m.state = M_SWEEP; m.timer = 0; } break;
    case M_SWEEP: if (m.timer >= 60) reform(g, who); break;
    case M_FALL: if (m.timer >= 40) reform(g, who); break;
    case M_EATEN:
        // pulled into the pool a unit every 4 ticks
        if (!(g.ticks & 3)) {
            m.x += m.x >> 8 < m.ax ? 256 : m.x >> 8 > m.ax ? -256 : 0;
            m.y += m.y >> 8 < m.ay ? 256 : m.y >> 8 > m.ay ? -256 : 0;
        }
        if (m.timer >= 40) reform(g, who);
        break;
    case M_SUCKED: if (m.timer >= 96) reform(g, who); break;
    case M_PECKED: if (m.timer >= m.timer2) reform(g, who); break;
    case M_PIPE: if (m.timer >= PIPES[m.timer2].hold) pipeOut(g, who); break;
    case M_REFORM:
        if (m.timer == 1) {
            uint8_t cp = m.cp;
            place(g, who, routeX(g, cp), routeY(g, cp));
            m.state = M_REFORM;
            m.steer = (uint8_t)(cp + 1);
        }
        if (m.timer >= m.timer2) { m.state = M_PLAY; event(g, E_RESPAWN, who, 0, m.x >> 8, m.y >> 8, m.h >> 8); }
        break;
    case M_DONE:
        m.vx = (uint16_t)(m.vx * 7 / 8);
        m.vy = (uint16_t)(m.vy * 7 / 8);
        integrate(m);
        break;
    }
}

// The camera the hazards wake on: the screen's centre (the original's
// framing) following the player, units / 4 down the course.
static void follow(Game &g, bool snap) {
    const Marble &m = g.m[YOU];
    int32_t h = m.h >> 8;
    if (h < g.lowH - 24) h = g.lowH - 24;
    int32_t want = ((m.x + m.y) >> 10) - h / 2 + ((g.L->flags & LF_UP) ? -14 : 8);
    if (snap) g.cam = want;
    else if (m.state != M_PIPE) g.cam += (want - g.cam) / 6;
}

void tick(Game &g, uint8_t you) {
    g.nev = 0;
    g.ticks++;
    follow(g, false);
    if ((g.ticks & 255) == 0) g.hammerPhase = (uint8_t)((g.hammerPhase + 4) & 12);
    // the time star (guide §7) on the middle four courses, once a
    // course and three times a game: the racers freeze 127 ticks, then +10 s
    if (g.star) {
        if (--g.star == 0) event(g, E_STAR_END, YOU, 10, px(g, YOU), py(g, YOU), pz(g, YOU));
    } else if (g.level >= 1 && g.level <= 4 && !g.starHere && g.starsGame < 3 && playing(g.m[YOU]) &&
               g.m[YOU].ground && rnd(g) == 0x52 && (g.ticks & 31) == 13) {
        g.star = 127;
        g.starHere = 1;
        g.starsGame++;
        event(g, E_STAR, YOU, 0, px(g, YOU), py(g, YOU), pz(g, YOU));
    }
    for (uint8_t w = 0; w < NMARBLES; w++) {
        Marble &m = g.m[w];
        if (m.state == M_OFF || m.state == M_GONE) continue;
        if (w == INKY && !g.inky) continue;
        if (g.star && w != INKY) continue;
        if (m.state == M_PLAY) {
            uint8_t pad = w == YOU ? you : inkyPad(g);
            roll(g, w, pad);
            track(g, w);
            if (w != INKY && m.h < ((int32_t)g.lowH - 120) * 256) lose(g, w, L_FALL);
        } else {
            states(g, w);
        }
        if (w == INKY && m.state != M_PLAY && m.state != M_GONE) {
            // knocked off (or broken): gone for good, and the score to the racers
            lose(g, INKY, L_FALL);
        }
    }
    marbleKnocks(g);
    int32_t camTop = g.cam - 64;
    for (uint8_t i = 0; i < g.nents; i++) {
        Ent &e = g.ents[i];
        switch (e.type) {
        case T_ZIG: zig(g, e, i); break;
        case T_GOO: goo(g, e); break;
        case T_VACUUM: vacuum(g, e); break;
        case T_HAMMER: hammer(g, e, i, camTop); break;
        case T_BIRD: bird(g, e); break;
        case T_MINI: mini(g, e, i); break;
        default: break;
        }
    }
    switch (g.level) {
    case 2: wave(g); break;
    case 3: pistons(g); catapult(g); break;
    case 5: retract(g); break;
    }
}

// ------------------------------------------------------------------ the autopilot

// Can a marble roll straight from x, y (at height h, Q8) to tx, ty? (sampled)
static bool clearWay(const Game &g, int32_t x, int32_t y, int32_t tx, int32_t ty, int32_t h) {
    for (uint8_t k = 1; k <= 3; k++) {
        Floor f;
        int32_t sx = x + (tx - x) * k / 3, sy = y + (ty - y) * k / 3;
        if (!floorAt(g, sx * 256, sy * 256, f) || f.h < h - 6 * 256 || f.h > h + 5 * 256) return false;
        h = f.h;
    }
    return true;
}

// The retracting segment under a point (0xFF none).
static uint8_t segmentAt(const Game &g, int32_t x, int32_t y) {
    Floor f;
    if (!floorAt(g, x * 256, y * 256, f) || f.sp == 0xFF || f.sp >> 5 != SP_RETRACT) return 0xFF;
    return f.sp & 31;
}

// Is a segment up for every tick from `from` to `to` ticks from now? (the
// floor's controller run ahead)
static bool segmentUp(const Game &g, uint8_t grp, int32_t from, int32_t to) {
    uint8_t a = RETRACT[grp * 2], b = RETRACT[grp * 2 + 1], p = g.retract;
    for (int32_t k = 0; k < to; k++) {
        if (k >= from && (a <= b ? p >= a && p < b : p >= a || p < b)) return false;
        uint32_t t = g.ticks + (uint32_t)k;
        if (!((p == 5 || p == 11 || p == 16 || p == 22) && ((t + 1) & 31))) p = (uint8_t)(p >= 22 ? 0 : p + 1);
    }
    return true;
}

// The retracting floor: 0 go (flat out), 1 wait, 2 back off.
static uint8_t segmentPlan(const Game &g, int32_t x, int32_t y, int32_t dx, int32_t dy, int32_t speed) {
    int32_t d = fix::hypot(dx, dy) | 1;
    uint8_t own = segmentAt(g, x, y);
    int32_t v = speed > 150 ? speed : 150;                  // Q8 units a tick, as it will go
    for (int32_t k = 4; k <= 40; k += 4) {
        uint8_t grp = segmentAt(g, x + dx * k / d, y + dy * k / d);
        if (grp == 0xFF || grp == own) continue;
        int32_t arrive = k * 256 / v, cross = 40 * 256 / v;
        if (segmentUp(g, grp, arrive, arrive + cross)) return 0;
        // not now: wait where it is, unless its own segment drops first
        return own != 0xFF && !segmentUp(g, own, 0, 48) ? 2 : 1;
    }
    return 0;
}

// A hazard near a point (the autopilot keeps clear).
static bool danger(const Game &g, int32_t x, int32_t y, int32_t h) {
    for (uint8_t i = 0; i < g.nents; i++) {
        const Ent &e = g.ents[i];
        int32_t d = iabs(e.x - x) + iabs(e.y - y);
        if (iabs(e.h - h) > 16) continue;
        switch (e.type) {
        case T_GOO: if (d < 22) return true; break;
        case T_ZIG: if (d < 20 && e.state == 0) return true; break;
        case T_BIRD: if (d < 20 && e.state == 2) return true; break;
        case T_HAMMER: if (d < 14 && e.t) return true; break;
        case T_VACUUM: if (d < 24 && e.t >= 16 && e.t < 30) return true; break;
        }
    }
    return false;
}

// Follow the route: aim a little way ahead along its legs (further the
// faster it rolls), at a speed the skill and the room there allow, slower
// into a sharp turn; push each axis toward that velocity, coast inside a
// dead band. Turbo only on a launch edge.
uint8_t aiPad(Game &g, uint8_t who, uint8_t skill) {
    Marble &m = g.m[who];
    if (!playing(m) || g.star) return 0;
    // the original's catch-up: a driver getting nowhere for 6 s (or lost
    // three times on one point) is put on its next point
    if (((!(g.ticks & 1) && ++m.timer2 >= 180) || m.fails >= 3) && m.steer < g.L->nroute) {
        m.fails = 0;
        m.cp = m.steer;
        while (jumpPoint(g, m.cp) && m.cp + 1 < g.L->nroute) m.cp++;     // never onto a jump
        m.timer2 = 0;
        reform(g, who);
        event(g, E_LOST, who, L_FALL, m.x >> 8, m.y >> 8, m.h >> 8);
        return 0;
    }
    if (!m.ground) return 0;
    uint8_t n = g.L->nroute;
    uint8_t w = m.steer < 1 ? 1 : m.steer < n ? m.steer : (uint8_t)(n - 1);
    int32_t x = m.x >> 8, y = m.y >> 8;
    int32_t ax = routeX(g, w - 1), ay = routeY(g, w - 1), bx = routeX(g, w), by = routeY(g, w);
    int32_t len = fix::hypot(bx - ax, by - ay) | 1;
    int32_t t = fix::clamp(along(g, w, x, y, nullptr), 0, 256);
    int32_t qx = ax + (bx - ax) * t / 256, qy = ay + (by - ay) * t / 256;
    int32_t rem = len * (256 - t) / 256;
    int32_t sp = m.vx > m.vy ? m.vx : m.vy;
    int32_t look = 8 + sp / 32;
    int32_t tx = bx, ty = by;
    int32_t turn = 256;                         // cos of the turn at the leg's end, 256 straight on
    if (w + 1 < n) {
        int32_t cx = routeX(g, w + 1), cy = routeY(g, w + 1);
        int32_t bl = fix::hypot(cx - bx, cy - by) | 1;
        turn = ((bx - ax) * (cx - bx) + (by - ay) * (cy - by)) * 256 / (len * bl);
        if (look <= rem) { tx = qx + (bx - ax) * look / len; ty = qy + (by - ay) * look / len; }
        else if (turn > 180) {
            // a gentle bend: start on the next leg (a sharp one is taken at the point)
            int32_t k = look - rem < bl ? look - rem : bl;
            tx = bx + (cx - bx) * k / bl; ty = by + (cy - by) * k / bl;
        }
    }
    {
        // a way over a drop, the void or a wall is no way: aim at the point
        // itself, and if that is no better, back at the one before (also when
        // it has been stuck a while)
        Floor here;
        if (floorAt(g, m.x, m.y, here, m.slab)) {
            if (!clearWay(g, x, y, tx, ty, here.h)) { tx = bx; ty = by; }
            if ((!clearWay(g, x, y, tx, ty, here.h) || m.timer > 40) && m.timer < 100) { tx = ax; ty = ay; }
        }
    }
    uint8_t room = (uint8_t)((g.L->route[w * 2] >> 7) | (g.L->route[w * 2 + 1] >> 7) << 1);
    static const uint16_t VMAX[4] = {140, 200, 256, 0};
    int32_t v = VMAX[room] * (128 + skill / 2) / 256;
    if (turn < 200 && v > 50 + rem * 4) v = 50 + rem * 4;      // into a sharp turn slowly
    uint8_t pad = 0;
    if (room == 3) {
        // a jump: over a launch edge flat out (A held) at where it lands;
        // into a pipe or onto the catapult gently, right on the point
        if (inLaunch(g, routeX(g, w) * 256, routeY(g, w) * 256)) {
            // along the leg to the edge flat out, then straight for the landing
            if (look > rem) { tx = bx; ty = by; }
            if (fix::hypot(bx - x, by - y) < 8 && w + 1 < n) { tx = routeX(g, w + 1); ty = routeY(g, w + 1); }
            v = 256;
            pad = P_TURBO;
        } else {
            tx = bx; ty = by;
            v = rem > 24 ? 120 : 60;
        }
    }
    if (v < 40) v = 40;
    if (g.level == 5) {
        int32_t sp = m.vx > m.vy ? m.vx : m.vy;
        uint8_t plan = segmentPlan(g, x, y, bx - ax, by - ay, sp);
        if (plan == 1) { tx = x; ty = y; }
        else if (plan == 2) { tx = ax; ty = ay; v = 220; }
        else if (segmentAt(g, x, y) != 0xFF) v = 256;       // on the moving floor: flat out
    }
    // a hazard on the way: wait for it to move on; one on top of it: back off
    if (danger(g, (x + tx) / 2, (y + ty) / 2, m.h >> 8)) {
        if (danger(g, x, y, m.h >> 8)) { tx = ax; ty = ay; v = 200; }
        else { tx = x; ty = y; }
    }
    int32_t dx = tx - x, dy = ty - y, dist = fix::hypot(dx, dy);
    int32_t ux = dist ? dx * v / dist : 0, uy = dist ? dy * v / dist : 0;
    int32_t vx = m.neg & 1 ? -(int32_t)m.vx : m.vx, vy = m.neg & 2 ? -(int32_t)m.vy : m.vy;
    int32_t band = 10 + (255 - skill) / 8;
    if (vx < ux - band) pad |= P_PX; else if (vx > ux + band) pad |= P_NX;
    if (vy < uy - band) pad |= P_PY; else if (vy > uy + band) pad |= P_NY;
    if (inLaunch(g, m.x, m.y)) pad |= P_TURBO;
    return pad;
}

}  // namespace course
