// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: ball physics (Phys.h).
#pragma GCC optimize("O2")
#include "Phys.h"

namespace phys {

using fix::iabs;
using fix::ONE;

void place(Ball &b, int32_t xmm, int32_t ymm, int16_t r, uint8_t mass) {
    b.x = xmm * 256; b.y = ymm * 256; b.z = 0;
    b.vx = b.vy = b.vz = 0;
    b.r = r; b.mass = mass ? mass : 1;
    b.flags = ACTIVE | STILL;
    b.follow = 0; b.curl = 0; b.hits = 0;
    b.rot.identity();
}

int32_t speed(const Ball &b) { return fix::hypot(b.vx, b.vy); }

void shoot(Ball &b, uint16_t angle, int32_t s) {
    b.vx = (fix::cos16(angle) * s) >> 14;
    b.vy = (fix::sin16(angle) * s) >> 14;
    b.flags &= (uint8_t)~STILL;
    b.hits = 0;
}

static void event(World &w, uint8_t type, uint8_t a, uint8_t b, int32_t sp, int32_t x, int32_t y) {
    if (w.nevents >= MAX_EVENTS) return;
    Event &e = w.events[w.nevents++];
    e.type = type; e.a = a; e.b = b;
    e.speed = (uint16_t)(sp > 65535 ? 65535 : sp < 0 ? 0 : sp);
    e.x = (int16_t)(x >> 8); e.y = (int16_t)(y >> 8);
}

static void collideBalls(World &w, uint8_t i, uint8_t j) {
    Ball &a = w.balls[i], &b = w.balls[j];
    int32_t rs = (int32_t)(a.r + b.r) * 256;
    int32_t dx = b.x - a.x, dy = b.y - a.y;
    if (iabs(dx) >= rs || iabs(dy) >= rs) return;
    if (iabs(a.z - b.z) >= rs) return;
    // squares in Q4 so they fit: (57 mm * 16)^2 is tiny
    int32_t dx4 = dx >> 4, dy4 = dy >> 4, rs4 = rs >> 4;
    int32_t d2 = dx4 * dx4 + dy4 * dy4;
    if (d2 >= rs4 * rs4) return;
    int32_t dist = (int32_t)fix::isqrt((uint32_t)d2) * 16;    // Q8
    int32_t nx, ny;
    if (dist == 0) { nx = ONE; ny = 0; dist = 1; }
    else { nx = (dx * 16384) / dist; ny = (dy * 16384) / dist; }
    int32_t ma = a.mass, mb = b.mass, mt = ma + mb;
    // push apart
    int32_t over = rs - dist;
    a.x -= (((over * mb) / mt) * nx) >> 14; a.y -= (((over * mb) / mt) * ny) >> 14;
    b.x += (((over * ma) / mt) * nx) >> 14; b.y += (((over * ma) / mt) * ny) >> 14;
    // closing speed along the normal
    int32_t vn = (((a.vx - b.vx) * nx) >> 14) + (((a.vy - b.vy) * ny) >> 14);
    if (vn <= 0) return;
    int32_t pvx = a.vx, pvy = a.vy;
    int32_t imp = (vn * (256 + w.p.ballE)) >> 8;              // relative speed change
    int32_t da = (imp * mb) / mt, db = (imp * ma) / mt;
    a.vx -= (da * nx) >> 14; a.vy -= (da * ny) >> 14;
    b.vx += (db * nx) >> 14; b.vy += (db * ny) >> 14;
    // pool's follow/draw: the spin takes over after the first hit
    if (a.follow && !a.hits) {
        a.vx += (pvx * a.follow) >> 8; a.vy += (pvy * a.follow) >> 8;
        a.follow = 0;
    }
    if (b.follow && !b.hits) {
        b.follow = 0;
    }
    a.hits++; b.hits++;
    a.flags &= (uint8_t)~STILL; b.flags &= (uint8_t)~STILL;
    event(w, HIT_BALL, i, j, vn, (a.x + b.x) >> 1, (a.y + b.y) >> 1);
}

static void collideSeg(World &w, uint8_t i, uint8_t si) {
    Ball &b = w.balls[i];
    const Seg &s = w.segs[si];
    int32_t r = b.r;
    // quick reject on the box, in mm
    int32_t bx = b.x >> 8, by = b.y >> 8;
    int32_t lox = (s.x0 < s.x1 ? s.x0 : s.x1) - r - 1, hix = (s.x0 > s.x1 ? s.x0 : s.x1) + r + 1;
    int32_t loy = (s.y0 < s.y1 ? s.y0 : s.y1) - r - 1, hiy = (s.y0 > s.y1 ? s.y0 : s.y1) + r + 1;
    if (bx < lox || bx > hix || by < loy || by > hiy) return;
    // closest point on the segment, in Q8 mm
    int32_t ax = (int32_t)s.x0 * 256, ay = (int32_t)s.y0 * 256;
    int32_t ex = ((int32_t)s.x1 * 256) - ax, ey = ((int32_t)s.y1 * 256) - ay;
    // the projection in 32 bits: lengths in Q2 mm (a 3 m segment's square fits),
    // the fraction along it in Q12, the point back in Q8 through Q4
    int32_t ex2 = ex >> 6, ey2 = ey >> 6;
    int32_t len2 = ex2 * ex2 + ey2 * ey2;
    int32_t t = len2 ? ((b.x - ax) >> 6) * ex2 + ((b.y - ay) >> 6) * ey2 : 0;
    int32_t qx, qy;
    if (t <= 0 || !len2) { qx = ax; qy = ay; }
    else if (t >= len2) { qx = ax + ex; qy = ay + ey; }
    else {
        int32_t frac = len2 >= 4096 ? t / (len2 >> 12) : (t * 4096) / len2;
        if (frac > 4096) frac = 4096;
        qx = ax + (((ex >> 4) * frac) >> 12) * 16;
        qy = ay + (((ey >> 4) * frac) >> 12) * 16;
    }
    int32_t dx = b.x - qx, dy = b.y - qy;
    int32_t r8 = r * 256;
    if (iabs(dx) >= r8 || iabs(dy) >= r8) return;
    int32_t dx4 = dx >> 4, dy4 = dy >> 4, r4 = r8 >> 4;
    int32_t d2 = dx4 * dx4 + dy4 * dy4;
    if (d2 >= r4 * r4) return;
    int32_t dist = (int32_t)fix::isqrt((uint32_t)d2) * 16;
    int32_t nx, ny;
    if (dist < 256) {
        // centre on the line: push out along the segment's normal facing the velocity's source
        int32_t l = fix::hypot(ex >> 8, ey >> 8);
        nx = l ? (-(ey >> 8) * 16384) / l : ONE; ny = l ? ((ex >> 8) * 16384) / l : 0;
        if ((((b.vx * nx) >> 14) + ((b.vy * ny) >> 14)) > 0) { nx = -nx; ny = -ny; }
        dist = 0;
    } else {
        nx = (dx * 16384) / dist; ny = (dy * 16384) / dist;
    }
    int32_t over = r8 - dist;
    b.x += (over * nx) >> 14; b.y += (over * ny) >> 14;
    int32_t vn = ((b.vx * nx) >> 14) + ((b.vy * ny) >> 14);
    if (vn >= 0) return;
    int32_t dv = (-vn * (256 + w.p.wallE)) >> 8;
    b.vx += (dv * nx) >> 14; b.vy += (dv * ny) >> 14;
    b.follow = 0;
    event(w, HIT_WALL, i, si, -vn, qx, qy);
}

static void rollRot(Ball &b) {
    int32_t s = speed(b);
    if (!s || !b.r) return;
    // axis = up x v, angle = distance / radius (Q14 radians)
    int32_t ax = (-b.vy * 16384) / s, ay = (b.vx * 16384) / s;
    int32_t ang = (s * 64) / b.r;
    while (ang > 6000) { fix::roll(b.rot, ax, ay, 6000); ang -= 6000; }
    fix::roll(b.rot, ax, ay, ang);
}

void step(World &w) {
    w.nevents = 0;
    w.ticks++;
    for (uint8_t sub = 0; sub < SUBSTEPS; sub++) {
        for (uint8_t i = 0; i < w.n; i++) {
            Ball &b = w.balls[i];
            if (!(b.flags & ACTIVE) || (b.flags & STILL)) continue;
            b.x += ((b.vx * (sub + 1)) >> 3) - ((b.vx * sub) >> 3);
            b.y += ((b.vy * (sub + 1)) >> 3) - ((b.vy * sub) >> 3);
        }
        for (uint8_t i = 0; i < w.n; i++) {
            Ball &a = w.balls[i];
            if (!(a.flags & ACTIVE) || (a.flags & GHOST)) continue;
            for (uint8_t j = i + 1; j < w.n; j++) {
                Ball &b = w.balls[j];
                if (!(b.flags & ACTIVE) || (b.flags & GHOST)) continue;
                if ((a.flags & STILL) && (b.flags & STILL)) continue;
                collideBalls(w, i, j);
            }
            if (a.flags & STILL) continue;
            for (uint8_t s = 0; s < w.nsegs; s++) collideSeg(w, i, s);
        }
    }
    for (uint8_t i = 0; i < w.n; i++) {
        Ball &b = w.balls[i];
        if (!(b.flags & ACTIVE) || (b.flags & STILL)) continue;
        // height
        if (b.z > 0 || b.vz > 0) {
            b.vz -= w.p.gravity;
            b.z += b.vz;
            if (b.z <= 0) {
                b.z = 0;
                if (b.vz < -w.p.gravity * 3) {
                    event(w, BOUNCE, i, 0, -b.vz, b.x, b.y);
                    b.vz = (-b.vz * w.p.bounceE) >> 8;
                } else {
                    b.vz = 0;
                }
            }
            rollRot(b);
            continue;                              // airborne: no friction, no curl
        }
        int32_t s = speed(b);
        if (s <= w.p.stopSpeed) {
            b.vx = b.vy = 0;
            b.flags |= STILL;
            b.follow = 0;
            event(w, STOPPED, i, 0, 0, b.x, b.y);
            continue;
        }
        rollRot(b);
        if (b.curl) {
            int32_t lx = (-b.vy * 256) / s, ly = (b.vx * 256) / s;
            b.vx += (lx * b.curl) >> 14;
            b.vy += (ly * b.curl) >> 14;
        }
        int32_t ns = s - w.p.rollDecel;
        if (w.p.drag) ns -= (ns * w.p.drag) >> 8;
        if (ns < 0) ns = 0;
        b.vx = b.vx / s * ns + (b.vx % s) * ns / s;       // exact, in 32 bits
        b.vy = b.vy / s * ns + (b.vy % s) * ns / s;
        if ((w.ticks & 63) == (uint32_t)(i & 63)) fix::orthonormalise(b.rot);
    }
}

bool moving(const World &w) {
    for (uint8_t i = 0; i < w.n; i++)
        if ((w.balls[i].flags & (ACTIVE | STILL)) == ACTIVE) return true;
    return false;
}

// Ray (o, unit d in Q14) against a circle (c, R), all mm. -1: missed.
static int32_t rayCircle(int32_t ox, int32_t oy, int32_t dx, int32_t dy, int32_t cx, int32_t cy, int32_t R) {
    int32_t fx = cx - ox, fy = cy - oy;
    int32_t tca = (fx * dx + fy * dy) >> 14;
    if (tca < 0) return -1;
    int32_t d2 = fx * fx + fy * fy - tca * tca;
    if (d2 > R * R) return -1;
    int32_t t = tca - (int32_t)fix::isqrt((uint32_t)(R * R - d2));
    return t < 0 ? 0 : t;
}

uint8_t cast(const World &w, int32_t ox, int32_t oy, int16_t r, uint16_t angle, int32_t range, uint8_t skip,
             int32_t *tout) {
    int32_t dx = fix::cos16(angle), dy = fix::sin16(angle);
    int32_t best = range;
    uint8_t hit = 0xFF;
    for (uint8_t i = 0; i < w.n; i++) {
        const Ball &b = w.balls[i];
        if (i == skip || !(b.flags & ACTIVE) || (b.flags & GHOST)) continue;
        int32_t t = rayCircle(ox, oy, dx, dy, b.x >> 8, b.y >> 8, r + b.r);
        if (t >= 0 && t < best) { best = t; hit = i; }
    }
    for (uint8_t s = 0; s < w.nsegs; s++) {
        const Seg &g = w.segs[s];
        // the two ends
        int32_t t = rayCircle(ox, oy, dx, dy, g.x0, g.y0, r);
        if (t >= 0 && t < best) { best = t; hit = 0xFE; }
        t = rayCircle(ox, oy, dx, dy, g.x1, g.y1, r);
        if (t >= 0 && t < best) { best = t; hit = 0xFE; }
        // the two sides, offset by r
        int32_t ex = g.x1 - g.x0, ey = g.y1 - g.y0, len = fix::hypot(ex, ey);
        if (!len) continue;
        int32_t nx = (-ey * 16384) / len, ny = (ex * 16384) / len;
        int32_t dn = (dx * nx + dy * ny) >> 14;               // Q14
        if (!dn) continue;
        int32_t side = dn < 0 ? 1 : -1;                         // the side the ray comes from
        int32_t px = g.x0 + ((side * r * nx) >> 14), py = g.y0 + ((side * r * ny) >> 14);
        int32_t num = (((px - ox) * nx) + ((py - oy) * ny)) >> 14;   // mm
        int32_t tt = (num * 16384) / dn;
        if (tt < 0 || tt >= best) continue;
        int32_t hx = ox + ((tt * dx) >> 14) - px, hy = oy + ((tt * dy) >> 14) - py;
        int32_t along = (hx * ex + hy * ey) / len;
        if (along < 0 || along > len) continue;
        best = tt; hit = 0xFE;
    }
    if (tout) *tout = best;
    return hit;
}

}  // namespace phys
