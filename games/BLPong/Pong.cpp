// BLPong: the rules and the physics (Pong.h).
#pragma GCC optimize("Os")
#include "Pong.h"

namespace pong {

static const uint8_t SUB = 4;               // sub-steps per tick (a fast ball moves ~13 mm each)
static const int32_t G = 220;               // REMIX gravity, Q8 mm / tick^2
static const int32_t ACCEL = 3 * 256;       // paddle acceleration, Q8 mm / tick^2
static const int32_t VMAX = 26 * 256;       // paddle top speed
static const int32_t DACCEL = 2 * 256;
static const int32_t DMAX = 12 * 256;
static const int32_t SPEED_TOP = 62 * 256;   // nothing flies faster (4 sub-steps hold it)
static const int32_t ANGLE_BOOST = 100;     // an edge hit's extra speed, /256
static const int32_t ARC_VY = 31 * 256;     // REMIX: at this speed up the court a ball falls at G
static const int32_t GENTLE_LEAN = 60;      // EASY: how far off-centre it feeds you
static const uint8_t GENTLE_CUT = 50;       // EASY: its skill, less this
static const int32_t VY_MIN = 9 * 256;      // a ball always crosses the court

static uint32_t rnd(Game &g) {
    g.seed = g.seed * 1103515245u + 12345u;
    return g.seed >> 16;
}

int32_t paddleY(const Game &g, uint8_t s) {
    int32_t d = g.p[s].d >> 8;
    return s ? L - d : d;
}

int32_t faceY(const Game &g, uint8_t s) {
    return s ? paddleY(g, s) - PT / 2 : paddleY(g, s) + PT / 2;
}

uint8_t ballsOn(const Game &g) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < NBALLS; i++) n += g.b[i].on;
    return n;
}

bool matchPoint(const Game &g) {
    return g.score[0] == WIN_SCORE - 1 || g.score[1] == WIN_SCORE - 1;
}

static void event(Game &g, uint8_t type, uint8_t side, uint8_t ball, uint8_t flags, int32_t speed, int32_t x,
                  int32_t y, int32_t z) {
    if (g.nev >= MAX_EVENTS) return;
    Event &e = g.ev[g.nev++];
    e.type = type; e.side = side; e.ball = ball; e.flags = flags;
    e.speed = (uint16_t)fix::clamp(speed, 0, 65535);
    e.x = (int16_t)x; e.y = (int16_t)y; e.z = (int16_t)z;
}

static void clearTrail(Ball &b) { b.ntrail = 0; }

void newGame(Game &g, uint8_t mode, uint32_t seed) {
    Game z = {};
    g = z;
    g.mode = mode;
    g.seed = seed ? seed : 1;
    for (uint8_t s = 0; s < 2; s++) {
        g.p[s].x = (W / 2) * 256;
        g.p[s].d = BASE * 256;
        g.p[s].half = HALF;
    }
    for (uint8_t i = 0; i < NBALLS; i++) g.b[i].rot.identity();
    g.server = (uint8_t)(rnd(g) & 1);
    g.lastHit = 0xFF;
    readyServe(g);
}

static void holdBall(Game &g) {
    Ball &b = g.b[0];
    const Paddle &p = g.p[g.server];
    b.x = p.x;
    b.y = (faceY(g, g.server) + (g.server ? -(R + 4) : R + 4)) * 256;
    b.z = 0;
    b.vx = b.vy = b.vz = 0;
}

void readyServe(Game &g) {
    g.state = SERVE;
    g.t = 0;
    g.hits = 0;
    g.lastHit = 0xFF;
    g.speed = g.easy ? EASY_SPEED0 : SPEED0;
    for (uint8_t i = 0; i < NBALLS; i++) { g.b[i].on = false; clearTrail(g.b[i]); g.b[i].curve = 0; }
    g.b[0].on = true;
    g.pu = P_NONE;
    g.puT = (uint16_t)(300 + rnd(g) % 240);
    for (uint8_t s = 0; s < 2; s++) { g.p[s].wideT = 0; g.p[s].fire = false; }
    holdBall(g);
}

