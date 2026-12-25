// BLPachinko: board, balls, reels and rules (Pachi.h).
#pragma GCC optimize("Os")
#include "Pachi.h"
#include "src/kit/Fix.h"

#ifdef CHTEST
#define RAMFUNC(n) __attribute__((noinline))
#else
#include <chgame/RamFunc.h>
#endif

namespace pachi {

using fix::iabs;

// Time scale: every speed is 5/2 of the first tuning's and gravity 25/4, so
// the balls fly the same paths 2.5 times as fast (the first tuning took
// 3-4 s to reach the nails and 7-10 s to reach the start pocket).
static const int16_t G = 75;            // gravity, Q8 mm/tick^2
static const int16_t VMAX = 7500;       // Q8 mm/tick, per axis
static const uint8_t SUB = 6;           // sub-steps per tick
static const uint8_t PIN_E = 120;       // restitution /256: nails
static const uint8_t WALL_E = 90;
static const uint8_t ARC_E = 40;
static const int32_t ARC_DRAG = 24;      // /1024 per sub-step in contact
static const uint8_t BALL_E = 150;

const Seg WALLS[] = {
    {LANE, 0, LANE, GUIDE_TOP},                     // the launch guide, then its rail round the arc
    {LANE, GUIDE_TOP, 21, 281},
    {21, 281, 35, 321},
    {35, 321, RAIL_X, RAIL_Y},
    {0, 0, 0, ARC_CY},                              // left side
    {W, 0, W, ARC_CY},                              // right side
    {LANE, 46, 178, 10},                            // the bottom funnel to the out hole
    {W, 46, 222, 10},
    {DISP_X0, DISP_Y1, 200, DISP_PEAK},             // the display's roof
    {200, DISP_PEAK, DISP_X1, DISP_Y1},
    {DISP_X0, DISP_Y0, DISP_X0, DISP_Y1},
    {DISP_X1, DISP_Y0, DISP_X1, DISP_Y1},
    {DISP_X0, DISP_Y0, DISP_X1, DISP_Y0},
};
const uint8_t NWALLS = sizeof(WALLS) / sizeof(WALLS[0]);
int16_t pinX[MAX_PINS], pinY[MAX_PINS];
uint8_t npins;
uint8_t bandStart[NBANDS + 1];

uint32_t rnd(Game &g) {
    g.rng = g.rng * 1664525u + 1013904223u;
    return g.rng >> 8;
}

// ------------------------------------------------------------------ the nails

Machine machine;
static_assert(sizeof(Machine)==214,"SD machine wire layout");

static bool fieldPoint(int16_t x,int16_t y) {
    if(x<LANE+BR+PR || x>W-BR-PR || y<24 || y>H-BR-PR) return false;
    int32_t dx=x-ARC_CX,dy=y-ARC_CY;
    return y<=ARC_CY || dx*dx+dy*dy<=(ARC_R-BR-PR)*(ARC_R-BR-PR);
}
bool validMachine() {
    if(!machine.id || !machine.name[0] || machine.name[15] ||
       !machine.pins || machine.pins>MAX_PINS || machine.walls>MAX_EXTRA_WALLS ||
       machine.stash<1 || machine.stash>1000 || machine.wingsTicks>3600 ||
       machine.feverOdds>500 || machine.reachMiss>500 ||
       machine.feverOdds+machine.reachMiss>900 || machine.roundTicks<60 || machine.roundTicks>1800 ||
       !machine.feverRounds || machine.feverRounds>10 || !machine.superRounds || machine.superRounds>10 ||
       machine.launchEvery<24 || !machine.roundBalls || machine.roundBalls>20 ||
       machine.leftMax>=machine.rightMin || machine.sweet>machine.leftMax || machine.right<machine.rightMin ||
       machine.targetBase>5000 || machine.rivalTulipPay>50 || machine.rivalSidePay>50) return false;
    for(uint8_t i=0;i<15 && machine.name[i];i++) if(machine.name[i]<32 || machine.name[i]>126) return false;
    for(uint8_t i=0;i<3;i++) if(machine.palette[i]>0xFFF) return false;
    for(uint8_t k=0;k<NPOCKETS;k++) {
        const Pocket &p=machine.pockets[k];
        uint8_t kind=k==P_START?K_START:k==P_TULIP?K_TULIP:k==P_GATE?K_GATE:k<=2?K_SIDE:K_LOW;
        if(p.kind!=kind || p.hw>p.hwOpen || p.hwOpen>30 || p.pay>50 || p.payOpen>50 ||
           !fieldPoint(p.x-p.hwOpen,p.y) || !fieldPoint(p.x+p.hwOpen,p.y+20) ||
           (p.x>DISP_X0-10 && p.x<DISP_X1+10 && p.y>DISP_Y0-20 && p.y<DISP_PEAK+10)) return false;
    }
    if(tulX()<60 || tulX()>W-36 || tulY()<40 || tulY()>230) return false;
    for(uint8_t i=0;i<machine.pins;i++) {
        if(!fieldPoint(pinX[i],pinY[i]) || (i && pinY[i]<pinY[i-1])) return false;
        for(uint8_t j=0;j<i;j++) {
            int32_t dx=pinX[i]-pinX[j],dy=pinY[i]-pinY[j];
            if(dx*dx+dy*dy<16) return false;
        }
    }
    for(uint8_t i=0;i<machine.walls;i++) {
        const Seg &s=machine.extraWalls[i];
        if(!fieldPoint(s.x0,s.y0) || !fieldPoint(s.x1,s.y1) || (s.x0==s.x1 && s.y0==s.y1)) return false;
    }
    return true;
}

void buildPins() {
    npins=machine.pins;
    // bands
    uint8_t p = 0;
    for (uint8_t b = 0; b <= NBANDS; b++) {
        while (p < npins && pinY[p] < b * BAND) p++;
        bandStart[b] = p;
    }
}

// ------------------------------------------------------------------ setup

static void event(Game &g, uint8_t type, uint8_t a, uint8_t b, int32_t x, int32_t y) {
    if (g.nevents >= MAX_EVENTS) return;
    Event &e = g.events[g.nevents++];
    e.type = type; e.a = a; e.b = b; e.x = (int16_t)(x / 256); e.y = (int16_t)(y / 256);
}

void newGame(Game &g, uint32_t seed, int32_t stash) {
    for (uint8_t i = 0; i < MAX_BALLS; i++) g.balls[i].flags = 0;
    g.nlive = 0;
    g.rng = seed * 2654435761u + 1;
    g.ticks = 0;
    g.stash = stash; g.pending = 0; g.won = 0; g.peak = stash;
    g.launched = g.spins = g.fevers = g.starts = 0;
    g.launchCool = 0;
    g.hold = 0; g.reelState = R_IDLE; g.reelT = 0;
    for (uint8_t i = 0; i < 3; i++) {
        g.target[i] = (uint8_t)(1 + (rnd(g) % 9));
        g.reelPos[i] = (uint16_t)((g.target[i] - 1) * 16);
    }
    g.reach = g.win = false;
    g.roundsLeft = 0; g.round = 0; g.roundBalls = 0; g.roundT = 0;
    g.tulipOpen = false; g.superFever = false; g.feverWon = 0;
    g.wingsT = 0;
    g.luck = 128;
    g.rig = 0;
    g.nevents = 0;
}

int16_t dropX(uint8_t power) {
    static const int16_t X[9] = {80, 121, 156, 186, 216, 254, 273, 296, 311};
    uint8_t i = power >> 5, f = power & 31;
    return (int16_t)(i >= 8 ? X[8] : X[i] + (X[i + 1] - X[i]) * f / 32);
}

int32_t launchSpeed(uint8_t power) { return 4250 + (int32_t)power * 2875 / 255; }

bool inFever(const Game &g) { return g.roundsLeft > 0 || (g.reelState == R_SHOW && g.win); }

bool busy(const Game &g) { return g.nlive > 0 || g.pending > 0 || g.reelState != R_IDLE || g.hold || g.roundsLeft; }

uint8_t pocketHw(const Game &g, uint8_t k) {
    const Pocket &p = machine.pockets[k];
    if (k == P_START) return g.wingsT ? p.hwOpen : p.hw;
    if (k == P_TULIP) return g.tulipOpen ? p.hwOpen : 0;
    return p.hw;
}

// ------------------------------------------------------------------ physics

struct Post { int32_t x, y; };              // Q8
static Post posts[NPOCKETS * 2];

static void makePosts(const Game &g) {
    for (uint8_t k = 0; k < NPOCKETS; k++) {
        const Pocket &p = machine.pockets[k];
        int32_t hw = k == P_TULIP ? p.hwOpen : pocketHw(g, k);
        int32_t off = (hw + BR + PR) * 256;
        posts[k * 2] = {p.x * 256 - off, (p.y + 3) * 256};
        posts[k * 2 + 1] = {p.x * 256 + off, (p.y + 3) * 256};
    }
}

// A ball against a fixed circle (a nail or a post) of radius pr at (cx, cy), Q8.
// Returns the closing speed if it hit (0 if not).
static inline int32_t hitCircle(Game &g, Ball &b, int32_t cx, int32_t cy, int32_t rs) {
    int32_t dx = b.x - cx, dy = b.y - cy;
    if (dx >= rs || dx <= -rs || dy >= rs || dy <= -rs) return 0;
    int32_t d2 = dx * dx + dy * dy;                      // (7 mm Q8)^2 ~ 3.2e6: fits
    if (d2 >= rs * rs) return 0;
    int32_t dist = (int32_t)fix::isqrt((uint32_t)d2);
    int32_t nx, ny;
    if (dist < 8) { nx = (rnd(g) & 1) ? 16384 : -16384; ny = 0; dist = 0; }
    else { nx = dx * 16384 / dist; ny = dy * 16384 / dist; }
    int32_t over = rs - dist;
    b.x += (over * nx) / 16384; b.y += (over * ny) / 16384;
    int32_t vn = (b.vx * nx + b.vy * ny) / 16384;
    if (vn >= 0) return 0;
    int32_t dv = (-vn * (256 + PIN_E)) / 256;
    b.vx = (int16_t)(b.vx + dv * nx / 16384);
    b.vy = (int16_t)(b.vy + dv * ny / 16384);
    // a nail is never perfectly round: a little sideways scatter
    int32_t jit = (int32_t)(rnd(g) % 41) - 20;
    b.vx = (int16_t)(b.vx + jit * (-vn) / 512 + ((ny > 15000 && iabs(b.vx) < 75) ? jit * 5 / 2 : 0));
    return -vn;
}

// Most segments are nowhere near the ball: hitSeg()'s quick test, in line.
static inline __attribute__((always_inline)) bool nearSeg(const Ball &b, const Seg &s) {
    int32_t bx = b.x / 256, by = b.y / 256;
    int32_t lox = (s.x0 < s.x1 ? s.x0 : s.x1) - BR - 1, hix = (s.x0 > s.x1 ? s.x0 : s.x1) + BR + 1;
    int32_t loy = (s.y0 < s.y1 ? s.y0 : s.y1) - BR - 1, hiy = (s.y0 > s.y1 ? s.y0 : s.y1) + BR + 1;
    return bx >= lox && bx <= hix && by >= loy && by <= hiy;
}

static void bounceSeg(Ball &b, const Seg &s, uint8_t e) {
    int32_t r8 = BR * 256;
    int32_t ax = s.x0 * 256, ay = s.y0 * 256;
    int32_t ex = (s.x1 - s.x0) * 256, ey = (s.y1 - s.y0) * 256;
    int64_t len2 = (int64_t)ex * ex + (int64_t)ey * ey;
    int64_t t = (int64_t)(b.x - ax) * ex + (int64_t)(b.y - ay) * ey;
    int32_t qx, qy;
    if (t <= 0) { qx = ax; qy = ay; }
    else if (t >= len2) { qx = ax + ex; qy = ay + ey; }
    else {
        // ex, ey are whole mm: take 256 out of both sides, and the divisor fits 32 bits
        int32_t mx = s.x1 - s.x0, my = s.y1 - s.y0, l2 = (mx * mx + my * my) * 256;
        qx = ax + fix::div64(mx * t, l2); qy = ay + fix::div64(my * t, l2);
    }
    int32_t dx = b.x - qx, dy = b.y - qy;
    if (dx >= r8 || dx <= -r8 || dy >= r8 || dy <= -r8) return;
    int32_t d2 = dx * dx + dy * dy;
    if (d2 >= r8 * r8) return;
    int32_t dist = (int32_t)fix::isqrt((uint32_t)d2);
    int32_t nx, ny;
    if (dist < 16) {
        int32_t l = fix::hypot(s.x1 - s.x0, s.y1 - s.y0);
        nx = l ? -(s.y1 - s.y0) * 16384 / l : 16384; ny = l ? (s.x1 - s.x0) * 16384 / l : 0;
        if (b.vx * nx + b.vy * ny > 0) { nx = -nx; ny = -ny; }
        dist = 0;
    } else {
        nx = dx * 16384 / dist; ny = dy * 16384 / dist;
    }
    int32_t over = r8 - dist;
    b.x += (over * nx) / 16384; b.y += (over * ny) / 16384;
    int32_t vn = (b.vx * nx + b.vy * ny) / 16384;
    if (vn >= 0) return;
    int32_t dv = (-vn * (256 + e)) / 256;
    b.vx = (int16_t)(b.vx + dv * nx / 16384);
    b.vy = (int16_t)(b.vy + dv * ny / 16384);
}

static inline __attribute__((always_inline)) void hitSeg(Ball &b, const Seg &s, uint8_t e) {
    if (nearSeg(b, s)) bounceSeg(b, s, e);
}

static void hitArc(Ball &b) {
    if (b.y <= ARC_CY * 256) return;
    int32_t dx = (b.x - ARC_CX * 256) / 16, dy = (b.y - ARC_CY * 256) / 16;   // Q4
    int32_t lim = (ARC_R - BR) * 16;
    int32_t d2 = dx * dx + dy * dy;
    if (d2 <= lim * lim) return;
    int32_t dist = (int32_t)fix::isqrt((uint32_t)d2);
    if (!dist) return;
    int32_t nx = dx * 16384 / dist, ny = dy * 16384 / dist;              // outward
    int32_t over = (dist - lim) * 16;
    b.x -= (over * nx) / 16384; b.y -= (over * ny) / 16384;
    int32_t vn = (b.vx * nx + b.vy * ny) / 16384;
    if (vn <= 0) return;
    int32_t dv = (vn * (256 + ARC_E)) / 256;
    b.vx = (int16_t)(b.vx - dv * nx / 16384);
    b.vy = (int16_t)(b.vy - dv * ny / 16384);
    // the rail's drag: a ball loses speed riding it, then drops off into the nails
    b.vx = (int16_t)(b.vx - b.vx * ARC_DRAG / 1024);
    b.vy = (int16_t)(b.vy - b.vy * ARC_DRAG / 1024);
}

static void hitBalls(Game &g, Ball &a, Ball &b) {
    int32_t rs = 2 * BR * 256;
    int32_t dx = b.x - a.x, dy = b.y - a.y;
    int32_t d2 = dx * dx + dy * dy;
    if (d2 >= rs * rs) return;
    int32_t dist = (int32_t)fix::isqrt((uint32_t)d2);
    int32_t nx, ny;
    if (dist < 8) { nx = 16384; ny = 0; dist = 0; }
    else { nx = dx * 16384 / dist; ny = dy * 16384 / dist; }
    int32_t over = (rs - dist) / 2;
    a.x -= (over * nx) / 16384; a.y -= (over * ny) / 16384;
    b.x += (over * nx) / 16384; b.y += (over * ny) / 16384;
    int32_t vn = ((a.vx - b.vx) * nx + (a.vy - b.vy) * ny) / 16384;
    if (vn <= 0) return;
    int32_t imp = (vn * (256 + BALL_E)) / 512;
    a.vx = (int16_t)(a.vx - imp * nx / 16384); a.vy = (int16_t)(a.vy - imp * ny / 16384);
    b.vx = (int16_t)(b.vx + imp * nx / 16384); b.vy = (int16_t)(b.vy + imp * ny / 16384);
    if (vn > 1750) event(g, E_BUMP, 0, 0, (a.x + b.x) / 2, (a.y + b.y) / 2);
}

static void removeBall(Game &g, uint8_t i) {
    g.balls[i].flags = 0;
    if (g.nlive) g.nlive--;
}

// Pockets, the gate, the out hole and the lane's bottom for ball i.
static void catchBall(Game &g, uint8_t i) {
    Ball &b = g.balls[i];
    int32_t bx = b.x / 256, by = b.y / 256;
    if (bx < LANE) {
        if (by < 10 && b.vy < 0) {                 // came back down the lane
            g.stash++;
            event(g, E_REFUND, i, 0, b.x, b.y);
            removeBall(g, i);
        }
        return;
    }
    if (by < 13) {
        event(g, E_OUT, i, 0, b.x, b.y);
        removeBall(g, i);
        return;
    }
    if (b.vy >= 0) return;
    for (uint8_t k = 0; k < NPOCKETS; k++) {
        const Pocket &p = machine.pockets[k];
        if (by > p.y + 2 || by < p.y - 6) continue;
        int32_t hw = pocketHw(g, k);
        if (k == P_TULIP && !g.tulipOpen) continue;
        if (iabs(b.x - p.x * 256) > hw * 256) continue;
        if (k == P_GATE) {
            // through the gate (it lets the ball pass): the wings open
            if (!g.wingsT) event(g, E_GATE, i, 0, b.x, b.y);
            g.wingsT = machine.wingsTicks;
            continue;
        }
        uint8_t pay = (k == P_TULIP) ? p.payOpen : (k == P_START && g.wingsT ? p.payOpen : p.pay);
        g.pending += pay;
        g.won += pay;
        if (g.roundsLeft) g.feverWon += pay;
        event(g, E_POCKET, k, pay, p.x * 256, p.y * 256);
        if (k == P_START) {
            g.starts++;
            if (g.hold < MAX_HOLD) g.hold++;
        }
        if (k == P_TULIP && g.tulipOpen) g.roundBalls++;
        removeBall(g, i);
        return;
    }
}

// The next nail from p on (up to e) whose x is within a hit of the ball's:
// the physics' busiest loop, so it alone runs from SRAM.
RAMFUNC(nextNail) static uint8_t nextNail(uint8_t p, uint8_t e, int32_t bx) {
    const int16_t *x = pinX + p;
    bx += BR + PR;
    for (; p < e; p++) if ((uint32_t)(bx - *x++) <= 2 * (BR + PR)) break;
    return p;
}

// (not a RAMFUNC: it would cost ~3 KB of RAM)
#if !defined(CHTEST) && !defined(CHSIM)
__attribute__((optimize("O2")))
#endif
static void physics(Game &g) {
    makePosts(g);
    const Seg LID[2]={{lidX0(),(int16_t)(tulY()+6),tulX(),(int16_t)(tulY()+13)}, {tulX(),(int16_t)(tulY()+13),lidX1(),(int16_t)(tulY()+20)}};
    // gravity, the speed limit, and the order for the pair sweep
    uint8_t n = 0;
    for (uint8_t i = 0; i < MAX_BALLS; i++) {
        Ball &b = g.balls[i];
        if (!(b.flags & LIVE)) continue;
        int32_t vy = b.vy - G;
        b.vy = (int16_t)fix::clamp(vy, -VMAX, VMAX);
        b.vx = (int16_t)fix::clamp(b.vx, -VMAX, VMAX);
        // insertion by y
        uint8_t j = n++;
        while (j > 0 && g.balls[g.order[j - 1]].y > b.y) { g.order[j] = g.order[j - 1]; j--; }
        g.order[j] = i;
    }
    int32_t rsPin = (BR + PR) * 256;
    for (uint8_t sub = 0; sub < SUB; sub++) {
        for (uint8_t o = 0; o < n; o++) {
            uint8_t i = g.order[o];
            Ball &b = g.balls[i];
            if (!(b.flags & LIVE)) continue;
            b.x += (b.vx * (sub + 1)) / SUB - (b.vx * sub) / SUB;
            b.y += (b.vy * (sub + 1)) / SUB - (b.vy * sub) / SUB;
            int32_t by = b.y / 256;
            // nails in the bands round the ball
            int32_t lo = (by - BR - PR) / BAND, hi = (by + BR + PR) / BAND + 1;
            if (lo < 0) lo = 0;
            if (hi > NBANDS) hi = NBANDS;
            if (lo < hi) {
                int32_t bx = b.x / 256;
                uint8_t end = bandStart[hi];
                for (uint8_t p = nextNail(bandStart[lo], end, bx); p < end; p = nextNail((uint8_t)(p + 1), end, bx)) {
                    int32_t sp = hitCircle(g, b, pinX[p] * 256, pinY[p] * 256, rsPin);
                    if (sp > 2250) event(g, E_PIN, i, 0, b.x, b.y);
                }
            }
            // posts, walls and the arc only where the ball is near them (most of the board is open)
            int32_t bx = b.x / 256;
            by = b.y / 256;
            for (uint8_t k = 0; k < NPOCKETS; k++) {
                int32_t dy = by - machine.pockets[k].y - 3;
                if (dy > BR + PR || dy < -BR - PR) continue;
                hitCircle(g, b, posts[k * 2].x, posts[k * 2].y, rsPin);
                hitCircle(g, b, posts[k * 2 + 1].x, posts[k * 2 + 1].y, rsPin);
            }
            if (bx < RAIL_X + BR + 2)
                for (uint8_t w = 0; w < 5; w++) hitSeg(b, WALLS[w], WALL_E);   // the rail, the left side
            if (bx > W - BR - 2) hitSeg(b, WALLS[5], WALL_E);
            if (by < 46 + BR + 2) { hitSeg(b, WALLS[6], WALL_E); hitSeg(b, WALLS[7], WALL_E); }
            if (bx > DISP_X0 - BR - 2 && bx < DISP_X1 + BR + 2 && by > DISP_Y0 - BR - 2 && by < DISP_PEAK + BR + 2)
                for (uint8_t w = 8; w < NWALLS; w++) hitSeg(b, WALLS[w], WALL_E);
            if (!g.tulipOpen && by < tulY() + 20 + BR + 2 && by > tulY() - BR && bx > lidX0() - BR - 2 && bx < lidX1() + BR + 2) {
                hitSeg(b, LID[0], WALL_E);
                hitSeg(b, LID[1], WALL_E);
            }
            for(uint8_t w=0;w<machine.walls;w++) hitSeg(b,machine.extraWalls[w],WALL_E);
            if (by > ARC_CY) hitArc(b);
        }
        // ball pairs: sorted by y, so stop once the gap is a diameter
        for (uint8_t o = 0; o < n; o++) {
            Ball &a = g.balls[g.order[o]];
            if (!(a.flags & LIVE)) continue;
            for (uint8_t q = (uint8_t)(o + 1); q < n; q++) {
                Ball &b = g.balls[g.order[q]];
                if (b.y - a.y >= 2 * BR * 256 + 2 * VMAX) break;
                if (!(b.flags & LIVE)) continue;
                int32_t dx = b.x - a.x;
                if (dx < 2 * BR * 256 && dx > -2 * BR * 256) hitBalls(g, a, b);
            }
        }
        for (uint8_t o = 0; o < n; o++) {
            uint8_t i = g.order[o];
            const Ball &b = g.balls[i];
            // only a ball on its way down, or one at the foot of the board
            if ((b.flags & LIVE) && (b.vy < 0 || b.y < 13 * 256)) catchBall(g, i);
        }
    }
    // stuck balls get a nudge (a real board's vibration)
    for (uint8_t o = 0; o < n; o++) {
        Ball &b = g.balls[g.order[o]];
        if (!(b.flags & LIVE)) continue;
        if (iabs(b.vx) + iabs(b.vy) < 100) {
            if (++b.slow > 30) {
                b.slow = 0;
                b.vx = (int16_t)((rnd(g) & 1) ? 400 : -400);
                b.vy = 300;
            }
        } else {
            b.slow = 0;
        }
    }
}

// ------------------------------------------------------------------ reels & fever

static const uint16_t STOP_L = 40, STOP_R = 64, STOP_C = 86, CRAWL = 190, SHOW = 34, SHOW_WIN = 80;

static void startSpin(Game &g) {
    g.hold--;
    g.spins++;
    g.reelState = R_SPIN;
    g.reelT = 0;
    uint32_t r = rnd(g) % 1000;
    // the odds: a FEVER one spin in 12, a REACH (two match) one in 4; so a
    // REACH comes good one time in three
    uint32_t feverOdds = machine.feverOdds + (g.luck > 128 ? (g.luck - 128) / 4 : 0);
    uint8_t s = (uint8_t)(1 + rnd(g) % 9);
    if (g.rig) { s = g.rig; r = 0; g.rig = 0; }
    if (r < feverOdds) {
        g.target[0] = g.target[1] = g.target[2] = s;
        g.reach = true; g.win = true;
    } else if (r < feverOdds + machine.reachMiss) {
        g.target[0] = g.target[2] = s;
        // a near miss: one symbol either side
        uint8_t c = (rnd(g) & 1) ? s + 1 : s + 8;
        g.target[1] = (uint8_t)((c - 1) % 9 + 1);
        g.reach = true; g.win = false;
    } else {
        g.target[0] = s;
        g.target[2] = (uint8_t)((s + rnd(g) % 8) % 9 + 1);
        g.target[1] = (uint8_t)(1 + rnd(g) % 9);
        g.reach = false; g.win = false;
    }
    event(g, E_SPIN, g.hold, 0, 0, 0);
}

static void reels(Game &g) {
    switch (g.reelState) {
    case R_IDLE:
        if (g.hold && !g.roundsLeft) startSpin(g);
        break;
    case R_SPIN: {
        g.reelT++;
        uint16_t t = g.reelT;
        // reel order: left (0), right (2), then the centre (1)
        if (t < STOP_L) g.reelPos[0] = (uint16_t)((g.reelPos[0] + 7) % 144);
        else if (t == STOP_L) { g.reelPos[0] = (uint16_t)((g.target[0] - 1) * 16); event(g, E_STOP, 0, 0, 0, 0); }
        if (t < STOP_R) g.reelPos[2] = (uint16_t)((g.reelPos[2] + 7) % 144);
        else if (t == STOP_R) {
            g.reelPos[2] = (uint16_t)((g.target[2] - 1) * 16);
            event(g, E_STOP, 2, 0, 0, 0);
            if (g.reach) event(g, E_REACH, g.target[0], 0, 0, 0);
        }
        uint16_t stopC = g.reach ? STOP_R + CRAWL : STOP_C;
        if (t < stopC) {
            if (g.reach && t > STOP_R) {
                // the crawl: slowing to the last symbol
                int32_t rem = stopC - t;
                g.reelPos[1] = (uint16_t)(((g.target[1] - 1) * 16 + rem * rem / 70) % 144);
            } else {
                g.reelPos[1] = (uint16_t)((g.reelPos[1] + 7) % 144);
            }
        } else if (t == stopC) {
            g.reelPos[1] = (uint16_t)((g.target[1] - 1) * 16);
            event(g, E_STOP, 1, 0, 0, 0);
            if (g.win) { g.fevers++; event(g, E_FEVER, g.target[0], 0, 0, 0); }
            else event(g, E_MISS, 0, 0, 0, 0);
            g.reelState = R_SHOW;
            g.reelT = 0;
        }
        break;
    }
    case R_SHOW:
        g.reelT++;
        if (g.reelT >= (g.win ? SHOW_WIN : SHOW)) {
            g.reelState = R_IDLE;
            if (g.win) {
                g.win = false;
                g.superFever = g.target[0] == 7;
                g.roundsLeft = g.superFever ? machine.superRounds : machine.feverRounds;
                g.round = 0;
                g.roundT = 0;
                g.tulipOpen = false;
                g.feverWon = FEVER_BONUS;
                g.pending += FEVER_BONUS;
                g.won += FEVER_BONUS;
            }
        }
        break;
    }
}

static const uint16_t ROUND_GAP = 60;

static void fever(Game &g) {
    if (!g.roundsLeft) return;
    g.roundT++;
    if (g.tulipOpen) {
        if (g.roundBalls >= machine.roundBalls || g.roundT >= machine.roundTicks) {
            g.tulipOpen = false;
            g.roundT = 0;
            g.roundsLeft--;
            event(g, E_ROUND_END, g.round, 0, 0, 0);
            if (!g.roundsLeft) {
                int32_t w = g.feverWon / 8;
                event(g, E_FEVER_END, (uint8_t)(w > 255 ? 255 : w), 0, 0, 0);
            }
        }
    } else if (g.roundT >= ROUND_GAP) {
        g.tulipOpen = true;
        g.roundT = 0;
        g.roundBalls = 0;
        g.round++;
        event(g, E_ROUND, g.round, 0, 0, 0);
    }
}

bool tick(Game &g, bool fire, uint8_t power) {
    g.nevents = 0;
    g.ticks++;
    if (g.launchCool) g.launchCool--;
    if (g.wingsT) g.wingsT--;
    bool launched = false;
    if (fire && !g.launchCool && g.stash > 0 && g.nlive < MAX_BALLS) {
        for (uint8_t i = 0; i < MAX_BALLS; i++) {
            Ball &b = g.balls[i];
            if (b.flags & LIVE) continue;
            b.x = 8 * 256; b.y = 14 * 256;
            b.vx = 0;
            b.vy = (int16_t)(launchSpeed(power) + (int32_t)(rnd(g) % 61) - 30);
            b.flags = LIVE | INLANE;
            b.slow = 0;
            g.nlive++;
            g.stash--;
            g.launched++;
            g.launchCool = machine.launchEvery;
            launched = true;
            event(g, E_LAUNCH, i, 0, b.x, b.y);
            break;
        }
    }
    physics(g);
    reels(g);
    fever(g);
    if (g.stash + g.pending > g.peak) g.peak = g.stash + g.pending;
    return launched;
}

uint8_t pour(Game &g, uint8_t perTick) {
    int32_t n = g.pending < perTick ? g.pending : perTick;
    g.pending -= n;
    g.stash += n;
    return (uint8_t)n;
}

}  // namespace pachi
