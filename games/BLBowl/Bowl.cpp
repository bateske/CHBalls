// BLBowl: the lane, the ball, the pins and the AI (Bowl.h).
#pragma GCC optimize("Os")
#include "Bowl.h"

namespace bowl {

using fix::iabs;
using phys::Ball;

const int16_t PIN_X[NPINS] = {0, -152, 152, -305, 0, 305, -457, -152, 152, 457};
const int16_t PIN_Y[NPINS] = {0, 264, 264, 528, 528, 528, 792, 792, 792, 792};

// The kickbacks: the side walls by the pin deck that throw pins back in.
static const phys::Seg WALLS[2] = {
    {-KICK, (int16_t)(L - 300), -KICK, (int16_t)(L + 1100)},
    {KICK, (int16_t)(L - 300), KICK, (int16_t)(L + 1100)},
};

static const phys::Params PARAMS = {
    40,     // rollDecel: the ball loses ~1 m/s down the lane
    0,      // drag
    165,    // ball-pin and pin-pin restitution
    110,    // off the kickbacks
    697,    // gravity
    50,     // pins landing
    100,    // stopSpeed
};

static const int32_t TOPPLE_V = 700;        // a hit this hard knocks a pin over (Q8 mm/tick)
static const int32_t WOBBLE_V = 180;        // this hard makes it wobble
static const int32_t FLY_V = 7000;          // this hard sends it flying
static const int16_t WOB_FALL = 1900;       // a wobble past this tips over
static const int32_t PIN_DECEL = 300;       // a pin sliding on the deck
static const uint8_t PIN_DRAG = 10;

int32_t speedOf(uint8_t power) { return 20000 + (int32_t)power * 18000 / 255; }
int16_t pull(int8_t ticks, uint8_t level) {
    static const int8_t K[3] = {4, 6, 8};
    if (!level && (ticks > 3 || ticks < -3)) ticks = ticks > 0 ? 3 : -3;   // EASY: a wild press costs no more than 3 ticks
    return (int16_t)(-ticks * K[level > 2 ? 2 : level]);
}
int32_t curlOf(int8_t hook) { return (int32_t)hook * 2000; }

// The curl at y: a tenth of it on the oil, ramping to all of it on the dry backend.
static int32_t curlAt(int32_t curl, int32_t y) {
    if (y < OIL) return curl * 24 / 256;
    if (y < OIL + 3000) return curl * (24 + 232 * (y - OIL) / 3000) / 256;
    return curl;
}

void rack(Game &g, uint16_t mask) {
    g.world.balls = g.balls;
    g.world.n = 1 + NPINS;
    g.world.segs = WALLS;
    g.world.nsegs = 2;
    g.world.p = PARAMS;
    g.world.nevents = 0;
    g.world.ticks = 0;
    phys::place(g.balls[0], 0, 0, BALL_R, 64);
    for (uint8_t i = 0; i < NPINS; i++) {
        Pin &p = g.pins[i];
        p.state = STAND; p.wobT = 0; p.yaw = 0; p.tilt = 0; p.tiltV = 0; p.wob = 0; p.spin = 0; p.gutter = 0; p.air = 0;
        phys::place(g.balls[1 + i], PIN_X[i], L + PIN_Y[i], PIN_R, 14);
        if (!(mask >> i & 1)) { p.state = GONE; g.balls[1 + i].flags = 0; }
    }
    g.hookCurl = 0;
    g.gutter = g.touched = false;
    g.impactSpeed = 0; g.impactX = g.impactY = 0;
    g.ticks = 0;
}

void release(Game &g, int32_t x, uint16_t angle, uint8_t power, int8_t hook) {
    Ball &b = g.balls[0];
    phys::place(b, x, 0, BALL_R, 64);
    phys::shoot(b, angle, speedOf(power));
    g.hookCurl = curlOf(hook);
    g.gutter = g.touched = false;
    g.impactSpeed = 0;
    g.ticks = 0;
}

static void topple(Pin &p, Ball &b, uint16_t dir, int32_t sp) {
    p.state = TOPPLE;
    p.yaw = dir;
    p.tiltV = (int16_t)fix::clamp(sp / 20, 30, 1800);
    p.spin = (int16_t)fix::clamp(sp / 40, 0, 900) * ((dir >> 9) & 1 ? 1 : -1);
    if (sp > FLY_V) b.vz = fix::clamp((sp - FLY_V) / 4, 0, 9000);
    b.flags &= (uint8_t)~phys::STILL;
}

// A standing pin took a hit of closing speed sp: over, a wobble, or nothing.
static void knock(Game &g, uint8_t i, int32_t sp, uint16_t dir) {
    Pin &p = g.pins[i];
    Ball &b = g.balls[1 + i];
    if (p.state != STAND && p.state != WOBBLE) return;
    if (sp >= TOPPLE_V) { topple(p, b, dir, sp); return; }
    b.vx = b.vy = 0;
    b.flags |= phys::STILL;
    if (sp < WOBBLE_V) return;
    int32_t w = sp * 3 + (p.state == WOBBLE ? p.wob : 0);
    if (w > WOB_FALL) { topple(p, b, dir, 0); return; }
    p.state = WOBBLE;
    p.wob = (int16_t)w;
    p.wobT = 0;
    p.yaw = dir;
}

static uint16_t dirOf(const Ball &b, uint16_t fallback) {
    if (!b.vx && !b.vy) return fallback;
    return fix::atan2(b.vy, b.vx);
}

// Distance (mm) from point p to segment a-b.
static int32_t segDist(int32_t px, int32_t py, int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    int32_t ex = bx - ax, ey = by - ay, l2 = ex * ex + ey * ey;
    int32_t t = l2 ? ((px - ax) * ex + (py - ay) * ey) : 0;
    int32_t qx = ax, qy = ay;
    if (t > 0 && l2) {
        if (t >= l2) { qx = bx; qy = by; }
        else { qx = ax + fix::mulDiv(ex, t, l2); qy = ay + fix::mulDiv(ey, t, l2); }
    }
    return fix::hypot(px - qx, py - qy);
}

// A pin going over, or sliding on its side, takes down the standing pins it sweeps.
static void sweep(Game &g, uint8_t i, int32_t sp) {
    const Pin &p = g.pins[i];
    const Ball &b = g.balls[1 + i];
    int32_t s = fix::sin16(p.tilt), dx = fix::cos16(p.yaw), dy = fix::sin16(p.yaw);
    int32_t cx = b.x >> 8, cy = b.y >> 8;
    int32_t ax = cx - ((dx * ((150 * s) >> 14)) >> 14), ay = cy - ((dy * ((150 * s) >> 14)) >> 14);
    int32_t ex = ax + ((dx * ((PIN_H * s) >> 14)) >> 14), ey = ay + ((dy * ((PIN_H * s) >> 14)) >> 14);
    for (uint8_t q = 0; q < NPINS; q++) {
        if (q == i) continue;
        Pin &o = g.pins[q];
        if (o.state != STAND && o.state != WOBBLE) continue;
        Ball &ob = g.balls[1 + q];
        int32_t ox = ob.x >> 8, oy = ob.y >> 8;
        if (segDist(ox, oy, ax, ay, ex, ey) > PIN_R + 22) continue;
        uint16_t dir = fix::atan2(oy - ay, ox - ax);
        ob.vx = (fix::cos16(dir) * (sp / 3)) >> 14;
        ob.vy = (fix::sin16(dir) * (sp / 3)) >> 14;
        knock(g, q, sp, dir);
    }
}

uint8_t tick(Game &g) {
    uint8_t ev = 0;
    g.ticks++;
    Ball &ball = g.balls[0];
    if ((ball.flags & phys::ACTIVE) && !g.gutter) ball.curl = (int16_t)curlAt(g.hookCurl, ball.y >> 8);
    phys::step(g.world);
    for (uint8_t k = 0; k < g.world.nevents; k++) {
        const phys::Event &e = g.world.events[k];
        if (e.type == phys::HIT_BALL) {
            if (e.a == 0) {
                if (!g.touched) {
                    g.touched = true;
                    ev |= EV_IMPACT;
                    g.impactSpeed = e.speed; g.impactX = e.x; g.impactY = e.y;
                }
                knock(g, (uint8_t)(e.b - 1), e.speed, dirOf(g.balls[e.b], 16384));
            } else {
                ev |= EV_CLACK;
                knock(g, (uint8_t)(e.a - 1), e.speed, dirOf(g.balls[e.a], 16384));
                knock(g, (uint8_t)(e.b - 1), e.speed, dirOf(g.balls[e.b], 16384));
            }
        } else if (e.type == phys::HIT_WALL) {
            ev |= EV_WALL;
        }
    }
    for (uint8_t i = 0; i < NPINS; i++) {
        Pin &p = g.pins[i];
        Ball &b = g.balls[1 + i];
        if (p.state == GONE || p.state == STAND) continue;
        int32_t x = b.x >> 8, y = b.y >> 8;
        if (y > PIT || y < -500) { p.state = GONE; b.flags = 0; continue; }
        bool air = b.z > 0 || b.vz > 0;
        if (p.state == WOBBLE) {
            p.wobT++;
            p.wob = (int16_t)(p.wob - p.wob / 14 - 2);
            if (p.wob <= 24) { p.state = STAND; p.wob = 0; p.tilt = 0; }
            else p.tilt = (uint16_t)(int16_t)((p.wob * fix::sin16((uint16_t)(p.wobT * 4600))) >> 14);
            continue;
        }
        if (p.state == TOPPLE) {
            if (air) {
                p.air = 1;
                p.tilt = (uint16_t)(p.tilt + p.tiltV);
            } else if (p.air) {
                // landed from a flight: flat on its side, whichever way is nearer
                p.tilt = p.tilt < 32768 ? 16384 : 49152;
                p.state = DOWN;
                p.air = 0;
                ev |= EV_FALL;
            } else {
                p.tiltV = (int16_t)(p.tiltV + 6 + ((fix::sin16(p.tilt) * 70) >> 14));
                uint16_t old = p.tilt;
                int32_t nt = (int32_t)p.tilt + p.tiltV;
                if (nt >= 16384) { nt = 16384; p.state = DOWN; ev |= EV_FALL; }
                p.tilt = (uint16_t)nt;
                // the base stays put: the middle of the pin moves out as it leans
                int32_t d = (150 * (fix::sin16(p.tilt) - fix::sin16(old))) >> 6;     // Q8 mm
                b.x += (fix::cos16(p.yaw) * d) >> 14;
                b.y += (fix::sin16(p.yaw) * d) >> 14;
                if (p.tilt > 3000) sweep(g, i, (int32_t)p.tiltV * 9 + phys::speed(b));
            }
        }
        if (air) continue;
        if (p.state == DOWN) {
            p.yaw = (uint16_t)(p.yaw + p.spin);
            p.spin = (int16_t)(p.spin - p.spin / 12);
            int32_t sp = phys::speed(b);
            if (sp > 1500 && !p.gutter) sweep(g, i, sp);
        }
        // the deck's friction on a pin that is down
        if (!(b.flags & phys::STILL)) {
            int32_t s = phys::speed(b);
            int32_t ns = s - PIN_DECEL - ((s * PIN_DRAG) >> 8);
            if (ns <= 0 || s == 0) {
                b.vx = b.vy = 0;
                if (p.state == DOWN) b.flags |= phys::STILL;
            } else {
                b.vx = fix::mulDiv(b.vx, ns, s);
                b.vy = fix::mulDiv(b.vy, ns, s);
            }
        }
        // off the lane before the deck: into the gutter
        if (!p.gutter && iabs(x) > HALF + PIN_R && y < L - 150) {
            p.gutter = 1;
            p.state = DOWN;
            p.tilt = 16384;
            p.yaw = 16384;
            p.spin = 0;
            b.flags |= phys::GHOST | phys::STILL;
            b.vx = b.vy = 0;
            b.x = (x < 0 ? -(HALF + GUTTER / 2) : HALF + GUTTER / 2) * 256;
        }
    }
    if (ball.flags & phys::ACTIVE) {
        int32_t x = ball.x >> 8, y = ball.y >> 8;
        if (!g.gutter && iabs(x) > HALF && y < PIT) {
            g.gutter = true;
            ev |= EV_GUTTER;
            ball.flags |= phys::GHOST;
            ball.vx = 0;
            ball.curl = 0;
        }
        if (g.gutter) {
            int32_t gx = (x < 0 ? -(HALF + GUTTER / 2) : HALF + GUTTER / 2) * 256;
            ball.x += (gx - ball.x) / 4;
        }
        if (y > PIT + 300) { ball.flags = 0; ev |= EV_PIT; }
    }
    // a safety net: nothing rolls for ever
    if (g.ticks > 60 * 14) {
        for (uint8_t i = 0; i < NPINS; i++) {
            Pin &p = g.pins[i];
            if (p.state == WOBBLE) { p.state = STAND; p.tilt = 0; }
            if (p.state == TOPPLE) { p.state = DOWN; p.tilt = 16384; }
            g.balls[1 + i].flags |= phys::STILL;
            g.balls[1 + i].z = 0; g.balls[1 + i].vz = 0;
        }
        ball.flags = 0;
    }
    return ev;
}

bool rolling(const Game &g) {
    if ((g.balls[0].flags & (phys::ACTIVE | phys::STILL)) == phys::ACTIVE) return true;
    for (uint8_t i = 0; i < NPINS; i++) {
        uint8_t s = g.pins[i].state;
        if (s == WOBBLE || s == TOPPLE) return true;
        if (s != GONE && (g.balls[1 + i].flags & (phys::ACTIVE | phys::STILL)) == phys::ACTIVE) return true;
    }
    return false;
}

uint16_t standing(const Game &g) {
    uint16_t m = 0;
    for (uint8_t i = 0; i < NPINS; i++)
        if (g.pins[i].state == STAND || g.pins[i].state == WOBBLE) m |= (uint16_t)(1u << i);
    return m;
}

bool isSplit(uint16_t mask) {
    if ((mask & 1) || __builtin_popcount(mask) < 2) return false;
    // flood the standing pins through neighbours (spots within 320 mm)
    uint16_t seen = (uint16_t)(mask & -mask), grow = 1;
    while (grow) {
        grow = 0;
        for (uint8_t i = 0; i < NPINS; i++) {
            if (!(seen >> i & 1)) continue;
            for (uint8_t j = 0; j < NPINS; j++) {
                if (!(mask >> j & 1) || (seen >> j & 1)) continue;
                int32_t dx = PIN_X[i] - PIN_X[j], dy = PIN_Y[i] - PIN_Y[j];
                if (dx * dx + dy * dy < 320 * 320) { seen |= (uint16_t)(1u << j); grow = 1; }
            }
        }
    }
    return seen != mask;
}

uint8_t predict(int32_t x, uint16_t angle, uint8_t power, int8_t hook, int32_t yEnd, int16_t *xs, int16_t *ys,
                uint8_t max, uint8_t every, int32_t *endX) {
    int32_t s0 = speedOf(power), curl = curlOf(hook);
    int32_t px = x * 256, py = 0;
    int32_t vx = (fix::cos16(angle) * s0) >> 14, vy = (fix::sin16(angle) * s0) >> 14;
    uint8_t n = 0;
    int32_t ex = 0;
    for (uint16_t t = 0; t < 700; t++) {
        if (xs && n < max && t % every == 0) { xs[n] = (int16_t)(px >> 8); ys[n] = (int16_t)(py >> 8); n++; }
        int32_t c = curlAt(curl, py >> 8);
        px += vx; py += vy;
        if (iabs(px >> 8) > HALF) { ex = px < 0 ? -2000 : 2000; break; }
        if ((py >> 8) >= yEnd) { ex = px >> 8; break; }
        int32_t s = fix::hypot(vx, vy);
        if (s <= PARAMS.stopSpeed) break;
        if (c) {
            int32_t lx = (-vy * 256) / s, ly = (vx * 256) / s;
            vx += (lx * c) >> 14;
            vy += (ly * c) >> 14;
        }
        int32_t ns = s - PARAMS.rollDecel;
        vx = fix::mulDiv(vx, ns, s);
        vy = fix::mulDiv(vy, ns, s);
    }
    if (xs && n < max) { xs[n] = (int16_t)(px >> 8); ys[n] = (int16_t)(py >> 8); n++; }
    if (endX) *endX = ex;
    return n;
}

Plan plan(uint16_t mask, uint8_t skill, uint8_t style, uint32_t seed) {
    uint32_t r = seed * 2654435761u + 0x9E37u;
    auto rnd = [&](int32_t amp) -> int32_t {
        r = r * 1103515245u + 12345u;
        int32_t a = (int32_t)((r >> 16) & 1023);
        r = r * 1103515245u + 12345u;
        int32_t b = (int32_t)((r >> 16) & 1023);
        return (a + b - 1023) * amp / 1023;         // triangular, -amp..amp
    };
    Plan p;
    int32_t tx, ty;
    if (mask == ALL || !mask) {
        // the 1-3 pocket, from the right, with the rival's own hook and pace
        p.hook = (int8_t)(1 + style / 90);
        p.power = (uint8_t)(140 + style * 100 / 255);
        p.x = (int16_t)(100 + p.hook * 75);
        tx = 62; ty = L;
    } else {
        // a spare: the front-most standing pin, leaning toward the rest
        uint8_t key = 0xFF;
        int32_t sx = 0, n = 0;
        for (uint8_t i = 0; i < NPINS; i++) {
            if (!(mask >> i & 1)) continue;
            sx += PIN_X[i]; n++;
            if (key == 0xFF || PIN_Y[i] < PIN_Y[key] || (PIN_Y[i] == PIN_Y[key] && iabs(PIN_X[i]) < iabs(PIN_X[key])))
                key = i;
        }
        int32_t cx = sx / n;
        tx = PIN_X[key] + (cx - PIN_X[key]) / 2;
        ty = L + PIN_Y[key] - 80;
        p.hook = 1;
        p.power = (uint8_t)(170 + style / 6);
        // cross the lane: a pin on the right is played from the left
        p.x = (int16_t)fix::clamp(-tx / 2 + 120, -380, 380);
    }
    uint16_t lo = STRAIGHT - 1800, hi = STRAIGHT + 1800;
    for (uint8_t k = 0; k < 13; k++) {
        uint16_t mid = (uint16_t)((lo + hi) / 2);
        int32_t ex;
        predict(p.x, mid, p.power, p.hook, ty, nullptr, nullptr, 0, 1, &ex);
        if (ex > tx) lo = mid; else hi = mid;
    }
    int32_t err = 256 - skill;
    p.angle = (uint16_t)((lo + hi) / 2 + rnd(err * 2 + 16));
    p.x = (int16_t)fix::clamp(p.x + rnd(err + 10), -HALF + BALL_R, HALF - BALL_R);
    p.power = (uint8_t)fix::clamp(p.power + rnd(err / 3 + 4), 20, 255);
    return p;
}

}  // namespace bowl