// Launch height for a ball leaving at |vy| that should first land `dist` mm on.
// Gravity grows with the square of the ball's speed up the court, so a
// return traces the same arc at any rally speed: up, down at `landing`, and
// a second hop that peaks in the receiver's step box.
static void launch(Game &g, Ball &b, uint8_t side, uint16_t ang, int32_t sp, int32_t landing) {
    b.vx = (sp * fix::sin16(ang)) >> 14;
    int32_t vy = (sp * fix::cos16(ang)) >> 14;
    b.vy = side ? -vy : vy;
    if (vy < 256) vy = 256;
    b.grav = (int16_t)fix::clamp(fix::div64((int64_t)G * vy * vy, ARC_VY * ARC_VY), 40, 3000);
    int32_t t = landing * 256 / vy;         // ticks to the first bounce
    // lands on tick t from the height it was hit at (gravity acts before each move)
    if (t < 1) t = 1;
    b.vz = g.mode == REMIX ? fix::clamp(b.grav * (t + 1) / 2 - b.z / t, 0, 12000) : 0;
}

static void hitPaddle(Game &g, uint8_t bi, uint8_t side) {
    Ball &b = g.b[bi];
    Paddle &p = g.p[side];
    int32_t off = (b.x - p.x) >> 8;
    int32_t o = fix::clamp(off * 1024 / (p.half + R), -1024, 1024);
    int32_t ang = o * 9000 / 1024;
    bool remix = g.mode == REMIX;
    bool smash = remix && ((b.z >> 8) >= SMASH_Z || p.fire);
    int32_t sp = g.speed;
    sp = sp * (256 + fix::iabs(o) * ANGLE_BOOST / 1024) / 256;   // an edge hit flies faster
    if (smash) sp = sp * 360 / 256;
    sp = fix::clamp(sp, 0, SPEED_TOP);
    // a return comes down just in front of the far paddle's home line: high
    // over its step box, low at home; a smash skims
    int32_t far = L - (BASE + PT / 2 + R) + 10, from = (side ? L - (b.y >> 8) : b.y >> 8);
    launch(g, b, side, (uint16_t)ang, sp, smash ? L * 30 / 100 : fix::clamp(far - from, L / 2, L));
    uint8_t flags = smash ? 1 : 0;
    if (remix) {
        // the paddle's swing: the ball leaves with some of it, then curls back
        b.vx += p.vx * 80 / 256;
        b.curve = (int16_t)fix::clamp(-p.vx / 140, -90, 90);
        if (fix::iabs(p.vx) > 12 * 256) flags |= 2;
        // a paddle stepping in pushes the ball on
        if (p.vd > 0) b.vy += side ? -p.vd / 2 : p.vd / 2;
    } else {
        b.curve = 0;
    }
    int32_t face = faceY(g, side);
    b.y = (side ? face - R : face + R) * 256;
    if (smash) { g.smashes[side]++; p.fire = false; }
    g.speed = g.easy ? fix::clamp(g.speed * (remix ? 268 : 263) / 256, 0, EASY_MAX)
                    : fix::clamp(g.speed * (remix ? 274 : 270) / 256, 0, SPEED_MAX);
    g.hits++;
    if (g.hits > g.bestRally) g.bestRally = g.hits;
    g.lastHit = side;
    event(g, E_PADDLE, side, bi, flags, fix::hypot(b.vx, b.vy), b.x >> 8, face, b.z >> 8);
}

static void goal(Game &g, uint8_t scorer, const Ball &b) {
    event(g, E_GOAL, scorer, 0, 0, fix::hypot(b.vx, b.vy), b.x >> 8, scorer ? 0 : L, b.z >> 8);
    g.score[scorer]++;
    g.winner = scorer;
    g.server = (uint8_t)(1 - scorer);
    g.t = 0;
    g.state = g.score[scorer] >= WIN_SCORE ? OVER : POINT;
    g.pu = P_NONE;
    for (uint8_t i = 0; i < NBALLS; i++) g.b[i].on = false;
}

