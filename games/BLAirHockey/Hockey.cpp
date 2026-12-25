// BLAirHockey: the rink, the puck, the mallets and the AI (Hockey.h).
#pragma GCC optimize("Os")
#include "Hockey.h"

namespace hockey {

using fix::iabs;
using fix::clamp;

static const int32_t WALL_E = 232;      // restitution off the walls, /256
static const int32_t POST_E = 200;      // off the goal posts
static const int32_t HIT_E = 230;       // mallet on puck
static const int32_t ACC = 3 * 256;     // a mallet's push per tick at full stick
static const int32_t MAGNET = 6;       // EASY's pull toward an incoming shot, Q8 mm/tick^2 per mm off

int32_t speed(const Body &b) { return fix::hypot(b.vx, b.vy); }

static void event(Game &g, uint8_t type, uint8_t who, int32_t sp, int32_t x, int32_t y) {
    if (g.nev >= MAX_EV) return;
    Event &e = g.ev[g.nev++];
    e.type = type; e.who = who;
    e.speed = (uint16_t)clamp(sp, 0, 65535);
    e.x = (int16_t)(x >> 8); e.y = (int16_t)(y >> 8);
}

static void home(Game &g, uint8_t p) {
    Body &m = g.mallet[p];
    m.x = (W / 2) * 256;
    m.y = (p ? L - 170 : 170) * 256;
    m.vx = m.vy = 0;
    g.lunge[p] = 0; g.cool[p] = 0;
}

void serve(Game &g, uint8_t to, uint8_t frozen) {
    home(g, 0); home(g, 1);
    g.puck.x = (W / 2) * 256;
    g.puck.y = (to ? L - L / 4 : L / 4) * 256;
    g.puck.vx = g.puck.vy = 0;
    g.frozen = frozen;
    g.hold = 0;
    g.holdSide = to;
    g.last = 0xFF;
    g.banks = 0;
    g.live = true;
}

void newMatch(Game &g, uint8_t firstServe) {
    g.score[0] = g.score[1] = 0;
    g.hits[0] = g.hits[1] = 0;
    g.top[0] = g.top[1] = 0;
    g.smashes[0] = g.smashes[1] = 0;
    g.ticks = 0;
    g.nev = 0;
    g.assist = false;
    serve(g, firstServe, 60);
}

// ------------------------------------------------------------------ physics

static void clampMallet(Body &m, uint8_t p) {
    int32_t x0 = MR * 256, x1 = (W - MR) * 256;
    int32_t y0 = p ? (L / 2 + MR) * 256 : MR * 256, y1 = p ? (L - MR) * 256 : (L / 2 - MR) * 256;
    if (m.x < x0) { m.x = x0; if (m.vx < 0) m.vx = 0; }
    if (m.x > x1) { m.x = x1; if (m.vx > 0) m.vx = 0; }
    if (m.y < y0) { m.y = y0; if (m.vy < 0) m.vy = 0; }
    if (m.y > y1) { m.y = y1; if (m.vy > 0) m.vy = 0; }
}

// Reflect (vx, vy) off a surface with unit normal (nx, ny) (Q14) pointing
// toward the puck. Returns the closing speed, 0 if it was leaving.
static int32_t bounce(int32_t &vx, int32_t &vy, int32_t nx, int32_t ny, int32_t e) {
    int32_t vn = ((vx * nx) >> 14) + ((vy * ny) >> 14);
    if (vn >= 0) return 0;
    int32_t dv = (-vn * (256 + e)) >> 8;
    vx += (dv * nx) >> 14; vy += (dv * ny) >> 14;
    return -vn;
}

// The bottom end (y = 0) in its own frame: the wall, the slot's posts and
// its side walls. The top end calls it mirrored.
static void endWall(Game &g, int32_t &x, int32_t &y, int32_t &vx, int32_t &vy, bool top) {
    const int32_t P = PR * 256;
    if (y >= P) return;
    int32_t gx0 = G0 * 256, gx1 = G1 * 256;
    if (y < 0) {
        // inside the slot: its two side walls
        if (x < gx0 + P) { x = gx0 + P; if (vx < 0) vx = -(vx * POST_E) / 256; }
        if (x > gx1 - P) { x = gx1 - P; if (vx > 0) vx = -(vx * POST_E) / 256; }
        return;
    }
    if (x <= gx0 || x >= gx1) {
        y = P;
        if (vy < 0) {
            event(g, E_WALL, 0, -vy, x, top ? L * 256 - y : y);
            vy = -(vy * WALL_E) / 256;
            g.banks++;
        }
        return;
    }
    // in the mouth: the two posts
    for (uint8_t k = 0; k < 2; k++) {
        int32_t px = k ? gx1 : gx0;
        int32_t dx = x - px, dy = y;
        if (iabs(dx) >= P) continue;
        int32_t d2 = (dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4);
        if (d2 >= (P >> 4) * (P >> 4)) continue;
        int32_t d = (int32_t)fix::isqrt((uint32_t)d2) * 16;
        int32_t nx, ny;
        if (d < 64) { nx = 0; ny = 16384; d = 0; }
        else { nx = (dx * 16384) / d; ny = (dy * 16384) / d; }
        x += ((P - d) * nx) >> 14; y += ((P - d) * ny) >> 14;
        int32_t s = bounce(vx, vy, nx, ny, POST_E);
        if (s) event(g, E_POST, 0, s, px, top ? L * 256 - y : y);
    }
}

static void walls(Game &g) {
    Body &b = g.puck;
    const int32_t P = PR * 256;
    if (b.x < P) {
        b.x = P;
        if (b.vx < 0) { event(g, E_WALL, 0, -b.vx, b.x, b.y); b.vx = -(b.vx * WALL_E) / 256; g.banks++; }
    }
    if (b.x > W * 256 - P) {
        b.x = W * 256 - P;
        if (b.vx > 0) { event(g, E_WALL, 0, b.vx, b.x, b.y); b.vx = -(b.vx * WALL_E) / 256; g.banks++; }
    }
    endWall(g, b.x, b.y, b.vx, b.vy, false);
    int32_t my = L * 256 - b.y, mvy = -b.vy;
    endWall(g, b.x, my, b.vx, mvy, true);
    b.y = L * 256 - my; b.vy = -mvy;
}

// The overlap of the puck and mallet p: false if apart; else the unit
// normal from the mallet to the puck (Q14) and the overlap (Q8 mm).
static bool contact(const Game &g, uint8_t p, int32_t &nx, int32_t &ny, int32_t &over) {
    const Body &a = g.mallet[p], &b = g.puck;
    const int32_t rs = (PR + MR) * 256;
    int32_t dx = b.x - a.x, dy = b.y - a.y;
    if (iabs(dx) >= rs || iabs(dy) >= rs) return false;
    int32_t d2 = (dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4);
    if (d2 >= (rs >> 4) * (rs >> 4)) return false;
    int32_t d = (int32_t)fix::isqrt((uint32_t)d2) * 16;
    if (d < 64) {
        // dead centre: out toward the far goal
        nx = 0; ny = p ? -16384 : 16384; d = 0;
    } else {
        nx = (dx * 16384) / d; ny = (dy * 16384) / d;
    }
    over = rs - d;
    return true;
}

static void capPuck(Body &b, int32_t cap) {
    int32_t s = speed(b);
    if (s > cap) {
        b.vx = fix::mulDiv(b.vx, cap, s);
        b.vy = fix::mulDiv(b.vy, cap, s);
    }
}

static void hitMallet(Game &g, uint8_t p) {
    int32_t nx, ny, over;
    if (!contact(g, p, nx, ny, over)) return;
    Body &m = g.mallet[p], &b = g.puck;
    if (g.frozen) {
        // the puck waits for the serve: the mallet stops against it
        m.x -= (over * nx) >> 14; m.y -= (over * ny) >> 14;
        clampMallet(m, p);
        return;
    }
    b.x += (over * nx) >> 14; b.y += (over * ny) >> 14;
    int32_t rvx = b.vx - m.vx, rvy = b.vy - m.vy;
    int32_t s = bounce(rvx, rvy, nx, ny, HIT_E);
    b.vx = rvx + m.vx; b.vy = rvy + m.vy;
    capPuck(b, g.assist && p ? SHOT_EASY : MAXP);
    if (s) {
        bool smash = s > SMASH && speed(m) > MAXM + 6 * 256;
        event(g, smash ? E_SMASH : E_MALLET, p, s, (b.x + m.x) >> 1, (b.y + m.y) >> 1);
        if (g.last != p || s > 1024) g.hits[p]++;
        if (smash) g.smashes[p]++;
        g.last = p;
        g.banks = 0;
        int32_t ps = speed(b);
        if (ps > g.top[p]) g.top[p] = (uint16_t)ps;
    }
}

// A puck squeezed into a wall by a mallet pushes the mallet back.
static void unpinch(Game &g, uint8_t p) {
    int32_t nx, ny, over;
    if (!contact(g, p, nx, ny, over)) return;
    Body &m = g.mallet[p];
    m.x -= (over * nx) >> 14; m.y -= (over * ny) >> 14;
    int32_t vn = ((m.vx * nx) >> 14) + ((m.vy * ny) >> 14);
    if (vn > 0) { m.vx -= (vn * nx) >> 14; m.vy -= (vn * ny) >> 14; }
    clampMallet(m, p);
}

static void drive(Game &g, uint8_t p, const Pad &pad) {
    Body &m = g.mallet[p];
    if (g.cool[p]) g.cool[p]--;
    if (pad.lunge && !g.cool[p] && !g.lunge[p]) {
        // the lunge: a burst straight at a puck within reach; further off,
        // a stab where the stick points (or up the rink) that still spends it
        int32_t dx = (g.puck.x - m.x) >> 8, dy = (g.puck.y - m.y) >> 8;
        int32_t d = fix::hypot(dx, dy);
        if (d > reach(g, p) || d < 1) {
            dx = pad.ax; dy = pad.ay;
            if (!dx && !dy) dy = p ? -1 : 1;
            d = fix::hypot(dx, dy);
        }
        m.vx = fix::mulDiv(LUNGE, dx, d);
        m.vy = fix::mulDiv(LUNGE, dy, d);
        g.lunge[p] = LUNGE_T;
        g.cool[p] = LUNGE_COOL;
        event(g, E_LUNGE, p, LUNGE, m.x, m.y);
        return;
    }
    if (g.lunge[p]) { g.lunge[p]--; return; }
    if (pad.ax) m.vx += (ACC * pad.ax) / 127;
    else m.vx = (m.vx * 190) / 256;
    if (pad.ay) m.vy += (ACC * pad.ay) / 127;
    else m.vy = (m.vy * 190) / 256;
    if (g.assist && !p && (pad.ax || pad.ay) && g.puck.vy < -4 * 256 && g.puck.y > m.y && !g.frozen) {
        // EASY's magnetism: a shot coming at you draws your mallet toward
        // where it will cross your line, while you are driving (a nudge; the
        // stick still wins)
        int32_t cx = predictX(g.puck.x >> 8, g.puck.y >> 8, g.puck.vx, g.puck.vy, m.y >> 8);
        m.vx += clamp((cx - (m.x >> 8)) * MAGNET, -ACC / 2, ACC / 2);
    }
    int32_t s = speed(m);
    if (s > MAXM) {
        // over the run speed (after a lunge): ease down to it
        int32_t ns = (s * 232) / 256;
        if (ns < MAXM) ns = MAXM;
        m.vx = fix::mulDiv(m.vx, ns, s);
        m.vy = fix::mulDiv(m.vy, ns, s);
    }
}

int8_t tick(Game &g, const Pad pad[2]) {
    g.nev = 0;
    g.ticks++;
    if (!g.live) return -1;
    drive(g, 0, pad[0]);
    drive(g, 1, pad[1]);
    Body &b = g.puck;
    for (uint8_t sub = 0; sub < SUB; sub++) {
        for (uint8_t p = 0; p < 2; p++) {
            Body &m = g.mallet[p];
            m.x += ((m.vx * (sub + 1)) >> 3) - ((m.vx * sub) >> 3);
            m.y += ((m.vy * (sub + 1)) >> 3) - ((m.vy * sub) >> 3);
            clampMallet(m, p);
        }
        if (!g.frozen) {
            b.x += ((b.vx * (sub + 1)) >> 3) - ((b.vx * sub) >> 3);
            b.y += ((b.vy * (sub + 1)) >> 3) - ((b.vy * sub) >> 3);
            walls(g);
        }
        hitMallet(g, 0);
        hitMallet(g, 1);
        if (!g.frozen) {
            walls(g);
            unpinch(g, 0);
            unpinch(g, 1);
        }
        // in a slot past the line: a goal
        if (b.y < -PR * 256) { g.live = false; g.score[1]++; return 1; }
        if (b.y > (L + PR) * 256) { g.live = false; g.score[0]++; return 0; }
    }
    if (g.frozen) g.frozen--;
    else {
        // the possession clock: a puck left in one half passes to the other side
        uint8_t side = b.y >= (L / 2) * 256 ? 1 : 0;
        if (side != g.holdSide) { g.holdSide = side; g.hold = 0; }
        else if (++g.hold >= HOLD) { g.live = false; return side ? TIME1 : TIME0; }
    }
    // the air table: the faintest drag
    b.vx -= b.vx / 512;
    b.vy -= b.vy / 512;
    if (iabs(b.vx) < 24 && iabs(b.vy) < 24) b.vx = b.vy = 0;
    return -1;
}

int32_t predictX(int32_t x, int32_t y, int32_t vx, int32_t vy, int32_t yl) {
    if (iabs(vy) < 128) return x;
    int32_t t = ((yl - y) * 256) / vy;              // ticks
    if (t <= 0) return x;
    if (t > 2000) t = 2000;
    int32_t px = x + (int32_t)(((int64_t)vx * t) >> 8);
    // fold into the ice between the side walls
    int32_t lo = PR, w = W - 2 * PR, u = px - lo, period = 2 * w;
    u %= period;
    if (u < 0) u += period;
    if (u > w) u = period - u;
    return lo + u;
}

// ------------------------------------------------------------------ the AI

static uint32_t rnd(Brain &b) {
    b.seed = b.seed * 1103515245u + 12345u;
    return b.seed >> 16;
}

void brainInit(Brain &b, uint8_t skill, uint8_t power, uint8_t nerve, uint32_t seed) {
    b.skill = skill; b.power = power; b.nerve = nerve;
    b.wait = 0; b.mode = 0;
    b.tx = W / 2; b.ty = 170;
    b.aimX = W / 2;
    b.shot = 0xFFFF; b.err = 0;
    b.delay = (uint8_t)(2 + (255 - skill) / 12);
    b.seed = seed | 1;
    for (uint8_t i = 0; i < 16; i++) { b.seen[i][0] = W / 2; b.seen[i][1] = L / 2; b.seen[i][2] = b.seen[i][3] = 0; }
}

enum : uint8_t { DEFEND, ATTACK, CHARGE };

Pad think(Brain &b, const Game &g, uint8_t who) {
    // everything in the AI's own frame: its goal at y = 0, the far goal at y = L
    const Body &P = g.puck, &M = g.mallet[who];
    // it reacts like a player: to where the puck was `delay` ticks ago
    int16_t *now = b.seen[g.ticks & 15];
    now[0] = (int16_t)(P.x >> 8); now[1] = (int16_t)(P.y >> 8);
    now[2] = (int16_t)clamp(P.vx, -32767, 32767); now[3] = (int16_t)clamp(P.vy, -32767, 32767);
    const int16_t *was = b.seen[(g.ticks - b.delay) & 15];
    int32_t px = was[0], py = was[1], pvx = was[2], pvy = was[3];
    int32_t mx = M.x >> 8, my = M.y >> 8, mvx = M.vx, mvy = M.vy;
    if (who) { py = L - py; pvy = -pvy; my = L - my; mvy = -mvy; }
    Pad pad = {0, 0, false};
    const int32_t sk = b.skill;
    int32_t sp = fix::hypot(pvx, pvy);
    if (b.wait) {
        b.wait--;
    } else {
        // a fresh look: slower and sloppier at low skill
        b.wait = (uint8_t)(2 + (255 - sk) / 26);
        // the misread: rolled once per shot (each touch or bank), so it does not average out
        uint16_t shot = (uint16_t)((g.hits[0] + g.hits[1]) * 8 + g.banks);
        if (shot != b.shot) { b.shot = shot; b.err = (int16_t)((int32_t)(rnd(b) % 201) - 100); }
        int32_t err = b.err * (300 - sk) / 300;               // mm
        bool mine = py < L / 2 + PR;
        bool coming = pvy < -3 * 256;
        if (mine && !(coming && py > my + 40 && sp > 14 * 256)) {
            // the puck is ours to play: line up behind it and go
            if (b.mode == DEFEND) {
                // pick the shot: straight at the goal, or a bank off a side wall
                uint32_t r = rnd(b) & 255;
                if (r < (uint32_t)b.nerve / 3) b.aimX = -W / 2 + (int32_t)(rnd(b) % 160);
                else if (r < (uint32_t)b.nerve * 2 / 3) b.aimX = W + W / 2 - (int32_t)(rnd(b) % 160);
                else if ((rnd(b) & 255) < (uint32_t)sk) {
                    // the side of the mouth the other mallet leaves open
                    b.aimX = (g.mallet[1 - who].x >> 8) < W / 2 ? G1 - 40 : G0 + 40;
                } else b.aimX = W / 2 + (int32_t)(rnd(b) % 140) - 70;
                b.mode = ATTACK;
            }
            int32_t ax = b.aimX - px, ay = L + 200 - py;
            int32_t al = fix::hypot(ax, ay);
            if (al < 1) al = 1;
            int32_t ux = ax * 1024 / al, uy = ay * 1024 / al;  // Q10 unit toward the target
            // behind the puck on the shot's line
            int32_t back = PR + MR + 40;
            int32_t bx = px - ux * back / 1024, by = py - uy * back / 1024;
            int32_t rx = mx - px, ry = my - py;
            int32_t along = (rx * ux + ry * uy) / 1024;        // < 0: behind the puck
            int32_t side = (rx * uy - ry * ux) / 1024;
            if (g.frozen) {
                // the serve: wait behind it
                b.tx = bx; b.ty = by;
            } else if (along < -(PR + MR) / 2 && iabs(side) < 40 + (sk >> 3)) {
                b.mode = CHARGE;
                b.tx = px + ux * 160 / 1024 + err / 4;
                b.ty = py + uy * 160 / 1024;
            } else {
                b.mode = ATTACK;
                if (along > -20) {
                    // on the wrong side: go round it
                    int32_t s = side >= 0 ? 1 : -1;
                    b.tx = px + s * (PR + MR + 50);
                    b.ty = py - (PR + MR);
                    if (b.tx < MR || b.tx > W - MR) { b.tx = px - s * (PR + MR + 50); }
                } else {
                    b.tx = bx + err / 3;
                    b.ty = by;
                }
            }
        } else {
            b.mode = DEFEND;
            // guard the mouth; meet a puck coming in where it will cross our line
            int32_t line = 150 + (sk >> 2);
            int32_t gx = W / 2 + (px - W / 2) * 2 / 5;
            if (coming) {
                // the misread is of the angle: a straight shot reads true, a
                // slanted one or a bank off a wall lands off the guess; a
                // hard shot adds a little more
                gx = predictX(px, py, pvx + pvx * err / 96, pvy, line);
                err = err * (8 * 256 + sp) / (24 * 256);
            }
            gx = clamp(gx + err, G0 - 40, G1 + 40);
            b.tx = gx;
            b.ty = line;
        }
    }
    // steer toward the target: a spring with damping, the stick capped by skill
    int32_t ex = b.tx - mx, ey = b.ty - my;
    int32_t gain = b.mode == CHARGE ? 5 : 3;
    int32_t sx = ex * gain - (mvx >> 8) * 6;
    int32_t sy = ey * gain - (mvy >> 8) * 6;
    int32_t cap = 70 + sk * 57 / 255;
    int32_t sl = fix::hypot(sx, sy);
    if (sl > cap) { sx = sx * cap / sl; sy = sy * cap / sl; }
    if (iabs(ex) < 6 && iabs(mvx) < 256) sx = 0;
    if (iabs(ey) < 6 && iabs(mvy) < 256) sy = 0;
    pad.ax = (int8_t)sx;
    pad.ay = (int8_t)(who ? -sy : sy);
    // the smash: close, behind it, and the nerve for it
    if (b.mode == CHARGE && !g.cool[who] && !g.frozen) {
        int32_t d = fix::hypot(px - mx, py - my);
        if (d < 150 + (b.power >> 2) && py > my && (rnd(b) & 255) < (uint32_t)(b.power / 2 + sk / 3)) pad.lunge = true;
    }
    return pad;
}

}  // namespace hockey
