// BLSkee: the alley and the rules (Skee.h).
#pragma GCC optimize("Os")
#include "Skee.h"

namespace skee {

const int16_t RINGS[NRINGS] = {60, 130, 200};
static const int16_t RING_VALUE[NRINGS] = {40, 30, 20};

static const phys::Seg WALLS[] = {
    {-HW, -300, -HW, BACK_Y},
    {HW, -300, HW, BACK_Y},
    {-HW, BACK_Y, HW, BACK_Y},
};

static const int32_t MIN_LAUNCH = 5600;     // Q8 mm/tick up the lane at the hump, or it turns back
static const int32_t INCLINE = 40;          // Q8 mm/tick^2: the lane's slope pulls a returning ball back

static uint32_t rnd(uint32_t &s) {
    s = s * 1103515245u + 12345u;
    return s >> 16;
}

static void setupWorld(Game &g) {
    g.world.balls = &g.ball;
    g.world.n = 1;
    g.world.segs = WALLS;
    g.world.nsegs = sizeof(WALLS) / sizeof(WALLS[0]);
    g.world.p.rollDecel = 20;
    g.world.p.drag = 0;
    g.world.p.ballE = 0;
    g.world.p.wallE = 110;
    g.world.p.gravity = 694;
    g.world.p.bounceE = 0;
    g.world.p.stopSpeed = 60;
    g.world.nevents = 0;
    g.world.ticks = 0;
    phys::place(g.ball, 0, START_Y, R, 16);
}

void newGame(Game &g, uint8_t players, uint32_t seed) {
    setupWorld(g);
    g.players = players == 2 ? 2 : 1;
    g.turn = 0;
    g.thrown[0] = g.thrown[1] = 0;
    g.score[0] = g.score[1] = 0;
    g.hundreds[0] = g.hundreds[1] = 0;
    g.state = READY;
    g.rattles = 0;
    g.value = -1;
    g.landX = g.landY = 0;
    g.releaseX = 0;
    g.ticks = 0;
    g.rng = seed ? seed : 1;
}

void beginShot(Game &g, int32_t x, uint16_t heading, uint8_t power, int8_t english) {
    if (x > MAX_X) x = MAX_X;
    if (x < -MAX_X) x = -MAX_X;
    int16_t d = (int16_t)(uint16_t)(heading - STRAIGHT);
    if (d > (int16_t)MAX_DEV) d = (int16_t)MAX_DEV;
    if (d < -(int16_t)MAX_DEV) d = -(int16_t)MAX_DEV;
    phys::place(g.ball, x, START_Y, R, 16);
    phys::shoot(g.ball, (uint16_t)(STRAIGHT + d), speedOf(power));
    g.ball.curl = (int16_t)(english * CURL_STEP);
    g.state = ROLL;
    g.rattles = 0;
    g.value = -1;
    g.landX = g.landY = 0;
    g.ticks = 0;
}

int16_t region(int32_t x, int32_t y) {
    if (y < BOARD_Y) return 0;
    int32_t ax = x < 0 ? -x : x;
    if (fix::hypot(ax - HOLE_X, y - HOLE_Y) < HOLE_R) return 100;
    if (fix::hypot(x, y - HOLE_Y) < FIFTY_R) return 50;
    int32_t d = fix::hypot(x, y - RING_Y);
    for (uint8_t i = 0; i < NRINGS; i++)
        if (d < RINGS[i]) return RING_VALUE[i];
    return 10;
}

bool onRim(int32_t x, int32_t y, int32_t *cx, int32_t *cy) {
    if (y < BOARD_Y) return false;
    for (int8_t s = -1; s <= 1; s++) {
        int32_t hx = s * HOLE_X;
        int32_t d = fix::hypot(x - hx, y - HOLE_Y);
        if (fix::iabs(d - (s ? HOLE_R : FIFTY_R)) < RIM) { *cx = hx; *cy = HOLE_Y; return true; }
    }
    int32_t d = fix::hypot(x, y - RING_Y);
    for (uint8_t i = 0; i < NRINGS; i++)
        if (fix::iabs(d - RINGS[i]) < RIM) { *cx = 0; *cy = RING_Y; return true; }
    return false;
}

static void resolve(Game &g, uint8_t &ev) {
    int32_t x = g.ball.x >> 8, y = g.ball.y >> 8;
    g.value = region(x, y);
    g.state = DONE;
    g.ball.flags = 0;
    ev |= g.value ? EV_SCORE : EV_GUTTER;
}

uint8_t tick(Game &g) {
    if (g.state != ROLL && g.state != FLY) return 0;
    uint8_t ev = 0;
    phys::Ball &b = g.ball;
    int32_t z0 = b.z, vz0 = b.vz, vy0 = b.vy;
    phys::step(g.world);
    g.ticks++;
    for (uint8_t i = 0; i < g.world.nevents; i++)
        if (g.world.events[i].type == phys::HIT_WALL && g.world.events[i].speed > 300) ev |= EV_WALL;
    if (g.state == ROLL) {
        if (b.vy < 0 && b.z == 0) {
            // turned back: the slope brings it home
            b.vy -= INCLINE;
            b.flags &= (uint8_t)~phys::STILL;
        }
        if (b.y >= HUMP_Y * 256 && b.vy > 0 && b.z == 0) {
            if (b.vy < MIN_LAUNCH) {
                b.vy = -b.vy / 2;
                b.vx /= 2;
                b.curl = 0;
                b.y = HUMP_Y * 256 - 256;
                ev |= EV_BACK;
            } else {
                // take off from the lip itself, not wherever this tick left it
                int32_t over = b.y - HUMP_Y * 256;
                b.x -= fix::mulDiv(b.vx, over, b.vy);
                b.y = HUMP_Y * 256;
                b.vz = b.vy * 45 / 100;
                b.vy = b.vy * 85 / 100;
                b.vx = b.vx * 85 / 100;
                b.curl = 0;
                g.state = FLY;
                ev |= EV_LAUNCH;
            }
        }
        if (g.state == ROLL && (b.y < 0 || (b.flags & phys::STILL) || g.ticks > 1500)) {
            g.value = 0;
            g.state = DONE;
            b.flags = 0;
            ev |= EV_GUTTER;
        }
        return ev;
    }
    // FLY: the back net is dead: the ball drops down it
    // (only the net turns a flying ball back)
    if (vy0 > 0 && b.vy < 0) { b.vy /= 64; b.vx /= 4; }
    // wait for it to come down
    if (b.z == 0 && b.vz == 0) {
        // it touched down part way through the tick: back up to that moment
        int32_t fall = g.world.p.gravity - vz0;           // how far it would have dropped, Q8
        if (z0 > 0 && fall > z0) {
            int32_t f = fix::mulDiv(fall - z0, 256, fall);   // the part of the tick after touchdown
            b.x -= (b.vx * f) >> 8;
            b.y -= (b.vy * f) >> 8;
        }
        int32_t x = b.x >> 8, y = b.y >> 8;
        if (!g.rattles && !g.landY) {
            g.landX = (int16_t)x; g.landY = (int16_t)y;
            ev |= EV_LAND;
        }
        if (y < BOARD_Y) {
            // came down short, on the hump: back to the gutter
            g.value = 0;
            g.state = DONE;
            b.flags = 0;
            return ev | EV_GUTTER;
        }
        int32_t cx, cy;
        if (g.rattles < 3 && g.ticks < 1200 && onRim(x, y, &cx, &cy)) {
            g.rattles++;
            int32_t dx = x - cx, dy = y - cy, d = fix::hypot(dx, dy);
            if (!d) { dx = 0; dy = 1; d = 1; }
            bool hole = cy == HOLE_Y;
            bool in = (int32_t)(rnd(g.rng) & 255) < (hole ? 100 : 115);
            int32_t sgn = in ? -1 : 1;
            b.vx = sgn * dx * 1300 / d;
            b.vy = sgn * dy * 1300 / d;
            b.vz = 1700 + (int32_t)(rnd(g.rng) % 600);
            b.flags &= (uint8_t)~phys::STILL;
            ev |= EV_RIM;
            return ev;
        }
        resolve(g, ev);
    } else if (g.ticks > 1500) {
        resolve(g, ev);
    }
    return ev;
}

bool over(const Game &g) {
    for (uint8_t p = 0; p < g.players; p++)
        if (g.thrown[p] < BALLS) return false;
    return true;
}

uint8_t ballsLeft(const Game &g, uint8_t p) { return (uint8_t)(BALLS - g.thrown[p]); }

bool finishBall(Game &g) {
    uint8_t p = g.turn;
    if (g.value > 0) g.score[p] = (uint16_t)(g.score[p] + g.value);
    if (g.value == 100) g.hundreds[p]++;
    g.thrown[p]++;
    g.state = READY;
    phys::place(g.ball, g.releaseX, START_Y, R, 16);
    if (g.players == 2) {
        uint8_t o = (uint8_t)(1 - p);
        if (g.thrown[o] < BALLS) g.turn = o;
    }
    return over(g);
}

bool predict(int32_t x, uint16_t heading, uint8_t power, int8_t english, int32_t *lx, int32_t *ly, Pt *path,
             uint8_t npath, uint8_t *nout) {
    Game t;
    newGame(t, 1, 1);
    beginShot(t, x, heading, power, english);
    uint8_t n = 0;
    bool ok = false;
    for (uint16_t k = 0; k < 600; k++) {
        if (path && n < npath && (k & 3) == 0) { path[n].x = (int16_t)(t.ball.x >> 8); path[n].y = (int16_t)(t.ball.y >> 8); n++; }
        uint8_t ev = tick(t);
        if (ev & EV_LAND) { ok = true; break; }
        if (path && t.state == FLY) break;          // a path is wanted only up the lane
        if (t.state == DONE) break;
        if (ev & EV_BACK) break;
    }
    if (nout) *nout = n;
    *lx = t.ball.x >> 8;
    *ly = ok ? t.ball.y >> 8 : 0;
    return ok;
}

Plan plan(const Game &g, uint8_t skill, uint8_t nerve, uint32_t seed) {
    uint32_t s = seed ? seed : 7;
    rnd(s);
    Plan p;
    p.english = 0;
    // the target: the safe 40, or the 50 or a 100 when the nerve says so
    // (or when behind late)
    int32_t r = (int32_t)(rnd(s) & 255);
    int32_t dare = nerve * skill / 255;      // a shaky hand plays safer
    uint8_t target = r < dare / 3 ? 100 : r < dare * 3 / 4 ? 50 : 40;
    if (g.players == 2) {
        uint8_t me = g.turn, o = (uint8_t)(1 - me);
        int32_t behind = (int32_t)g.score[o] + 30 * (BALLS - g.thrown[o]) - g.score[me];
        uint8_t left = (uint8_t)(BALLS - g.thrown[me]);
        if (left <= 3 && behind > 40 * left) target = 100;
    }
    int32_t tx = 0, ty = target == 40 ? RING_Y : HOLE_Y;
    if (target == 100) tx = (rnd(s) & 1) ? HOLE_X : -HOLE_X;
    p.target = target;
    int32_t x0 = tx / 2;
    uint16_t hd = fix::atan2(ty - START_Y, tx - x0);
    // the power: a search on where it comes down
    int32_t lo = 0, hi = 255;
    for (uint8_t it = 0; it < 9; it++) {
        int32_t mid = (lo + hi) / 2, lx, ly;
        predict(x0, hd, (uint8_t)mid, 0, &lx, &ly);
        if (ly < ty) lo = mid; else hi = mid;
    }
    int32_t pw = (lo + hi + 1) / 2;
    // the hand shakes: less the better they are
    int32_t miss = 255 + 12 - skill;
    int32_t pn = miss / 6, an = miss, xn = miss / 4;
    if (pn) pw += (int32_t)(rnd(s) % (uint32_t)(2 * pn + 1)) - pn;
    // and now and then a weak hand fluffs it: way short or way long
    if ((int32_t)(rnd(s) & 255) < (miss - 70) / 2) pw += (rnd(s) & 1) ? 45 : -45;
    if (an) hd = (uint16_t)(hd + (int32_t)(rnd(s) % (uint32_t)(2 * an + 1)) - an);
    if (xn) x0 += (int32_t)(rnd(s) % (uint32_t)(2 * xn + 1)) - xn;
    p.x = (int16_t)fix::clamp(x0, -MAX_X, MAX_X);
    p.heading = hd;
    p.power = (uint8_t)fix::clamp(pw, 0, 255);
    return p;
}

uint8_t levelSkill(uint8_t castSkill, uint8_t level) {
    static const uint8_t FLOOR[3] = {100, 215, 250};
    return (uint8_t)((castSkill + FLOOR[level > 2 ? 2 : level]) / 2);
}

uint16_t tickets(uint16_t score, uint8_t hundreds) { return (uint16_t)(score / 20 + hundreds * 5); }

}  // namespace skee