static void paddles(Game &g, const Input in[2]) {
    for (uint8_t s = 0; s < 2; s++) {
        Paddle &p = g.p[s];
        if (in[s].dx) {
            p.vx += in[s].dx * ACCEL;
            // turning round is quick
            if ((p.vx > 0) != (in[s].dx > 0)) p.vx = p.vx * 128 / 256;
            p.vx = fix::clamp(p.vx, -VMAX, VMAX);
        } else {
            p.vx = p.vx * 140 / 256;
        }
        int32_t want = p.wideT ? HALF_WIDE : HALF;
        if (p.wideT) p.wideT--;
        if (p.half < want) p.half += 6;
        if (p.half > want) p.half -= 6;
        if (fix::iabs(p.half - want) < 6) p.half = want;
        p.x += p.vx;
        int32_t lo = p.half * 256, hi = (W - p.half) * 256;
        if (p.x < lo) { p.x = lo; p.vx = 0; }
        if (p.x > hi) { p.x = hi; p.vx = 0; }
        if (g.mode == REMIX) {
            if (in[s].dd) p.vd = fix::clamp(p.vd + in[s].dd * DACCEL, -DMAX, DMAX);
            else p.vd = p.vd * 120 / 256;
            p.d += p.vd;
            if (p.d < BASE * 256) { p.d = BASE * 256; p.vd = 0; }
            if (p.d > (BASE + STEP_MAX) * 256) { p.d = (BASE + STEP_MAX) * 256; p.vd = 0; }
        } else {
            p.vd = 0;
            p.d = BASE * 256;
        }
    }
}

static void rollBall(Ball &b, int32_t vx, int32_t vy) {
    int32_t v = fix::hypot(vx, vy);
    if (v < 64) return;
    int32_t ax = (-vy * 64 / v) * 256, ay = (vx * 64 / v) * 256;   // up x velocity, Q14
    int32_t ang = (v * 64 / R) / SUB;                               // (v/256 mm) / R rad, Q14
    fix::roll(b.rot, ax, ay, ang);
}

static void spawnPower(Game &g) {
    g.pu = (uint8_t)(1 + rnd(g) % 3);
    g.pux = 300 + (int32_t)(rnd(g) % (W - 600));
    g.puy = L * 35 / 100 + (int32_t)(rnd(g) % (L * 30 / 100));
    g.puT = 0;
    event(g, E_SPAWN, 0, 0, g.pu, 0, g.pux, g.puy, 0);
}

static void collect(Game &g, uint8_t bi) {
    uint8_t side = g.lastHit, kind = g.pu;
    const Ball &src = g.b[bi];
    event(g, E_POWER, side, bi, kind, 0, g.pux, g.puy, src.z >> 8);
    g.pu = P_NONE;
    g.puT = (uint16_t)(420 + rnd(g) % 300);
    if (kind == P_MULTI) {
        int8_t sgn = 1;
        for (uint8_t i = 0; i < NBALLS; i++) {
            if (g.b[i].on) continue;
            Ball &n = g.b[i];
            fix::M3 rot = n.rot;
            n = src;
            n.rot = rot;
            clearTrail(n);
            // turned by about 15 degrees, one each way
            int32_t c = fix::cos16((uint16_t)(sgn * 2700)), s = fix::sin16((uint16_t)(sgn * 2700));
            n.vx = (src.vx * c - src.vy * s) >> 14;
            n.vy = (src.vx * s + src.vy * c) >> 14;
            n.vz = src.vz + 256 * 2 * (sgn > 0 ? 1 : 2);
            n.curve = (int16_t)-src.curve;
            sgn = (int8_t)-sgn;
        }
    } else if (kind == P_WIDE) {
        g.p[side].wideT = 60 * 12;
    } else if (kind == P_FIRE) {
        g.p[side].fire = true;
    }
}

