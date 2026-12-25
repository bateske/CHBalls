// BLDodge: the rules and the team AI (Dodge.h).
#pragma GCC optimize("Os", "no-jump-tables", "no-tree-forwprop", "no-tree-dominator-opts", "no-move-loop-invariants", "no-tree-loop-im", "no-caller-saves", "no-tree-tail-merge", "no-tree-sra")  // measured: 400 B smaller than plain Os
#include "Dodge.h"
#include <string.h>
#include "src/kit/Fix.h"

namespace dodge {

static const int32_t EDGE = 150;            // inner players keep this far inside the lines
static const int32_t REACH = 330;           // a loose ball this near the feet is picked up
static const int32_t AGRAV = 88;            // Q4 mm/tick^2: a 1.1 m jump, 40 ticks in the air
static const int32_t JUMP_V = 1760;
static const int32_t BGRAV = 96;            // the ball's
static const uint8_t READY_T = 70, DONE_T = 170;

// The characters. walk / run: mm per tick; def: the original's defence
// multiplier (16 takes a ball's power as damage, lower takes less).
struct Kind { uint8_t hp, pow, walk, run, def, ground, air; };
static const Kind KINDS[] = {
    {28, 8, 30, 54, 16, S_BLAST, S_METEOR},     // yours: the captain
    {24, 7, 34, 60, 16, S_ZIGZAG, S_BLAST},     //   the quick one
    {34, 8, 26, 48, 11, S_WAVE, S_UPPER},       //   the big one
    {26, 7, 30, 54, 16, S_BLAST, S_METEOR},     // the rival's two mates
    {26, 7, 30, 54, 16, S_WAVE, S_ZIGZAG},
    {28, 8, 32, 56, 13, S_BURST, S_ZIGZAG},     // the rivals (rivals::Id): VEX, precise
    {28, 9, 28, 52, 16, S_BLAST, S_UPPER},      //   BLAZE, all power
    {28, 8, 30, 54, 16, S_METEOR, S_WAVE},      //   CHIP, the lob
    {26, 8, 36, 62, 16, S_ZIGZAG, S_BURST},     //   LIAM, fast hands
    {28, 7, 28, 50, 11, S_WAVE, S_METEOR},      //   NANA, soft touch
    {30, 9, 30, 56, 16, S_UPPER, S_BLAST},      //   CHAZ, throws hard
};
// Per shot: power (ordinary shots: added to the thrower's), speed in mm per
// tick, and where it is aimed, cm above the target's feet (the ball's middle).
static const uint8_t SPOW[SHOTS] = {0, 0, 2, 3, 16, 15, 13, 13, 14, 15};
static const uint8_t SPEED[SHOTS] = {70, 88, 104, 96, 175, 90, 115, 120, 82, 140};
static const uint8_t AIMZ[SHOTS] = {80, 90, 90, 35, 85, 30, 70, 90, 90, 40};
// The power windows, by level: a run's age at the release (ticks), and how
// near the top of a running jump (|vz|, Q4).
static const uint8_t WIN0[3] = {14, 20, 24}, WIN1[3] = {46, 38, 34};
static const int16_t APEXV[3] = {44 * 16, 34 * 16, 26 * 16};

enum Plan : uint8_t { P_NONE, P_QUICK, P_RUN, P_JUMP, P_PASS };
enum Dfn : uint8_t { D_NONE, D_CATCH, D_DUCK };

// What an actor is told this tick, by the human's pad or the AI.
struct In { int8_t dx, dy, run, to; uint8_t k; };
enum : uint8_t { K_B = 1, K_A = 2, K_HOLD = 4, K_JUMP = 8 };

// ------------------------------------------------------------------ helpers

static uint32_t rnd(Game &g) {
    g.seed = g.seed * 1103515245u + 12345u;
    return (g.seed >> 8) & 0xFFFF;
}
__attribute__((noinline)) static int32_t rr(Game &g, int32_t n) { return n > 0 ? (int32_t)(rnd(g) % (uint32_t)n) : 0; }
__attribute__((noinline)) static int32_t rs(Game &g, int32_t n) { return rr(g, 2 * n + 1) - n; }
static int8_t sgn(int32_t v, int32_t dead) { return v > dead ? 1 : v < -dead ? -1 : 0; }
static int32_t bx(const Ball &b) { return b.x >> 4; }
static int32_t by(const Ball &b) { return b.y >> 4; }

// Something happened at an actor's or the ball's spot (z: Q4, how high).
static void emit(Game &g, uint8_t type, uint8_t p, uint8_t v, uint8_t f, const Spot &at, int32_t z) {
    if (g.nev >= MAX_EV) return;
    Event &e = g.ev[g.nev++];
    e.type = type; e.p = p; e.v = v; e.f = f;
    e.x = (int16_t)(at.x >> 4); e.y = (int16_t)(at.y >> 4); e.z = (int16_t)(z >> 4);
}

uint8_t alive(const Game &g, uint8_t team) {
    uint8_t n = 0;
    for (uint8_t k = 0; k < 3; k++) n += g.a[team * 6 + k].hp > 0;
    return n;
}

__attribute__((noinline)) uint8_t maxHp(const Game &g, uint8_t i) {
    return (uint8_t)(KINDS[g.a[i].kind].hp + (i < 6 ? 0 : g.cfg.level * 2));
}

// The rectangle actor i keeps to, mm: inner players their half, the
// outfielders the strip past their line round the other half.
static void zone(uint8_t i, int32_t &x0, int32_t &x1, int32_t &y0, int32_t &y1) {
    uint8_t k = i % 6;
    bool left = (i < 6) == (k < 3);
    x0 = left ? EDGE : MID + EDGE;
    x1 = left ? MID - EDGE : W - EDGE;
    y0 = EDGE; y1 = H - EDGE;
    if (k < 3) return;
    if (left) x0 = -GYM + 250; else x1 = W + GYM - 250;
    if (k == 3) { y0 = H + 200; y1 = H + GYM - 250; }
    else if (k == 4) { y0 = -GYM + 250; y1 = -200; }
    else {
        if (left) x1 = -200; else x0 = W + 200;
        y0 = -GYM + 250; y1 = H + GYM - 250;
    }
}

static bool outside(uint8_t i, const Actor &m) {
    int32_t x0, x1, y0, y1;
    zone(i, x0, x1, y0, y1);
    int32_t x = ax(m), y = ay(m);
    return x < x0 - 60 || x > x1 + 60 || y < y0 - 60 || y > y1 + 60;
}

// How far actor i would be from the ball at its zone's nearest point (the AI's
// "can I get it"), and that point.
static int32_t reachOf(const Game &g, uint8_t i, int32_t &px, int32_t &py) {
    int32_t x0, x1, y0, y1;
    zone(i, x0, x1, y0, y1);
    px = fix::clamp(bx(g.b), x0, x1);
    py = fix::clamp(by(g.b), y0, y1);
    return fix::hypot(bx(g.b) - px, by(g.b) - py);
}

static int32_t cheb(const Actor &a, const Actor &b) {
    int32_t dx = fix::iabs(ax(a) - ax(b)), dy = fix::iabs(ay(a) - ay(b));
    return dx > dy ? dx : dy;
}

// ------------------------------------------------------------------ queries

int8_t aimTarget(const Game &g, uint8_t i, int8_t dy) {
    const Actor &m = g.a[i];
    uint8_t o = i < 6 ? 6 : 0;
    int8_t best = -1;
    int32_t bestS = 0x7FFFFFFF;
    for (uint8_t j = o; j < o + 3; j++) {
        const Actor &q = g.a[j];
        if (!q.hp) continue;
        int32_t s = cheb(m, q);
        if (dy) {
            int32_t side = (ay(q) - ay(m)) * dy;
            s = side > 0 ? s - side : s + 8000;
        }
        if (s < bestS) { bestS = s; best = (int8_t)j; }
    }
    return best;
}

int32_t threat(const Game &g, uint8_t i) {
    const Ball &B = g.b;
    const Actor &m = g.a[i];
    if (B.state != FLIGHT || B.team == i / 6 || !inner(i)) return -1;
    int32_t vx = B.vx, vy = B.vy;
    int32_t sp = fix::hypot(vx, vy);
    if (sp < 160) return B.to == (int8_t)i ? 40 : -1;      // a pause or a dive: its target waits
    int32_t dx = ax(m) - bx(B), dy = ay(m) - by(B);
    int32_t along = (dx * vx + dy * vy) / sp;
    if (along < -(BR + BODY_R) / 2) return -1;
    int32_t perp = fix::iabs(dx * vy - dy * vx) / sp;
    int32_t r = BR + BODY_R;
    if (perp > r + 60) return -1;
    int32_t pc = perp < r - 60 ? perp : r - 60;
    int32_t t = ((along - (int32_t)fix::isqrt((uint32_t)(r * r - pc * pc))) * 16) / sp;
    return t < 0 ? 0 : t;
}

__attribute__((noinline)) uint8_t catchWindow(const Game &g, uint8_t team) {
    return (uint8_t)((g.b.shot >= S_BLAST ? 5 : 8) + (!team && !g.cfg.level ? 3 : 0));
}

bool facing(const Game &g, uint8_t i) {
    const Actor &m = g.a[i];
    int32_t dx = bx(g.b) - ax(m), dy = by(g.b) - ay(m);
    // the ball within 112 degrees of where it looks (the original's 0x50)
    return dx * m.face * 8 >= -3 * fix::hypot(dx, dy);
}

// The special a throw begun `ahead` ticks before its release would be.
static uint8_t qualify(const Game &g, uint8_t i, int32_t ahead) {
    const Actor &m = g.a[i];
    const Kind &K = KINDS[m.kind];
    uint8_t lv = g.cfg.level;
    if (m.air == 2) return fix::iabs(m.vz - AGRAV * ahead) <= APEXV[lv] ? K.air : 0;
    if (m.air || !m.runAge) return 0;
    int32_t a = m.runAge + ahead;
    return a >= WIN0[lv] && a <= WIN1[lv] ? K.ground : 0;
}

uint8_t powerShot(const Game &g, uint8_t i) { return qualify(g, i, RELEASE); }

void shift(Game &g, uint8_t i, int32_t dx) { g.a[i].x += dx * 16; }

// ------------------------------------------------------------------ the ball

__attribute__((noinline)) static void take(Game &g, uint8_t i) {
    Ball &B = g.b;
    B.state = HELD;
    B.holder = (int8_t)i;
    B.vx = B.vy = B.vz = 0;
    g.a[i].plan = P_NONE;
}

// Head the ball for actor t at `speed` mm/tick, aimed `aimz` cm up its body.
static void aimAt(Game &g, int8_t t, int32_t speed, int32_t aimz) {
    Ball &B = g.b;
    const Actor &T = g.a[t];
    int32_t dx = ax(T) - bx(B), dy = ay(T) - by(B), dz = az(T) + aimz * 10 - BR - (B.z >> 4);
    int32_t d = fix::hypot(dx, dy) + 1, d3 = fix::hypot(d, dz);
    B.hx = (int16_t)(dx * 256 / d);
    B.hy = (int16_t)(dy * 256 / d);
    B.vx = (int16_t)(dx * speed * 16 / d3);
    B.vy = (int16_t)(dy * speed * 16 / d3);
    B.vz = (int16_t)(dz * speed * 16 / d3);
}

__attribute__((noinline)) static void launch(Game &g, uint8_t i, uint8_t state) {
    Ball &B = g.b;
    Actor &m = g.a[i];
    B.state = state;
    B.from = (int8_t)i;
    B.team = (uint8_t)(i / 6);
    B.t = B.ph = B.hits = 0;
    if (!++B.id) B.id = 1;
    B.x = m.x + m.face * 180 * 16;
    B.y = m.y;
    B.z = m.z + (850 - BR) * 16;
}

static void release(Game &g, uint8_t i) {
    Actor &m = g.a[i];
    Ball &B = g.b;
    if (B.state != HELD || B.holder != (int8_t)i) return;
    int8_t t = m.aim;
    if (t < 0 || t / 6 == i / 6 || !g.a[t].hp) t = aimTarget(g, i, 0);
    if (t < 0) return;
    const Kind &K = KINDS[m.kind];
    uint8_t s = qualify(g, i, 0);
    if (!s) s = m.air ? S_JUMP : m.runAge ? S_RUN : S_NORMAL;
    m.face = ax(g.a[t]) >= ax(m) ? 1 : -1;
    launch(g, i, FLIGHT);
    B.to = t;
    B.shot = s;
    B.power = (uint8_t)(s >= S_BLAST ? SPOW[s] : K.pow + SPOW[s]);
    aimAt(g, t, SPEED[s], AIMZ[s]);
    B.ph = s <= S_JUMP && i == g.sel && !g.cpu[0];     // the human's: aftertouch
    if (s == S_METEOR) {
        // a lob that turns over high on the way (at most 2 m up), then dives
        int32_t d = fix::hypot(ax(g.a[t]) - bx(B), ay(g.a[t]) - by(B));
        B.vz = (int16_t)(BGRAV * fix::clamp(d / SPEED[s], 8, 26));
    }
    m.runAge = 0;
    g.passes = 0;
    g.throws[B.team]++;
    emit(g, E_THROW, i, s, 0, B, B.z);
}

// The teammate a pass in direction (dx, dy) goes to (none held: the one
// nearest the man to beat).
static int8_t passTo(const Game &g, uint8_t i, int8_t dx, int8_t dy) {
    const Actor &m = g.a[i];
    int8_t t = aimTarget(g, i, 0), best = -1;
    int32_t bestS = -0x7FFFFFFF;
    for (uint8_t j = i / 6 * 6; j < i / 6 * 6 + 6; j++) {
        const Actor &q = g.a[j];
        if (j == i || q.act >= FLY || (inner(j) && !q.hp)) continue;
        int32_t ex = ax(q) - ax(m), ey = ay(q) - ay(m), s;
        if (dx || dy) s = (ex * dx + ey * dy) * 256 / (fix::hypot(ex, ey) + 1);
        else s = t >= 0 ? -cheb(q, g.a[t]) : 0;
        if (s > bestS) { bestS = s; best = (int8_t)j; }
    }
    return best;
}

static void lob(Game &g, uint8_t i) {
    Actor &m = g.a[i];
    Ball &B = g.b;
    if (B.state != HELD || B.holder != (int8_t)i) return;
    int8_t r = m.mate;
    if (r < 0 || r / 6 != i / 6 || r == (int8_t)i || g.a[r].act >= FLY) r = passTo(g, i, 0, 0);
    if (r < 0) return;
    launch(g, i, LOB);
    B.to = r;
    B.shot = S_PASS;
    B.power = 0;
    const Actor &R = g.a[r];
    int32_t dx = ax(R) - bx(B), dy = ay(R) - by(B);
    int32_t T = fix::clamp(fix::hypot(dx, dy) / SPEED[S_PASS], 12, 40);
    B.vx = (int16_t)(dx * 16 / T);
    B.vy = (int16_t)(dy * 16 / T);
    B.vz = (int16_t)((az(R) + 800 - BR - (B.z >> 4)) * 16 / T + BGRAV * T / 2);
    g.passes++;
    emit(g, E_PASS, i, (uint8_t)r, 0, B, B.z);
}

static void fly(Game &g, const Pad &pad) {
    Ball &B = g.b;
    if (B.state == HELD) {
        const Actor &m = g.a[B.holder];
        B.x = m.x + m.face * 150 * 16;
        B.y = m.y;
        B.z = m.z + 500 * 16;
        return;
    }
    if (B.t < 255) B.t++;
    bool grav = B.state != FLIGHT;
    if (B.state == FLIGHT) {
        int32_t sp = SPEED[B.shot];
        switch (B.shot) {
        case S_METEOR:
            if (!B.ph) {
                grav = true;
                if (B.vz <= 0) { B.ph = 1; aimAt(g, B.to, 165, 20); }
            }
            break;
        case S_WAVE:        // up and down through the duck height and the head
            B.vz = (int16_t)((fix::cos16((uint16_t)(B.t * 3000)) * 1600) >> 14);
            break;
        case S_ZIGZAG: {    // side to side across its heading
            int32_t side = ((B.t + 4) / 9) & 1 ? 1 : -1;
            B.vx = (int16_t)((B.hx * sp - B.hy * side * sp * 5 / 8) / 16);
            B.vy = (int16_t)((B.hy * sp + B.hx * side * sp * 5 / 8) / 16);
            break;
        }
        case S_BURST:       // stops dead, takes aim again, and goes
            if (B.t == 14) B.vx = B.vy = B.vz = 0;
            if (B.t == 26) aimAt(g, B.to, 200, AIMZ[S_BURST]);
            break;
        case S_NORMAL: case S_RUN: case S_JUMP:
            // the thrower's aftertouch, up or down the court
            if (B.ph && B.t < 24) B.y += pad.dy * 7 * 16;
            break;
        }
    }
    B.x += B.vx; B.y += B.vy; B.z += B.vz;
    if (grav) B.vz -= BGRAV;
    if (B.z <= 0) {
        B.z = 0;
        if (B.state != LOOSE) { B.state = LOOSE; B.vx /= 2; B.vy /= 2; }
        if (B.vz < -48) {
            emit(g, E_BOUNCE, B.from, (uint8_t)(-B.vz >> 4), 0, B, 0);
            B.vz = (int16_t)(-B.vz / 2);
        } else {
            B.vz = 0;
            B.vx -= B.vx / 16;
            B.vy -= B.vy / 16;
        }
    }
    // the gym walls
    int32_t lo = (-GYM + BR) * 16, hx = (W + GYM - BR) * 16, hy = (H + GYM - BR) * 16;
    bool wall = false;
    if (B.x < lo || B.x > hx) { B.x = fix::clamp(B.x, lo, hx); B.vx = (int16_t)(-B.vx / 4); wall = true; }
    if (B.y < lo || B.y > hy) { B.y = fix::clamp(B.y, lo, hy); B.vy = (int16_t)(-B.vy / 4); wall = true; }
    if (wall && B.state != LOOSE) {
        B.state = LOOSE;
        emit(g, E_WALL, B.from, 0, 0, B, B.z);
    }
}

static bool touching(const Game &g, uint8_t i) {
    const Ball &B = g.b;
    const Actor &m = g.a[i];
    int32_t dx = bx(B) - ax(m), dy = by(B) - ay(m), r = BR + BODY_R;
    if (fix::iabs(dx) > r || fix::iabs(dy) > r || dx * dx + dy * dy > r * r) return false;
    int32_t z = B.z >> 4, f = az(m);
    return z < f + (m.act == DUCK ? DUCK_H : BODY_H) && z + 2 * BR > f;
}

// The ball pops off a body and is anybody's.
__attribute__((noinline)) static void popOff(Ball &B, int32_t up) {
    B.vx = (int16_t)(-B.vx / 4);
    B.vy = (int16_t)(-B.vy / 4);
    B.vz = (int16_t)up;
    B.state = LOOSE;
}

static void hit(Game &g, uint8_t i) {
    Actor &m = g.a[i];
    Ball &B = g.b;
    uint8_t p = B.power;
    // the original's arithmetic: power x defence / 16, rounded up, at least 1
    uint8_t dmg = (uint8_t)((p * KINDS[m.kind].def + 15) / 16);
    if (!dmg) dmg = 1;
    m.hp = m.hp > dmg ? (uint8_t)(m.hp - dmg) : 0;
    B.power = p > 2 ? (uint8_t)(p - 2) : 0;
    int8_t dir = B.vx >= 0 ? 1 : -1;
    bool big = p >= 13 || !m.hp;
    m.t = 0; m.runAge = 0; m.air = 0;
    m.face = (int8_t)-dir;
    if (big) {
        // sent flying; a special that knocks somebody out sends them a long way
        int32_t kick = 14 + p * 2 + (!m.hp && B.shot >= S_BLAST ? 40 : 0);
        m.act = FLY;
        m.vx = (int16_t)(dir * kick * 16);
        m.vy = (int16_t)(B.vy / 4);
        m.vz = (int16_t)((40 + p * 3) * 16);
        if (B.shot == S_UPPER) { m.vx /= 4; m.vz = 170 * 16; }
    } else {
        m.act = HURT;
        m.vx = (int16_t)(dir * 22 * 16);
        m.vy = 0;
    }
    g.hits[B.team]++;
    uint8_t f = (big ? 1 : 0) | (m.hp ? 0 : 2) | (B.shot >= S_BLAST ? 4 : 0) | (alive(g, i / 6) ? 0 : 8);
    emit(g, E_HIT, i, dmg, f, m, B.z);
}

static void contacts(Game &g) {
    Ball &B = g.b;
    if (B.state != FLIGHT && B.state != LOB) return;
    for (uint8_t i = 0; i < N; i++) {
        Actor &m = g.a[i];
        if (i == (uint8_t)B.from || m.touched == B.id || m.act >= FLY || !touching(g, i)) continue;
        uint8_t team = i / 6;
        if (team == B.team) {
            // a pass reaches its receiver; a throw that got past everybody
            // is taken by the far side of the team (it passes through the near)
            if ((B.state == LOB ? i == (uint8_t)B.to : B.t > 8 && !(inner(i) && inner(B.from))) && m.act != HURT) {
                take(g, i);
                m.act = CAUGHT; m.t = 0;
                emit(g, E_RECV, i, 0, 0, m, B.z);
                return;
            }
            continue;
        }
        m.touched = B.id;
        if (m.act == CATCH && m.t <= catchWindow(g, team) && facing(g, i)) {
            // caught: possession turns round at the contact
            emit(g, E_CATCH, i, B.shot, B.state == LOB, m, B.z);
            take(g, i);
            m.act = CAUGHT; m.t = 0;
            g.catches[team]++;
            return;
        }
        if (B.state == LOB || !inner(i)) {
            // a pass blocked, or an outfielder (no hit points) in the way
            popOff(B, 30 * 16);
            if (!inner(i)) { m.act = HURT; m.t = 6; }
            return;
        }
        uint8_t shot = B.shot;
        hit(g, i);
        // the blast goes on through (each body takes 2 off it), the rest pop up
        if (shot != S_BLAST || ++B.hits >= 3) {
            popOff(B, (shot == S_UPPER ? 130 : 60) * 16);
            return;
        }
    }
}

static void pickups(Game &g) {
    Ball &B = g.b;
    if (B.state != LOOSE || B.z > 450 * 16) return;
    int8_t best = -1;
    int32_t bestD = REACH;
    for (uint8_t i = 0; i < N; i++) {
        const Actor &m = g.a[i];
        if (m.act > DUCK || m.act == JUMP || m.z || outside(i, m)) continue;
        int32_t d = fix::hypot(bx(B) - ax(m), by(B) - ay(m));
        if (d < bestD) { bestD = d; best = (int8_t)i; }
    }
    if (best < 0) return;
    take(g, (uint8_t)best);
    emit(g, E_PICK, (uint8_t)best, 0, 0, B, 0);
}

// ------------------------------------------------------------------ actions

static void control(Game &g, uint8_t i, const In &in) {
    Actor &m = g.a[i];
    const Kind &K = KINDS[m.kind];
    bool holds = g.b.state == HELD && g.b.holder == (int8_t)i;
    bool ground = !m.z && m.vz <= 0;
    uint8_t a = m.act;
    if (a >= LAND || (ground && outside(i, m))) return;      // walking back to its place
    if (in.to >= 0 && !(in.k & K_A)) m.aim = in.to;
    // A + B jumps, from the ground; the chord may cancel a start-up it caught
    if ((in.k & K_JUMP) && ground && (a <= RUN || a >= CAUGHT || m.t <= 3)) {
        m.air = a == RUN || m.runAge ? 2 : 1;
        m.act = JUMP; m.t = 0;
        m.vz = JUMP_V;
        if (m.air == 1) { m.vx = (int16_t)(in.dx * K.walk * 16); m.vy = (int16_t)(in.dy * K.walk * 16); }
        return;
    }
    bool free = a <= JUMP || a == CAUGHT;
    if ((in.k & K_B) && holds && free) { m.act = THROW; m.t = 0; return; }
    if ((in.k & K_B) && !holds && (a <= JUMP || a == DUCK) && !m.cool) {
        m.act = CATCH; m.t = 0; m.cool = 26;
        return;
    }
    if ((in.k & K_A) && holds && free) {
        m.act = PASS; m.t = 0;
        m.mate = in.to >= 0 ? in.to : passTo(g, i, in.dx, in.dy);
        return;
    }
    if ((in.k & K_A) && !holds && ground && a <= RUN) { m.act = DUCK; m.t = 0; m.runAge = 0; return; }
    if (a == DUCK) {
        if (!(in.k & K_HOLD) && m.t > 6) m.act = STAND;
        return;
    }
    if (a == RUN) {
        m.vy = (int16_t)(in.dy * 14 * 16);           // the run steers up and down the court
        if (in.dx == -m.run) { m.act = STAND; m.runAge = 0; }
        return;
    }
    if (a != STAND && a != CAUGHT) return;
    if (in.run && i % 6 != 5 && a == STAND) {
        m.act = RUN; m.t = 0; m.run = in.run; m.face = in.run; m.runAge = 1;
        m.vx = (int16_t)(in.run * K.run * 16);
        return;
    }
    int32_t s = a == CAUGHT ? 0 : K.walk * 16;
    if (in.dx && in.dy) s = s * 181 / 256;
    m.vx = (int16_t)(in.dx * s);
    m.vy = (int16_t)(in.dy * s);
    if (in.dx || in.dy) m.idle = 0;
    else if (m.idle < 255) m.idle++;
    // look where it matters: at the man it throws at, else (standing) the ball
    int32_t look = holds && m.aim >= 0 ? ax(g.a[m.aim]) : bx(g.b);
    if (in.dx) m.face = in.dx;
    else if ((holds || m.idle > 12) && look != ax(m)) m.face = look > ax(m) ? 1 : -1;
}

// The physics of one actor: its acts running out, its run, jump and flight.
static void move(Game &g, uint8_t i) {
    Actor &m = g.a[i];
    if (m.t < 255) m.t++;
    if (m.cool) m.cool--;
    bool air = m.z > 0 || m.vz > 0;
    if (m.runAge && m.runAge < 255 && (m.act == RUN || m.act == THROW || air)) m.runAge++;
    // friction for a body nobody is driving
    if (!air && m.act != STAND && m.act != RUN && !(m.act == THROW && m.runAge)) {
        m.vx -= m.vx / 6;
        m.vy -= m.vy / 6;
    }
    bool out = !air && m.act < FLY && outside(i, m);
    int32_t x0, x1, y0, y1;
    zone(i, x0, x1, y0, y1);
    if (out) {
        // landed past its line (a jump over the middle, a blast): back it walks
        m.vx = (int16_t)(sgn(fix::clamp(ax(m), x0, x1) - ax(m), 0) * 36 * 16);
        m.vy = (int16_t)(sgn(fix::clamp(ay(m), y0, y1) - ay(m), 0) * 36 * 16);
        m.face = m.vx > 0 ? 1 : m.vx < 0 ? -1 : m.face;
        if (m.act > STAND) m.act = STAND;
    }
    m.x += m.vx;
    m.y += m.vy;
    if (air) {
        m.z += m.vz;
        m.vz -= AGRAV;
        if (m.z <= 0) {
            m.z = 0;
            if (m.act == FLY && m.vz < -50 * 16) {
                // a body comes down hard: it bounces once
                emit(g, E_THUD, i, (uint8_t)(-m.vz >> 5), 0, m, 0);
                m.vz = (int16_t)(-m.vz / 3);
            } else {
                if (m.act == FLY) { m.act = DOWN; m.t = 0; emit(g, E_THUD, i, 0, 0, m, 0); }
                else {
                    if (m.act == JUMP) { m.act = LAND; m.t = 0; }
                    m.vx = m.vy = 0;
                }
                m.vz = 0;
                m.air = 0;
                m.runAge = 0;
            }
        }
    } else if (!out && m.act < FLY) {
        int32_t x = fix::clamp(ax(m), x0, x1), y = fix::clamp(ay(m), y0, y1);
        if (x != ax(m) && m.act == RUN) { m.act = STAND; m.runAge = 0; }   // the run brakes at the line
        if (x != ax(m)) m.x = x * 16;
        if (y != ay(m)) m.y = y * 16;
    }
    m.x = fix::clamp(m.x, (-GYM + 120) * 16, (W + GYM - 120) * 16);
    m.y = fix::clamp(m.y, (-GYM + 120) * 16, (H + GYM - 120) * 16);
    // the acts run out (after the move: a release sees this tick's run age and rise)
    bool settle = false;
    switch (m.act) {
    case THROW: if (m.t == RELEASE) release(g, i); settle = m.t > RELEASE + 8; break;
    case PASS: if (m.t == 5) lob(g, i); settle = m.t > 12; break;
    case CATCH: settle = m.t > 18; break;
    case CAUGHT: settle = m.t > 10; break;
    case LAND: settle = m.t > 6; break;
    case HURT: settle = m.t > 16; break;
    case DOWN:
        if (m.t > 44) { m.act = m.hp || !inner(i) ? STAND : KO; m.t = 0; }
        break;
    }
    if (settle) { m.act = m.z ? JUMP : STAND; m.runAge = 0; }
}

// ------------------------------------------------------------------ the human

static In humanIn(Game &g, const Pad &pad) {
    In in = {pad.dx, pad.dy, 0, -1, 0};
    uint8_t now = (uint8_t)g.t;
    // a double tap left or right runs
    if (pad.dx && pad.dx != g.pdx) {
        if (pad.dx == g.tapDir && (uint8_t)(now - g.tapT) < 15) in.run = pad.dx;
        g.tapDir = pad.dx;
        g.tapT = now;
    }
    g.pdx = pad.dx;
    // A and B within three ticks of each other jump
    if (g.aAge < 255) g.aAge++;
    if (g.bAge < 255) g.bAge++;
    bool chord = (pad.aDown && (pad.bDown || g.bAge <= 3)) || (pad.bDown && g.aAge <= 3);
    if (pad.aDown) g.aAge = 0;
    if (pad.bDown) g.bAge = 0;
    if (chord) { in.k = K_JUMP; g.aAge = g.bAge = 255; }
    else in.k = (pad.bDown ? K_B : 0) | (pad.aDown ? K_A : 0);
    if (pad.a) in.k |= K_HOLD;
    if (!(in.k & K_A) && g.b.state == HELD && g.b.holder == (int8_t)g.sel) in.to = aimTarget(g, g.sel, pad.dy);
    return in;
}

// Control follows the play: the holder, a pass's receiver, the inner player
// an enemy throw is coming at (or the enemy holder is aiming at), else the
// one nearest a loose ball.
static void select(Game &g) {
    const Ball &B = g.b;
    if (g.selT < 255) g.selT++;
    int8_t want = -1;
    if (B.state == HELD) want = B.holder < 6 ? B.holder : g.a[B.holder].aim;
    else if (B.state == LOB) want = B.team ? -1 : B.to;
    else if (B.state == FLIGHT && B.team) {
        int32_t soon = 0x7FFF;
        for (uint8_t i = 0; i < 3; i++) {
            int32_t t = threat(g, i);
            if (t >= 0 && t < soon) { soon = t; want = (int8_t)i; }
        }
    } else if (B.state == LOOSE) {
        int32_t best = 0x7FFFFFFF;
        for (uint8_t i = 0; i < 3; i++) {
            int32_t d = fix::hypot(bx(B) - ax(g.a[i]), by(B) - ay(g.a[i]));
            if (g.a[i].act < FLY && d < best) { best = d; want = (int8_t)i; }
        }
    }
    const Actor &s = g.a[g.sel];
    bool stuck = s.act >= FLY || (g.sel < 3 ? !s.hp : !(B.state == HELD && B.holder == (int8_t)g.sel));
    if (want < 0 || want > 5 || g.a[want].act >= FLY || (want < 3 && !g.a[want].hp)) {
        if (!stuck) return;
        for (uint8_t i = 0; i < 3; i++) if (g.a[i].hp && g.a[i].act < FLY) want = (int8_t)i;
        if (want < 0 || want > 5) return;
    }
    bool must = stuck || (B.state == HELD && B.holder == want);
    if (want != (int8_t)g.sel && (must || (g.selT > 10 && s.act <= RUN))) {
        g.sel = (uint8_t)want;
        g.selT = 0;
    }
}

// ------------------------------------------------------------------ the AI

static void walkTo(In &in, const Actor &m, int32_t x, int32_t y) {
    in.dx = sgn(x - ax(m), 50);
    in.dy = sgn(y - ay(m), 50);
}

static void newPlan(Game &g, uint8_t i) {
    Actor &m = g.a[i];
    uint8_t team = i / 6, k = i % 6;
    const Config &c = g.cfg;
    m.aim = aimTarget(g, i, 0);
    if (rr(g, 256) < 60) {
        uint8_t o = team ? 0 : 6, r = (uint8_t)rr(g, 3);
        for (uint8_t j = 0; j < 3; j++) if (g.a[o + (r + j) % 3].hp) { m.aim = (int8_t)(o + (r + j) % 3); break; }
    }
    if (m.aim < 0) return;
    const Actor &T = g.a[m.aim];
    int32_t pw = team ? c.power : 150, pp = g.passes < 3 ? (team ? c.nerve / 4 : 40) + 25 : 0;
    int32_t r = rr(g, 256);
    m.err = (int8_t)rs(g, (300 - m.sk) / 28);
    m.aiT = (uint8_t)(12 + rr(g, 24) + (255 - (team ? c.nerve : 140)) / 10);
    m.gx = (int16_t)ax(m);
    m.gy = (int16_t)(k == 3 || k == 4 ? ay(m) : fix::clamp(ay(T) + rs(g, 500), EDGE, H - EDGE));
    if (r < pp) {
        m.plan = P_PASS;
        // to the outfielder with the best look at the target, now and then anyone
        int8_t best = -1;
        int32_t bestD = 0x7FFFFFFF;
        for (uint8_t j = team * 6; j < team * 6 + 6; j++) {
            if (j == i || (inner(j) && !g.a[j].hp) || g.a[j].act >= FLY) continue;
            int32_t d = cheb(g.a[j], T) + (inner(j) ? 1500 : 0) + rr(g, 1800);
            if (d < bestD) { bestD = d; best = (int8_t)j; }
        }
        m.mate = best;
        if (best < 0) m.plan = P_QUICK;
        return;
    }
    if (k >= 3) { m.plan = r < pp + 80 ? P_JUMP : P_QUICK; return; }
    r -= pp;
    m.plan = r < pw / 2 ? P_RUN : r < pw * 3 / 4 ? P_JUMP : P_QUICK;
    int32_t back = m.plan == P_QUICK ? 600 + rr(g, 900) : MID - 450 - rr(g, 300);
    m.gx = (int16_t)(team ? MID + back : MID - back);
    // a run-up: time to walk back first
    if (m.plan != P_QUICK) m.aiT = (uint8_t)fix::clamp(m.aiT + fix::iabs(m.gx - ax(m)) / KINDS[m.kind].walk, 0, 250);
}

static void attack(Game &g, uint8_t i, In &in) {
    Actor &m = g.a[i];
    if (!m.plan) newPlan(g, i);
    if (m.aim < 0 || !g.a[m.aim].hp) m.aim = aimTarget(g, i, 0);
    if (m.aim < 0) return;
    const Actor &T = g.a[m.aim];
    in.to = m.aim;
    if (m.plan == P_PASS) {
        if (m.aiT < 6) { in.k = K_A; in.to = m.mate; }
        return;
    }
    int8_t toward = ax(T) > ax(m) ? 1 : -1;
    if (m.act == JUMP) {
        // let go so the ball leaves near the top of the jump
        if (qualify(g, i, RELEASE + m.err) || m.vz <= AGRAV * (RELEASE + m.err)) in.k = K_B;
        return;
    }
    if (m.act == RUN) {
        in.dy = sgn(ay(T) - ay(m), 250);
        if (m.plan == P_JUMP && m.runAge >= 3 + fix::iabs(m.err)) in.k = K_JUMP;
        else if (m.plan == P_RUN && (qualify(g, i, RELEASE + m.err) || m.runAge > WIN1[g.cfg.level] + 4)) in.k = K_B;
        return;
    }
    if (m.plan == P_QUICK || (m.plan == P_JUMP && i % 6 >= 3)) {
        walkTo(in, m, m.gx, m.gy);
        if (m.aiT == 0) { in.k = m.plan == P_JUMP ? K_JUMP : K_B; in.dx = in.dy = 0; }
        return;
    }
    // a run-up: to the back, then go (no room left to run: just throw)
    walkTo(in, m, m.gx, m.gy);
    if (m.aiT == 0 || (!in.dx && !in.dy)) {
        in.dx = 0;
        if (fix::iabs(ax(m) - MID) < 900) in.k = K_B;
        else in.run = toward;
    }
}

static In brain(Game &g, uint8_t i) {
    In in = {0, 0, 0, -1, 0};
    Actor &m = g.a[i];
    const Ball &B = g.b;
    uint8_t team = i / 6, k = i % 6;
    if (m.aiT) m.aiT--;
    if (m.act >= LAND) return in;
    // 1. a throw coming at me: catch it, duck it or take it, decided once
    int32_t tta = threat(g, i);
    if (m.act == DUCK) {
        if (tta >= 0 || m.t < 12) in.k = K_HOLD;
        return in;
    }
    if (tta >= 0) {
        if (m.react != B.id) {
            m.react = B.id;
            int32_t r = rr(g, 256), sk = m.sk;
            int32_t pc = sk / 2 + (B.shot >= S_BLAST ? -20 : 40);
            bool high = (B.z >> 4) > DUCK_H + 40 && B.shot != S_WAVE && B.shot != S_METEOR;
            m.plan = P_NONE;
            m.err = (int8_t)rs(g, (300 - sk) / 24);
            m.dfn = r < pc ? D_CATCH : high && r < pc + 60 + sk / 4 ? D_DUCK : D_NONE;
            // a good player turns to face it
            if (rr(g, 256) < sk) m.face = bx(B) > ax(m) ? 1 : -1;
        }
        if (m.dfn == D_CATCH && tta <= catchWindow(g, team) / 2 + m.err) in.k = K_B;
        else if (m.dfn == D_DUCK && tta <= 12 + m.err) in.k = K_A;
        return in;
    }
    // 1b. their pass sailing over me: jump and take it out of the air (a good player, now and then)
    if (B.state == LOB && B.team != team && inner(i)) {
        int32_t dx = bx(B) - ax(m), dy = by(B) - ay(m), sp = fix::hypot(B.vx, B.vy) + 1;
        int32_t t = fix::hypot(dx, dy) * 16 / sp;           // ticks till it is over me
        if (m.react == B.id && m.act == JUMP) {
            if (t <= 5) in.k = K_B;
            return in;
        }
        if (m.react != B.id && dx * B.vx + dy * B.vy < 0 && fix::iabs(dx * B.vy - dy * B.vx) / sp < 350 && t >= 13 &&
            t <= 17) {
            m.react = B.id;
            if (rr(g, 256) < m.sk - 110) { in.k = K_JUMP; return in; }
        }
    }
    // 2. holding: the plan
    if (B.state == HELD && B.holder == (int8_t)i) {
        attack(g, i, in);
        return in;
    }
    m.plan = P_NONE;
    if (B.state == LOB && B.to == (int8_t)i) return in;     // stand and take the pass
    if (m.act != STAND) return in;
    // 3. a loose ball: the one of us who can get to it first goes
    if (B.state == LOOSE && g.phase == PLAY) {
        int32_t px, py, mine = 0x7FFFFFFF;
        int8_t who = -1;
        for (uint8_t j = team * 6; j < team * 6 + 6; j++) {
            const Actor &q = g.a[j];
            if (q.act >= FLY || (inner(j) && !q.hp) || reachOf(g, j, px, py) > REACH - 40) continue;
            int32_t d = fix::hypot(px - ax(q), py - ay(q));
            if (!team && j == g.sel && !g.cpu[0] && d > 900) continue;      // the human's: only if right there
            if (d < mine) { mine = d; who = (int8_t)j; }
        }
        if (who == (int8_t)i) {
            reachOf(g, i, px, py);
            walkTo(in, m, px, py);
            return in;
        }
    }
    // 4. a place to stand
    int32_t bxx = bx(B), byy = by(B);
    if (k == 3 || k == 4) {
        int32_t x0, x1, y0, y1;
        zone(i, x0, x1, y0, y1);
        walkTo(in, m, fix::clamp(bxx, x0 + 300, x1 - 400), k == 3 ? H + LINE : -LINE);
    } else if (k == 5) {
        walkTo(in, m, team ? -LINE : W + LINE, fix::clamp(byy, 300, H - 300));
    } else {
        if (!m.aiT) {
            // spread out: each at its own depth and lane (the side view stacks a crowd)
            bool danger = B.state != LOOSE && (B.state == HELD ? B.holder / 6 : B.team) != team;
            int32_t depth = (danger ? 1100 : 500) + k * 650 + rr(g, 500);
            m.gx = (int16_t)(team ? MID + depth : MID - depth);
            m.gy = (int16_t)fix::clamp((2 - k) * H / 3 + H / 6 + rs(g, 400), EDGE, H - EDGE);
            m.aiT = (uint8_t)(40 + rr(g, 60));
        }
        walkTo(in, m, m.gx, m.gy);
    }
    return in;
}

// ------------------------------------------------------------------ the match

static void home(Game &g, uint8_t i) {
    Actor &m = g.a[i];
    uint8_t team = i / 6, k = i % 6;
    bool left = (i < 6) == (k < 3);
    int32_t x = left ? MID / 2 : MID + MID / 2, y = H / 2;
    if (k < 3) { x = team ? W - 1000 : 1000; y = H / 2 + ((int32_t)k - 1) * 1100; if (k == 1) x += team ? -300 : 300; }
    else if (k == 3) y = H + LINE;
    else if (k == 4) y = -LINE;
    else x = left ? -LINE : W + LINE;
    m.x = x * 16; m.y = y * 16; m.z = 0;
    m.gx = (int16_t)x; m.gy = (int16_t)y;
}

void newMatch(Game &g, const Config &cfg, uint32_t seed) {
    memset(&g, 0, sizeof g);            // READY, STAND, HELD, no stats; the rest below
    g.cfg = cfg;
    if (g.cfg.level > 2) g.cfg.level = 2;
    g.seed = seed ? seed : 1;
    g.aAge = g.bAge = 255;
    // the rival's teammates are at least as good as yours: the rival makes the difference
    uint8_t lead = cfg.skill > cfg.mates + 15 ? cfg.skill : (uint8_t)(cfg.mates + 15);
    uint8_t mate = lead - 30 > cfg.mates ? (uint8_t)(lead - 30) : cfg.mates;
    static const uint8_t KIND1[6] = {3, 0, 4, 3, 4, 3};
    for (uint8_t i = 0; i < N; i++) {
        Actor &m = g.a[i];
        uint8_t team = i / 6, k = i % 6;
        m.kind = team ? (i == LEADER ? (uint8_t)(5 + cfg.rival % 6) : KIND1[k]) : (uint8_t)(k % 3);
        m.hp = k < 3 ? maxHp(g, i) : 0;
        m.sk = team ? (i == LEADER ? lead : mate) : cfg.mates;
        m.face = (k == 3 || k == 4) ? (i < 6 ? -1 : 1) : (i < 6) == (k < 3) ? 1 : -1;
        m.aim = m.mate = -1;
        m.aiT = (uint8_t)rr(g, 20);
        home(g, i);
    }
    Ball &B = g.b;
    B.holder = B.from = 1;              // your middle player has the ball to start
    B.x = g.a[1].x; B.y = g.a[1].y;
    B.to = -1;
    B.hx = 256;
    g.sel = 1;
}

void tick(Game &g, const Pad &pad) {
    g.nev = 0;
    if (g.t < 0xFFFF) g.t++;
    static const In NONE = {0, 0, 0, -1, 0};
    if (g.phase == PLAY) {
        if (!g.cpu[0]) select(g);
        for (uint8_t i = 0; i < N; i++)
            control(g, i, i == g.sel && !g.cpu[0] ? humanIn(g, pad) : brain(g, i));
    } else {
        for (uint8_t i = 0; i < N; i++) {
            Actor &m = g.a[i];
            control(g, i, NONE);
            if (g.phase >= DONE && i / 6 == g.winner && m.act == STAND && (inner(i) ? m.hp : 1)) { m.act = CHEER; m.t = 0; }
        }
        if (g.phase == READY && g.t >= READY_T) { g.phase = PLAY; g.t = 0; emit(g, E_GO, 0, 0, 0, g.b, 0); }
        if (g.phase == DONE && g.t >= DONE_T) { g.phase = OVER; g.t = 0; }
    }
    for (uint8_t i = 0; i < N; i++) move(g, i);
    fly(g, pad);
    if (g.phase != PLAY) return;
    contacts(g);
    pickups(g);
    uint8_t a0 = alive(g, 0), a1 = alive(g, 1);
    if (!a0 || !a1) {
        g.winner = a0 ? 0 : 1;
        g.phase = DONE;
        g.t = 0;
        emit(g, E_END, g.winner, 0, 0, g.b, 0);
    }
}

}  // namespace dodge
