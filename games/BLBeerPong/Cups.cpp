// BLBeerPong: the cups, the flight and the rules (Cups.h).
#pragma GCC optimize("Os")
#include "Cups.h"

namespace cups {

// |(x, y)| without the kit's overflow: fix::hypot squares values up to 46339
// into an int32, which overflows when both are large (Q8 millimetres are).
static int32_t hyp(int32_t x, int32_t y) {
    uint32_t ax = (uint32_t)fix::iabs(x), ay = (uint32_t)fix::iabs(y);
    uint8_t s = 0;
    while ((ax | ay) >= 32768) { ax >>= 1; ay >>= 1; s++; }
    return (int32_t)(fix::isqrt(ax * ax + ay * ay) << s);
}

// ------------------------------------------------------------------ racks

struct Spot { int8_t hx, row; };            // half-spacings across, rows from the back
static const Spot S10[10] = {{-3, 0}, {-1, 0}, {1, 0}, {3, 0}, {-2, 1}, {0, 1}, {2, 1}, {-1, 2}, {1, 2}, {0, 3}};
static const Spot S6[6] = {{-2, 0}, {0, 0}, {2, 0}, {-1, 1}, {1, 1}, {0, 2}};
static const Spot S3[3] = {{-1, 0}, {1, 0}, {0, 1}};
static const Spot S1[1] = {{0, 1}};

uint8_t count(const Rack &r) { return (uint8_t)__builtin_popcount(r.alive); }

// Put the standing cups (in index order) on a shape.
static void form(Rack &r, const Spot *s, uint8_t n) {
    uint8_t k = 0;
    for (uint8_t i = 0; i < NCUPS && k < n; i++) {
        if (!(r.alive >> i & 1)) continue;
        r.x[i] = (int16_t)(s[k].hx * SP / 2);
        r.y[i] = (int16_t)(BACK - s[k].row * RS);
        k++;
    }
}

void newGame(Game &g, uint8_t cupsAtStart) {
    uint8_t n = cupsAtStart == 6 ? 6 : 10;
    for (uint8_t p = 0; p < 2; p++) {
        Rack &r = g.rack[p];
        r.alive = (uint16_t)((1u << n) - 1);
        r.reracked = n == 6 ? 1 : 0;
        for (uint8_t i = 0; i < NCUPS; i++) { r.x[i] = 0; r.y[i] = 0; }
        form(r, n == 6 ? S6 : S10, n);
        g.streak[p] = g.bestStreak[p] = 0;
        g.throws[p] = g.hits[p] = 0;
    }
    g.cupsAtStart = n;
    g.turn = 0;
    g.ballsLeft = 2;
    g.pair = 0;
    g.thrown = 0;
    g.fire = false;
    g.rebut = false;
    g.f.state = F_IDLE;
    g.f.nev = 0;
    g.f.rot.identity();
}

uint8_t rerackDue(Game &g) {
    Rack &r = target(g);
    uint8_t n = count(r);
    if (n == 6 && !(r.reracked & 1)) { r.reracked |= 1; form(r, S6, 6); return 6; }
    if (n == 3 && !(r.reracked & 2)) { r.reracked |= 3; form(r, S3, 3); return 3; }
    if (n == 1 && !(r.reracked & 4)) { r.reracked |= 7; form(r, S1, 1); return 1; }
    return 0;
}

// ------------------------------------------------------------------ the meters

int32_t distanceOf(uint8_t power) { return DMIN + (int32_t)power * (DMAX - DMIN) / 255; }

uint16_t elevationOf(uint8_t arc) {
    // 12 degrees (a line drive) .. 66 degrees (a moon ball)
    return (uint16_t)(2185 + (int32_t)arc * (12015 - 2185) / 255);
}

int32_t wobbleOf(uint8_t arc) { return arc > 150 ? ((int32_t)arc - 150) * 64 / 105 : 0; }

void landing(const Throw &t, int32_t &x, int32_t &y) {
    int32_t d = distanceOf(t.power);
    uint16_t a = (uint16_t)(16384 + t.aim);
    x = (fix::cos16(a) * d) >> 14;
    y = YR + ((fix::sin16(a) * d) >> 14);
}

void velocity(const Throw &t, int32_t errD, int32_t errX, int32_t &vx, int32_t &vy, int32_t &vz) {
    int32_t d = distanceOf(t.power) + errD;
    if (d < 300) d = 300;
    uint16_t e = elevationOf(t.arc);
    int32_t s = fix::sin16(e), c = fix::cos16(e);
    // v^2 = g D^2 / (2 cos^2 (h + D tan)), the speed that crosses the rim plane at D
    int32_t h = ZR - HC;
    int32_t a = fix::div64((int64_t)G * 256 * d * d, 2 * (h + d * s / c));
    int32_t v = (int32_t)fix::isqrt((uint32_t)fix::div64((int64_t)a << 28, c * c));     // the test covers every throw: no overflow
    int32_t vh = v * c / 16384;
    uint16_t ang = (uint16_t)(16384 + t.aim + errX * 10430 / d);
    vx = vh * fix::cos16(ang) / 16384;
    vy = vh * fix::sin16(ang) / 16384;
    vz = v * s / 16384;
}

void launch(Game &g, const Throw &t, int32_t errD, int32_t errX) {
    Flight &f = g.f;
    velocity(t, errD, errX, f.vx, f.vy, f.vz);
    f.x = 0;
    f.y = YR * 256;
    f.z = ZR * 256;
    f.state = F_FLYING;
    f.rolling = false;
    f.cup = -1;
    f.bounces = f.rims = 0;
    f.ticks = 0;
    f.nev = 0;
}

// ------------------------------------------------------------------ flight

static void event(Flight &f, uint8_t type, int8_t cup, int32_t speed) {
    if (f.nev >= MAX_EV) return;
    Event &e = f.ev[f.nev++];
    e.type = type; e.cup = cup;
    e.speed = (uint16_t)(speed > 65535 ? 65535 : speed < 0 ? 0 : speed);
    e.x = (int16_t)(f.x >> 8); e.y = (int16_t)(f.y >> 8); e.z = (int16_t)(f.z >> 8);
}

static const int32_t E_RIM = 140, E_WALL = 110;     // restitution, /256

// The ball against one cup: the rim (a ring at the top), the opening and the
// outside wall. Returns true when the ball dropped in.
static bool cupHit(Flight &f, int32_t cx, int32_t cy, int8_t idx) {
    int32_t dx = f.x - cx * 256, dy = f.y - cy * 256;
    const int32_t reach = (RC + BR + 8) * 256;
    if (dx > reach || dx < -reach || dy > reach || dy < -reach) return false;
    int32_t d = hyp(dx, dy);
    if (d < 16) return false;
    int32_t ux = fix::mulDiv(dx, 16384, d), uy = fix::mulDiv(dy, 16384, d);
    int32_t zc = f.z;
    // the rim: the nearest point of the ring to the ball's centre
    int32_t rad = d - RC * 256, nz = zc - HC * 256;
    int32_t dist = hyp(rad, nz);
    const int32_t touch = (BR + 2) * 256;
    if (dist < touch && dist > 0) {
        int32_t nr = fix::mulDiv(rad, 16384, dist), nzn = fix::mulDiv(nz, 16384, dist);
        int32_t vr = (f.vx * ux + f.vy * uy) / 16384;
        int32_t vn = (vr * nr + f.vz * nzn) / 16384;
        if (vn < 0) {
            int32_t j = vn * (256 + E_RIM) / 256;                 // < 0
            int32_t dvr = -j * nr / 16384;
            f.vx += dvr * ux / 16384;
            f.vy += dvr * uy / 16384;
            f.vz += -j * nzn / 16384;
            // a rim takes some of the run out of it
            f.vx = f.vx * 230 / 256;
            f.vy = f.vy * 230 / 256;
            f.rims++;
            event(f, EV_RIM, idx, -vn);
        }
        int32_t pen = touch - dist;
        int32_t pr = pen * nr / 16384;
        f.x += pr * ux / 16384;
        f.y += pr * uy / 16384;
        f.z += pen * nzn / 16384;
        return false;
    }
    if (zc < HC * 256) {
        // in the opening: down it goes
        if (d < (RC - BR / 2) * 256 || (d < RC * 256 && zc < (HC - BR) * 256)) return true;
        if (d > RC * 256 && zc > -BR * 256) {
            // the outside wall, flaring from the base to the rim
            int32_t zz = zc < 0 ? 0 : zc;
            int32_t rw = RB * 256 + fix::mulDiv(RC - RB, zz, HC);
            if (d < rw + BR * 256) {
                int32_t pen = rw + BR * 256 - d;
                f.x += pen * ux / 16384;
                f.y += pen * uy / 16384;
                int32_t vr = (f.vx * ux + f.vy * uy) / 16384;
                if (vr < 0) {
                    int32_t dv = -vr * (256 + E_WALL) / 256;
                    f.vx += dv * ux / 16384;
                    f.vy += dv * uy / 16384;
                    f.rims++;
                    event(f, EV_WALL, idx, -vr);
                }
            }
        }
    }
    return false;
}

static bool overTable(const Flight &f) {
    return f.x >= -TW / 2 * 256 && f.x <= TW / 2 * 256 && f.y >= 0 && f.y <= L * 256;
}

bool tick(Game &g) {
    Flight &f = g.f;
    f.nev = 0;
    if (f.state != F_FLYING) return false;
    f.ticks++;
    const Rack &r = target(g);
    for (uint8_t s = 0; s < 4; s++) {
        f.x += f.vx / 4;
        f.y += f.vy / 4;
        if (!f.rolling) {
            f.z += f.vz / 4 - G / 32;
            f.vz -= G / 4;
        }
        for (uint8_t i = 0; i < NCUPS; i++) {
            if (!(r.alive >> i & 1)) continue;
            if (cupHit(f, r.x[i], r.y[i], (int8_t)i)) {
                f.state = F_SUNK;
                f.cup = (int8_t)i;
                event(f, EV_SINK, (int8_t)i, f.vz < 0 ? -f.vz : f.vz);
                return false;
            }
        }
        bool on = overTable(f);
        if (f.rolling && !on) f.rolling = false;
        if (!f.rolling && on && f.z < BR * 256 && f.z > -BR * 256 && f.vz < 0) {
            // a bounce on the table
            f.z = 2 * BR * 256 - f.z;
            int32_t sp = -f.vz;
            f.vz = sp * 212 / 256;
            f.vx = f.vx * 244 / 256;
            f.vy = f.vy * 244 / 256;
            f.bounces++;
            event(f, EV_BOUNCE, -1, sp);
            if (f.vz < G * 2) { f.rolling = true; f.vz = 0; f.z = BR * 256; }
        }
        if (f.z < -700 * 256) {
            event(f, EV_FLOOR, -1, -f.vz);
            f.state = F_MISS;
            return false;
        }
    }
    if (f.rolling) {
        f.vx = f.vx * 250 / 256;
        f.vy = f.vy * 250 / 256;
    }
    // the ball's spin: back spin from the throw, a roll on the table
    int32_t sp = hyp(f.vx, f.vy);
    if (sp > 64) {
        int32_t ax = fix::mulDiv(-f.vy, 16384, sp), ay = fix::mulDiv(f.vx, 16384, sp);
        int32_t ang = sp * 64 / BR;
        if (ang > 5000) ang = 5000;
        fix::roll(f.rot, ax, ay, f.rolling ? ang : -ang / 2);
        if ((f.ticks & 15) == 0) fix::orthonormalise(f.rot);
    }
    if ((f.rolling && sp < 48) || f.ticks > 420 || f.y > (L + 900) * 256) {
        f.state = F_MISS;
        return false;
    }
    return true;
}

// ------------------------------------------------------------------ rules

Outcome resolve(Game &g) {
    Outcome o = {};
    o.cup = o.bonus = -1;
    uint8_t p = g.turn;
    Rack &r = target(g);
    g.throws[p]++;
    g.thrown++;
    bool hit = g.f.state == F_SUNK && g.f.cup >= 0;
    g.pair = (uint8_t)((g.pair << 1) | (hit ? 1 : 0));
    if (hit) {
        o.hit = true;
        o.cup = g.f.cup;
        r.alive &= (uint16_t)~(1u << g.f.cup);
        g.hits[p]++;
        if (g.f.bounces) {
            // a bounce shot: the nearest other cup goes too
            o.bounce = true;
            int32_t best = 0x7FFFFFFF;
            for (uint8_t i = 0; i < NCUPS; i++) {
                if (!(r.alive >> i & 1)) continue;
                int32_t d = hyp(r.x[i] - r.x[o.cup], r.y[i] - r.y[o.cup]);
                if (d < best) { best = d; o.bonus = (int8_t)i; }
            }
            if (o.bonus >= 0) r.alive &= (uint16_t)~(1u << o.bonus);
        }
        if (g.streak[p] < 255) g.streak[p]++;
        if (g.streak[p] > g.bestStreak[p]) g.bestStreak[p] = g.streak[p];
        if (g.streak[p] >= 3 && !g.fire && !g.rebut) { g.fire = true; o.fireOn = true; }
    } else {
        g.streak[p] = 0;
        if (g.fire) { g.fire = false; o.fireOut = true; }
    }
    g.f.state = F_IDLE;
    if (g.rebut && !hit) {                      // the rebuttal missed: the other side wins
        o.win = true;
        o.winner = p ^ 1;
        return o;
    }
    if (count(r) == 0) {
        g.fire = false;
        g.ballsLeft = 2;
        g.thrown = g.pair = 0;
        o.turnOver = true;
        g.turn ^= 1;
        if (g.rebut) {
            // the rebuttal emptied the rack too: overtime, three cups each
            g.rebut = false;
            o.overtime = true;
            for (uint8_t q = 0; q < 2; q++) {
                g.rack[q].alive = 7;
                g.rack[q].reracked = 3;
                form(g.rack[q], S3, 3);
            }
        } else {
            g.rebut = true;                     // the owner throws back until they miss
            o.rebuttal = true;
            g.ballsLeft = 1;
        }
        return o;
    }
    if (g.rebut) return o;                      // a rebuttal hit: throw again
    g.ballsLeft--;
    if (hit && g.fire) g.ballsLeft++;           // on fire: throw until you miss
    if (g.ballsLeft == 0) {
        if (g.thrown >= 2 && (g.pair & 3) == 3) {
            o.ballsBack = true;
        } else {
            o.turnOver = true;
            g.turn ^= 1;
            g.fire = false;
        }
        g.ballsLeft = 2;
        g.thrown = 0;
        g.pair = 0;
    }
    return o;
}

// ------------------------------------------------------------------ the AI

uint32_t rnd(uint32_t &s) {
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

static int32_t tri(uint32_t &seed, int32_t spread) {
    if (spread <= 0) return 0;
    uint32_t m = (uint32_t)spread + 1;
    return (int32_t)(rnd(seed) % m) + (int32_t)(rnd(seed) % m) - spread;
}

Throw aimAt(int32_t x, int32_t y, uint8_t arc) {
    Throw t;
    int32_t dy = y - YR;
    int32_t d = hyp(x, dy);
    t.aim = (int16_t)(uint16_t)(fix::atan2(dy, x) - 16384);
    int32_t pw = ((d - DMIN) * 255 + (DMAX - DMIN) / 2) / (DMAX - DMIN);
    t.power = (uint8_t)fix::clamp(pw, 0, 255);
    t.arc = arc;
    return t;
}

Plan plan(const Game &g, uint8_t skill, uint8_t power, uint32_t seed) {
    Plan p;
    if (!seed) seed = 0x9E3779B9u;
    const Rack &r = target(g);
    // the cup with the most neighbours: a near miss still finds a cup
    int32_t best = -0x7FFF;
    p.cup = -1;
    int32_t noise = 3 + (255 - skill) / 24;
    for (uint8_t i = 0; i < NCUPS; i++) {
        if (!(r.alive >> i & 1)) continue;
        int32_t sc = 0;
        for (uint8_t j = 0; j < NCUPS; j++)
            if (j != i && (r.alive >> j & 1) && hyp(r.x[j] - r.x[i], r.y[j] - r.y[i]) < SP + 12) sc += 8;
        sc += (int32_t)(rnd(seed) % (uint32_t)noise);
        if (sc > best) { best = sc; p.cup = (int8_t)i; }
    }
    int32_t cx = p.cup >= 0 ? r.x[p.cup] : 0, cy = p.cup >= 0 ? r.y[p.cup] : BACK - RS;
    // hard throwers fire flatter, soft ones lob
    int32_t arc = 150 - ((int32_t)power - 128) / 3;
    arc = fix::clamp(arc + tri(seed, (255 - skill) / 10), 70, 210);
    p.t = aimAt(cx, cy, (uint8_t)arc);
    int32_t exact = hyp(cx, cy - YR) - distanceOf(p.t.power);
    int32_t spread = 44 + (255 - skill) * 5 / 8;
    int32_t wob = wobbleOf(p.t.arc);
    p.errD = (int16_t)(exact + tri(seed, spread) + tri(seed, wob));
    p.errX = (int16_t)(tri(seed, spread * 3 / 4) + tri(seed, wob));
    return p;
}

}  // namespace cups
