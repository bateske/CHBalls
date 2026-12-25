// BLMiniGolf: the course, the ball and the rules (Golf.h).
#pragma GCC optimize("Os")
#include "Golf.h"

namespace golf {

using fix::iabs;

Hole hole;
uint8_t assist;

static const phys::Params PARAMS = {
    /*rollDecel*/ DECEL, /*drag*/ 0, /*ballE*/ 220, /*wallE*/ 170, /*gravity*/ 694, /*bounceE*/ 80, /*stopSpeed*/ 40,
};
static const int32_t SLOPE_A = 64;          // a ramp's pull, Q8 mm/tick^2
static const int32_t SAND_DRAG = 64;        // sand's extra friction
static const int32_t TUNNEL_R = 84, BOOST_R = 120;

// ------------------------------------------------------------------ the grid

// Each tile's edge codes (E, N, W, S): two tiles join where the codes match.
// 0 the flat, 1 a plateau, 2-5 the sides of a ramp (by direction), 15 the void.
static const uint8_t EDGE[13][4] = {
    {15, 15, 15, 15}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {1, 1, 1, 1},
    {1, 2, 0, 2}, {3, 1, 3, 0}, {0, 4, 1, 4}, {5, 0, 5, 1},
    {15, 15, 0, 0}, {0, 15, 15, 0}, {0, 0, 15, 15}, {15, 0, 0, 15},
};

static uint8_t tileXY(int x, int y) {
    if (x < 0 || y < 0 || x >= hole.w || y >= hole.h) return VOID;
    return hole.tiles[y][x];
}

uint8_t tileAt(int32_t x, int32_t y) {
    if (x < 0 || y < 0) return VOID;
    return tileXY((int)(x >> 8), (int)(y >> 8));
}

int32_t floorZ(int32_t x, int32_t y) {
    int32_t fx = x & 255, fy = y & 255;
    switch (tileAt(x, y)) {
    case MESA: return RISE;
    case RAMP_E: return (RISE * fx) >> 8;
    case RAMP_W: return (RISE * (255 - fx)) >> 8;
    case RAMP_N: return (RISE * fy) >> 8;
    case RAMP_S: return (RISE * (255 - fy)) >> 8;
    default: return 0;
    }
}

static uint8_t edge(int x, int y, uint8_t side) { return EDGE[tileXY(x, y)][side]; }

const uint8_t *holeData(uint8_t index) {
    const uint8_t *p = COURSE;
    for (uint8_t i = 0; i < index; i++) {
        uint8_t w = p[0] & 15, h = p[0] >> 4, nobs = p[1] >> 4;
        p += 6 + (w * h + 1) / 2 + nobs * 6;
    }
    return p;
}

uint8_t parOf(uint8_t index) { return holeData(index)[1] & 15; }

static void addSeg(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (hole.nsegs >= MAXSEG) return;
    phys::Seg &s = hole.segs[hole.nsegs++];
    s.x0 = (int16_t)x0; s.y0 = (int16_t)y0; s.x1 = (int16_t)x1; s.y1 = (int16_t)y1;
}

static bool passable(uint8_t t) { return t != VOID && t != WATER; }

void loadHole(uint8_t index) {
    const uint8_t *p = holeData(index);
    hole.index = index;
    hole.w = p[0] & 15; hole.h = p[0] >> 4;
    hole.par = p[1] & 15; hole.nobs = p[1] >> 4;
    hole.teeX = (int16_t)e8(p[2]); hole.teeY = (int16_t)e8(p[3]);
    hole.cupX = (int16_t)e8(p[4]); hole.cupY = (int16_t)e8(p[5]);
    p += 6;
    for (uint8_t y = 0; y < GH; y++)
        for (uint8_t x = 0; x < GW; x++) hole.tiles[y][x] = VOID;
    uint16_t n = (uint16_t)(hole.w * hole.h);
    for (uint16_t i = 0; i < n; i++) {
        uint8_t v = (i & 1) ? p[i >> 1] >> 4 : p[i >> 1] & 15;
        hole.tiles[i / hole.w][i % hole.w] = v;
    }
    p += (n + 1) / 2;
    hole.nbump = 0;
    hole.moving = false;
    for (uint8_t i = 0; i < hole.nobs && i < MAXOBS; i++, p += 6) {
        Ob &o = hole.obs[i];
        o.type = p[0]; o.a = p[1]; o.b = p[2]; o.c = p[3]; o.d = p[4]; o.e = p[5];
        if (o.type == OB_BUMPER && hole.nbump < MAXBUMP) hole.nbump++;
        if (o.type == OB_MILL || (o.type == OB_BUMPER && o.e)) hole.moving = true;
    }
    // the walls: runs of edges where the tiles do not join
    hole.nsegs = 0;
    for (uint8_t ax = 0; ax < 2; ax++) {        // east-west walls on each line y, then north-south on each x
        int na = ax ? hole.w : hole.h, nb = ax ? hole.h : hole.w;
        for (int a = 0; a <= na; a++) {
            int run = -1;
            for (int b = 0; b <= nb; b++) {
                bool wall = b < nb && (ax ? edge(a - 1, b, 0) != edge(a, b, 2) : edge(b, a - 1, 1) != edge(b, a, 3));
                if (wall && run < 0) run = b;
                if (!wall && run >= 0) {
                    if (ax) addSeg(a * T, run * T, a * T, b * T);
                    else addSeg(run * T, a * T, b * T, a * T);
                    run = -1;
                }
            }
        }
    }
    for (int y = 0; y < hole.h; y++)
        for (int x = 0; x < hole.w; x++) {
            uint8_t t = hole.tiles[y][x];
            int32_t x0 = x * T, y0 = y * T;
            if (t == CUT_NE || t == CUT_SW) addSeg(x0, y0 + T, x0 + T, y0);
            else if (t == CUT_NW || t == CUT_SE) addSeg(x0, y0, x0 + T, y0 + T);
        }
    for (uint8_t i = 0; i < hole.nobs; i++) {
        const Ob &o = hole.obs[i];
        if (o.type == OB_WALL) addSeg(e8(o.a), e8(o.b), e8(o.c), e8(o.d));
    }
    hole.nstatic = hole.nsegs;
    for (uint8_t i = 0; i < hole.nobs; i++)
        if (hole.obs[i].type == OB_MILL)
            for (uint8_t b = 0; b < hole.obs[i].e; b++) addSeg(0, 0, 0, 0);
    // the path field: breadth first from the cup's tile
    for (uint8_t y = 0; y < GH; y++)
        for (uint8_t x = 0; x < GW; x++) hole.field[y][x] = 255;
    for (uint8_t i = 0; i < hole.nobs; i++) {       // a fixed post plugs its tile
        const Ob &o = hole.obs[i];
        if (o.type == OB_BUMPER && !o.e) hole.field[o.b >> 3][o.a >> 3] = 254;
    }
    uint8_t queue[GW * GH], qh = 0, qt = 0;
    int cx = hole.cupX >> 8, cy = hole.cupY >> 8;
    hole.field[cy][cx] = 0;
    queue[qt++] = (uint8_t)(cy * GW + cx);
    static const int8_t DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
    while (qh < qt) {
        uint8_t q = queue[qh++];
        int x = q % GW, y = q / GW;
        for (uint8_t d = 0; d < 4; d++) {
            int nx = x + DX[d], ny = y + DY[d];
            if (!passable(tileXY(nx, ny)) || hole.field[ny][nx] != 255) continue;
            if (edge(x, y, d) != edge(nx, ny, (uint8_t)((d + 2) & 3))) continue;
            hole.field[ny][nx] = (uint8_t)(hole.field[y][x] + 1);
            queue[qt++] = (uint8_t)(ny * GW + nx);
        }
    }
    for (uint8_t y = 0; y < GH; y++)
        for (uint8_t x = 0; x < GW; x++)
            if (hole.field[y][x] == 254) hole.field[y][x] = 255;
}

int32_t pathDist(int32_t x, int32_t y) {
    int32_t e = fix::hypot(x - hole.cupX, y - hole.cupY);
    uint8_t t = tileAt(x, y);
    if (t == VOID) return 30000;
    uint8_t f = hole.field[y >> 8][x >> 8];
    if (f == 255) return 20000 + e;
    if (f == 0) return e;
    return f * T + e / 4;
}

// ------------------------------------------------------------------ obstacles

void millBlade(uint8_t ob, uint8_t blade, uint16_t clock, int32_t &x0, int32_t &y0, int32_t &x1, int32_t &y1) {
    const Ob &o = hole.obs[ob];
    uint16_t a = (uint16_t)(clock * (int16_t)(int8_t)o.d * 16 + blade * (65536 / o.e));
    x0 = e8(o.a); y0 = e8(o.b);
    int32_t arm = e8(o.c);
    x1 = x0 + ((fix::cos16(a) * arm) >> 14);
    y1 = y0 + ((fix::sin16(a) * arm) >> 14);
}

static void bumperAt(const Ob &o, uint16_t clock, int32_t &x, int32_t &y) {
    int32_t x0 = e8(o.a), y0 = e8(o.b), x1 = e8(o.c), y1 = e8(o.d);
    if (!o.e) { x = x0; y = y0; return; }
    uint16_t period = (uint16_t)(o.e * 8);
    // ease to and fro: (1 - cos) / 2 over the period
    int32_t s = (16384 - fix::cos16((uint16_t)((uint32_t)(clock % period) * 65536 / period))) / 2;   // 0..16384
    x = x0 + (((x1 - x0) * s) >> 14);
    y = y0 + (((y1 - y0) * s) >> 14);
}

static void place(Game &g) {
    uint8_t s = hole.nstatic, k = 2;
    for (uint8_t i = 0; i < hole.nobs; i++) {
        const Ob &o = hole.obs[i];
        if (o.type == OB_MILL) {
            for (uint8_t b = 0; b < o.e && s < MAXSEG; b++, s++) {
                int32_t x0, y0, x1, y1;
                millBlade(i, b, g.clock, x0, y0, x1, y1);
                hole.segs[s] = {(int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1};
            }
        } else if (o.type == OB_BUMPER && k < NB) {
            phys::Ball &b = g.balls[k++];
            int32_t x, y, nx, ny;
            bumperAt(o, g.clock, x, y);
            bumperAt(o, (uint16_t)(g.clock + 1), nx, ny);
            b.x = x * 256; b.y = y * 256; b.z = 0;
            b.vx = (nx - x) * 256; b.vy = (ny - y) * 256; b.vz = 0;
            b.flags = phys::ACTIVE | (o.e ? 0 : phys::STILL);
        }
    }
}

void animate(Game &g) {
    g.clock++;
    place(g);
}

// ------------------------------------------------------------------ the round

void ballPos(const Game &g, uint8_t p, int32_t &x, int32_t &y) {
    if (g.pl[p].teed) { x = g.balls[p].x >> 8; y = g.balls[p].y >> 8; }
    else { x = hole.teeX; y = hole.teeY; }
}

void newRound(Game &g, uint8_t np, uint8_t first, uint8_t holes) {
    g.np = np;
    g.first = first;
    g.nholes = holes;
    g.holeNo = 0;
    g.turn = 0;
    for (uint8_t p = 0; p < 2; p++)
        for (uint8_t i = 0; i < MAXHOLES; i++) g.pl[p].card[i] = 0;
    startHole(g);
}

void startHole(Game &g) {
    loadHole((uint8_t)((g.first + g.holeNo) % NHOLES));
    g.world.balls = g.balls;
    g.world.n = (uint8_t)(2 + hole.nbump);
    g.world.segs = hole.segs;
    g.world.nsegs = hole.nsegs;
    g.world.p = PARAMS;
    g.world.nevents = 0;
    g.world.ticks = 0;
    for (uint8_t i = 0; i < NB; i++) {
        phys::place(g.balls[i], 0, 0, i < 2 ? R : BUMP_R, i < 2 ? 4 : 255);
        g.balls[i].flags = 0;
    }
    for (uint8_t p = 0; p < 2; p++) {
        Player &q = g.pl[p];
        q.strokes = 0; q.holed = p >= g.np; q.teed = false; q.splash = false;
        q.slow = 0; q.tunnel = 0; q.lipped = false;
    }
    // the honour: the lower score on the last hole goes first
    if (g.holeNo > 0 && g.np == 2) {
        uint8_t a = g.pl[0].card[g.holeNo - 1], b = g.pl[1].card[g.holeNo - 1];
        if (a != b) g.turn = a < b ? 0 : 1;
    } else {
        g.turn = 0;
    }
    g.clock = 0;
    g.shotEv = 0;
    place(g);
}

static bool clearOf(const Game &g, uint8_t p, int32_t x, int32_t y) {
    uint8_t o = (uint8_t)(1 - p);
    if (!(g.balls[o].flags & phys::ACTIVE)) return true;
    return fix::hypot((g.balls[o].x >> 8) - x, (g.balls[o].y >> 8) - y) > 2 * R + 4;
}

// Put ball p down at (x, y), or as near beside it as the other ball allows.
static void setDown(Game &g, uint8_t p, int32_t x, int32_t y) {
    static const int8_t OFF[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (uint8_t i = 0; i < 5; i++) {
        int32_t nx = x + OFF[i][0] * (2 * R + 8), ny = y + OFF[i][1] * (2 * R + 8);
        if (passable(tileAt(nx, ny)) && clearOf(g, p, nx, ny)) { x = nx; y = ny; break; }
    }
    phys::Ball &b = g.balls[p];
    fix::M3 rot = b.rot;
    phys::place(b, x, y, R, 4);
    b.rot = rot;
}

void prepareTurn(Game &g) {
    Player &q = g.pl[g.turn];
    if (!q.teed && !q.holed) {
        setDown(g, g.turn, hole.teeX, hole.teeY);
        g.balls[g.turn].rot.identity();
        q.teed = true;
    }
}

int32_t speedOf(uint8_t power) {
    return VMAX * (int32_t)fix::isqrt((uint32_t)power * 65536u / 255u) / 256;
}

void putt(Game &g, uint16_t angle, uint8_t power) {
    prepareTurn(g);
    phys::Ball &b = g.balls[g.turn];
    g.pl[g.turn].strokes++;
    for (uint8_t p = 0; p < 2; p++) {
        Player &q = g.pl[p];
        q.slow = 0; q.splash = false;
        q.lastX = g.balls[p].x >> 8; q.lastY = g.balls[p].y >> 8;     // where each ball rests: water sends it back
    }
    g.shotEv = 0;
    phys::shoot(b, angle, speedOf(power));
}

bool rolling(const Game &g) {
    for (uint8_t p = 0; p < 2; p++) {
        if (g.pl[p].tunnel) return true;
        const phys::Ball &b = g.balls[p];
        if (!(b.flags & phys::ACTIVE)) continue;
        if (!(b.flags & phys::STILL)) return true;
        // stopped on a ramp for a moment: the slope starts it again
        uint8_t t = tileAt(b.x >> 8, b.y >> 8);
        if (t >= RAMP_E && t <= RAMP_S && g.pl[p].slow < 45) return true;
    }
    return false;
}

// 32-bit on purpose (speeds stay under ~20,000, so v * num fits): a 64-bit
// division would pull in libgcc's __divdi3, ~1 KB of flash.
static void scaleV(phys::Ball &b, int32_t num, int32_t den) {
    b.vx = b.vx * num / den;
    b.vy = b.vy * num / den;
}

// Push the ball along (dx, dy), Q8 mm/tick per tick, waking it.
static void push(phys::Ball &b, int32_t dx, int32_t dy) {
    b.vx += dx; b.vy += dy;
    b.flags &= (uint8_t)~phys::STILL;
}

// The point of segment s nearest (x, y); returns the distance.
static int32_t nearest(const phys::Seg &s, int32_t x, int32_t y, int32_t &qx, int32_t &qy) {
    int32_t ex = s.x1 - s.x0, ey = s.y1 - s.y0;
    int32_t l2 = ex * ex + ey * ey;
    // t = clamp(dot * 1024 / l2, 0, 1024), exactly, without 64-bit maths (see scaleV)
    int32_t dot = (x - s.x0) * ex + (y - s.y0) * ey, t = 0;
    if (dot >= l2) t = 1024;
    else if (dot > 0)
        for (uint8_t i = 0; i < 10; i++) {
            dot *= 2; t *= 2;
            if (dot >= l2) { dot -= l2; t++; }
        }
    qx = s.x0 + ex * t / 1024; qy = s.y0 + ey * t / 1024;
    return fix::hypot(x - qx, y - qy);
}

static uint16_t ev;

static void note(Game &g, uint16_t e, int32_t x, int32_t y) {
    ev |= e;
    g.evX = (int16_t)x; g.evY = (int16_t)y;
}

// The forces the kit does not know: slopes, sand, speed pads, the cup's lip.
static void forces(Game &g, uint8_t p) {
    phys::Ball &b = g.balls[p];
    Player &q = g.pl[p];
    if (!(b.flags & phys::ACTIVE) || q.tunnel || b.z > 0) return;
    int32_t x = b.x >> 8, y = b.y >> 8;
    uint8_t t = tileAt(x, y);
    bool still = b.flags & phys::STILL;
    if (t >= RAMP_E && t <= RAMP_S && q.slow < 45) {
        static const int8_t DIR[4][2] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}};   // downhill
        push(b, DIR[t - RAMP_E][0] * SLOPE_A, DIR[t - RAMP_E][1] * SLOPE_A);
    } else if (t == SAND && !still) {
        int32_t s = phys::speed(b);
        if (s > 0) scaleV(b, s > SAND_DRAG ? s - SAND_DRAG : 0, s);
        if ((g.world.ticks & 7) == 0) note(g, EV_SAND, x, y);
    }
    for (uint8_t i = 0; i < hole.nobs; i++) {
        const Ob &o = hole.obs[i];
        if (o.type == OB_BOOST && fix::hypot(x - e8(o.a), y - e8(o.b)) < BOOST_R) {
            uint16_t a = (uint16_t)(o.c * 256);
            push(b, (fix::cos16(a) * o.d) >> 15, (fix::sin16(a) * o.d) >> 15);
            if ((g.world.ticks & 15) == 0) note(g, EV_BOOST, x, y);
        }
        if (o.type == OB_MILL && still) {
            // wake a ball in the blades' reach so they can hit it
            if (fix::hypot(x - e8(o.a), y - e8(o.b)) < e8(o.c) + R + 12) b.flags &= (uint8_t)~phys::STILL;
        }
    }
    // the cup's lip draws a passing ball in (further and harder for an assisted ball 0)
    int32_t dx = hole.cupX - x, dy = hole.cupY - y, d = fix::hypot(dx, dy);
    int32_t pull = p ? 0 : assist;
    if (d < CUP_R + 24 + pull * 4 && d > 0 && !still) push(b, dx * (18 + pull) / d, dy * (18 + pull) / d);
}

// The blades move: a ball they touch takes the blade's speed there.
static void blades(Game &g, uint8_t p) {
    phys::Ball &b = g.balls[p];
    if (!(b.flags & phys::ACTIVE) || g.pl[p].tunnel) return;
    int32_t x = b.x >> 8, y = b.y >> 8;
    uint8_t s = hole.nstatic;
    for (uint8_t i = 0; i < hole.nobs; i++) {
        const Ob &o = hole.obs[i];
        if (o.type != OB_MILL) continue;
        for (uint8_t k = 0; k < o.e; k++, s++) {
            int32_t qx, qy, d = nearest(hole.segs[s], x, y, qx, qy);
            if (d > R + 2) continue;
            int32_t nx = d ? (x - qx) * 16384 / d : 16384, ny = d ? (y - qy) * 16384 / d : 0;
            // the blade's velocity at the contact point (omega x r), Q8 mm/tick
            int32_t w = (int8_t)o.d * 16;
            int32_t rx = qx - e8(o.a), ry = qy - e8(o.b);
            int32_t bvx = -ry * w / 41, bvy = rx * w / 41;
            int32_t rel = (((bvx - b.vx) * nx) >> 14) + (((bvy - b.vy) * ny) >> 14);
            if (d < R) { b.x += ((R - d) * nx) >> 6; b.y += ((R - d) * ny) >> 6; }
            if (rel > 0) {
                int32_t dv = rel * 3 / 2 + 300;
                push(b, (dv * nx) >> 14, (dv * ny) >> 14);
                note(g, EV_MILL, qx, qy);
            }
        }
    }
}

// Tunnels, water, the cup and the pads, after the kit's step.
static void specials(Game &g, uint8_t p) {
    phys::Ball &b = g.balls[p];
    Player &q = g.pl[p];
    if (q.tunnel) {
        if (--q.tunnel == 0) {
            const Ob &o = hole.obs[q.tunnelOb];
            int32_t x = e8(o.c), y = e8(o.d);
            setDown(g, p, x, y);
            phys::shoot(b, (uint16_t)(o.e * 256), q.tunnelSpeed);
            note(g, EV_TUNNEL_OUT, x, y);
        }
        return;
    }
    if (!(b.flags & phys::ACTIVE)) return;
    int32_t x = b.x >> 8, y = b.y >> 8;
    if (b.z > 0) return;
    uint8_t t = tileAt(x, y);
    if (t == WATER || t == VOID) {
        b.flags = 0;
        q.splash = true;
        note(g, EV_SPLASH, x, y);
        return;
    }
    int32_t sp = phys::speed(b);
    for (uint8_t i = 0; i < hole.nobs; i++) {
        const Ob &o = hole.obs[i];
        if (o.type == OB_TUNNEL && fix::hypot(x - e8(o.a), y - e8(o.b)) < TUNNEL_R) {
            q.tunnel = 36;
            q.tunnelOb = i;
            q.tunnelSpeed = sp < 1600 ? 1600 : sp;
            b.flags = phys::ACTIVE | phys::STILL | phys::GHOST;
            b.vx = b.vy = 0;
            note(g, EV_TUNNEL_IN, x, y);
            return;
        }
    }
    // the cup
    int32_t dx = hole.cupX - x, dy = hole.cupY - y, d = fix::hypot(dx, dy);
    if (d < CUP_R) {
        int32_t cap = 1000 + (CUP_R - d) * 12;
        if (sp < cap) {
            b.flags = 0;
            q.holed = true;
            note(g, EV_HOLED, hole.cupX, hole.cupY);
            return;
        }
        if (!q.lipped) {
            static const int32_t HOP = 1000 + CUP_R * 12 + 1300;
            if (sp >= HOP) {
                q.lipped = true;
                b.vz = 1900;            // too quick: it hops the cup
                scaleV(b, 7, 8);
                note(g, EV_HOP, x, y);
            } else if ((b.vx >> 4) * dx + (b.vy >> 4) * dy < 0) {
                // past the middle and still too quick: round the lip and out, turned
                // away from the side it passed on, and slowed
                q.lipped = true;
                int32_t cross = (b.vx >> 4) * dy - (b.vy >> 4) * dx;
                uint16_t a = (uint16_t)(6000 + (HOP - sp) * 3);
                if (cross > 0) a = (uint16_t)(65536 - a);
                int32_t c = fix::cos16(a), s = fix::sin16(a);
                int32_t vx = (b.vx * c - b.vy * s) >> 14, vy = (b.vx * s + b.vy * c) >> 14;
                b.vx = vx * 9 / 16; b.vy = vy * 9 / 16;
                note(g, EV_LIPOUT, x, y);
            }
        }
    } else if (d > CUP_R + 16) {
        q.lipped = false;
    }
    // crawling: a ball pinned on a slope against a wall stops in the end
    if (!(b.flags & phys::STILL)) {
        if (sp < 110) {
            if (++q.slow >= 45) { b.vx = b.vy = 0; b.flags |= phys::STILL; q.slow = 45; }
        } else if (sp > 220) {
            q.slow = 0;
        }
    }
}

uint16_t tick(Game &g) {
    ev = 0;
    place(g);
    for (uint8_t p = 0; p < 2; p++) forces(g, p);
    phys::step(g.world);
    for (uint8_t i = 0; i < g.world.nevents; i++) {
        const phys::Event &e = g.world.events[i];
        if (e.type == phys::HIT_WALL && e.a < 2 && e.speed > 500) note(g, EV_WALL, e.x, e.y);
        if (e.type == phys::HIT_BALL) {
            uint8_t a = e.a, k = e.b;
            if (a >= 2) { uint8_t t = a; a = k; k = t; }
            if (a < 2 && k >= 2) {
                // a bumper pops the ball away
                phys::Ball &b = g.balls[a], &m = g.balls[k];
                int32_t dx = (b.x - m.x) >> 8, dy = (b.y - m.y) >> 8, d = fix::hypot(dx, dy);
                if (d > 0) push(b, dx * 1400 / d, dy * 1400 / d);
                note(g, EV_BUMPER, e.x, e.y);
            } else if (a < 2 && k < 2 && e.speed > 300) {
                note(g, EV_BALL, e.x, e.y);
            }
        }
    }
    for (uint8_t p = 0; p < 2; p++) { blades(g, p); specials(g, p); }
    g.clock++;
    g.shotEv |= ev;
    return ev;
}

Outcome endShot(Game &g) {
    uint8_t s = g.turn;
    Outcome out = O_NONE;
    for (uint8_t p = 0; p < 2; p++) {
        Player &q = g.pl[p];
        if (q.splash) {
            if (p == s) { q.strokes++; out = O_SPLASH; }
            q.splash = false;
            setDown(g, p, q.lastX, q.lastY);
        }
        if (q.holed && p < g.np && g.pl[p].card[g.holeNo] == 0) {
            q.card[g.holeNo] = q.strokes;
            if (p == s) out = O_HOLED;
        }
    }
    Player &q = g.pl[s];
    if (!q.holed && q.strokes >= MAXSTROKES) {
        q.holed = true;
        q.card[g.holeNo] = MAXSTROKES + 1;
        g.balls[s].flags = 0;
        out = O_PICKUP;
    }
    // the next player: the one farther from the cup (ties: the other one)
    int32_t best = -1;
    uint8_t next = s;
    for (uint8_t k = 1; k <= 2; k++) {
        uint8_t p = (uint8_t)((s + k) & 1);
        if (p >= g.np || g.pl[p].holed) continue;
        int32_t x, y;
        ballPos(g, p, x, y);
        int32_t d = pathDist(x, y);
        if (d > best) { best = d; next = p; }
    }
    g.turn = next;
    return out;
}

bool holeOver(const Game &g) {
    for (uint8_t p = 0; p < g.np; p++)
        if (!g.pl[p].holed) return false;
    return true;
}

// ------------------------------------------------------------------ the AI

// Can a ball roll straight from (x0, y0) to (x1, y1)? No wall, no water.
static bool clearLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t len = fix::hypot(x1 - x0, y1 - y0);
    if (len < 1) return true;
    phys::World w;
    w.balls = nullptr; w.n = 0; w.segs = hole.segs; w.nsegs = hole.nstatic;
    int32_t t;
    if (phys::cast(w, x0, y0, R - 4, fix::atan2(y1 - y0, x1 - x0), len, 0xFF, &t) != 0xFF) return false;
    for (int32_t k = 48; k < len; k += 48)
        if (tileAt(x0 + (x1 - x0) * k / len, y0 + (y1 - y0) * k / len) == WATER) return false;
    phys::Seg line = {(int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1};
    for (uint8_t i = 0; i < hole.nobs; i++) {       // a fixed post in the way
        const Ob &o = hole.obs[i];
        int32_t qx, qy;
        if (o.type == OB_BUMPER && !o.e && nearest(line, e8(o.a), e8(o.b), qx, qy) < R + BUMP_R) return false;
    }
    return true;
}

static uint8_t powerFor(int32_t mm) { return (uint8_t)fix::clamp(mm * 255 / DMAX, 6, 255); }

// How far a putt must be "on the flat" to roll from (x0, y0) to (x1, y1):
// sand and uphill cost more, downhill less (reading the slopes).
static int32_t effort(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t len = fix::hypot(x1 - x0, y1 - y0), e = len;
    if (len < 1) return 0;
    int32_t dx = (x1 - x0) * 64 / len, dy = (y1 - y0) * 64 / len;   // unit, Q6
    static const int8_t UP[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    for (int32_t k = 16; k < len; k += 32) {
        uint8_t t = tileAt(x0 + (x1 - x0) * k / len, y0 + (y1 - y0) * k / len);
        if (t == SAND) e += 32 * SAND_DRAG / DECEL;
        else if (t >= RAMP_E && t <= RAMP_S)
            e += (UP[t - RAMP_E][0] * dx + UP[t - RAMP_E][1] * dy) * SLOPE_A / DECEL / 2;   // 32 mm * cos
    }
    return e;
}

void aiBegin(Search &s, const Game &g, uint8_t skill, uint16_t fireClock, uint32_t seed) {
    s.player = g.turn;
    s.skill = skill;
    s.fireClock = fireClock;
    s.seed = seed | 1;
    s.stage = 0; s.k = 0;
    s.ncand = skill < 140 ? 4 : 8;
    s.running = false; s.done = false;
    s.bestScore = 0x7FFFFFFF;
    int32_t bx, by;
    ballPos(g, s.player, bx, by);
    int32_t tx = hole.cupX, ty = hole.cupY, dist;
    uint8_t here = hole.field[by >> 8][bx >> 8];
    for (uint8_t i = 0; i < hole.nobs; i++)
        if (here == 255 && hole.obs[i].type == OB_TUNNEL) { tx = e8(hole.obs[i].a); ty = e8(hole.obs[i].b); }
    if (tx != hole.cupX || clearLine(bx, by, tx, ty)) {
        dist = fix::hypot(tx - bx, ty - by) + 200;
    } else {
        // the visible tile nearest the cup along the path
        uint8_t bf = 255;
        int32_t bd = 0;
        for (int y = 0; y < hole.h; y++)
            for (int x = 0; x < hole.w; x++) {
                uint8_t f = hole.field[y][x];
                if (f > bf || tileXY(x, y) == SAND) continue;
                int32_t cx = x * T + T / 2, cy = y * T + T / 2, d = fix::hypot(cx - bx, cy - by);
                if (f == bf && d < bd) continue;
                if (!clearLine(bx, by, cx, cy)) continue;
                bf = f; bd = d; tx = cx; ty = cy;
            }
        dist = fix::hypot(tx - bx, ty - by);
    }
    s.baseAngle = fix::atan2(ty - by, tx - bx);
    // the better the player, the better they read the slopes
    dist += (effort(bx, by, tx, ty) - fix::hypot(tx - bx, ty - by)) * fix::clamp(skill - 60, 0, 160) / 160;
    s.basePower = powerFor(dist);
    s.bestAngle = s.baseAngle; s.bestPower = s.basePower;
}

// The k-th try: an angle and a power round the base (stage 0) or the best (stage 1).
static void candidate(Search &s) {
    static const int16_t DA0[8] = {0, 0, 0, 0, 450, -450, 900, -900};
    static const uint8_t PW0[8] = {100, 80, 120, 145, 100, 100, 105, 105};
    static const int16_t DA1[4] = {220, -220, 0, 0};
    static const uint8_t PW1[4] = {100, 100, 91, 110};
    uint16_t a; int32_t pw;
    if (s.stage == 0) { a = (uint16_t)(s.baseAngle + DA0[s.k]); pw = s.basePower * PW0[s.k] / 100; }
    else { a = (uint16_t)(s.bestAngle + DA1[s.k]); pw = s.bestPower * PW1[s.k] / 100; }
    s.curAngle = a;
    s.curPower = (uint8_t)fix::clamp(pw, 6, 255);
}

static int32_t score(const Search &s) {
    const Game &p = s.probe;
    const Player &q = p.pl[s.player];
    if (q.holed) return -100000;
    if (q.splash) return 60000;
    const phys::Ball &b = p.balls[s.player];
    return pathDist(b.x >> 8, b.y >> 8);
}

bool aiStep(Search &s, const Game &g, uint16_t budget) {
    while (budget && !s.done) {
        if (!s.running) {
            candidate(s);
            s.probe = g;
            s.probe.world.balls = s.probe.balls;
            s.probe.turn = s.player;
            s.probe.clock = s.fireClock;
            place(s.probe);
            putt(s.probe, s.curAngle, s.curPower);
            s.ticks = 0;
            s.running = true;
        }
        while (budget && s.running) {
            tick(s.probe);
            budget--;
            if (++s.ticks > 900 || !rolling(s.probe) || s.probe.pl[s.player].holed) s.running = false;
        }
        if (s.running) break;
        int32_t sc = score(s);
        if (sc < s.bestScore) { s.bestScore = sc; s.bestAngle = s.curAngle; s.bestPower = s.curPower; }
        s.k++;
        if (s.bestScore <= -100000) s.done = true;
        else if (s.stage == 0 && s.k >= s.ncand) { s.k = 0; s.stage = s.skill < 140 ? 2 : 1; }
        else if (s.stage == 1 && s.k >= 4) s.stage = 2;
        if (s.stage == 2) s.done = true;
    }
    return s.done;
}

Plan aiResult(const Search &s) {
    // the hand is not perfect: a triangular wobble on the angle and the power
    uint32_t r = s.seed * 2654435761u;
    r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
    int32_t miss = 255 - s.skill;
    int32_t ta = (int32_t)(r & 255) + (int32_t)((r >> 8) & 255) - 255;          // -255..255
    int32_t tp = (int32_t)((r >> 16) & 255) + (int32_t)((r >> 24) & 255) - 255;
    // up to 0.3 degrees at skill 245 (PRO at home), 2.8 at 205, 10 at 150
    int32_t da = ta * fix::clamp(miss * 24 - 200, 60, 4000) / 255;              // angle units
    int32_t dp = tp * (20 + miss * 3) / 255;                                    // per mille
    Plan p;
    p.angle = (uint16_t)(s.bestAngle + da);
    p.power = (uint8_t)fix::clamp(s.bestPower + s.bestPower * dp / 1000, 6, 255);
    return p;
}

}  // namespace golf