static void moveBall(Game &g, uint8_t bi) {
    Ball &b = g.b[bi];
    bool remix = g.mode == REMIX;
    // per tick: curl and gravity
    b.vx += b.curve;
    b.curve = (int16_t)(b.curve * 250 / 256);
    if (fix::iabs(b.vy) < VY_MIN) b.vy = b.vy < 0 ? -VY_MIN : VY_MIN;
    if (fix::iabs(b.vx) > fix::iabs(b.vy) * 2) b.vx = b.vx < 0 ? -fix::iabs(b.vy) * 2 : fix::iabs(b.vy) * 2;
    if (remix) b.vz -= b.grav;
    bool walled = false, bounced = false;
    for (uint8_t k = 0; k < SUB; k++) {
        int32_t py = b.y;
        b.x += b.vx / SUB;
        b.y += b.vy / SUB;
        if (remix) {
            b.z += b.vz / SUB;
            if (b.z < 0) {
                b.z = -b.z;
                int32_t was = -b.vz;
                b.vz = was * 205 / 256;
                if (b.vz < 3 * 256) b.vz = 3 * 256;
                if (!bounced && was > 3 * 256) { bounced = true; event(g, E_BOUNCE, 0, bi, 0, was, b.x >> 8, b.y >> 8, 0); }
            }
        }
        if (b.x < R * 256) {
            b.x = 2 * R * 256 - b.x; b.vx = fix::iabs(b.vx); b.curve = (int16_t)(-b.curve / 2); walled = true;
        } else if (b.x > (W - R) * 256) {
            b.x = 2 * (W - R) * 256 - b.x; b.vx = -fix::iabs(b.vx); b.curve = (int16_t)(-b.curve / 2); walled = true;
        }
        // the paddles
        for (uint8_t s = 0; s < 2; s++) {
            bool toward = s ? b.vy > 0 : b.vy < 0;
            if (!toward) continue;
            const Paddle &p = g.p[s];
            int32_t face = faceY(g, s) * 256, back = (s ? faceY(g, s) + PT : faceY(g, s) - PT) * 256;
            int32_t lead = s ? b.y + R * 256 : b.y - R * 256;
            bool reached = s ? lead >= face : lead <= face;
            bool notBehind = s ? b.y <= back + (R / 2) * 256 : b.y >= back - (R / 2) * 256;
            if (!reached || !notBehind) continue;
            int32_t dx = fix::iabs(b.x - p.x) >> 8;
            // EASY: your paddle reaches a little past its ends (a forgiving first game)
            if (dx > p.half + R * 3 / 4 + (s == 0 && g.easy ? EASY_REACH : 0)) continue;
            (void)py;
            hitPaddle(g, bi, s);
            break;
        }
        rollBall(b, b.vx, b.vy);
        if (b.y < -3 * R * 256) { goal(g, 1, b); return; }
        if (b.y > (L + 3 * R) * 256) { goal(g, 0, b); return; }
    }
    if (walled) event(g, E_WALL, 0, bi, 0, fix::iabs(b.vx), b.x >> 8, b.y >> 8, b.z >> 8);
    // the trail, every other tick
    if ((g.t & 1) == 0) {
        for (uint8_t i = TRAIL - 1; i > 0; i--) { b.tx[i] = b.tx[i - 1]; b.ty[i] = b.ty[i - 1]; b.tz[i] = b.tz[i - 1]; }
        b.tx[0] = (int16_t)(b.x >> 8); b.ty[0] = (int16_t)(b.y >> 8); b.tz[0] = (int16_t)(b.z >> 8);
        if (b.ntrail < TRAIL) b.ntrail++;
    }
    // the power-up
    if (g.pu && g.lastHit != 0xFF && (b.z >> 8) < 260) {
        int32_t dx = (b.x >> 8) - g.pux, dy = (b.y >> 8) - g.puy;
        if (dx * dx + dy * dy < (R + PU_R) * (R + PU_R)) collect(g, bi);
    }
}

void step(Game &g, const Input in[2]) {
    g.nev = 0;
    g.t++;
    paddles(g, in);
    if (g.state == SERVE) {
        holdBall(g);
        uint8_t s = g.server;
        if (in[s].serve && g.t > 20) {
            Ball &b = g.b[0];
            int32_t sw = g.p[s].vx * 9000 / VMAX;
            int32_t ang = fix::clamp(sw + (int32_t)(rnd(g) % 3001) - 1500, -6000, 6000);
            launch(g, b, s, (uint16_t)ang, g.speed, L * 50 / 100);
            if (g.mode == REMIX) b.curve = (int16_t)fix::clamp(-g.p[s].vx / 140, -90, 90);
            g.state = RALLY;
            g.t = 0;
            g.lastHit = s;
            event(g, E_SERVE, s, 0, 0, g.speed, b.x >> 8, b.y >> 8, 0);
        }
        return;
    }
    if (g.state != RALLY) return;
    for (uint8_t i = 0; i < NBALLS; i++) {
        if (!g.b[i].on) continue;
        moveBall(g, i);
        if (g.state != RALLY) return;
        if ((g.t & 31) == (uint16_t)(i * 8)) fix::orthonormalise(g.b[i].rot);
    }
    if (g.mode == REMIX) {
        if (g.pu == P_NONE) {
            if (g.puT) g.puT--;
            else spawnPower(g);
        } else if (++g.puT > 60 * 8) {
            g.pu = P_NONE;
            g.puT = (uint16_t)(300 + rnd(g) % 300);
        }
    }
}

