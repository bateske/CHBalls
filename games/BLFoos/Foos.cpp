// BLFoos: the table, the rods and the rules (Foos.h).
#pragma GCC optimize("Os")
#include "Foos.h"

namespace foos {

using fix::iabs;
using fix::clamp;

// x = W * (2i + 1) / 16; travel lets the outer men reach the walls.
static const int32_t REACH = H / 2 - FOOT_R - 4;
const RodDef RODS[NRODS] = {
    {69,   0, GOALIE,   1, 0,   REACH,       3328},
    {206,  0, DEFENSE,  2, 230, REACH - 115, 2816},
    {344,  1, ATTACK,   3, 190, REACH - 190, 2304},
    {481,  0, MIDFIELD, 5, 118, REACH - 236, 2048},
    {619,  1, MIDFIELD, 5, 118, REACH - 236, 2048},
    {756,  0, ATTACK,   3, 190, REACH - 190, 2304},
    {894,  1, DEFENSE,  2, 230, REACH - 115, 2816},
    {1031, 1, GOALIE,   1, 0,   REACH,       3328},
};
const uint8_t SIDE_RODS[2][4] = {{0, 1, 3, 5}, {7, 6, 4, 2}};

static const int16_t C = 45;        // corner bevel
static const int32_t LIFT = 12000;  // feet lifted out of the way (66 degrees)
static const int32_t LIFT_V = 1500; // an own ball faster than this (Q8 mm/tick) goes under the men in front
static const int32_t SOFT_W = 1200;  // the gentle rival's kick (a tap is 1700)
static const int32_t FLAT = 160;    // /256: how much a swing's direction follows the foot
static const phys::Seg SEGS[] = {
    {0, 0, (int16_t)W, 0},
    {0, (int16_t)H, (int16_t)W, (int16_t)H},
    {0, 0, 0, (int16_t)GOAL_Y0},
    {0, (int16_t)GOAL_Y1, 0, (int16_t)H},
    {(int16_t)W, 0, (int16_t)W, (int16_t)GOAL_Y0},
    {(int16_t)W, (int16_t)GOAL_Y1, (int16_t)W, (int16_t)H},
    {0, (int16_t)GOAL_Y0, (int16_t)-GOAL_D, (int16_t)GOAL_Y0},
    {(int16_t)-GOAL_D, (int16_t)GOAL_Y0, (int16_t)-GOAL_D, (int16_t)GOAL_Y1},
    {(int16_t)-GOAL_D, (int16_t)GOAL_Y1, 0, (int16_t)GOAL_Y1},
    {(int16_t)W, (int16_t)GOAL_Y0, (int16_t)(W + GOAL_D), (int16_t)GOAL_Y0},
    {(int16_t)(W + GOAL_D), (int16_t)GOAL_Y0, (int16_t)(W + GOAL_D), (int16_t)GOAL_Y1},
    {(int16_t)(W + GOAL_D), (int16_t)GOAL_Y1, (int16_t)W, (int16_t)GOAL_Y1},
    {0, C, C, 0},
    {(int16_t)(W - C), 0, (int16_t)W, C},
    {(int16_t)W, (int16_t)(H - C), (int16_t)(W - C), (int16_t)H},
    {C, (int16_t)H, 0, (int16_t)(H - C)},
};

static uint32_t rnd(Game &g) {
    g.seed = g.seed * 1103515245u + 12345u;
    return g.seed >> 16;
}

// ------------------------------------------------------------------ geometry

static int32_t manOffset(uint8_t rod, uint8_t k) {
    const RodDef &d = RODS[rod];
    return ((int32_t)(2 * k) - (d.men - 1)) * d.spacing / 2;
}

int32_t manY(const Game &g, uint8_t rod, uint8_t k) { return (g.rods[rod].y >> 8) + manOffset(rod, k); }

static int32_t footU(int32_t a) { return (LEG * fix::sin16((uint16_t)a)) / 16384; }

int32_t footX(const Game &g, uint8_t rod) { return RODS[rod].x + dirOf(RODS[rod].side) * footU(g.rods[rod].a); }

int32_t footZ(const Game &g, uint8_t rod) { return ROD_Z - (LEG * fix::cos16((uint16_t)g.rods[rod].a)) / 16384; }

bool ballLive(const Game &g) { return (g.balls[0].flags & phys::ACTIVE) != 0; }

bool inMouth(int32_t y) { return y > GOAL_Y0 + 6 && y < GOAL_Y1 - 6; }

// Where a ball at (x, y) Q8 moving (vx, vy) crosses side's goal line, folded off the side walls.
static bool headingV(int32_t x, int32_t y, int32_t vx, int32_t vy, uint8_t side, int32_t &yAt) {
    int32_t gx = side ? W * 256 : 0;
    if (side ? vx <= 64 : vx >= -64) return false;
    int32_t yy = y + fix::mulDiv(vy, gx - x, vx);
    int32_t L = (H - 2 * R) * 256;
    int32_t m = (yy - R * 256) % (2 * L);
    if (m < 0) m += 2 * L;
    if (m > L) m = 2 * L - m;
    yAt = m / 256 + R;
    return true;
}

bool heading(const Game &g, uint8_t side, int32_t &yAt) {
    const phys::Ball &b = g.balls[0];
    if (!ballLive(g)) return false;
    return headingV(b.x, b.y, b.vx, b.vy, side, yAt);
}

bool threat(const Game &g, uint8_t side, int32_t range) {
    const phys::Ball &b = g.balls[0];
    int32_t yAt, gx = side ? W : 0;
    if (!heading(g, side, yAt) || !inMouth(yAt) || phys::speed(b) < 3000) return false;
    int32_t bx = b.x >> 8;
    if (iabs(gx - bx) > range) return false;
    for (uint8_t q = 0; q < 4; q++) {
        uint8_t ri = SIDE_RODS[side][q];
        const RodDef &d = RODS[ri];
        if ((d.x - bx) * (gx - bx) <= 0 || iabs(d.x - bx) > iabs(gx - bx)) continue;   // not between it and the goal
        int32_t tc = iabs((d.x - bx) * 256 / b.vx) + 1;           // ticks until it crosses the rod
        int32_t yc = (b.y >> 8) + b.vy * tc / 256;
        if (yc < R) yc = 2 * R - yc;
        if (yc > H - R) yc = 2 * (H - R) - yc;
        int32_t reach = d.speed * tc / 256 + R + FOOT_R - 4;
        for (uint8_t k = 0; k < d.men; k++)
            if (iabs(manY(g, ri, k) - yc) <= reach) return false;
    }
    return true;
}

// The rod middle (Q8) that puts the best-placed man at y (mm).
static int32_t rodTargetFor(const Game &g, uint8_t rod, int32_t y) {
    const RodDef &d = RODS[rod];
    int32_t lo = H / 2 - d.travel, hi = H / 2 + d.travel, cur = g.rods[rod].y >> 8;
    int32_t best = cur, bestErr = 0x7FFFFFFF;
    for (uint8_t k = 0; k < d.men; k++) {
        int32_t off = manOffset(rod, k);
        int32_t mid = clamp(y - off, lo, hi);
        int32_t err = iabs(mid + off - y) * 4 + iabs(mid - cur);
        if (err < bestErr) { bestErr = err; best = mid; }
    }
    return best * 256;
}

// ------------------------------------------------------------------ the match

static void clearBall(Game &g) {
    g.balls[0].flags = 0;
    for (uint8_t i = 1; i <= SLOTS; i++) g.balls[i].flags = 0;
}

void newMatch(Game &g, uint8_t target, uint32_t seed) {
    g.seed = seed ? seed : 1;
    for (uint8_t i = 0; i < NRODS; i++) {
        Rod &r = g.rods[i];
        r.y = (H / 2) * 256; r.vy = 0; r.a = 0; r.w = 0; r.state = K_IDLE; r.wind = 0; r.kdir = 1;
        RodCmd &c = g.cmd[i];
        c.track = false; c.dir = 0; c.speed = 0; c.kick = false; c.soft = false; c.target = r.y;
    }
    phys::World &w = g.world;
    w.balls = g.balls;
    w.n = 1 + SLOTS;
    w.segs = SEGS;
    w.nsegs = (uint8_t)(sizeof(SEGS) / sizeof(SEGS[0]));
    w.p.rollDecel = 5;
    w.p.drag = 1;
    w.p.ballE = 150;
    w.p.wallE = 170;
    w.p.gravity = 694;
    w.p.bounceE = 0;
    w.p.stopSpeed = 24;
    w.nevents = 0;
    w.ticks = 0;
    for (uint8_t i = 0; i <= SLOTS; i++) phys::place(g.balls[i], W / 2, H / 2, i ? FOOT_R : R, i ? 255 : 4);
    clearBall(g);
    g.score[0] = g.score[1] = 0;
    g.target = target;
    g.phase = P_SERVE;
    g.phaseT = 0;
    g.scorer = 0;
    g.lastRod = 0xFF;
    g.serveSide = (uint8_t)(rnd(g) & 1);
    g.slowT = 0;
    g.touchT = 0;
    g.ev = 0;
    g.kickSpeed = g.wallSpeed = 0;
    g.kickRod = 0;
    g.evX = g.evY = 0;
    for (uint8_t s = 0; s < 2; s++) { g.shots[s] = 0; g.saves[s] = 0; g.topShot[s] = 0; }
}

static void serve(Game &g) {
    phys::Ball &b = g.balls[0];
    bool fromBottom = rnd(g) & 1;
    int32_t x = W / 2 + (int32_t)(rnd(g) % 41) - 20;
    phys::place(b, x, fromBottom ? R + 2 : H - R - 2, R, 4);
    b.vy = (fromBottom ? 1 : -1) * (int32_t)(1900 + rnd(g) % 600);
    b.vx = (g.serveSide ? 1 : -1) * (int32_t)(40 + rnd(g) % 120);
    b.flags = phys::ACTIVE;
    g.phase = P_PLAY;
    g.phaseT = 0;
    g.slowT = 0;
    g.lastRod = 0xFF;
    g.ev |= EV_SERVE;
}

static void moveRod(Game &g, uint8_t i) {
    const RodDef &d = RODS[i];
    Rod &r = g.rods[i];
    const RodCmd &c = g.cmd[i];
    int32_t maxv = d.speed, want;
    if (c.track) {
        int32_t lim = maxv * c.speed / 100;
        want = clamp(c.target - r.y, -lim, lim);
    } else {
        want = c.dir * maxv;
    }
    int32_t acc = maxv / 3;
    if (r.vy < want) r.vy = r.vy + acc > want ? want : r.vy + acc;
    else if (r.vy > want) r.vy = r.vy - acc < want ? want : r.vy - acc;
    int32_t lo = (H / 2 - d.travel) * 256, hi = (H / 2 + d.travel) * 256;
    int32_t ny = clamp(r.y + r.vy, lo, hi);
    r.vy = ny - r.y;
    r.y = ny;
    // the men in front of their own side's hard ball lift their feet and let it through
    bool lift = false;
    if (ballLive(g) && g.lastRod < NRODS && g.lastRod != i && RODS[g.lastRod].side == d.side) {
        int32_t front = (d.x - (g.balls[0].x >> 8)) * dirOf(d.side);
        lift = front > -60 && front < 400 && g.balls[0].vx * dirOf(d.side) > LIFT_V;
    }
    // the spin
    switch (r.state) {
    case K_IDLE:
    case K_RETURN:
        if (lift && !c.kick) {
            // forward, away from the ball coming at them
            r.a = r.a + 4000 > LIFT ? LIFT : r.a + 4000;
            r.state = K_RETURN;
            break;
        }
        if (c.kick) {
            r.state = K_WIND;
            r.wind = 0;
            // the rod spins either way: a ball just behind the midfield or the attack gets a back heel
            int32_t behind = ballLive(g) ? (d.x - (g.balls[0].x >> 8)) * dirOf(d.side) : 0;
            r.kdir = (int8_t)(d.role >= MIDFIELD && behind > 6 && behind < 100 ? -1 : 1);
            // the goalie and the defence roll over the top instead (a back heel would be an own goal)
            if (d.role < MIDFIELD && behind > 6 && behind < 100 && r.a >= 0) r.state = K_ROLL;
            break;
        }
        // the feet come back softly through the bottom: a follow-through never swats the ball backward
        if (r.a > 0) r.a = r.a > STRIKE + 1100 ? r.a - 1100 : r.a > 300 ? r.a - 300 : 0;
        else if (r.a < 0) r.a = r.a < -1500 ? r.a + 1500 : 0;
        if (r.a == 0) r.state = K_IDLE;
        break;
    case K_WIND:
        if (c.kick) {
            r.a = clamp(r.a - r.kdir * 1000, -WIND_MAX, WIND_MAX);
            if (r.wind < 255) r.wind++;
        } else {
            int32_t back = -r.a * r.kdir;
            if (back < 0) back = 0;
            // a back heel is a soft pass back, never a shot at your own goal
            r.w = r.kdir < 0 ? 1100 : c.soft ? SOFT_W : 1700 + back * 2700 / WIND_MAX;
            r.state = K_SWING;
        }
        break;
    case K_ROLL:
        r.a += ROLL;
        if (r.a > 32767) { r.a -= 65536; r.w = ROLL; r.kdir = 1; r.state = K_SWING; }
        break;
    case K_SWING:
        r.a += r.kdir * r.w;
        if (r.a * r.kdir >= SWING_END) { r.a = r.kdir * SWING_END; r.state = K_RETURN; }
        break;
    }
}

// The men whose feet are down near the ball become physics bodies for this tick.
static void fillSlots(Game &g, const int32_t *oldFoot, const int32_t *oldA) {
    const phys::Ball &b = g.balls[0];
    int32_t bx = b.x >> 8, by = b.y >> 8;
    uint8_t n = 0;
    for (uint8_t i = 0; i < NRODS && n < SLOTS; i++) {
        const Rod &r = g.rods[i];
        bool down = feetDown(r) || (oldA[i] > -STRIKE && oldA[i] < STRIKE);
        if (!down) continue;
        int32_t fx = footX(g, i);
        if (iabs(fx - bx) > 150) continue;
        for (uint8_t k = 0; k < RODS[i].men && n < SLOTS; k++) {
            int32_t my = manY(g, i, k);
            if (iabs(my - by) > 120) continue;
            phys::Ball &m = g.balls[1 + n];
            m.x = oldFoot[i];
            m.y = my * 256 - r.vy;
            m.vx = fx * 256 - oldFoot[i];
            m.vy = r.vy;
            m.z = 0; m.vz = 0;
            m.r = FOOT_R;
            m.mass = 255;
            m.follow = 0; m.curl = 0;
            m.flags = phys::ACTIVE;
            g.slotRod[n] = i;
            g.slotMan[n] = k;
            n++;
        }
    }
    for (; n < SLOTS; n++) g.balls[1 + n].flags = 0;
}

static void play(Game &g, const int32_t *oldFoot, const int32_t *oldA) {
    phys::Ball &b = g.balls[0];
    fillSlots(g, oldFoot, oldA);
    int32_t bx = b.x >> 8, by = b.y >> 8;
    int32_t sp = phys::speed(b);
    // the table's edges slope a little: a slow ball drifts off a wall
    if (g.phase == P_PLAY && sp < 1200) {
        int32_t nx = 0, ny = 0;
        if (by < R + 24) ny = 10;
        else if (by > H - R - 24) ny = -10;
        if (by < GOAL_Y0 || by > GOAL_Y1) {
            if (bx < R + 24) nx = 10;
            else if (bx > W - R - 24) nx = -10;
        }
        if (nx || ny) { b.vx += nx; b.vy += ny; b.flags &= (uint8_t)~phys::STILL; }
    }
    if (sp > 12800) { b.vx = b.vx * 12800 / sp; b.vy = b.vy * 12800 / sp; }
    int32_t pvx = b.vx, pvy = b.vy, px = b.x, py = b.y;
    uint8_t kickSlot = 0;
    if (g.touchT < 60000) g.touchT++;
    phys::step(g.world);
    for (uint8_t i = 0; i < g.world.nevents; i++) {
        const phys::Event &e = g.world.events[i];
        if (e.type == phys::HIT_BALL && e.a == 0 && e.b >= 1) {
            uint8_t rod = g.slotRod[e.b - 1];
            g.ev |= EV_KICK;
            g.kickRod = rod;
            kickSlot = e.b;
            g.evX = e.x; g.evY = e.y;
        } else if (e.type == phys::HIT_WALL && e.a == 0) {
            g.ev |= EV_WALL;
            if (e.speed > g.wallSpeed) g.wallSpeed = e.speed;
            if ((iabs(e.x) <= 2 || iabs(e.x - W) <= 2) && (iabs(e.y - GOAL_Y0) <= 2 || iabs(e.y - GOAL_Y1) <= 2)) {
                g.ev |= EV_POST;
                g.evX = e.x; g.evY = e.y;
            }
        }
    }
    if (g.ev & EV_KICK) {
        uint8_t rod = g.kickRod, side = RODS[rod].side;
        int32_t s = phys::speed(b), yAt;
        // The feet are flat: a swinging foot sends the ball mostly where the foot is going
        // (forward, angled by the rod's slide), the point of contact only bends it a little.
        const phys::Ball &f = g.balls[kickSlot];
        int32_t fl = fix::hypot(f.vx, f.vy);
        if (g.rods[rod].state == K_SWING && fl > 256 && s > 0) {
            int32_t vx = (b.vx * (256 - FLAT) + f.vx * s / fl * FLAT) / 256;
            int32_t vy = (b.vy * (256 - FLAT) + f.vy * s / fl * FLAT) / 256;
            int32_t l = fix::hypot(vx, vy);
            if (l > 0) { b.vx = vx * s / l; b.vy = vy * s / l; }
        }
        g.kickSpeed = (uint16_t)(s > 65535 ? 65535 : s);
        bool fresh = g.lastRod != rod || g.touchT > 10;
        g.touchT = 0;
        if (headingV(px, py, pvx, pvy, side, yAt) && inMouth(yAt) && fix::hypot(pvx, pvy) > 2500 &&
            !(headingV(b.x, b.y, b.vx, b.vy, side, yAt) && inMouth(yAt))) {
            if (RODS[rod].role == GOALIE && g.saves[side] < 255) g.saves[side]++;      // the result counts the keeper's saves
            g.ev |= EV_SAVE;
        }
        if (fresh && s > 3500 && headingV(b.x, b.y, b.vx, b.vy, (uint8_t)(1 - side), yAt) && inMouth(yAt)) {
            if (RODS[rod].role >= MIDFIELD && g.shots[side] < 255) g.shots[side]++;   // and the shots from the front two rods
            if (s > g.topShot[side]) g.topShot[side] = (uint16_t)s;
            g.ev |= EV_SHOT;
        }
        g.lastRod = rod;
    }
    bx = b.x >> 8; by = b.y >> 8;
    if (g.phase == P_PLAY) {
        if (bx < -R || bx > W + R) {
            uint8_t s = bx < 0 ? 1 : 0;
            g.scorer = s;
            if (g.score[s] < 99) g.score[s]++;
            g.serveSide = (uint8_t)(1 - s);
            g.phase = P_GOAL;
            g.phaseT = 0;
            g.ev |= EV_GOAL;
            return;
        }
        bool lost = bx < -GOAL_D - 30 || bx > W + GOAL_D + 30 || by < -30 || by > H + 30;
        g.slowT = phys::speed(b) < 160 ? g.slowT + 1 : 0;
        // between the midfields nobody is defending: a ball left there is served again sooner
        bool gap = bx > RODS[3].x && bx < RODS[4].x;
        if (g.slowT > (gap ? 120 : 240) || lost) {
            g.ev |= EV_DEAD;
            // the serve goes the way of the side that left it lying (the nearest rod's other side)
            if (!lost) {
                uint8_t near = 0;
                for (uint8_t i = 1; i < NRODS; i++)
                    if (iabs(RODS[i].x - bx) < iabs(RODS[near].x - bx)) near = i;
                g.serveSide = (uint8_t)(1 - RODS[near].side);
            }
            clearBall(g);
            g.phase = P_SERVE;
            g.phaseT = 20;
            g.slowT = 0;
        }
    }
}

void tick(Game &g) {
    g.ev = 0;
    g.kickSpeed = 0;
    g.wallSpeed = 0;
    if (g.phaseT < 60000) g.phaseT++;
    int32_t oldFoot[NRODS], oldA[NRODS];
    for (uint8_t i = 0; i < NRODS; i++) {
        oldFoot[i] = footX(g, i) * 256;
        oldA[i] = g.rods[i].a;
        moveRod(g, i);
    }
    switch (g.phase) {
    case P_SERVE:
        if (g.phaseT >= 60) serve(g);
        break;
    case P_GOAL:
        if (g.phaseT >= 110) {
            if (g.score[0] >= g.target || g.score[1] >= g.target) { g.phase = P_OVER; g.phaseT = 0; }
            else { clearBall(g); g.phase = P_SERVE; g.phaseT = 0; }
        }
        break;
    default:
        break;
    }
    if (ballLive(g)) play(g, oldFoot, oldA);
}

// ------------------------------------------------------------------ control

uint8_t autoRod(const Game &g, uint8_t side, uint8_t cur) {
    if (!ballLive(g)) return cur < 4 ? cur : 2;
    int32_t bx = g.balls[0].x >> 8;
    int8_t dir = dirOf(side);
    uint8_t best = 0;
    int32_t bestD = 0x7FFFFFFF, curD = 0x7FFFFFFF;
    for (uint8_t q = 0; q < 4; q++) {
        int32_t d = iabs(bx - (RODS[SIDE_RODS[side][q]].x + dir * 35));
        if (d < bestD) { bestD = d; best = q; }
        if (q == cur) curD = d;
    }
    if (cur < 4 && curD <= bestD + 50) return cur;
    return best;
}

void human(Game &g, uint8_t side, uint8_t active, int8_t dir, bool kick, uint8_t assist) {
    int32_t by = ballLive(g) ? g.balls[0].y >> 8 : H / 2;
    for (uint8_t q = 0; q < 4; q++) {
        uint8_t ri = SIDE_RODS[side][q];
        RodCmd &c = g.cmd[ri];
        if (q == active) {
            c.track = false; c.dir = dir; c.kick = kick;
        } else {
            c.track = true; c.dir = 0; c.kick = false;
            c.speed = assist;
            // a ball just behind the rod: step aside rather than shove it toward your own goal
            int32_t ty = by;
            if (ballLive(g)) {
                int32_t behind = (RODS[ri].x - (g.balls[0].x >> 8)) * dirOf(side);
                if (behind > 0 && behind < 60) {
                    int32_t near = rodTargetFor(g, ri, by) / 256;   // where the nearest man would stand
                    int32_t cur = g.rods[ri].y >> 8;
                    ty = by + (cur >= near ? 1 : -1) * (R + FOOT_R + 12);
                }
            }
            c.target = rodTargetFor(g, ri, ty);
        }
    }
}

void aiReset(Ai &a) {
    a.think = 0;
    a.aimErr = 0;
    a.doze = 0;
    a.gentle = 0;
    for (uint8_t q = 0; q < 4; q++) { a.windGoal[q] = 1; a.want[q] = (H / 2) * 256; }
}

// The gentle (EASY) rival: one skill whoever it is, slow reactions and rods, soft kicks.
static const uint8_t GENTLE_SKILL = 90, GENTLE_THINK = 18, GENTLE_SPEED = 20;
static const int32_t PIN_X = 90;     // a ball this close in front of an opponent's man is pinned
// An opponent man standing right in front of the ball (as `side` attacks): its y, or -1.
static int32_t pinnedBy(const Game &g, uint8_t side, int32_t bx, int32_t by, int32_t range) {
    for (uint8_t q = 0; q < 4; q++) {
        uint8_t ri = SIDE_RODS[1 - side][q];
        int32_t front = (RODS[ri].x - bx) * dirOf(side);
        if (front <= 0 || front > range || !feetDown(g.rods[ri])) continue;
        for (uint8_t k = 0; k < RODS[ri].men; k++) {
            int32_t my = manY(g, ri, k);
            if (iabs(my - by) < R + FOOT_R + 4) return my;
        }
    }
    return -1;
}

void ai(Game &g, uint8_t side, uint8_t skill, uint8_t power, Ai &st) {
    const phys::Ball &b = g.balls[0];
    bool live = ballLive(g) && g.phase == P_PLAY;
    int32_t bx = b.x >> 8, by = b.y >> 8;
    int8_t dir = dirOf(side);
    int32_t sp = phys::speed(b);
    bool think = false;
    if (st.gentle) { skill = GENTLE_SKILL; power /= 4; }
    if (st.think) st.think--;
    else {
        st.think = (uint8_t)(st.gentle ? GENTLE_THINK : 21 - skill / 15);
        think = true;
        // the weaker the player, the more often a rod dozes through a chance (the gentle rival never does)
        st.doze = 0;
        for (uint8_t q = 0; q < 4 && !st.gentle; q++)
            if ((rnd(g) & 255) < (uint32_t)(255 - skill) / 2) st.doze |= (uint8_t)(1 << q);
        int32_t spread = 300 - skill;                       // aim error, in angle units / 16
        st.aimErr = (int16_t)(((int32_t)(rnd(g) % (uint32_t)(2 * spread + 1)) - spread) * 16);
    }
    // the gentle rival won't kick a ball pinned against one of your men (it would bounce back past
    // its own raised feet: passive play scored that way); it slides it off the man's line instead
    int32_t pin = live && st.gentle ? pinnedBy(g, side, bx, by, PIN_X) : -1;
    for (uint8_t q = 0; q < 4; q++) {
        uint8_t ri = SIDE_RODS[side][q];
        const RodDef &d = RODS[ri];
        const Rod &r = g.rods[ri];
        RodCmd &c = g.cmd[ri];
        c.track = true;
        c.dir = 0;
        c.soft = st.gentle != 0;
        c.speed = (uint8_t)(st.gentle ? GENTLE_SPEED : 25 + skill * 75 / 255);
        if (!live) {
            if (think) st.want[q] = rodTargetFor(g, ri, by);
            c.target = st.want[q];
            c.kick = false;
            continue;
        }
        int32_t ahead = (bx - d.x) * dir;                   // + : the ball is in front of the rod
        if (think) {
            int32_t py = by;
            if (ahead > 0 && b.vx * dir < -64) {
                int32_t t = ((d.x - bx) * 256) / b.vx;      // ticks until it reaches the rod
                if (t > 0 && t < 120) {
                    int32_t yAt = by + (b.vy * t) / 256;
                    if (yAt < R) yAt = 2 * R - yAt;
                    if (yAt > H - R) yAt = 2 * (H - R) - yAt;
                    py = by + (yAt - by) * skill / 255;
                }
            }
            int32_t want = py;
            if ((ahead > -10 || (d.role < MIDFIELD && ahead > -72)) && ahead < 110 && sp < 2500) {
                // line up a shot: the foot behind the ball on the line to the goal
                int32_t gx = side ? 0 : W, gy = H / 2;
                if (skill > 150) {
                    // the open corner: away from their goalie
                    int32_t keeper = manY(g, SIDE_RODS[1 - side][0], 0);
                    gy = keeper > H / 2 ? GOAL_Y0 + 34 : GOAL_Y1 - 34;
                }
                uint16_t th = (uint16_t)(fix::atan2(gy - by, (gx - bx)) + st.aimErr);
                want = by - ((R + FOOT_R - 6) * fix::sin16(th)) / 16384;
                if (pin >= 0 && ahead > 0) want = by + (pin > by ? -1 : 1) * (R + FOOT_R + 4);
            }
            st.want[q] = rodTargetFor(g, ri, want);
        }
        c.target = st.want[q];
        // the kick
        int32_t dy = 0x7FFF;
        for (uint8_t k = 0; k < d.men; k++) {
            int32_t e = iabs(manY(g, ri, k) - by);
            if (e < dy) dy = e;
        }
        bool aligned = dy < R + FOOT_R - 6;
        bool coming = b.vx * dir < -200;
        switch (r.state) {
        case K_IDLE:
        case K_RETURN:
            c.kick = false;
            if (aligned && !(st.doze >> q & 1) && !(pin >= 0 && ahead > 0) &&
                ((ahead > 4 && ahead < 72) || (ahead < -8 && ahead > -72 && b.vx * dir < 1500))) {
                uint8_t wg = 1;
                if (sp < 900 && ahead > 20) wg = (uint8_t)(2 + (power * 12 / 255) * skill / 255);
                st.windGoal[q] = wg;
                c.kick = true;
            }
            break;
        case K_WIND:
            ahead *= r.kdir;
            if (r.kdir < 0) coming = !coming && b.vx != 0;
            c.kick = r.wind < st.windGoal[q] && !(coming && ahead < 40) && ahead > -20 && ahead < 110;
            break;
        default:
            c.kick = false;
            // the feet are flat: aim by sliding through the kick, away from the first man in the way
            if (r.state == K_SWING && r.kdir > 0) {
                int32_t block = pinnedBy(g, side, bx, by, 400);
                int32_t aimY = block >= 0 ? (block > by ? -1 : 1) : (st.aimErr >= 0 ? 1 : -1);
                c.track = false;
                c.dir = (int8_t)aimY;
            }
            break;
        }
    }
}

}  // namespace foos
