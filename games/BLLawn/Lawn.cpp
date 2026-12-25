// BLLawn: the four rule sets, the shared physics and the AI (Lawn.h).
#pragma GCC optimize("Os")
#include "Lawn.h"

namespace lawn {

using fix::iabs;

#define HH HOOP_HALF
const Hoop HOOPS[NHOOPS] = {{1000, 1100, 0}, {2300, 550, 0}, {3100, 1100, 1}, {2300, 1650, 2}, {1000, 1650, 2}};

static const phys::Seg BOARDS[4] = {{0, 0, L, 0}, {L, 0, L, 1300}, {L, 1300, 0, 1300}, {0, 1300, 0, 0}};
static const phys::Seg LAWN_SEGS[15] = {
    {0, 0, L, 0}, {L, 0, L, 2200}, {L, 2200, 0, 2200}, {0, 2200, 0, 0},
    {1000, 1100 - HH, 1000, 1100 - HH}, {1000, 1100 + HH, 1000, 1100 + HH},
    {2300, 550 - HH, 2300, 550 - HH}, {2300, 550 + HH, 2300, 550 + HH},
    {3100 - HH, 1100, 3100 - HH, 1100}, {3100 + HH, 1100, 3100 + HH, 1100},
    {2300, 1650 - HH, 2300, 1650 - HH}, {2300, 1650 + HH, 2300, 1650 + HH},
    {1000, 1650 - HH, 1000, 1650 - HH}, {1000, 1650 + HH, 1000, 1650 + HH},
    {PEG_X, PEG_Y, PEG_X, PEG_Y},
};
static const uint8_t PEG_SEG = 14;

//                         w     r  mass side startX maxS spin target  {decel drag ballE wallE grav bounce stop}
const Spec SPECS[MODES] = {
    {1300, 80, 16, 4, 300, 9300, 2, 7, {45, 0, 150, 120, 300, 0, 30}},
    {700, 70, 16, 4, 250, 7300, 0, 30, {28, 0, 200, 0, 694, 0, 25}},
    {1300, 80, 32, 4, 250, 6500, 2, 4, {22, 0, 215, 0, 694, 0, 22}},
    {2200, 60, 16, 1, 350, 8800, 0, 0, {40, 0, 170, 110, 694, 0, 30}},
};

static const int16_t LOFT[3] = {900, 3600, 6000};     // bocce: vz by loft
static const uint8_t LAND[3] = {0, 90, 150};          // bocce: speed lost on landing, /256
static const int16_t CURL_K = 13000;                   // curling: lateral accel per curl step
static const int16_t CURL_AIM = 600;                  // curling: how far the AI aims off per curl step

static int32_t mm(int32_t q8) { return q8 >> 8; }
static int32_t distTo(const phys::Ball &b, int32_t x, int32_t y) { return fix::hypot(mm(b.x) - x, mm(b.y) - y); }

bool isJack(const Game &g, uint8_t b) { return g.mode == BOCCE && b == 0; }
bool inPlay(const Game &g, uint8_t b) {
    return (g.balls[b].flags & (phys::ACTIVE | phys::GHOST)) == phys::ACTIVE;
}

int16_t deliveryMax(const Game &g) {
    const Spec &s = SPECS[g.mode];
    return (int16_t)(s.w / 2 - s.r - 30);
}

int32_t speedOf(uint8_t mode, uint8_t power) {
    return (SPECS[mode].maxS * (int32_t)fix::isqrt((uint32_t)power * 257)) >> 8;
}

static void setWorld(Game &g) {
    g.world.balls = g.balls;
    g.world.n = MAXB;
    g.world.segs = g.mode == BOCCE ? BOARDS : g.mode == CROQUET ? LAWN_SEGS : nullptr;
    g.world.nsegs = g.mode == BOCCE ? 4 : g.mode == CROQUET ? 15 : 0;
    g.world.p = SPECS[g.mode].p;
}

static int16_t along(const Hoop &h, int32_t x, int32_t y, int32_t *perp) {
    int32_t dx = x - h.x, dy = y - h.y, a, p;
    switch (h.dir) {
    case 0: a = dx; p = dy; break;
    case 1: a = dy; p = dx; break;
    case 2: a = -dx; p = dy; break;
    default: a = -dy; p = dx; break;
    }
    if (perp) *perp = p;
    return (int16_t)fix::clamp(a, -30000, 30000);
}

static void hoopDir(uint8_t dir, int32_t &dx, int32_t &dy) {
    dx = dir == 0 ? 1 : dir == 2 ? -1 : 0;
    dy = dir == 1 ? 1 : dir == 3 ? -1 : 0;
}

static void resetPrev(Game &g, uint8_t p) {
    uint8_t h = g.hoop[p];
    g.prevS[p] = h < NHOOPS ? along(HOOPS[h], mm(g.balls[p].x), mm(g.balls[p].y), nullptr) : 0;
}

void startEnd(Game &g) {
    const Spec &s = SPECS[g.mode];
    for (uint8_t i = 0; i < MAXB; i++) { g.balls[i].flags = 0; g.owner[i] = NOBODY; }
    g.nb = 0;
    g.left[0] = g.left[1] = s.perSide;
    g.counted = 0;
    g.shot = 0;
    g.outMask = 0;
    g.airborne = 0;
    g.turn = g.starter;
    setWorld(g);
    if (g.mode == CROQUET) {
        for (uint8_t p = 0; p < 2; p++) {
            phys::place(g.balls[p], s.startX, p ? 1250 : 950, s.r, s.mass);
            g.owner[p] = p;
            g.hoop[p] = 0;
            resetPrev(g, p);
        }
        g.nb = 2;
        g.strokes = 1;
        g.roqueted = 0;
    }
}

void newMatch(Game &g, uint8_t mode, uint8_t starter) {
    uint8_t *p = (uint8_t *)&g;
    for (uint32_t i = 0; i < sizeof(Game); i++) p[i] = 0;
    g.mode = mode;
    g.starter = starter;
    g.endWho = NOBODY;
    startEnd(g);
}

void setDelivery(Game &g, int16_t yoff) {
    if (g.mode == CROQUET) return;
    const Spec &s = SPECS[g.mode];
    int16_t m = deliveryMax(g);
    phys::Ball &b = g.balls[g.cur];
    b.x = (int32_t)s.startX * 256;
    b.y = (s.w / 2 + fix::clamp(yoff, -m, m)) * 256;
}

bool prepare(Game &g) {
    const Spec &s = SPECS[g.mode];
    g.shot = 0;
    g.outMask = 0;
    if (g.mode == CROQUET) { g.cur = g.turn; return true; }
    if (g.nb >= MAXB) return false;
    if (g.mode == BOCCE && g.nb == 0) {
        g.turn = g.starter;
        g.cur = 0;
        g.owner[0] = NOBODY;
        phys::place(g.balls[0], s.startX, s.w / 2, JACK_R, 4);
    } else {
        if (!(g.left[0] + g.left[1])) return false;
        uint8_t t;
        if (g.mode == BOCCE && g.nb > 1) {
            uint8_t who, pts;
            standing(g, who, pts);
            t = who == NOBODY ? (uint8_t)(g.owner[g.nb - 1] ^ 1) : (uint8_t)(who ^ 1);
        } else {
            t = (g.nb & 1) && g.mode != BOCCE ? (uint8_t)(g.starter ^ 1) : g.starter;
        }
        if (!g.left[t]) t ^= 1;
        g.turn = t;
        g.cur = g.nb;
        g.owner[g.cur] = t;
        phys::place(g.balls[g.cur], s.startX, s.w / 2, s.r, s.mass);
    }
    g.balls[g.cur].flags |= phys::GHOST;
    g.nb++;
    return true;
}

void throwBall(Game &g, const Shot &s) {
    setDelivery(g, s.yoff);
    phys::Ball &b = g.balls[g.cur];
    b.flags = phys::ACTIVE;
    phys::shoot(b, s.angle, speedOf(g.mode, s.power));
    g.world.p = SPECS[g.mode].p;
    g.shot = 0;
    g.outMask = 0;
    g.sweep = 0;
    g.curlA = 0;
    g.curlX = g.curlY = 0;
    int8_t sp = s.spin;
    if (g.mode == BOCCE) {
        sp = (int8_t)fix::clamp(sp, 0, 2);
        b.vz = LOFT[sp];
        g.airborne = (uint8_t)(1u << g.cur);
        g.land = LAND[sp];
    }
    if (g.mode == CURLING) g.curlA = (int16_t)(fix::clamp(sp, -2, 2) * CURL_K);
    if (g.mode != CROQUET && g.owner[g.cur] < 2) g.left[g.turn]--;
}

static void removeBall(Game &g, uint8_t i) {
    g.balls[i].flags = 0;
    g.outMask |= (uint16_t)(1u << i);
    g.shot |= g.owner[i] != g.turn ? S_KNOCKOUT : S_OUT;
}

static void pre(Game &g) {
    const Spec &s = SPECS[g.mode];
    phys::Ball &c = g.balls[g.cur];
    if (g.mode == CURLING) {
        g.world.p.rollDecel = (int16_t)(s.p.rollDecel - ((s.p.rollDecel * g.sweep * 100) >> 16));
        if (g.sweep) g.sweep = g.sweep > 3 ? (uint8_t)(g.sweep - 3) : 0;
        if (g.curlA && (c.flags & (phys::ACTIVE | phys::STILL)) == phys::ACTIVE) {
            int32_t sp = phys::speed(c);
            if (sp > 0) {
                int32_t a = (int32_t)g.curlA * (512 - g.sweep) / 512;
                g.curlX += (-c.vy * a) / sp;
                g.curlY += (c.vx * a) / sp;
                int32_t dx = g.curlX / 4096, dy = g.curlY / 4096;
                c.vx += dx; c.vy += dy;
                g.curlX -= dx * 4096; g.curlY -= dy * 4096;
            }
        }
    }
}

static void post(Game &g) {
    const Spec &s = SPECS[g.mode];
    for (uint8_t i = 0; i < g.world.nevents; i++) {
        const phys::Event &e = g.world.events[i];
        if (g.mode != CROQUET) continue;
        if (e.type == phys::HIT_BALL && !g.roqueted && (e.a == g.cur || e.b == g.cur)) {
            g.roqueted = 1;
            g.shot |= S_ROQUET;
        }
        // croquet: the striker's ball off the lawn ends the turn
        if (e.type == phys::HIT_WALL && e.b < 4 && e.a == g.cur) g.shot |= S_OUT;
        if (e.type == phys::HIT_WALL && e.b == PEG_SEG && e.a < 2 && g.hoop[e.a] == NHOOPS) {
            g.shot |= S_PEG;
            g.endWho = e.a;
        }
    }
    for (uint8_t i = 0; i < MAXB; i++) {
        phys::Ball &b = g.balls[i];
        if (!(b.flags & phys::ACTIVE)) continue;
        if ((g.airborne >> i & 1) && b.z == 0 && b.vz == 0) {
            g.airborne &= (uint8_t)~(1u << i);
            b.vx = b.vx * (256 - g.land) / 256;
            b.vy = b.vy * (256 - g.land) / 256;
        }
        int32_t x = mm(b.x), y = mm(b.y);
        if (g.mode == SHUFFLE && (x > L || y < 0 || y > s.w)) removeBall(g, i);
        if (g.mode == CURLING && (x - s.r > BACK_X || y < 0 || y > s.w)) removeBall(g, i);
    }
    if (g.mode == CROQUET) {
        for (uint8_t p = 0; p < 2; p++) {
            uint8_t h = g.hoop[p];
            if (h >= NHOOPS) continue;
            int32_t perp;
            int16_t a = along(HOOPS[h], mm(g.balls[p].x), mm(g.balls[p].y), &perp);
            if (g.prevS[p] < 0 && a >= 0 && iabs(perp) < HOOP_HALF) {
                g.hoop[p]++;
                if (p == g.cur) g.shot |= S_HOOP;
                resetPrev(g, p);
            } else {
                g.prevS[p] = a;
            }
        }
    }
}

void tick(Game &g) {
    pre(g);
    phys::step(g.world);
    post(g);
}

// May the thrown ball run one tick alone, touching nothing? (the AI's cheap coast)
static bool clear(const Game &g) {
    const phys::Ball &b = g.balls[g.cur];
    if ((b.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE) return false;
    int32_t v = (iabs(b.vx) + iabs(b.vy)) >> 8, bx = mm(b.x), by = mm(b.y);
    for (uint8_t i = 0; i < MAXB; i++) {
        const phys::Ball &o = g.balls[i];
        if (i == g.cur || !(o.flags & phys::ACTIVE) || (o.flags & phys::GHOST)) continue;
        if (!(o.flags & phys::STILL)) return false;
        int32_t lim = b.r + o.r + v + 3, dx = mm(o.x) - bx, dy = mm(o.y) - by;
        if (iabs(dx) < lim && iabs(dy) < lim && dx * dx + dy * dy < lim * lim) return false;
    }
    int32_t m = b.r + v + 3;
    for (uint8_t k = 0; k < g.world.nsegs; k++) {
        const phys::Seg &e = g.world.segs[k];
        int32_t lox = e.x0 < e.x1 ? e.x0 : e.x1, hix = e.x0 < e.x1 ? e.x1 : e.x0;
        int32_t loy = e.y0 < e.y1 ? e.y0 : e.y1, hiy = e.y0 < e.y1 ? e.y1 : e.y0;
        if (bx > lox - m && bx < hix + m && by > loy - m && by < hiy + m) return false;
    }
    return true;
}

// phys::step for that one ball alone (the same sums, no collisions).
static void coast(Game &g) {
    phys::Ball &b = g.balls[g.cur];
    const phys::Params &p = g.world.p;
    g.world.nevents = 0;
    b.x += b.vx;
    b.y += b.vy;
    if (b.z > 0 || b.vz > 0) {
        b.vz -= p.gravity;
        b.z += b.vz;
        if (b.z <= 0) { b.z = 0; b.vz = 0; }
        return;
    }
    int32_t sp = phys::speed(b);
    if (sp <= p.stopSpeed) { b.vx = b.vy = 0; b.flags |= phys::STILL; return; }
    int32_t ns = sp - p.rollDecel;
    if (p.drag) ns -= (ns * p.drag) >> 8;
    if (ns < 0) ns = 0;
    b.vx = b.vx / sp * ns + (b.vx % sp) * ns / sp;       // exact in 32 bits, as phys::step
    b.vy = b.vy / sp * ns + (b.vy % sp) * ns / sp;
}

bool rolling(const Game &g) { return phys::moving(g.world); }

// The rules at rest: dead discs, hog-line stones, a short jack.
static void cleanup(Game &g) {
    const Spec &s = SPECS[g.mode];
    for (uint8_t i = 0; i < MAXB; i++) {
        if (!inPlay(g, i) || g.owner[i] == NOBODY) continue;
        int32_t x = mm(g.balls[i].x);
        if ((g.mode == SHUFFLE && x < DEAD_X) || (g.mode == CURLING && x < HOG_X)) {
            removeBall(g, i);
            if (i == g.cur) g.shot |= S_SHORT;
        }
    }
    if (g.mode == BOCCE && g.cur == 0 && mm(g.balls[0].x) < JACK_MIN_X) {
        phys::place(g.balls[0], 2700, s.w / 2, JACK_R, 4);
        g.shot |= S_JACKRESET;
    }
}

int8_t zone(int32_t x, int32_t y) {
    if (y < 0 || y > 700) return 0;
    if (x >= TRI_X1 && x < OFF_X1) return -10;
    if (x < TRI_X0 || x >= TRI_X1) return 0;
    int32_t half = (x - TRI_X0) * 320 / (TRI_X1 - TRI_X0);
    if (iabs(y - 350) > half) return 0;
    int32_t band = (x - TRI_X0) * 3 / (TRI_X1 - TRI_X0);
    return band == 0 ? 10 : band == 1 ? 8 : 7;
}

void focus(const Game &g, int32_t &x, int32_t &y) {
    const Spec &s = SPECS[g.mode];
    y = s.w / 2;
    switch (g.mode) {
    case BOCCE:
        if (g.nb > 1 || (g.nb == 1 && !(g.balls[0].flags & phys::GHOST))) { x = mm(g.balls[0].x); y = mm(g.balls[0].y); }
        else x = 2700;
        break;
    case SHUFFLE: x = 2690; y = 350; break;
    case CURLING: x = TEE_X; break;
    default: {
        uint8_t h = g.hoop[g.turn];
        if (h < NHOOPS) { x = HOOPS[h].x; y = HOOPS[h].y; }
        else { x = PEG_X; y = PEG_Y; }
        break;
    }
    }
}

void standing(const Game &g, uint8_t &who, uint8_t &pts, uint16_t *mask, int16_t *pts2) {
    who = NOBODY;
    pts = 0;
    uint16_t m = 0;
    if (g.mode == CROQUET) {
        who = g.hoop[0] > g.hoop[1] ? 0 : g.hoop[1] > g.hoop[0] ? 1 : NOBODY;
        pts = g.hoop[0] > g.hoop[1] ? g.hoop[0] : g.hoop[1];
    } else if (g.mode == SHUFFLE) {
        int16_t sc[2] = {0, 0};
        for (uint8_t i = 0; i < MAXB; i++) {
            if (!inPlay(g, i) || g.owner[i] > 1) continue;
            int8_t z = zone(mm(g.balls[i].x), mm(g.balls[i].y));
            if (z) { sc[g.owner[i]] += z; m |= (uint16_t)(1u << i); }
        }
        who = sc[0] > sc[1] ? 0 : sc[1] > sc[0] ? 1 : NOBODY;
        pts = (uint8_t)iabs(sc[0] - sc[1]);
        if (pts2) { pts2[0] = sc[0]; pts2[1] = sc[1]; }
    } else {
        int32_t tx, ty;
        if (g.mode == BOCCE) {
            if (!inPlay(g, 0)) { if (mask) *mask = 0; return; }
            tx = mm(g.balls[0].x); ty = mm(g.balls[0].y);
        } else {
            tx = TEE_X; ty = SPECS[g.mode].w / 2;
        }
        const int32_t BIG = 0x7FFFFF;
        int32_t best[2] = {BIG, BIG}, d[MAXB];
        for (uint8_t i = 0; i < MAXB; i++) {
            d[i] = BIG;
            if (!inPlay(g, i) || g.owner[i] > 1) continue;
            d[i] = distTo(g.balls[i], tx, ty);
            if (g.mode == CURLING && d[i] > HOUSE_R + SPECS[CURLING].r) d[i] = BIG;
            if (d[i] < best[g.owner[i]]) best[g.owner[i]] = d[i];
        }
        if (best[0] != best[1]) {
            who = best[0] < best[1] ? 0 : 1;
            for (uint8_t i = 0; i < MAXB; i++)
                if (g.owner[i] == who && d[i] < best[who ^ 1]) { pts++; m |= (uint16_t)(1u << i); }
        }
    }
    if (mask) *mask = m;
}

Result judge(Game &g) {
    const Spec &s = SPECS[g.mode];
    cleanup(g);
    const phys::Ball &c = g.balls[g.cur];
    if (inPlay(g, g.cur)) {
        if (g.mode == BOCCE && g.cur && inPlay(g, 0) && distTo(c, mm(g.balls[0].x), mm(g.balls[0].y)) <= s.r + JACK_R + 12)
            g.shot |= S_KISS;
        if (g.mode == CURLING && distTo(c, TEE_X, s.w / 2) < s.r + 40) g.shot |= S_BUTTON;
        if (g.mode == SHUFFLE && zone(mm(c.x), mm(c.y)) == 10) g.shot |= S_TEN;
    }
    if (g.mode == CROQUET) {
        if (g.shot & S_PEG) return R_OVER;
        uint8_t st = (uint8_t)(g.strokes - 1);
        if (g.shot & S_HOOP) { if (st < 1) st = 1; g.roqueted = 0; }
        if (g.shot & S_ROQUET) st = 2;
        if (g.shot & S_OUT) st = 0;
        if (!st) { g.turn ^= 1; st = 1; g.roqueted = 0; }
        g.strokes = st;
        return R_NEXT;
    }
    if (g.left[0] + g.left[1]) return R_NEXT;
    // the end is over: score it
    uint8_t who, pts;
    uint16_t mask;
    int16_t p2[2] = {0, 0};
    standing(g, who, pts, &mask, p2);
    g.counted = mask;
    g.endWho = who;
    g.endPts = pts;
    g.end++;
    bool over;
    if (g.mode == SHUFFLE) {
        for (uint8_t p = 0; p < 2; p++) {
            g.score[p] = (int16_t)(g.score[p] + p2[p]);
            if (g.score[p] < 0) g.score[p] = 0;
        }
        g.starter ^= 1;
        over = (g.score[0] >= s.target || g.score[1] >= s.target || g.end >= SHUFFLE_ENDS) && g.score[0] != g.score[1];
    } else {
        if (who != NOBODY) {
            g.score[who] = (int16_t)(g.score[who] + pts);
            g.starter = who;
        }
        if (g.mode == BOCCE) over = who != NOBODY && g.score[who] >= s.target;
        else over = g.end >= s.target && g.score[0] != g.score[1];
    }
    return over ? R_OVER : R_END;
}

uint8_t winner(const Game &g) {
    if (g.mode == CROQUET) return g.endWho;
    return g.score[1] > g.score[0] ? 1 : 0;
}

int32_t reachSide;

int32_t reach(const Game &g, uint8_t power, int8_t spin) {
    const phys::Params &p = SPECS[g.mode].p;
    int32_t v = speedOf(g.mode, power), d = 0, w = 0, side = 0, ca = g.mode == CURLING ? spin * CURL_K : 0;
    if (g.mode == BOCCE) {
        spin = (int8_t)fix::clamp(spin, 0, 2);
        int32_t vz = LOFT[spin], z = 0;
        do { d += v; vz -= p.gravity; z += vz; } while (z > 0);
        v = v * (256 - LAND[spin]) / 256;
    }
    for (int n = 0; n < 3000; n++) {
        if (v <= p.stopSpeed) { d += v; break; }
        w += ca;                    // curling: the curl's sideways drift (1/4096 Q8, as in pre())
        side += w;
        d += v;
        int32_t ns = v - p.rollDecel;
        if (p.drag) ns -= (ns * p.drag) >> 8;
        ns = ns < 0 ? 0 : ns;
        w = w / v * ns + (w % v) * ns / v;  // friction slows the sideways part too (exact in 32 bits)
        v = ns;
    }
    reachSide = side / (4096 * 256);
    return d >> 8;
}

static uint8_t reachPower(const Game &g, int32_t dist, int8_t spin) {
    uint8_t lo = 1, hi = 255;
    while (lo < hi) {
        uint8_t mid = (uint8_t)((lo + hi) >> 1);
        if (reach(g, mid, spin) < dist) lo = (uint8_t)(mid + 1);
        else hi = mid;
    }
    return lo;
}

// ------------------------------------------------------------------ evaluation

static int32_t progress(const Game &g, uint8_t p) {
    uint8_t h = g.hoop[p];
    const phys::Ball &b = g.balls[p];
    int32_t x = mm(b.x), y = mm(b.y), d;
    if (h >= NHOOPS) {
        d = fix::hypot(x - PEG_X, y - PEG_Y);
    } else {
        const Hoop &H = HOOPS[h];
        int32_t perp, dx, dy;
        int32_t a = along(H, x, y, &perp);
        hoopDir(H.dir, dx, dy);
        if (a < 0 && a > -450 && iabs(perp) < HOOP_HALF - 45) d = -a / 4;
        else d = fix::hypot(x - (H.x - dx * 260), y - (H.y - dy * 260)) + 150 + (a > 0 ? 500 : 0);
    }
    return (int32_t)h * 5000 - d;
}

int32_t evaluate(const Game &g, uint8_t me) {
    uint8_t op = (uint8_t)(me ^ 1);
    uint8_t who, pts;
    if (g.mode == CROQUET) {
        if ((g.shot & S_PEG) && g.endWho == me) return 1000000;
        int32_t v = progress(g, me) - progress(g, op) / 2;
        if (g.shot & S_HOOP) v += 1500;
        if (g.shot & S_ROQUET) v += 1800;
        if (g.shot & S_OUT) v -= 2500;
        return v;
    }
    if (g.mode == SHUFFLE) {
        int16_t p2[2];
        standing(g, who, pts, nullptr, p2);
        // a score never drops below 0 (a 10 OFF costs only what you have); own points weigh more: they win the match
        for (uint8_t q = 0; q < 2; q++) if (p2[q] < -g.score[q]) p2[q] = (int16_t)-g.score[q];
        int32_t v = (int32_t)(p2[me] - p2[op]) * 100 + p2[me] * 30;
        for (uint8_t i = 0; i < MAXB; i++)
            if (inPlay(g, i) && g.owner[i] < 2) v += g.owner[i] == me ? 12 : -12;
        return v;
    }
    if (g.mode == BOCCE && g.cur == 0) {
        if (!inPlay(g, 0)) return -100000;
        int32_t x = mm(g.balls[0].x), y = mm(g.balls[0].y);
        return -iabs(x - 2750) - iabs(y - SPECS[BOCCE].w / 2) / 2 - (x < JACK_MIN_X ? 5000 : 0);
    }
    standing(g, who, pts);
    int32_t v = who == me ? pts * 1000 : who == op ? -(int32_t)pts * 1000 : 0;
    int32_t tx, ty;
    focus(g, tx, ty);
    if (g.mode == BOCCE && inPlay(g, 0)) { tx = mm(g.balls[0].x); ty = mm(g.balls[0].y); }
    int32_t best[2] = {4000, 4000};
    for (uint8_t i = 0; i < MAXB; i++) {
        if (!inPlay(g, i) || g.owner[i] > 1) continue;
        int32_t d = distTo(g.balls[i], tx, ty);
        if (d < best[g.owner[i]]) best[g.owner[i]] = d;
        if (g.mode == CURLING) v += g.owner[i] == me ? 40 : -40;
    }
    v += fix::clamp((best[op] - best[me]) / 2, -700, 700);
    return v;
}

// ------------------------------------------------------------------ the AI

enum : uint8_t { DRAW, HIT };
static int16_t TX[6], TY[6];
static uint8_t TK[6], nt, ns;
static int8_t SP[3];
static Game sim;                        // the scratch game (never on the stack: it is ~700 B)

static uint32_t rnd(uint32_t &s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }

static void add(int32_t x, int32_t y, uint8_t k) {
    if (nt >= 6) return;
    TX[nt] = (int16_t)x; TY[nt] = (int16_t)y; TK[nt] = k; nt++;
}

void plan(Planner &p, const Game &g, uint8_t skill, uint8_t power, uint32_t seed) {
    p.i = 0;
    p.running = 0;
    p.work = 0;
    p.bestScore = -0x7FFFFFFF;
    p.bestShot = Shot{0, 128, 0, 0};
    p.seed = seed | 1;
    p.skill = skill;
    p.power = power;
    nt = 0;
    ns = 1;
    SP[0] = 0;
    uint8_t me = g.turn, op = (uint8_t)(me ^ 1);
    const Spec &s = SPECS[g.mode];
    // the other side's best-placed ball (bocce / curling / shuffle targets)
    int32_t tx, ty;
    focus(g, tx, ty);
    int8_t bestOp = -1;
    int32_t bd = 0x7FFFFF;
    for (uint8_t i = 0; i < MAXB; i++) {
        if (!inPlay(g, i) || g.owner[i] != op) continue;
        int32_t d = distTo(g.balls[i], tx, ty);
        // shuffle: the best-scoring disc, else the one guarding the middle of the lane
        if (g.mode == SHUFFLE) d = 100 - zone(mm(g.balls[i].x), mm(g.balls[i].y)) * 10 + iabs(mm(g.balls[i].y) - 350) / 8;
        if (d < bd) { bd = d; bestOp = (int8_t)i; }
    }
    switch (g.mode) {
    case BOCCE:
        if (g.cur == 0) { add(2750, s.w / 2, DRAW); break; }
        add(tx, ty, DRAW);
        if (bestOp >= 0) add(mm(g.balls[bestOp].x), mm(g.balls[bestOp].y), HIT);
        ns = 2; SP[1] = 2;
        break;
    case SHUFFLE:
        add(2690, 350, DRAW);
        add(3000, 200, DRAW);
        add(3000, 500, DRAW);
        if (bestOp >= 0) add(mm(g.balls[bestOp].x), mm(g.balls[bestOp].y), HIT);
        break;
    case CURLING:
        add(TEE_X, s.w / 2, DRAW);
        if (bestOp >= 0 && bd < HOUSE_R + s.r) add(mm(g.balls[bestOp].x), mm(g.balls[bestOp].y), HIT);
        else add(TEE_X - 200, s.w / 2, DRAW);
        ns = 2; SP[0] = -2; SP[1] = 2;
        break;
    default: {
        uint8_t h = g.hoop[me];
        if (h < NHOOPS) {
            const Hoop &H = HOOPS[h];
            int32_t dx, dy;
            hoopDir(H.dir, dx, dy);
            add(H.x - dx * 240, H.y - dy * 240, DRAW);
            add(H.x + dx * 380, H.y + dy * 380, DRAW);
        } else {
            add(PEG_X, PEG_Y, HIT);
        }
        if (!g.roqueted) add(mm(g.balls[op].x), mm(g.balls[op].y), DRAW);
        break;
    }
    }
    p.n = (uint8_t)(nt * 3 * 3 * ns);
}

static const int16_t AOFF[MODES] = {260, 120, 300, 260};
static const int8_t POFF[3] = {-9, 0, 9};
static const uint8_t HITP[3] = {195, 228, 255};

static Shot candidate(const Game &g, uint8_t i) {
    uint8_t t = (uint8_t)(i % nt);
    i = (uint8_t)(i / nt);
    uint8_t ai = (uint8_t)(i % 3);
    i = (uint8_t)(i / 3);
    uint8_t pi = (uint8_t)(i % 3);
    uint8_t si = (uint8_t)(i / 3);
    const phys::Ball &b = g.balls[g.cur];
    int32_t x0 = g.mode == CROQUET ? mm(b.x) : SPECS[g.mode].startX;
    int32_t y0 = g.mode == CROQUET ? mm(b.y) : SPECS[g.mode].w / 2;
    Shot s;
    s.yoff = 0;
    s.spin = SP[si < ns ? si : 0];
    int32_t ao = AOFF[g.mode] * (ai - 1);
    // the sliding games: from the centre and from either side of the line (around a guard)
    if (g.mode == SHUFFLE || g.mode == CURLING) { s.yoff = (int16_t)((ai - 1) * (deliveryMax(g) - 20)); y0 += s.yoff; ao = 0; }
    int32_t dx = TX[t] - x0, dy = TY[t] - y0;
    s.angle = (uint16_t)(fix::atan2(dy, dx) + ao - (g.mode == CURLING ? s.spin * CURL_AIM : 0));
    if (TK[t] == HIT) {
        s.power = HITP[pi];
        if (g.mode == CROQUET) s.power = (uint8_t)fix::clamp(reachPower(g, fix::hypot(dx, dy), 0) + 10 + pi * 16, 1, 255);
    } else {
        s.power = (uint8_t)fix::clamp(reachPower(g, fix::hypot(dx, dy), s.spin) + POFF[pi], 1, 255);
    }
    return s;
}

bool planStep(Planner &p, const Game &g, uint16_t budget) {
    while (p.running || p.i < p.n) {
        if (!p.running) {
            p.shot = candidate(g, p.i++);
            sim = g;
            sim.world.balls = sim.balls;
            throwBall(sim, p.shot);
            p.running = 1;
            p.t = 0;
        }
        while (p.running) {
            if (!budget) return false;
            uint16_t cost = 1;
            if (clear(sim)) { pre(sim); coast(sim); post(sim); }
            else { tick(sim); cost = 10; }
            budget = budget > cost ? (uint16_t)(budget - cost) : 0;
            p.work += cost;
            if (!rolling(sim) || ++p.t > 1500) {
                cleanup(sim);
                int32_t v = evaluate(sim, g.turn);
                if (v > p.bestScore) { p.bestScore = v; p.bestShot = p.shot; }
                p.running = 0;
            }
        }
    }
    return true;
}

Shot best(const Planner &p, const Game &g) {
    Shot s = p.bestShot;
    uint32_t r = p.seed;
    int32_t miss = (256 - p.skill) * (256 - p.skill) / 53;   // steep: EASY is wild, PRO barely misses
    int32_t ea = (int32_t)(rnd(r) & 511) - 256, ep = (int32_t)(rnd(r) & 511) - 256;
    s.angle = (uint16_t)(s.angle + ea * miss / (g.mode == CROQUET ? 128 : 96));
    int32_t dp = ep * miss / 1800;
    if (p.power < 100 && dp < 0) dp = -dp;          // the soft touch: never short
    if (p.power > 200) dp += 3;                      // the big arm
    s.power = (uint8_t)fix::clamp(s.power + dp, 1, 255);
    return s;
}

}  // namespace lawn