// ------------------------------------------------------------------ prediction

bool predict(const Ball &b0, int32_t y, int32_t *x, int32_t *z, int32_t *ticks, uint8_t mode) {
    int32_t bx = b0.x, by = b0.y, bz = b0.z, vx = b0.vx, vy = b0.vy, vz = b0.vz, cv = b0.curve;
    int32_t ty = y * 256;
    if (vy == 0) return false;
    if (vy > 0 ? by > ty : by < ty) return false;
    for (int32_t t = 1; t < 400; t++) {
        vx += cv;
        cv = cv * 250 / 256;
        if (fix::iabs(vy) < VY_MIN) vy = vy < 0 ? -VY_MIN : VY_MIN;
        if (fix::iabs(vx) > fix::iabs(vy) * 2) vx = vx < 0 ? -fix::iabs(vy) * 2 : fix::iabs(vy) * 2;
        int32_t px = bx, py = by;
        bx += vx; by += vy;
        if (mode == REMIX) {
            vz -= b0.grav;
            bz += vz;
            if (bz < 0) { bz = -bz; vz = -vz * 205 / 256; if (vz < 768) vz = 768; }
        }
        if (bx < R * 256) { bx = 2 * R * 256 - bx; vx = fix::iabs(vx); cv = -cv / 2; }
        else if (bx > (W - R) * 256) { bx = 2 * (W - R) * 256 - bx; vx = -fix::iabs(vx); cv = -cv / 2; }
        if (vy > 0 ? by >= ty : by <= ty) {
            // interpolate the crossing
            int32_t span = by - py, part = ty - py;
            int32_t ix = span ? px + fix::mulDiv(bx - px, part, span) : bx;
            *x = fix::clamp(ix >> 8, R, W - R);
            *z = bz >> 8;
            *ticks = t;
            return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------ the AI

void aiReset(Ai &a, uint32_t seed) {
    a.aimX = W / 2; a.aimD = BASE; a.watch = 0; a.react = 0; a.swing = 0; a.serveAt = 0; a.gentle = false;
    a.seed = seed ? seed : 7;
}

static uint32_t arnd(Ai &a) {
    a.seed = a.seed * 1664525u + 1013904223u;
    return a.seed >> 16;
}

static int32_t contactY(const Game &g, uint8_t side, int32_t d) {
    // the ball's centre where it meets a paddle `d` mm from the end line
    return side ? L - d - PT / 2 - R : d + PT / 2 + R;
}

Input aiThink(const Game &g, Ai &a, uint8_t side, uint8_t skill, uint8_t power, uint8_t nerve) {
    Input in = {0, 0, false};
    if (a.gentle) skill = skill > GENTLE_CUT ? (uint8_t)(skill - GENTLE_CUT) : 0;
    const Paddle &p = g.p[side];
    int32_t px = p.x >> 8, pd = p.d >> 8;
    int32_t ticksTo = 9999;
    if (g.state == SERVE) {
        if (g.server == side) {
            if (g.t <= 1) {
                a.serveAt = (uint16_t)(25 + arnd(a) % 30);
                a.aimX = W / 4 + (int32_t)(arnd(a) % (W / 2));
                a.swing = (int8_t)((arnd(a) & 1) ? 1 : -1);
            }
            if (g.t + 8 >= a.serveAt && g.mode == REMIX && nerve > 120 && !a.gentle) in.dx = a.swing;
            if (g.t >= a.serveAt) in.serve = true;
        } else {
            a.aimX = W / 2;
        }
        a.aimD = BASE;
        a.react = 0;
    } else if (g.state == RALLY) {
        if (a.react) {
            a.react--;
        } else {
            a.react = (uint8_t)(2 + (255 - skill) / 12);
            // the ball that reaches us first
            int32_t best = 9999, bx = W / 2;
            uint8_t w = 0xFF;
            for (uint8_t i = 0; i < NBALLS; i++) {
                const Ball &b = g.b[i];
                if (!b.on) continue;
                int32_t x, z, t;
                if (predict(b, contactY(g, side, pd), &x, &z, &t, g.mode) && t < best) {
                    best = t; bx = x; w = i;
                }
            }
            if (w == 0xFF) {
                // nothing coming: drift back toward the middle, shadowing the ball
                const Ball &b = g.b[a.watch < NBALLS && g.b[a.watch].on ? a.watch : 0];
                a.aimX = W / 2 + ((b.x >> 8) - W / 2) / 3;
                a.aimD = BASE + (power > 170 ? 60 : 0);
                a.swing = 0;
            } else {
                a.watch = w;
                // its error, fixed for this return
                uint32_t h = (a.seed ^ (g.hits * 2654435761u) ^ (w * 977u)) >> 7;
                // worse as the rally speeds up
                int32_t r = g.speed * 16 / (g.easy ? EASY_SPEED0 : SPEED0);   // the rally's speed, x16
                int32_t e = ((255 - skill) + 30) * (r * r + 16 * r) / 512;
                int32_t err = (int32_t)(h % (uint32_t)(2 * e + 1)) - e;
                // where on the paddle to take it: away from the other paddle, by nerve
                int32_t other = g.p[1 - side].x >> 8;
                int32_t aimSide = other < W / 2 ? 1 : -1;
                int32_t lean = ((int32_t)nerve + skill) * skill / 255 * p.half / 600;
                if ((h >> 9) % 256 > (uint32_t)skill) lean = 0;
                if (a.gentle) { aimSide = -aimSide; lean = GENTLE_LEAN; }   // a feed toward you
                a.aimX = bx + err - aimSide * lean;
                a.swing = 0;
                if (g.mode == REMIX && !a.gentle) {
                    if (nerve > 150 && ((h >> 4) & 3) != 0) a.swing = (int8_t)(aimSide > 0 ? -1 : 1);
                    // step in to take the ball high: a smash
                    a.aimD = BASE;
                    if (power > 140 && ((h >> 12) & 255) < (uint32_t)(power - 140)) {
                        for (int32_t d = BASE + 60; d <= BASE + STEP_MAX; d += 40) {
                            int32_t x, z, t;
                            if (predict(g.b[w], contactY(g, side, d), &x, &z, &t, g.mode) && z >= SMASH_Z + 10 &&
                                t > fix::iabs(d - pd) / 9 + 4) {
                                a.aimD = d;
                                a.aimX = x + err - aimSide * lean;
                                break;
                            }
                        }
                    }
                }
                // the swing carries the paddle ~70 mm in its last ticks: start that far back
                if (a.swing) a.aimX -= a.swing * 70;
                ticksTo = best;
            }
        }
        if (ticksTo == 9999 && a.watch < NBALLS && g.b[a.watch].on) {
            const Ball &b = g.b[a.watch];
            int32_t vy = fix::iabs(b.vy) >> 8;
            int32_t dist = fix::iabs((b.y >> 8) - contactY(g, side, pd));
            bool toward = side ? b.vy > 0 : b.vy < 0;
            if (toward && vy) ticksTo = dist / vy;
        }
    }
    // move toward the aim, braking in time (a released paddle slides ~2.2x its speed)
    int32_t diff = a.aimX - px;
    int32_t slide = fix::iabs(p.vx >> 8) * 2;
    if (fix::iabs(diff) > 10 + slide / 2) in.dx = diff > 0 ? 1 : -1;
    else if (fix::iabs(diff) > 10 && (diff > 0) != (p.vx > 0)) in.dx = diff > 0 ? 1 : -1;
    // slow hands at low skill
    if ((uint32_t)(g.t & 7) < (uint32_t)((255 - skill) / 45)) in.dx = 0;
    if (a.swing && ticksTo < 7) in.dx = a.swing;
    if (g.mode == REMIX) {
        int32_t dd = a.aimD - pd;
        if (dd > 15) in.dd = 1;
        else if (dd < -15) in.dd = -1;
    }
    return in;
}

}  // namespace pong
