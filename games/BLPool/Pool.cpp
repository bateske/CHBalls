// BLPool: table, balls and rules (Pool.h).
#pragma GCC optimize("Os")
#include "Pool.h"

namespace pool {

using fix::iabs;

// Corner mouths start CM mm along each rail from the corner; side mouths
// are SM either side of the middle. Jaws angle back into the pockets.
static const int16_t CM = 105, SM = 70, J = 55;
static const int16_t W2 = W / 2;

const Pocket POCKETS[NPOCKETS] = {
    {-28, -28, 70}, {W2, -42, 62}, {W + 28, -28, 70},
    {-28, H + 28, 70}, {W2, H + 42, 62}, {W + 28, H + 28, 70},
};

const phys::Seg CUSHIONS[] = {
    // bottom
    {CM - 40, -J, CM, 0}, {CM, 0, W2 - SM, 0}, {W2 - SM, 0, W2 - SM + 15, -50},
    {W2 + SM - 15, -50, W2 + SM, 0}, {W2 + SM, 0, W - CM, 0}, {W - CM, 0, W - CM + 40, -J},
    // top
    {CM - 40, H + J, CM, H}, {CM, H, W2 - SM, H}, {W2 - SM, H, W2 - SM + 15, H + 50},
    {W2 + SM - 15, H + 50, W2 + SM, H}, {W2 + SM, H, W - CM, H}, {W - CM, H, W - CM + 40, H + J},
    // left
    {-J, CM - 40, 0, CM}, {0, CM, 0, H - CM}, {0, H - CM, -J, H - CM + 40},
    // right
    {W + J, CM - 40, W, CM}, {W, CM, W, H - CM}, {W, H - CM, W + J, H - CM + 40},
};
const uint8_t NCUSHIONS = sizeof(CUSHIONS) / sizeof(CUSHIONS[0]);

// The cloth's rolling resistance is applied here, not by phys::step (whose
// rollDecel is 0): the kit truncates each velocity component toward zero
// as it slows a ball, which bends a slow ball's path toward the nearest axis
// by up to 3 degrees, enough to miss a pot the aim line showed going in.
static const int32_t ROLL_DECEL = 24;      // Q8 mm/tick^2
static const phys::Params PARAMS = {
    /*rollDecel*/ 0, /*drag*/ 0, /*ballE*/ 238, /*wallE*/ 196, /*gravity*/ 694, /*bounceE*/ 100, /*stopSpeed*/ 36,
};

static const int32_t HARD_CUSHION = 4000;   // Q8 mm/tick into a cushion before it soaks up more
static const int32_t CUSHION_SOAK = 48;          // ... then 1/256 less kept per this much more speed

static uint32_t rng;
static uint32_t next() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

bool onTable(const Game &g, uint8_t b) { return !(g.down >> b & 1); }

static bool isSolid(uint8_t b) { return b >= 1 && b <= 7; }
static bool isStripe(uint8_t b) { return b >= 9 && b <= 15; }
static bool inGroup(uint8_t b, uint8_t grp) { return grp == SOLIDS ? isSolid(b) : grp == STRIPES ? isStripe(b) : false; }

uint8_t remaining(const Game &g, uint8_t p) {
    uint8_t n = 0;
    if (g.mode == EIGHT && g.group[p] != OPEN) {
        for (uint8_t b = 1; b < NBALLS; b++)
            if (onTable(g, b) && inGroup(b, g.group[p])) n++;
        return n;
    }
    for (uint8_t b = 1; b < NBALLS; b++)
        if (onTable(g, b)) n++;
    return n;
}

uint8_t lowestOnTable(const Game &g) {
    for (uint8_t b = 1; b < NBALLS; b++)
        if (onTable(g, b)) return b;
    return 0;
}

bool legalTarget(const Game &g, uint8_t b) {
    if (b == 0 || !onTable(g, b)) return false;
    switch (g.mode) {
    case NINE: return b == lowestOnTable(g);
    case EIGHT: {
        uint8_t grp = g.group[g.turn];
        if (grp == OPEN) return b != 8;
        if (remaining(g, g.turn) == 0) return b == 8;
        return inGroup(b, grp);
    }
    default: return true;
    }
}

// The rack: rows of 1, 2, 3, 4, 5 toward the foot rail.
static void rackPos(uint8_t slot, int32_t &x, int32_t &y) {
    uint8_t row = 0, k = slot;
    while (k > row) { k -= row + 1; row++; }
    // row spacing sqrt(3) * R, ball spacing 2R + 1
    x = W * 3 / 4 + row * (R * 1732 / 1000 + 1);
    y = H / 2 + (k * 2 - row) * (R + 1);
}

void newRack(Game &g, uint8_t mode, uint32_t seed) {
    rng = seed * 2654435761u + 1;
    g.mode = mode;
    g.turn = 0;
    g.group[0] = g.group[1] = OPEN;
    g.down = 0;
    g.ballInHand = true;
    g.breakShot = true;
    uint8_t order[15];
    uint8_t n;
    if (mode == NINE) {
        // a diamond: 1 at the apex, 9 in the middle, the rest anywhere
        uint8_t rest[7] = {2, 3, 4, 5, 6, 7, 8};
        for (uint8_t i = 6; i > 0; i--) { uint8_t j = next() % (i + 1); uint8_t t = rest[i]; rest[i] = rest[j]; rest[j] = t; }
        // diamond slots in rack coordinates: rows 1,2,3,2,1
        static const uint8_t SLOT[9] = {0, 1, 2, 3, 4, 5, 7, 8, 12};
        for (uint8_t b = 1; b < NBALLS; b++) g.balls[b].flags = 0;
        uint8_t ri = 0;
        for (uint8_t i = 0; i < 9; i++) {
            uint8_t b = i == 0 ? 1 : i == 4 ? 9 : rest[ri++];
            int32_t x, y;
            rackPos(SLOT[i], x, y);
            phys::place(g.balls[b], x, y, R, 16);
        }
        for (uint8_t b = 10; b < NBALLS; b++) g.down |= (uint16_t)(1u << b);
        n = 0;
    } else {
        // 8-ball: the 8 in the middle, a solid and a stripe in the back corners
        n = 0;
        for (uint8_t b = 1; b < NBALLS; b++) if (b != 8 && b != 1 && b != 9) order[n++] = b;
        for (uint8_t i = n - 1; i > 0; i--) { uint8_t j = next() % (i + 1); uint8_t t = order[i]; order[i] = order[j]; order[j] = t; }
        uint8_t oi = 0;
        bool swap = next() & 1;
        for (uint8_t s = 0; s < 15; s++) {
            uint8_t b = s == 4 ? 8 : s == 10 ? (swap ? 1 : 9) : s == 14 ? (swap ? 9 : 1) : order[oi++];
            int32_t x, y;
            rackPos(s, x, y);
            // a hair of jitter so no two breaks are the same
            phys::place(g.balls[b], x, y + (int32_t)(next() % 3) - 1, R, 16);
        }
    }
    phys::place(g.balls[0], W / 4, H / 2, R, 16);
    // give every ball a different starting turn, so the numbers face all ways
    for (uint8_t b = 0; b < NBALLS; b++) {
        fix::roll(g.balls[b].rot, 16384, 0, (int32_t)(next() % 12000));
        fix::spinZ(g.balls[b].rot, (int32_t)(next() % 12000));
        fix::orthonormalise(g.balls[b].rot);
    }
    g.world.balls = g.balls;
    g.world.n = NBALLS;
    g.world.segs = CUSHIONS;
    g.world.nsegs = NCUSHIONS;
    g.world.p = PARAMS;
    g.world.nevents = 0;
    g.world.ticks = 0;
}

void beginShot(Game &g, uint16_t angle, int32_t speed, int16_t follow) {
    ShotLog &l = g.log;
    l.firstHit = 0; l.potted = 0; l.npotted = 0; l.cushions = 0; l.cueCushions = 0; l.banked = 0; l.nineBy = 0xFF;
    l.scratch = false;
    for (uint8_t b = 0; b < NBALLS; b++) g.balls[b].hits = 0;
    g.balls[0].follow = follow;
    // the break is struck with the whole arm: a quarter more than any other shot
    if (g.breakShot) speed += speed / 4;
    phys::shoot(g.balls[0], angle, speed);
    g.ballInHand = false;
}

static bool inPocket(const phys::Ball &b, uint8_t &which) {
    int32_t x = b.x >> 8, y = b.y >> 8;
    for (uint8_t k = 0; k < NPOCKETS; k++) {
        int32_t dx = x - POCKETS[k].x, dy = y - POCKETS[k].y;
        int32_t r = POCKETS[k].r;
        if (dx * dx + dy * dy < r * r) { which = k; return true; }
    }
    if (x < -12 || y < -12 || x > W + 12 || y > H + 12) {
        // past the cushion line: only a pocket mouth lets it there; the nearest pocket
        int32_t best = 0x7FFFFFFF;
        for (uint8_t k = 0; k < NPOCKETS; k++) {
            int32_t dx = x - POCKETS[k].x, dy = y - POCKETS[k].y, d = dx * dx + dy * dy;
            if (d < best) { best = d; which = k; }
        }
        return true;
    }
    return false;
}

// Slow every rolling ball by ROLL_DECEL along its own path, rounding to nearest.
static void cloth(Game &g) {
    for (uint8_t b = 0; b < NBALLS; b++) {
        phys::Ball &ball = g.balls[b];
        if ((ball.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE || ball.z > 0 || ball.vz) continue;
        int32_t s = phys::speed(ball);
        if (!s) continue;
        int32_t ns = s > ROLL_DECEL ? s - ROLL_DECEL : 0;
        int32_t rx = (ball.vx % s) * ns, ry = (ball.vy % s) * ns;
        ball.vx = ball.vx / s * ns + (rx + (rx < 0 ? -s / 2 : s / 2)) / s;
        ball.vy = ball.vy / s * ns + (ry + (ry < 0 ? -s / 2 : s / 2)) / s;
    }
}

uint16_t tick(Game &g) {
    phys::step(g.world);
    cloth(g);
    ShotLog &l = g.log;
    for (uint8_t i = 0; i < g.world.nevents; i++) {
        const phys::Event &e = g.world.events[i];
        if (e.type == phys::HIT_BALL) {
            if (!l.firstHit && (e.a == 0 || e.b == 0)) l.firstHit = e.a == 0 ? e.b : e.a;
            if (l.nineBy == 0xFF && (e.a == 9 || e.b == 9)) l.nineBy = e.a == 9 ? e.b : e.a;
        } else if (e.type == phys::HIT_WALL) {
            if (l.firstHit) {
                l.cushions++;
                if (e.b % 3 == 1) l.banked |= (uint16_t)(1u << e.a);   // a rail (CUSHIONS[1, 4, 7 ...]), not a jaw
            }
            else if (e.a == 0) l.cueCushions++;
            // a cushion hit hard gives back less (the rubber squashes): a
            // smashed ball dies in a few rails instead of touring the table
            int32_t over = (int32_t)e.speed - HARD_CUSHION;
            if (over > 0 && !g.breakShot) {                 // the break is meant to scatter
                phys::Ball &b = g.balls[e.a];
                int32_t keep = 256 - over / CUSHION_SOAK;
                if (keep < 128) keep = 128;
                b.vx = b.vx / 256 * keep + (b.vx % 256) * keep / 256;
                b.vy = b.vy / 256 * keep + (b.vy % 256) * keep / 256;
            }
        }
    }
    uint16_t now = 0;
    for (uint8_t b = 0; b < NBALLS; b++) {
        phys::Ball &ball = g.balls[b];
        if (!(ball.flags & phys::ACTIVE)) continue;
        uint8_t k;
        if (inPocket(ball, k)) {
            ball.flags = 0;
            ball.vx = ball.vy = 0;
            g.down |= (uint16_t)(1u << b);
            g.lastPocket[b] = k;
            l.potted |= (uint16_t)(1u << b);
            if (l.npotted < NBALLS) l.pottedOrder[l.npotted++] = b;
            if (b == 0) l.scratch = true;
            now |= (uint16_t)(1u << b);
        }
    }
    return now;
}

bool rolling(const Game &g) { return phys::moving(g.world); }

static bool clearSpot(const Game &g, int32_t x, int32_t y, uint8_t skip) {
    if (x < R || y < R || x > W - R || y > H - R) return false;
    for (uint8_t b = 0; b < NBALLS; b++) {
        if (b == skip || !onTable(g, b) || !(g.balls[b].flags & phys::ACTIVE)) continue;
        int32_t dx = x - (g.balls[b].x >> 8), dy = y - (g.balls[b].y >> 8);
        if (dx * dx + dy * dy < (2 * R + 2) * (2 * R + 2)) return false;
    }
    return true;
}

// Put a ball back on the foot spot, or the first free place behind it.
static void respot(Game &g, uint8_t b) {
    int32_t x = W * 3 / 4, y = H / 2;
    while (!clearSpot(g, x, y, b) && x < W - R) x += 4;
    while (!clearSpot(g, x, y, b) && x > R) x -= 4;
    phys::place(g.balls[b], x, y, R, 16);
    g.down &= (uint16_t)~(1u << b);
}

bool canPlace(const Game &g, int32_t x, int32_t y) {
    if (g.breakShot && x > W / 4) return false;            // behind the head string to break
    return clearSpot(g, x, y, 0);
}

void placeCue(Game &g, int32_t x, int32_t y) {
    fix::M3 keep = g.balls[0].rot;
    phys::place(g.balls[0], x, y, R, 16);
    g.balls[0].rot = keep;
    g.down &= (uint16_t)~1u;
}

static void cueBack(Game &g) {
    // after a scratch: the cue ball comes back, in hand
    int32_t x = W / 4, y = H / 2;
    while (!clearSpot(g, x, y, 0) && x > R) x -= 8;
    placeCue(g, x, y);
}

Result judge(Game &g) {
    ShotLog &l = g.log;
    uint8_t p = g.turn, q = (uint8_t)(1 - p);
    bool wasBreak = g.breakShot;
    g.breakShot = false;
    Result res;
    if (g.mode == PRACTICE) {
        if (l.scratch) { cueBack(g); g.ballInHand = true; }
        return R_AGAIN;
    }
    if (g.mode == NINE) {
        // the lowest ball before the shot is the lowest of what is down now plus what is up
        uint8_t lowest = 0;
        for (uint8_t b = 1; b < NBALLS; b++)
            if (onTable(g, b) || (l.potted >> b & 1)) { lowest = b; break; }
        bool foul = l.scratch || l.firstHit == 0 || l.firstHit != lowest;
        bool nine = l.potted >> 9 & 1;
        // the 9 on: the last ball, or sent in by the lowest (a combination)
        bool clean = lowest == 9 || l.nineBy == lowest;
        if (nine && !foul && clean) return R_WIN;
        if (nine) respot(g, 9);
        if (l.scratch) cueBack(g);
        if (foul) { g.turn = q; g.ballInHand = true; return R_FOUL; }
        if (nine) { g.turn = q; return R_SPOT; }
        bool any = (l.potted & ~1u) != 0;
        if (any) return R_AGAIN;
        g.turn = q;
        return R_TURN;
    }
    // 8-ball
    bool eight = l.potted >> 8 & 1;
    uint8_t grp = g.group[p];
    // was the shooter on the 8 before this shot?
    bool onEight = false;
    if (grp != OPEN) {
        uint8_t left = 0;
        for (uint8_t b = 1; b < NBALLS; b++)
            if (inGroup(b, grp) && (onTable(g, b) || (l.potted >> b & 1))) left++;
        onEight = left == 0;
    }
    bool foul = l.scratch || l.firstHit == 0;
    if (!foul && grp != OPEN) foul = onEight ? l.firstHit != 8 : !inGroup(l.firstHit, grp);
    if (!foul && grp == OPEN && l.firstHit == 8 && !wasBreak) foul = true;
    if (eight) {
        if (wasBreak) {
            respot(g, 8);
            if (l.scratch) { cueBack(g); g.turn = q; g.ballInHand = true; return R_FOUL; }
            return R_AGAIN;
        }
        if (onEight && !foul) return R_WIN;
        g.lost = !onEight ? LOST_EARLY : l.scratch ? LOST_SCRATCH : LOST_FOUL;
        return R_LOSE;
    }
    if (l.scratch) cueBack(g);
    // the first legal pot on an open table decides the groups
    if (!foul && grp == OPEN && !wasBreak) {
        for (uint8_t i = 0; i < l.npotted; i++) {
            uint8_t b = l.pottedOrder[i];
            if (isSolid(b) || isStripe(b)) {
                g.group[p] = isSolid(b) ? SOLIDS : STRIPES;
                g.group[q] = isSolid(b) ? STRIPES : SOLIDS;
                break;
            }
        }
        grp = g.group[p];
    }
    if (foul) { g.turn = q; g.ballInHand = true; return R_FOUL; }
    bool own = false;
    for (uint8_t i = 0; i < l.npotted; i++) {
        uint8_t b = l.pottedOrder[i];
        if (wasBreak ? b != 0 : inGroup(b, grp)) own = true;
    }
    if (own) return R_AGAIN;
    g.turn = q;
    res = R_TURN;
    return res;
}

// ------------------------------------------------------------------ the AI

// Where to send an object ball into pocket k: a little inside the mouth.
static void aimPoint(uint8_t k, int32_t &x, int32_t &y) {
    x = POCKETS[k].x; y = POCKETS[k].y;
    if (k == 1 || k == 4) { y += (k == 1) ? 30 : -30; }
    else { x += (x < W2) ? 22 : -22; y += (y < 0) ? 22 : -22; }
}

// The angle of (dx, dy), to a fraction of a unit: fix::atan2 is off by up
// to a degree, which misses pots; two Newton steps on the exact sine and
// cosine fix it.
uint16_t aimAt(int32_t dx, int32_t dy) {
    uint16_t a = fix::atan2(dy, dx);
    int32_t l = fix::hypot(dx, dy);
    if (l < 1) return a;
    for (uint8_t i = 0; i < 2; i++) {
        int32_t cross = (dy * fix::cos16(a) - dx * fix::sin16(a)) / l;     // sin(error), Q14
        a = (uint16_t)(a + cross * 10430 / 16384);                         // radians to 65536 per turn
    }
    return a;
}

// The cue ball's speed (Q8 mm/tick) so that the object ball rolls `objRoll`
// mm after a hit at cos(cut) * 1024 = cosc, the cue ball having rolled cueRoll mm first.
static int32_t paceFor(int32_t objRoll, int32_t cueRoll, int32_t cosc) {
    const int32_t K = 2 * ROLL_DECEL * 256;       // v^2 per mm of roll
    int32_t vo = (int32_t)fix::isqrt((uint32_t)(K * objRoll));
    int32_t vc = vo * 1024 / (cosc > 300 ? cosc : 300) * 512 / (256 + PARAMS.ballE);
    vc = fix::clamp(vc, 0, 30000);
    return fix::clamp((int32_t)fix::isqrt((uint32_t)(vc * vc + K * cueRoll)), 2200, 22000);
}

static int16_t evalShot(const Game &g, int32_t cx, int32_t cy, uint8_t t, uint8_t k, int32_t extra, Plan &out) {
    int32_t ox = g.balls[t].x >> 8, oy = g.balls[t].y >> 8;
    int32_t px, py;
    aimPoint(k, px, py);
    int32_t ux = px - ox, uy = py - oy, dop = fix::hypot(ux, uy);
    if (dop < 1) return -32000;
    int32_t gx = ox - (ux * 2 * R) / dop, gy = oy - (uy * 2 * R) / dop;
    int32_t vx = gx - cx, vy = gy - cy, dcg = fix::hypot(vx, vy);
    if (dcg < R) return -32000;
    int32_t cosc = ((vx * ux + vy * uy) / dcg * 1024) / dop;    // cos(cut) * 1024
    if (cosc < 300) return -32000;                               // thinner than ~73 degrees
    uint16_t ang = aimAt(vx, vy);
    int32_t tt;
    uint8_t hit = phys::cast(g.world, cx, cy, R, ang, dcg + 3 * R, 0, &tt);
    if (hit != t) return -32000;
    if (iabs(tt - dcg) > R / 2 + 4) return -32000;
    uint16_t oang = fix::atan2(uy, ux);
    hit = phys::cast(g.world, ox, oy, R, oang, dop, t, &tt);
    if (hit < NBALLS && tt < dop - R) return -32000;             // a ball in the way
    if (hit == 0xFE && tt < dop - 90) return -32000;             // a cushion in the way (a jaw is fine)
    // side pockets refuse sharp entries
    if ((k == 1 || k == 4) && iabs(ux) * 10 > iabs(uy) * 14) return -32000;
    int32_t score = cosc * 3 - (dcg + dop) / 4;
    out.angle = ang;
    out.target = t;
    out.pocket = k;
    // pace: the object ball reaches the pocket with `extra` mm of roll to
    // spare, and the cue ball reaches it fast enough after its own roll
    // (a ball rolls v^2 / (2 * rollDecel) Q8 mm; the hit passes cos(cut) *
    // (1 + e) / 2 of the speed on)
    out.speed = paceFor(dop + extra, dcg, cosc);
    out.follow = 0;
    out.score = (int16_t)fix::clamp(score, -30000, 30000);
    return out.score;
}

// Where a ball rolling d mm from (x, y) along (vx, vy) stops, mirrored off the cushions.
static void rollTo(int32_t &x, int32_t &y, int32_t vx, int32_t vy, int32_t d) {
    int32_t v = fix::hypot(vx, vy);
    if (v > 0) { x += vx * d / v; y += vy * d / v; }
    for (uint8_t i = 0; i < 4; i++) {
        if (x < R) x = 2 * R - x;
        if (x > W - R) x = 2 * (W - R) - x;
        if (y < R) y = 2 * R - y;
        if (y > H - R) y = 2 * (H - R) - y;
    }
    x = fix::clamp(x, R, W - R); y = fix::clamp(y, R, H - R);
}

// Where the cue ball (from cx, cy along `angle` at `speed`, with `follow`
// as Ball::follow) and the object ball at (ox, oy) come to rest: the cue
// ball leaves along the tangent line plus its follow or draw, the object
// ball along the line of centres. A guess, not a simulation: enough to play
// position and safeties.
static void afterHit(int32_t cx, int32_t cy, uint16_t angle, int32_t speed, int16_t follow, int32_t &ox, int32_t &oy,
                     int32_t &rx, int32_t &ry) {
    const int32_t K = 2 * ROLL_DECEL * 256;                 // v^2 per mm of roll
    int32_t ax = fix::cos16(angle), ay = fix::sin16(angle);        // Q14
    int32_t wx = ox - cx, wy = oy - cy;
    int32_t along = (wx * ax + wy * ay) >> 14, perp = (wx * ay - wy * ax) >> 14;
    rx = cx; ry = cy;
    if (along <= 0 || iabs(perp) >= 2 * R) {                      // a miss: it just rolls
        rollTo(rx, ry, ax, ay, fix::mulDiv(speed, speed, K));
        return;
    }
    int32_t tc = along - (int32_t)fix::isqrt((uint32_t)(4 * R * R - perp * perp));
    if (tc < 0) tc = 0;
    int32_t gx = cx + ((ax * tc) >> 14), gy = cy + ((ay * tc) >> 14);
    int32_t nx = (ox - gx) * 16384 / (2 * R), ny = (oy - gy) * 16384 / (2 * R);   // Q14
    int32_t v2 = speed * speed - K * tc, vc = v2 > 0 ? (int32_t)fix::isqrt((uint32_t)v2) : 0;
    int32_t dn = (ax * nx + ay * ny) >> 14;                        // cos(cut), Q14
    int32_t tx = ax - ((dn * nx) >> 14), ty = ay - ((dn * ny) >> 14);
    int32_t f = (vc * follow) >> 8;
    int32_t vx = ((tx * vc) >> 14) + ((ax * f) >> 14), vy = ((ty * vc) >> 14) + ((ay * f) >> 14);
    int32_t v = fix::hypot(vx, vy);
    rx = gx; ry = gy;
    rollTo(rx, ry, vx, vy, fix::mulDiv(v, v, K));
    int32_t vo = (vc * dn >> 14) * (256 + PARAMS.ballE) / 512;
    rollTo(ox, oy, nx, ny, fix::mulDiv(vo, vo, K));
}

// The other player's best pot with the cue ball at (rx, ry): -32000 for none.
static int16_t bestPotFor(const Game &g, int32_t rx, int32_t ry, int32_t extra) {
    int16_t best = -32000;
    for (uint8_t b = 1; b < NBALLS; b++) {
        if (!legalTarget(g, b)) continue;
        for (uint8_t k = 0; k < NPOCKETS; k++) {
            Plan q;
            int16_t sc = evalShot(g, rx, ry, b, k, extra, q);
            if (sc > best) best = sc;
        }
    }
    return best;
}

// The best pot from (cx, cy), or a safe hit when there is none (score -32000).
// look 0..256: how much the shot after counts (the AI playing position).
static Plan bestFrom(const Game &g, int32_t cx, int32_t cy, int32_t extra, int16_t look) {
    Plan best = {0, 9000, 0, 0, 0, -32000};
    Plan top[3];
    uint8_t ntop = 0;
    for (uint8_t t = 1; t < NBALLS; t++) {
        if (!legalTarget(g, t)) continue;
        for (uint8_t k = 0; k < NPOCKETS; k++) {
            Plan p;
            if (evalShot(g, cx, cy, t, k, extra, p) == -32000) continue;
            if (p.score > best.score) best = p;
            // keep the three best for the position check
            uint8_t i = ntop < 3 ? ntop++ : 3;
            while (i > 0 && top[i - 1].score < p.score) { if (i < 3) top[i] = top[i - 1]; i--; }
            if (i < 3) top[i] = p;
        }
    }
    if (look && ntop) {
        // position: where does the cue ball stop, and what is on from there?
        Game &m = const_cast<Game &>(g);          // the target is lifted off for the look, then put back
        int32_t bestTotal = -0x7FFFFFFF;
        for (uint8_t i = 0; i < ntop; i++) {
            Plan &p = top[i];
            uint8_t t = p.target, keepFlags = m.balls[t].flags;
            uint16_t keepDown = m.down;
            m.down |= (uint16_t)(1u << t);
            m.balls[t].flags = 0;
            bool last = lowestOnTable(m) == 0 || (m.mode == NINE && t == 9) || t == 8;
            for (int8_t sp = -1; sp <= 1; sp++) {
                int16_t f = (int16_t)(sp * 140);
                int32_t rx, ry, ox = g.balls[t].x >> 8, oy = g.balls[t].y >> 8;
                afterHit(cx, cy, p.angle, p.speed, f, ox, oy, rx, ry);
                int32_t next = last ? 0 : bestPotFor(m, rx, ry, extra);
                if (next == -32000) next = -2500;
                // the cue ball resting by a pocket is a scratch waiting to happen
                for (uint8_t k = 0; k < NPOCKETS; k++)
                    if (fix::hypot(rx - POCKETS[k].x, ry - POCKETS[k].y) < 130) next -= 3000;
                int32_t total = p.score + next * look / 256 - (sp ? 60 : 0);
                if (total > bestTotal) { bestTotal = total; best = p; best.follow = f; }
            }
            m.balls[t].flags = keepFlags;
            m.down = keepDown;
        }
    }
    if (best.score == -32000) {
        // no pot on: a soft hit on a legal ball the cue ball can reach (full,
        // or half-ball either side); a blocked one only if there is no other.
        // With an eye for position it plays a safety: the hit that leaves the
        // other player the least.
        Game &m = const_cast<Game &>(g);          // balls moved for the look, then put back
        int32_t bd = 0x7FFFFFFF, roll = 0;
        for (uint8_t t = 1; t < NBALLS; t++) {
            if (!legalTarget(g, t)) continue;
            int32_t dx = (g.balls[t].x >> 8) - cx, dy = (g.balls[t].y >> 8) - cy, d = fix::hypot(dx, dy);
            if (d < 1) continue;
            for (int8_t side = 0; side < 3; side++) {
                int32_t off = side == 0 ? 0 : side == 1 ? R : -R;
                uint16_t a = fix::atan2(dy + dx * off / d, dx - dy * off / d);
                int32_t tt;
                uint8_t hit = phys::cast(g.world, cx, cy, R, a, d + 2 * R, 0, &tt);
                int32_t cost = hit == t ? d / 4 + (side ? 50 : 0) : 100000 + d;
                if (hit == t && look) {
                    int32_t ox = g.balls[t].x >> 8, oy = g.balls[t].y >> 8, rx, ry;
                    afterHit(cx, cy, a, paceFor(extra + 300, d, 1024), 0, ox, oy, rx, ry);
                    int32_t kx = m.balls[t].x, ky = m.balls[t].y;
                    m.balls[t].x = ox * 256; m.balls[t].y = oy * 256;
                    m.turn ^= 1;
                    int16_t opp = bestPotFor(m, rx, ry, extra);
                    m.turn ^= 1;
                    m.balls[t].x = kx; m.balls[t].y = ky;
                    if (opp != -32000) cost += 3000 + opp;
                    for (uint8_t k = 0; k < NPOCKETS; k++)
                        if (fix::hypot(rx - POCKETS[k].x, ry - POCKETS[k].y) < 130) cost += 3000;
                }
                if (cost < bd) { bd = cost; best.angle = a; best.target = t; roll = d; }
            }
        }
        if (bd >= 100000) {
            // blocked: a kick off one cushion, the rebound angle flattened by
            // the cushion (it keeps wallE of the speed into it)
            for (uint8_t t = 1; t < NBALLS; t++) {
                if (!legalTarget(g, t)) continue;
                int32_t tx = g.balls[t].x >> 8, ty = g.balls[t].y >> 8;
                for (uint8_t rail = 0; rail < 4; rail++) {
                    bool across = rail < 2;                         // rails y = R, y = H - R
                    int32_t line = rail == 0 ? R : rail == 1 ? H - R : rail == 2 ? R : W - R;
                    int32_t dc = iabs((across ? cy : cx) - line), dt = iabs((across ? ty : tx) - line);
                    if (dc < 4 || dt < 4) continue;
                    int32_t span = across ? tx - cx : ty - cy;
                    int32_t edc = dc * PARAMS.wallE / 256;
                    int32_t along = span * edc / (edc + dt);
                    int32_t bx = across ? cx + along : line + (rail == 2 ? 2 : -2);
                    int32_t by = across ? line + (rail == 0 ? 2 : -2) : cy + along;
                    // on the straight rubber, clear of the pocket mouths
                    int32_t at = across ? bx : by, len = across ? W : H;
                    if (at < CM + R || at > len - CM - R || (across && iabs(at - W2) < SM + R)) continue;
                    int32_t d1 = fix::hypot(bx - cx, by - cy), d2 = fix::hypot(tx - bx, ty - by), tt;
                    uint16_t a = fix::atan2(by - cy, bx - cx);
                    if (phys::cast(g.world, cx, cy, R, a, d1, 0, &tt) != 0xFF) continue;
                    if (phys::cast(g.world, bx, by, R, fix::atan2(ty - by, tx - bx), d2 + 2 * R, 0, &tt) != t) continue;
                    int32_t cost = 50000 + d1 + d2;              // better than a blocked hit
                    if (cost < bd) { bd = cost; best.angle = a; best.target = t; roll = (d1 + d2) * 3 / 2; }
                }
            }
        }
        // softly: the object ball rolls on to a cushion, no further
        best.speed = paceFor(extra + 300, roll, 1024);
    }
    return best;
}

Plan plan(const Game &g, uint8_t skill, uint32_t seed, uint8_t pace, bool position) {
    // position play grows from nothing at skill 170 to nearly full at 255
    int16_t look = position && skill > 170 ? (int16_t)((skill - 170) * 3) : 0;
    uint32_t s = seed | 1;
    auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; };
    int32_t cx = g.balls[0].x >> 8, cy = g.balls[0].y >> 8;
    Plan best;
    if (g.breakShot) {
        best.angle = fix::atan2(H / 2 - cy, W * 3 / 4 - cx);
        best.speed = 24000;
        best.follow = 0;
        best.target = 1; best.pocket = 0; best.score = 0;
    } else {
        best = bestFrom(g, cx, cy, 150 + pace * 3, look);
    }
    // aim noise: a good player is steady
    int32_t spread = (int32_t)(260 - skill) * 2;
    best.angle = (uint16_t)(best.angle + (int32_t)(rnd() % (uint32_t)(spread * 2 + 1)) - spread);
    // and pace: within (270 - skill) / 16 percent
    int32_t ds = best.speed * (270 - skill) / 1600;
    best.speed += (int32_t)(rnd() % (uint32_t)(ds * 2 + 1)) - ds;
    return best;
}

void placeBest(Game &g, uint32_t seed) {
    int16_t bestScore = -32767;
    int32_t bx = g.balls[0].x >> 8, by = g.balls[0].y >> 8;
    int32_t xmax = g.breakShot ? W / 4 : W - R;
    for (int32_t yy = 160; yy < H; yy += 170)
        for (int32_t xx = 140; xx <= xmax; xx += 170) {
            if (!canPlace(g, xx, yy)) continue;
            placeCue(g, xx, yy);
            Plan p = plan(g, 255, seed, 128, false);
            if (p.score > bestScore) { bestScore = p.score; bx = xx; by = yy; }
        }
    placeCue(g, bx, by);
}

}  // namespace pool
