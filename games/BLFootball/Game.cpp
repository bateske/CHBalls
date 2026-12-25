// BLFootball: the game without graphics (Game.h).
// Smaller code (measured on the release build, P1-11): switches as compare
// chains, not jump tables, and no tree forward propagation (it fattens -Os).
// P2: more passes off, each measured smaller (NOTES.md, size log p2).
#pragma GCC optimize("no-tree-loop-optimize", "no-move-loop-invariants", "no-shrink-wrap", "no-ipa-sra", "no-tree-dominator-opts", "no-tree-loop-im", "no-jump-tables", "no-tree-forwprop", "Os", "no-inline-functions-called-once", "no-caller-saves", "no-partial-inlining", "no-ipa-cp")
#include "Game.h"
#include <string.h>

namespace fb {

#define NOINLINE __attribute__((noinline))

// ------------------------------------------------------------------ basics
NOINLINE int32_t dist(int32_t dx, int32_t dy) {
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx > dy ? dx + dy * 3 / 8 : dy + dx * 3 / 8;
}
NOINLINE static uint32_t rnd(uint32_t &r) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r; }
NOINLINE static uint8_t roll(Play &p) { return (uint8_t)(rnd(p.rng) >> 8); }
NOINLINE static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
bool offense(uint8_t i) { return i < 5; }
NOINLINE bool passing(const Play &p) { return p.carrier == QB && p.call == PASS && !p.thrown && !p.crossed; }
NOINLINE static bool sameSide(uint8_t i, uint8_t j) { return (i < 5) == (j < 5); }
NOINLINE static const Side &sideOf(const Play &p, uint8_t i) { return p.side[i < 5 ? 0 : 1]; }

// Top speed a tick: receivers and backs about 8.5 yards a second, the big
// men 6.5, the quarterback 7.5. The team's speed rating adds; the boost a quarter.
static const uint8_t PACE[N] = {14, 22, 22, 23, 23, 15, 19, 23, 23, 22};
NOINLINE static int32_t topSpeed(const Play &p, uint8_t i) {
    int32_t v = PACE[i] * 26 + sideOf(p, i).speed * 4;
    if (i == (uint8_t)p.carrier) v = v * 15 / 16;
    if (i == (uint8_t)p.human && p.boost) v += v / 4;
    // Coverage on a pass is a step slow when its call is beaten, a step quick when it is right (2 %).
    if (i >= LB && p.call == PASS && !p.crossed && p.carrier != WL && p.carrier != WR && p.carrier != RB) v = v * (100 - p.adv * 2) / 100;
    return v;
}

// The matchup: +1 when the offense's call beats the defense's.
int8_t matchup(uint8_t call, uint8_t d) {
    static const int8_t ADV[3][3] = {{1, -1, 0}, {0, 1, -1}, {-1, 0, 1}};   // [PASS, HANDOFF, QBRUN][CLOSE, DEEP, RUSH]
    return call < 3 && d < 3 ? ADV[call][d] : 0;
}

// ------------------------------------------------------------------ the formations
// Half yards from the ball: x across, y along (negative behind the line,
// positive on the defense's side). One row per call (C QB RB WL WR) and per
// defense (DL LB CL CR S); kicks have their own.
static const int8_t OFF_SPOT[4][5][2] = {
    {{0, -1}, {0, -8}, {5, -8}, {-16, -1}, {16, -1}},          // scrimmage
    {{-10, -1}, {10, -1}, {0, -10}, {-30, -1}, {30, -1}},       // kickoff (RB kicks)
    {{0, -1}, {0, -24}, {-6, -1}, {-30, -1}, {30, -1}},         // punt (QB punts)
    {{0, -1}, {-1, -14}, {-4, -18}, {-6, -1}, {6, -1}},         // field goal (QB holds, RB kicks)
};
static const int8_t DEF_SPOT[6][5][2] = {
    {{0, 2}, {0, 9}, {-16, 4}, {16, 4}, {0, 18}},               // CLOSE
    {{0, 2}, {0, 20}, {-20, 26}, {20, 26}, {0, 40}},            // DEEP
    {{-2, 2}, {3, 3}, {-16, 5}, {16, 5}, {0, 30}},              // RUSH
    {{-14, 50}, {14, 50}, {-24, 90}, {24, 90}, {0, 124}},       // kick return (S returns)
    {{0, 2}, {6, 2}, {-28, 4}, {28, 4}, {0, 84}},               // punt return
    {{0, 2}, {4, 2}, {-8, 3}, {8, 3}, {0, 14}},                 // field goal block
};
// Routes for the left receiver (the right mirrors them): up to two legs.
static const int8_t ROUTE[6][4] = {
    {-18, 70, -18, 70},     // go
    {-16, 10, -2, 26},      // slant
    {-16, 18, -36, 18},     // out
    {-16, 26, 4, 54},       // post
    {-16, 22, -12, 17},     // curl
    {-16, 10, 24, 20},      // cross
};

static int32_t hx(const Play &p, int8_t h) { return clamp(p.ballX + h * (YD / 2), YD / 2, FIELD_W - YD / 2); }
static int32_t hy(const Play &p, int8_t h) { return p.los + h * (YD / 2); }
static void goal(Man &m, int32_t x, int32_t y, uint8_t want = 255) { m.gx = x; m.gy = y; m.want = want; }
static bool kickPlay(const Play &p) { return p.call >= PUNT; }

void setup(Play &p, uint8_t call, uint8_t defense, int32_t los, int32_t ballX, int32_t toGain,
           const Side &off, const Side &def, uint8_t humanSide, uint32_t seed) {
    memset(&p, 0, sizeof p);
    p.call = call; p.defense = defense; p.adv = matchup(call, defense);
    p.los = los; p.ballX = ballX; p.toGain = toGain;
    p.side[0] = off; p.side[1] = def;
    p.rng = seed | 1;
    p.humanSide = humanSide;
    p.carrier = p.human = p.sel = p.lunger = p.hitter = p.victim = -1;
    p.b.holder = p.b.target = -1;
    uint8_t oRow = call == KICKOFF ? 1 : call == PUNT ? 2 : call == FIELDGOAL ? 3 : 0;
    uint8_t dRow = call == KICKOFF ? 3 : call == PUNT ? 4 : call == FIELDGOAL ? 5 : defense;
    for (uint8_t i = 0; i < N; i++) {
        Man &m = p.m[i];
        const int8_t *s = i < 5 ? OFF_SPOT[oRow][i] : DEF_SPOT[dRow][i - 5];
        m.x = hx(p, s[0]); m.y = hy(p, s[1]);
        m.gx = m.x; m.gy = m.y;
        m.mate = -1;
        m.face = i < 5 ? 0 : 2;
        m.pose = (i == C || i == DL) && !oRow ? P_STANCE : P_STAND;
    }
    // Press coverage lines up on its man.
    if (dRow == CLOSE || dRow == RUSH) { p.m[CL].x = p.m[WL].x; p.m[CR].x = p.m[WR].x; }
    p.routes = (uint8_t)(rnd(p.rng) % 36);
    if (p.routes / 6 == 5 && p.routes % 6 == 5) p.routes = 0;     // never both crossing
    p.lane = (uint8_t)(rnd(p.rng) % 3);
    // The sack clock: how long the protection holds (shorter against the rush).
    p.sack = p.sackT = defense == RUSH ? 72 : defense == DEEP ? 175 : 140;
    p.idle = 255;
    p.b.x = ballX; p.b.y = los; p.b.state = B_DEAD;
    // The human starts as the passer, or on defense as the man the call features.
    if (humanSide == 0) p.human = call == KICKOFF ? RB : call == PUNT || call == FIELDGOAL ? -1 : QB;
    if (humanSide == 1) p.human = (int8_t)(dRow == 3 || dRow == 4 ? S : defense == RUSH ? LB : defense == DEEP ? S : LB);
}

NOINLINE static void dead(Play &p, uint8_t why, int32_t x, int32_t y) {
    if (p.phase == 2) return;
    p.phase = 2; p.end = why; p.endX = x; p.endY = y;
    p.b.state = B_DEAD;                // the whistle sounds from settle()
}

// The human takes over our free man nearest c (within bd); a drift's charge stays behind.
NOINLINE static void follow(Play &p, const Man &c, int32_t bd) {
    p.charge = 0;
    for (uint8_t i = p.humanSide ? 5 : 0; i < (p.humanSide ? N : 5); i++) {
        const Man &o = p.m[i];
        if (o.act || (o.st & (ENGAGED | DOWNED))) continue;
        int32_t d = dist(o.x - c.x, o.y - c.y);
        if (d < bd) { bd = d; p.human = (int8_t)i; }
    }
}

// The ball changes hands: the human follows it on his side, and the camera with him.
// A catch, a handoff or a pick is not dived on for a moment (it reads first).
static void give(Play &p, int8_t to, uint32_t ev) {
    p.b.state = B_HELD; p.b.holder = to; p.carrier = to;
    p.charge = 0;
    p.events |= ev;
    if (ev) p.grace = 6;
    if (to < 0 || p.humanSide > 1) return;
    if ((p.humanSide == 0) == offense((uint8_t)to)) p.human = to;
    else follow(p, p.m[to], 0x7FFFFFFF);          // ours lost it: our nearest man to the new carrier
}

void snap(Play &p) {
    if (p.phase) return;
    p.phase = 1;
    p.events |= V_SNAP;
    for (uint8_t i = 0; i < N; i++) if (p.m[i].pose == P_STANCE) p.m[i].pose = P_RUN;
    if (p.call == KICKOFF) return;
    // The snap: to the passer, the punter or the holder.
    uint8_t to = QB;
    // The passer has it (not give(): on defense the human stays the man his call features).
    if (p.call == QBRUN || p.call < PUNT) { p.b.state = B_HELD; p.b.holder = p.carrier = (int8_t)to; }
    else { p.b.state = B_AIR; p.b.x0 = p.ballX; p.b.y0 = p.los; p.b.x1 = p.m[to].x; p.b.y1 = p.m[to].y; p.b.t = 0; p.b.T = 18; p.b.peak = 1; p.b.target = (int8_t)to; }
    // The center takes the rusher.
    p.m[C].mate = DL; p.m[DL].mate = C; p.m[C].st |= ENGAGED; p.m[DL].st |= ENGAGED;
}

// ------------------------------------------------------------------ helpers
static int8_t nearestFoe(const Play &p, uint8_t i, int32_t *dOut = nullptr) {
    int8_t best = -1; int32_t bd = 0x7FFFFFFF;
    for (uint8_t j = 0; j < N; j++) {
        if (sameSide(i, j) || (p.m[j].st & (DOWNED | STUN))) continue;
        int32_t d = dist(p.m[j].x - p.m[i].x, p.m[j].y - p.m[i].y);
        if (d < bd) { bd = d; best = (int8_t)j; }
    }
    if (dOut) *dOut = bd;
    return best;
}

// Pursuit: aim where the carrier will be when we can get there. Close in
// (3.5 yd) and not behind him, a man waiting for the dive token circles as
// a shark: 2.5 yd off his flank, keeping pace, coiled for his turn (one
// behind keeps running him down).
static void pursue(Play &p, uint8_t i) {
    Man &m = p.m[i];
    int32_t cx = p.b.x, cy = p.b.y, cvx = 0, cvy = 0;
    if (p.b.state == B_AIR || p.b.state == B_KICK) { cx = p.b.x1; cy = p.b.y1; }
    else if (p.carrier >= 0) {
        const Man &c = p.m[p.carrier]; cx = c.x; cy = c.y; cvx = c.vx; cvy = c.vy;
        int32_t dx = m.x - cx, dy = m.y - cy, d = dist(dx, dy) + 1;
        if (d < 7 * YD / 2 && dx * cvx + dy * cvy >= 0) { goal(m, cx + dx * (5 * YD / 2) / d + cvx * 8, cy + dy * (5 * YD / 2) / d + cvy * 8); return; }
    }
    int32_t s = topSpeed(p, i), t = dist(cx - m.x, cy - m.y) / s, px = cx, py = cy;
    for (uint8_t k = 0; k < 3; k++) {
        if (t > 80) t = 80;
        px = cx + cvx * t; py = cy + cvy * t;
        t = dist(px - m.x, py - m.y) / s;
    }
    goal(m, px, py);
}

// The runner's eye (the CPU's carriers): seven headings, ground gained
// against the danger where each leads.
static const int8_t HEAD[7][2] = {{-60, 34}, {-45, 45}, {-24, 60}, {0, 64}, {24, 60}, {45, 45}, {60, 34}};
static void runner(Play &p, uint8_t i) {
    Man &m = p.m[i];
    if ((p.tick + i) & 3) return;
    int8_t dir = offense(i) ? 1 : -1;
    int32_t best = -0x7FFFFFFF; uint8_t bh = 3;
    for (uint8_t h = 0; h < 7; h++) {
        int32_t px = m.x + HEAD[h][0] * 3 * YD / 64, py = m.y + HEAD[h][1] * dir * 3 * YD / 64;
        int32_t score = HEAD[h][1] * 48;
        if (px < YD || px > FIELD_W - YD) score -= 8000;
        for (uint8_t j = 0; j < N; j++) {
            if (sameSide(i, j) || (p.m[j].st & (DOWNED | STUN))) continue;
            int32_t threat = 5 * YD - dist(p.m[j].x - px, p.m[j].y - py);
            if (threat > 0) score -= threat / 16 * (p.m[j].st & ENGAGED ? 1 : 3);
        }
        if (score > best) { best = score; bh = h; }
    }
    goal(m, m.x + HEAD[bh][0] * 8 * YD / 64, m.y + HEAD[bh][1] * dir * 8 * YD / 64);
}

// Where a throw meets receiver r, and how long it flies.
static int32_t lead(const Play &p, uint8_t r, int32_t &lx, int32_t &ly) {
    const Man &q = p.m[QB], &t = p.m[r];
    int32_t T = 0;
    lx = t.x; ly = t.y;
    for (uint8_t k = 0; k < 3; k++) {
        T = dist(lx - q.x, ly - q.y) / 1500 + 4;
        lx = t.x + t.vx * T; ly = t.y + t.vy * T;
    }
    return T;
}

int16_t openness(const Play &p, uint8_t r) {
    if (p.m[r].st & (DOWNED | STUN)) return -999;
    int32_t lx, ly, T = lead(p, r, lx, ly), margin = 0x7FFFFFF;
    for (uint8_t j = 5; j < N; j++) {
        const Man &d = p.m[j];
        if (d.st & (DOWNED | STUN | ENGAGED)) continue;
        int32_t run = T > 10 ? T - 10 : 0;
        int32_t mg = dist(d.x - lx, d.y - ly) - topSpeed(p, j) * run * 3 / 4 - YD / 2;
        if (mg < margin) margin = mg;
    }
    return (int16_t)clamp(margin / (YD / 16), -999, 999);
}

static void throwTo(Play &p, uint8_t r) {
    if (p.carrier != QB || p.thrown || p.m[QB].y > p.los) return;
    int32_t lx, ly, T = lead(p, r, lx, ly);
    // Accuracy: the passer's skill, the distance and the rush in his face.
    int32_t d = dist(lx - p.m[QB].x, ly - p.m[QB].y), pr;
    nearestFoe(p, QB, &pr);
    int32_t miss = 16 - p.side[0].skill + (pr < 2 * YD ? 5 : 0);
    int32_t err = d / YD * miss * (YD / 96);
    lx += ((int32_t)(rnd(p.rng) % 129) - 64) * err / 64;
    ly += ((int32_t)(rnd(p.rng) % 129) - 64) * err / 64;
    Ball &b = p.b;
    b.state = B_AIR; b.holder = -1; b.target = (int8_t)r;
    b.x0 = p.m[QB].x; b.y0 = p.m[QB].y; b.x1 = lx; b.y1 = ly; b.t = 0; b.T = (uint16_t)T;
    b.peak = (int16_t)clamp(d / (5 * YD), 1, 10);
    p.thrown = 1; p.carrier = -1;
    p.m[QB].pose = P_THROW; p.m[QB].t = 0;
    p.events |= V_THROW;
}

// A pitch to a teammate: the handoff's exchange.
static void pitch(Play &p, uint8_t to) {
    Ball &b = p.b;
    const Man &c = p.m[p.carrier];
    b.state = B_AIR; b.holder = -1; b.target = (int8_t)to;
    b.x0 = c.x; b.y0 = c.y; b.x1 = p.m[to].x + p.m[to].vx * 6; b.y1 = p.m[to].y + p.m[to].vy * 6;
    b.t = 0; b.T = 8; b.peak = 1;
    p.carrier = -1;
    p.events |= V_LATERAL;
}

// ------------------------------------------------------------------ thinking
NOINLINE static uint8_t react(const Play &p) {        // the defense's beat before it breaks on the ball
    int16_t r = 26 - p.side[1].skill + p.adv * 12;
    return (uint8_t)(r < 2 ? 2 : r);
}

NOINLINE static void think(Play &p, uint8_t i) {
    Man &m = p.m[i];
    if (m.act) return;
    if (m.st & (DOWNED | STUN)) { m.want = 0; return; }
    if (m.st & (DIVING | LUNGE)) return;
    bool o = offense(i);
    // The human's man runs his job while the human does not steer him.
    bool human = i == (uint8_t)p.human && p.idle < 20;
    if (i == (uint8_t)p.carrier) {
        if (human) return;                                  // the pad steers him
        // The CPU's carriers: the QB in his drop, the runner in the lane, then the open field.
        if (i == QB && !p.crossed && (p.call == PASS)) return;      // the passer: quarterback()
        if (i == QB && !p.crossed && p.call == HANDOFF) { goal(m, m.x, m.y, 0); return; }   // waiting for the back
        if (!p.crossed && m.t < 40) {
            m.t++;
            // The QB keeps it to the edge away from the linebacker; the back hits his lane.
            int8_t lane = p.call == QBRUN ? (p.m[LB].x > p.ballX ? -18 : 18) : (int8_t)((p.lane - 1) * 10);
            goal(m, hx(p, lane), p.los + YD);
            return;
        }
        runner(p, i);
        return;
    }
    if (human) return;
    // The ball in the air: the target to the spot; defenders break on it.
    if (p.b.state == B_AIR && p.b.target >= 0) {
        if (i == (uint8_t)p.b.target) { goal(m, p.b.x1, p.b.y1); return; }
        if (!o && p.b.t > react(p) / 2) { goal(m, p.b.x1, p.b.y1); return; }
    }
    if (p.b.state == B_KICK) {
        // Under a kick: the returner to the ball, the kicking team downfield, the rest set up.
        if (i == S && !o) goal(m, p.b.x1, p.b.y1, 230);
        else if (o) goal(m, m.x, p.b.y1, 230);
        else goal(m, m.x, m.y - 4 * YD, 120);
        return;
    }
    // A carrier on the move: the other side pursues, ours blocks.
    if (p.carrier >= 0 && (p.carrier != QB || p.crossed || p.call == QBRUN || p.turnover || p.kicked)) {
        bool job = false;
        if (!sameSide(i, (uint8_t)p.carrier)) {
            if (m.st & ENGAGED) return;
            // Until the defense reads the play it keeps to its job (man
            // coverage has its back to the play and reads a QB run late).
            uint8_t late = (i == CL || i == CR) && p.defense != DEEP && p.call == QBRUN ? 18 : 0;
            if (p.tick < react(p) + 4 + late && !p.turnover && !p.kicked) job = true;
            else pursue(p, i);
        } else if ((i == WL || i == WR) && p.call == QBRUN && p.tick < 50 && !p.turnover) {
            goal(m, m.x, p.los + 20 * YD);               // clearing out the man coverage first
        } else {
            // Block: put yourself between the carrier and the nearest threat.
            int32_t d; int8_t f = nearestFoe(p, (uint8_t)p.carrier, &d);
            if (f >= 0 && !(m.st & ENGAGED)) goal(m, (p.m[f].x * 3 + p.m[p.carrier].x) / 4, (p.m[f].y * 3 + p.m[p.carrier].y) / 4);
        }
        if (!job) return;
    }
    // Before the ball moves: each man's job for the call.
    switch (i) {
    case C: break;                                     // engaged with the rusher
    case QB:
        if (p.call == HANDOFF && p.carrier == QB) goal(m, (m.x + p.m[RB].x) / 2, (m.y + p.m[RB].y) / 2, 160);
        break;
    case RB:
        if (p.call == HANDOFF) goal(m, p.m[QB].x + (p.lane - 1) * YD, p.m[QB].y + YD, 220);   // to the mesh
        else if (p.call == QBRUN) goal(m, p.m[QB].x + (p.lane == 2 ? 3 : -3) * YD, p.los, 255);
        else if (p.tick < 50 || p.defense == RUSH) {
            // Pass protection: pick up the blitzer.
            goal(m, (p.m[LB].x + p.m[QB].x) / 2, (p.m[LB].y + p.m[QB].y) / 2, 200);
        } else goal(m, hx(p, p.m[RB].x < p.ballX ? -18 : 18), p.los + 3 * YD, 220);   // the checkdown in the flat
        break;
    case WL: case WR: {
        if (p.call != PASS) {                          // run plays: clear out deep, then block
            goal(m, m.x, p.los + (p.call == QBRUN ? 20 : 6) * YD, p.call == QBRUN ? 255 : 160);
            break;
        }
        const int8_t *r = ROUTE[i == WL ? p.routes / 6 : p.routes % 6];
        int8_t s = i == WL ? 1 : -1;
        bool second = m.t || dist(hx(p, (int8_t)(r[0] * s)) - m.x, hy(p, r[1]) - m.y) < YD;
        if (second) m.t = 1;
        goal(m, hx(p, (int8_t)((second ? r[2] : r[0]) * s)), hy(p, second ? r[3] : r[1]));
        break;
    }
    case LB:
        if (p.defense == RUSH) goal(m, p.call == PASS ? p.m[QB].x : p.ballX, p.call == PASS ? p.m[QB].y : p.los - 4 * YD);   // the blitz hits the pocket
        else if (p.defense == CLOSE) goal(m, p.m[QB].x, p.los + 4 * YD, 200);       // the spy
        else goal(m, (p.ballX + p.m[RB].x) / 2, p.los + 8 * YD, 200);                // the hook zone
        break;
    case CL: case CR: {
        const Man &w = p.m[i == CL ? WL : WR];
        if (p.defense == DEEP) {
            // A deep third: stay on top of the receiver in your half.
            goal(m, (w.x * 2 + m.x) / 3, (w.y + 4 * YD > p.los + 12 * YD ? w.y + 4 * YD : p.los + 12 * YD), 230);
        } else {
            // Man: mirror him with the lag of a weaker reader (and of a beaten call).
            int32_t lag = 6 + p.adv * 4 - p.side[1].skill / 4;
            goal(m, w.x + w.vx * (8 - lag), w.y + w.vy * (8 - lag) + YD);
        }
        break;
    }
    case S:
        if (p.defense == CLOSE) goal(m, p.ballX, p.los + 7 * YD, 200);   // 7 yd off (9 before the heavy CPU: the handoff ran through CLOSE)
        else {
            int32_t deep = p.m[WL].y > p.m[WR].y ? p.m[WL].y : p.m[WR].y;
            goal(m, p.ballX + (p.m[WL].x + p.m[WR].x - 2 * p.ballX) / 4, (deep + 6 * YD > p.los + 18 * YD ? deep + 6 * YD : p.los + 18 * YD), 220);
        }
        break;
    case DL: if (!(m.st & ENGAGED)) goal(m, p.m[QB].x, p.m[QB].y); break;   // free: after the passer
    }
}

// The CPU passer: throws when a man is open, early against the clock.
NOINLINE static void quarterback(Play &p) {
    if (!passing(p)) return;
    Man &q = p.m[QB];
    if (q.y > p.los - 7 * YD / 2 && q.t < 30) { goal(q, q.x, p.los - 4 * YD, 200); q.t++; return; }   // the drop
    goal(q, q.x, q.y, 0);
    // The human's receiver: the most open until he picks one.
    int16_t best = -999; uint8_t bi = WL;
    static const uint8_t R[3] = {WL, WR, RB};
    for (uint8_t k = 0; k < 3; k++) {
        int16_t o = openness(p, R[k]);
        if (o > best) { best = o; bi = R[k]; }
    }
    if (!p.selLock) p.sel = (int8_t)bi;
    if (p.human == QB) return;
    int16_t want = 30 - p.side[0].skill;
    if (best > want && p.tick > 40) throwTo(p, bi);   // his receivers are rolling by then (they reach speed as balls do)
    else if (p.sack < 6) { p.crossed = 1; q.t = 0; }       // nothing there: run for it
}

// ------------------------------------------------------------------ physics
// Facing (0 up, 1 right, 2 down, 3 left) along a world vector (+y is up the
// field). The axis he faces now must be beaten by an eighth (no flicker).
NOINLINE static void faceTo(Man &m, int32_t dx, int32_t dy) {
    int32_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (m.face & 1) ax += ax / 8; else ay += ay / 8;
    m.face = ay >= ax ? (dy > 0 ? 0 : 2) : (dx > 0 ? 1 : 3);
}

// A kick along (fx, fy) of v: a B tap, a juke's cut, a drift's release; never past VMAX.
NOINLINE static void shove(Man &m, int32_t fx, int32_t fy, int32_t v) {
    int32_t l = dist(fx, fy) + 1, vx = m.vx + fx * v / l, vy = m.vy + fy * v / l, s = dist(vx, vy);
    if (s > VMAX) { vx = vx * VMAX / s; vy = vy * VMAX / s; }
    m.vx = (int16_t)vx; m.vy = (int16_t)vy;
}

// The human's drift fires (a charged arc lined up, let go, cut back or
// tapped): a push along f and the boost, charge ticks of top x5/4.
NOINLINE static void release(Play &p, Man &m, int32_t fx, int32_t fy) {
    if (p.charge >= CH_MIN) { shove(m, fx, fy, CH_V * p.charge); p.boost = p.charge; p.events |= V_BOOST; }
    p.charge = 0;
}

uint8_t dust(const Play &p, uint8_t i) {
    if (i == (uint8_t)p.human) return p.drift;
    return i == (uint8_t)p.carrier && p.m[i].slip >= DUST_SLIP;   // (slip is 0 under DRIFT_SP)
}

// Momentum with nobody steering (a fall, or anyone after the whistle):
// friction f/64 (keeps f of 64 a tick), and small speeds die.
NOINLINE static void slide(Man &m, uint8_t f) {
    m.x = clamp(m.x + m.vx, -3 * YD, FIELD_W + 3 * YD);       // a flown man stops on the track
    m.y = clamp(m.y + m.vy, -3 * YD, FIELD_L + 3 * YD);
    m.vx = (int16_t)(m.vx * f / 64); m.vy = (int16_t)(m.vy * f / 64);
    if (m.vx > -48 && m.vx < 48) m.vx = 0;
    if (m.vy > -48 && m.vy < 48) m.vy = 0;
}

// ------------------------------------------------------------------ the dive
// A defender's dive is a duel in beats. SET: he plants and winds up, aiming
// where the carrier will be, the aim locked for the last LOCK ticks. AIR:
// AIR_T ticks off the turf, a long glide, his hands live on air ticks
// HIT_ON..HIT_OFF. Then SKID, GROUND (groundT ticks: a miss costs him about
// a second) and GETUP. A token (contact()) spaces the divers out, so each
// can be beaten in turn: a juke in his window (the locked SET and his first
// WIN_AFTER air ticks) beats him for certain; earlier he re-aims, later it
// is only the cut. sk: the diver's side's skill.
static const uint8_t AIR_T = 20, HIT_ON = 2, SKID_T = 10, GETUP_T = 10;     // LOCK, WIN_AFTER, HIT_OFF: Game.h
static const int32_t HIT_R = YD * 5 / 4, HIT_R_HUMAN = YD, POINT_BLANK = YD * 4 / 5, ARM_R = YD * 7 / 10;
static const int16_t JUKE_V = 560;
static const uint8_t AIRZ[AIR_T] = {1, 2, 3, 4, 4, 5, 5, 5, 4, 4, 3, 3, 2, 2, 1, 1, 1, 0, 0, 0};   // lift, px
NOINLINE static uint8_t setT(uint8_t sk) { return (uint8_t)(22 - sk * 2 / 3); }          // 20 rookie .. 13 all-pro
static int32_t reach(uint8_t sk) { return 3 * YD + sk * (YD / 8); }              // the longest dive
static uint8_t gap(uint8_t sk) { return (uint8_t)(sk > 14 ? 10 : 24 - sk); }    // ticks between SETs (> the 8-tick window)
static uint8_t groundT(uint8_t sk) { return (uint8_t)(46 - sk); }                // on the turf, then GETUP_T to get up

NOINLINE static void land(Play &p, uint8_t i) { p.events |= V_LAND; p.lander = i; }

// On the turf (a missed dive, a broken tackle), then getting up.
static void actTick(Play &p, uint8_t i) {
    Man &m = p.m[i];
    if (m.act == A_GROUND) {
        m.pose = P_DOWN;
        if (++m.at >= groundT(sideOf(p, i).skill)) { m.act = A_GETUP; m.at = 0; }
    } else if (m.act == A_GETUP) {
        m.pose = P_LOAD;
        if (++m.at >= GETUP_T) { m.act = A_NONE; m.at = 0; m.st &= ~STUN; m.fl = 0; m.pose = P_STAND; }
    }
}

// Off the turf, at gx/gy: an explosive launch that glides out (about the whole length in the air).
static void launch(Play &p, uint8_t j) {
    Man &d = p.m[j];
    int32_t dx = d.gx - d.x, dy = d.gy - d.y, l = dist(dx, dy) + 1, v0 = l * 88 / 1024;
    // Your dive carries half your run along its aim, at most 400 (a silly-fast
    // defender's dive does not fly 10 yd; the CPU's divers plant through the SET).
    if (d.fl & F_HUMAN) { int32_t run = (d.vx * dx + d.vy * dy) / (2 * l); if (run > 0) v0 += run > 400 ? 400 : run; }
    d.vx = (int16_t)(dx * v0 / l); d.vy = (int16_t)(dy * v0 / l);
    d.act = A_AIR; d.at = 0; d.cool = 0;
    d.st = (uint8_t)((d.st & ~(LUNGE | HELD)) | DIVING);
    d.pose = P_DIVE;
    p.events |= V_DIVE;
}

// The dive's beats, once a tick in play.
static void actMove(Play &p, uint8_t i) {
    Man &m = p.m[i];
    uint8_t sk = sideOf(p, i).skill, T0 = setT(sk);
    switch (m.act) {
    case A_SET: {
        slide(m, 52);                                        // planted: he stops in about 10 ticks
        m.pose = P_LOAD;
        if (p.carrier != m.mate) { m.act = A_NONE; m.at = 0; m.fl = 0; m.st &= ~LUNGE; return; }   // the ball's gone
        const Man &c = p.m[m.mate];
        int32_t cd = dist(c.x - m.x, c.y - m.y);
        faceTo(m, c.x - m.x, c.y - m.y);
        if (m.at < T0 - LOCK) {
            // The aim: where the carrier will be when they meet (a rookie under-leads),
            // the dive a little past it, as long as he can reach.
            int32_t T = T0 - m.at + cd / 1024, lf = sk < 10 ? 6 + sk : 16;
            int32_t dx = c.x + c.vx * T * lf / 16 - m.x, dy = c.y + c.vy * T * lf / 16 - m.y, l = dist(dx, dy) + 1;
            int32_t f = clamp(l + 3 * YD / 4, 2 * YD, reach(sk)) * 256 / l;
            m.gx = m.x + (dx * f >> 8); m.gy = m.y + (dy * f >> 8);
        } else if (m.at == T0 - LOCK) {
            // The lock: his window opens (on the human's carrier, the B cue).
            m.fl |= F_LOCKED; p.events |= V_LOCK;
            if (m.mate == p.human) { p.qte = LOCK + WIN_AFTER; p.lunger = (int8_t)i; }
        }
        // Run into a coiled man and he goes now (before his lock: with no window at all).
        if (cd < POINT_BLANK || ++m.at >= T0) launch(p, i);
        break;
    }
    case A_AIR:
        slide(m, 60);
        m.z = (int8_t)AIRZ[m.at];
        if (++m.at >= AIR_T) {
            m.act = A_SKID; m.at = 0; m.z = 0; land(p, i);
            // The human's dive missed: control jumps to our man nearest the ball.
            if (i == (uint8_t)p.human && p.carrier >= 0) {
                follow(p, p.m[p.carrier], 20 * YD);
                if (p.human != (int8_t)i) p.events |= V_SWITCH;
            }
        }
        break;
    case A_SKID:
        slide(m, 48);
        m.pose = P_DOWN;
        if (++m.at >= SKID_T) {
            m.act = A_GROUND; m.at = 0; m.st = (uint8_t)((m.st & ~DIVING) | STUN);
            if (!(m.fl & F_HIT)) { p.lander = i; p.events |= V_WHIFF; }      // he missed
        }
        break;
    default:
        slide(m, 52); actTick(p, i);
    }
}

// Every man rolls like a ball: each tick 1/GRIP of the gap between his
// velocity and the one he wants (the last of it under GRIP at once: no
// creeping), at most CAP a tick (the grip, a friction circle, so he carries
// his momentum through a cut); he eases off inside ARRIVE of his goal. A
// juke's cut digs in: GRIP 4, CAP x3 for its 12 ticks.
// Your man is heavy and strong: GRIP 20 (top in about 90 ticks from a
// standstill), CAP 12 + speed + |v|/40 (the pad alone mostly bends his path;
// the grip grows with his speed, so a 2,000 run still turns), and what he has
// he keeps, the pad's way, less a drag of 1/DRAG a tick, to VMAX: the turf
// turns him, it does not slow him. B taps (human()) are how he GOES.
// The CPU's men (CAP 20 + speed, GRIP_CPU) burst from a standstill (the cap
// up to x2, none at top speed) and keep nothing past their top.
static const int32_t GRIP = 20, GRIP_CPU = 12, ARRIVE = 3 * YD / 2, DRAG = 96, SKID_DV = 12;
NOINLINE static void move(Play &p, uint8_t i) {
    Man &m = p.m[i];
    if (m.act) { actMove(p, i); return; }
    int32_t top = topSpeed(p, i) * m.want / 255;
    if (m.st & (DOWNED | STUN | ENGAGED)) top = 0;
    if (m.st & HELD) top /= 3;
    if (m.st & JUKED) top = top * 5 / 4;
    bool ball = i == (uint8_t)p.human;
    int32_t cur = dist(m.vx, m.vy), keep = 0;
    if (ball && !(m.st & (DOWNED | STUN | ENGAGED | HELD))) {
        // Heavy: what he has he keeps (less the drag), to VMAX.
        keep = cur - cur / DRAG;
        if (keep > VMAX) keep = VMAX;
        if (keep > top) top = keep; else keep = 0;
    }
    int32_t dx = m.gx - m.x, dy = m.gy - m.y, d = dist(dx, dy);
    int32_t want = d < ARRIVE ? top * d / ARRIVE : top;
    int32_t tvx = d ? dx * want / d : 0, tvy = d ? dy * want / d : 0;
    int32_t ax = tvx - m.vx, ay = tvy - m.vy, acc = (ball ? 12 + cur / 40 : 20) + sideOf(p, i).speed;
    bool turn = keep && want == top && tvx * m.vx + tvy * m.vy >= 0;   // the pad within 90 degrees of his run
    int32_t g = m.st & JUKED ? 4 : ball ? GRIP : GRIP_CPU, qx = ax / g, qy = ay / g;
    if (qx) ax = qx;
    if (qy) ay = qy;
    if (!ball) {
        // The burst: hardest from a standstill.
        int32_t full = topSpeed(p, i);
        if (cur < full) acc += acc * (full - cur) / full;
    }
    if (m.st & JUKED) acc *= 3;
    int32_t a = dist(ax, ay);
    if (a > acc) { ax = ax * acc / a; ay = ay * acc / a; }
    int32_t ovx = m.vx, ovy = m.vy;
    m.vx = (int16_t)(m.vx + ax); m.vy = (int16_t)(m.vy + ay);
    if (turn) {
        // The turf turns him, it does not slow him (but the drag; against his run it brakes).
        int32_t s = dist(m.vx, m.vy);
        if (s) { m.vx = (int16_t)(m.vx * keep / s); m.vy = (int16_t)(m.vy * keep / s); }
    }
    m.x = clamp(m.x + m.vx, -4 * YD, FIELD_W + 4 * YD);
    m.y = clamp(m.y + m.vy, -3 * YD, FIELD_L + 3 * YD);
    int32_t sp = dist(m.vx, m.vy);
    // The slip: at DRIFT_SP or more, his speed across the way he wants to go
    // (all of it braking against it; 0 with nowhere to go), the dust's
    // measure. (al, cr: along and across that velocity, times its size.)
    // The dust is a skid: only while his run itself turns, its velocity
    // pushed sideways this tick (tw / cur) by sp / 32 (1/32 of a radian) or
    // SKID_DV, the less: a cut or an arc at any speed (a heavy breakaway
    // turns by under 2 degrees a tick, so the bar stops growing with speed);
    // speeding up or braking along his line and a tap's kick (human(),
    // before this) never.
    int32_t al = m.vx * tvx + m.vy * tvy, cr = m.vx * tvy - m.vy * tvx, ac = cr < 0 ? -cr : cr;
    int32_t tw = ovx * m.vy - ovy * m.vx;
    bool fast = sp >= DRIFT_SP, skid = fast && (uint32_t)(tw < 0 ? -tw : tw) * 32 >= (uint32_t)cur * (uint32_t)(sp < 32 * SKID_DV ? sp : 32 * SKID_DV);
    uint32_t sl = (al < 0 ? (uint32_t)sp : (uint32_t)ac / (uint32_t)(want + 1)) / 4;
    m.slip = (uint8_t)(!skid ? 0 : sl > 255 ? 255 : sl);
    // The human's drift (Game.h): the arc 25-104 degrees off the pad's way at
    // speed charges; lining up under 15, letting go or cutting back fires it;
    // past 104 the charge is lost; 15-25, or too slow, it holds.
    if (ball) {
        if (m.st & (ENGAGED | STUN | DOWNED)) p.charge = 0;     // blocked or down: the charge is lost, no boost
        else if (p.idle || ac * 15 <= al * 4) release(p, m, tvx, tvy);   // (with nowhere to go, al = ac = 0)
        else if (al * 4 < -ac) { p.charge = 0; p.drift = skid; }
        else if (ac * 15 >= al * 7 && fast) {
            int8_t s = cr > 0 ? 1 : -1;
            if (s != p.arc) release(p, m, tvx, tvy);       // the cutback fires it along the new line
            p.arc = s;
            uint8_t c = p.charge;
            if (c < CH_CAP) c++;
            if (c == CH_MIN) p.events |= V_CHARGE;
            p.charge = c; p.drift = (uint8_t)(c >= CH_MIN ? 2 : skid);
        }
    }
    // He faces where he wants to go, leaning into the turn (2T - v: pressing
    // across his run shows the side pose while he slides on), else along his
    // run. Presentation only: the play never reads `face`.
    if (want > 60) faceTo(m, 2 * tvx - m.vx, 2 * tvy - m.vy);
    else if (sp > 60) faceTo(m, m.vx, m.vy);
    if (m.st & DOWNED) m.pose = P_DOWN;
    else if (m.st & ENGAGED) m.pose = P_BLOCK;
    else if (m.st & STUN) m.pose = m.cool > 12 ? P_DOWN : P_LOAD;   // the beaten center: down, then up
    else if (m.fl & F_STIFF) m.pose = P_STIFF;
    else if ((m.pose == P_THROW || m.pose == P_CATCH || m.pose == P_KICK) && ++m.t < 14) {}
    else if (m.pose == P_STANCE && sp < 100) {}
    else m.pose = sp > 60 ? P_RUN : P_STAND;
}

// The whistle on a downed carrier: the goal lines decide touchdowns and safeties.
static void downAt(Play &p, int32_t x, int32_t y) {
    bool off = p.carrier < 0 || offense((uint8_t)p.carrier);
    if (off && y >= GOAL_OPP) dead(p, E_TD, x, y);
    else if (!off && y <= GOAL_OWN) dead(p, E_TD, x, y);
    else if (off && y <= GOAL_OWN) dead(p, p.kicked || p.intercepted ? E_TOUCHBACK : E_SAFETY, x, y);
    else if (!off && y >= GOAL_OPP) dead(p, E_TOUCHBACK, x, y);
    else dead(p, E_TACKLE, x, y);
}

// ------------------------------------------------------------------ the hit
// A dive that reaches the carrier. The tier is how hard they met (closing
// speed, units a tick): CPU against CPU about 70 % wraps, 24 % big hits and
// 6 % crushes (test_game prints the shares; recalibrate when the dive
// changes); 4 is the human's perfect dive.
uint8_t forceTier;
enum { HOW_DIVE, HOW_PERFECT, HOW_ARM };
static const int32_t HIT_BIG = 926, HIT_CRUSH = 996;
// The flight: the knock is the closing speed x FLY/16 (head on at full tilt
// he flies three sprites, from behind he barely moves), at least KN_MIN by
// tier (a sack, a forced tier and the perfect hit always fly), at most KN_MAX
// (1.4 px a tick); from TUMBLE_KN he turns head over heels.
static const int32_t FLY = 9, KN_MAX = 880, TUMBLE_KN = 256;
static const int16_t KN_MIN[4] = {0, 420, 560, 720};           // by tier 1-4
static const uint8_t FUMBLE[4] = {0, 8, 16, 16};               // by tier 1-4, /256: about 1.1 % of tackles
static void hit(Play &p, uint8_t j, uint8_t how) {
    uint8_t ci = (uint8_t)p.carrier;
    Man &c = p.m[ci], &d = p.m[j];
    if (d.fl & F_BEATEN) return;                               // juked: he flies on by
    int32_t rel = dist(d.vx - c.vx, d.vy - c.vy);
    uint8_t tier = how == HOW_PERFECT ? 4 : how == HOW_ARM ? 1 : rel >= HIT_CRUSH ? 3 : rel >= HIT_BIG ? 2 : 1;
    bool sack = passing(p) && c.y < p.los;
    if (sack) {                                                // at least big; harder from his blind side
        if (tier < 2) tier = 2;
        if (d.y < c.y && tier < 3) tier++;
    }
    if (forceTier) { tier = forceTier; forceTier = 0; }
    // A strong runner sometimes bounces off a wrap or a big hit (an arm tackle often).
    int16_t brk = (int16_t)(28 + (sideOf(p, ci).power - sideOf(p, j).power) * 4 + (how == HOW_ARM ? 64 : 0));
    if (tier < 3 && how != HOW_PERFECT && roll(p) < brk) {
        p.events |= V_BREAK; p.hitter = (int8_t)j;
        c.vx = (int16_t)(c.vx + d.vx / 4); c.vy = (int16_t)(c.vy + d.vy / 4);
        c.st |= HELD; c.cool = 8; c.fl |= F_STIFF;                       // he stumbles on, stiff-arming
        d.vx = (int16_t)(-d.vx / 3); d.vy = (int16_t)(-d.vy / 3);        // the hitter bounces onto his back
        d.act = A_GROUND; d.at = (uint8_t)(groundT(sideOf(p, j).skill) - 30); d.z = 0; d.cool = 0;
        d.st = (uint8_t)((d.st & ~(DIVING | LUNGE)) | STUN);
        return;
    }
    p.events |= V_TACKLE;
    p.tier = tier; p.hitter = (int8_t)j; p.victim = (int8_t)ci; d.fl |= F_HIT;
    if (roll(p) < FUMBLE[tier - 1]) {
        p.fumbled = 1; p.events |= V_FUMBLE;
        p.turnover = offense(ci);          // the hitter's side falls on it
        give(p, (int8_t)j, 0);
    }
    c.st = (uint8_t)((c.st & ~(DIVING | LUNGE)) | DOWNED); d.st = (uint8_t)((d.st & ~(DIVING | LUNGE)) | DOWNED);
    if (sack) p.events |= V_SACK, p.sacked = 1;
    // The spot, from the speed he had (the knock below never moves it).
    int32_t fall = clamp((int32_t)c.vy * 8, -YD, YD);
    downAt(p, c.x, c.y + (offense(ci) == (fall > 0) ? fall : 0));
    // The knock: along the hitter's momentum (3 x his, + the carrier's own; a
    // sacked passer goes back), as hard as they met. Cosmetic: the spot is set.
    int32_t kx = 3 * d.vx + c.vx, ky = 3 * d.vy + c.vy;
    if (sack) { kx /= 2; ky = -(dist(kx, ky) + 1); }
    if (!kx && !ky) ky = -1;
    int32_t k = dist(kx, ky), kn = clamp(rel * FLY / 16, KN_MIN[tier - 1], KN_MAX);
    c.vx = (int16_t)(kx * kn / k); c.vy = (int16_t)(ky * kn / k);
    // In the air T ticks (t), up to kn/80 px (want); at rest about T + 5 ticks of
    // the knock on (T + 6 with the hop): g, the pile's spot and the camera's aim.
    uint8_t T = (uint8_t)(kn / 48 + 6), r;
    if (T > 20) T = 20;
    r = (uint8_t)(T + 5 + (T >= 9));
    c.t = T; c.want = (uint8_t)(kn / 80); c.cool = 0;
    c.gx = clamp(c.x + c.vx * r, -3 * YD, FIELD_W + 3 * YD); c.gy = clamp(c.y + c.vy * r, -3 * YD, FIELD_L + 3 * YD);
    c.act = A_HIT; c.at = 0; c.pose = P_HIT; c.face = kx >= 0 ? 1 : 3;   // face: the way he tumbles
    // The tackler wraps him up and rides him down, glued a third of a yard
    // behind (g: the offset), or, when he tumbles, goes down where they met.
    if (kn < TUMBLE_KN) {
        d.act = A_RIDE; d.pose = P_DIVE;
        d.gx = -kx * (YD / 3) / k; d.gy = -ky * (YD / 3) / k;
        d.x = c.x + d.gx; d.y = c.y + d.gy;
    } else { d.act = A_LIE; d.vx = (int16_t)(c.vx / 3); d.vy = (int16_t)(c.vy / 3); d.z = 0; d.pose = P_DOWN; }
}

// A CPU carrier sees a dive coming: sometimes he jukes, `at` (> 0) ticks from
// now (his own clock: a good one in the window, a rookie early or late). More
// often when his call won the matchup, less when it lost.
static void sense(Play &p, int16_t at) {
    uint8_t ci = (uint8_t)p.carrier;
    if (roll(p) < 16 + sideOf(p, ci).skill * 6 + (offense(ci) ? p.adv * 24 : 0)) p.m[ci].at = (uint8_t)at;
}

// Diver j winds up on the carrier: the token is his for gap ticks.
static void startSet(Play &p, uint8_t j) {
    Man &d = p.m[j];
    uint8_t ci = (uint8_t)p.carrier, sk = sideOf(p, j).skill, h = (uint8_t)((17 - sideOf(p, ci).skill) / 2);
    d.act = A_SET; d.at = 0; d.fl = 0; d.mate = (int8_t)ci; d.st |= LUNGE;
    p.nextSet = (uint16_t)(p.tick + gap(sk));
    if (ci != (uint8_t)p.human) sense(p, (int16_t)(setT(sk) - 3 + roll(p) % (2 * h + 1) - h));
}

// The dives (each SET waits for the token: at most maxThreats coming at once,
// gap ticks apart, the best placed first), their hands in the air, and arm
// tackles: nobody runs through a man standing in his way.
static void contact(Play &p) {
    if (p.carrier < 0) return;
    uint8_t ci = (uint8_t)p.carrier;
    const Man &c = p.m[ci];
    uint8_t sk = p.side[offense(ci) ? 1 : 0].skill, T0 = setT(sk), threats = 0;
    int8_t best = -1; int32_t bpd = reach(sk) - YD / 2;
    for (uint8_t j = 0; j < N && p.phase == 1; j++) {
        Man &d = p.m[j];
        if (sameSide(j, ci)) continue;
        if (d.act == A_SET || d.act == A_AIR) {
            if (d.mate == (int8_t)ci && (d.act == A_SET || d.at < 10)) threats++;
            // In the air: his hands (two ticks ahead of him) against the carrier.
            if (d.act == A_AIR && d.at > HIT_ON && d.at <= HIT_OFF + 1 && !(d.fl & (F_BEATEN | F_COSMETIC))) {
                int32_t hd = dist(c.x - d.x - d.vx * 2, c.y - d.y - d.vy * 2);
                if (hd < (d.fl & F_HUMAN ? HIT_R_HUMAN : HIT_R)) hit(p, j, d.fl & F_PERFECT ? HOW_PERFECT : HOW_DIVE);
            }
            continue;
        }
        if (d.act || (d.st & (DOWNED | STUN | ENGAGED)) || d.cool) continue;
        int32_t dd = dist(d.x - c.x, d.y - c.y);
        if (dd < ARM_R) { hit(p, j, HOW_ARM); continue; }
        bool read = p.tick >= react(p) || passing(p) || (p.defense == RUSH && j < CL);   // blitzers attack at once
        if (j == (uint8_t)p.human || p.grace || !read || dd >= 8 * YD) continue;   // the human dives with A
        // Where he will be when the wind-up ends, against how far this man can dive.
        int32_t pd = dist(c.x + c.vx * T0 - d.x, c.y + c.vy * T0 - d.y);
        if (pd < bpd) { bpd = pd; best = (int8_t)j; }
    }
    // Two at once (one for a rookie side), three in the red zone.
    bool red = offense(ci) ? c.y > GOAL_OPP - 20 * YD : c.y < GOAL_OWN + 20 * YD;
    if (best >= 0 && p.phase == 1 && threats < (sk < 8 ? 1 : 2 + red) && p.tick >= p.nextSet) startSet(p, (uint8_t)best);
}

// The juke: a cut your pad's way, else square to the diver's line, away from
// where his dive lands. Against each dive coming at him: in its
// window he is beaten for sure (V_PERFECT); late it is only the cut, and the
// next juke waits longer. Your press before his lock (he is still aiming, and
// re-aims) cuts nothing: it is only a tap, and the next juke waits 30 ticks.
// Whether he cut.
static bool juke(Play &p, uint8_t ci) {
    Man &c = p.m[ci];
    uint8_t cd = 255; int8_t first = -1;
    for (uint8_t j = 0; j < N; j++) {
        Man &d = p.m[j];
        if (d.mate != (int8_t)ci || sameSide(j, ci) || !(d.act == A_SET || (d.act == A_AIR && d.at < 12)) || (uint32_t)(d.x - c.x + 6 * YD) > 12 * YD || (uint32_t)(d.y - c.y + 6 * YD) > 12 * YD) continue;
        if (first < 0) first = (int8_t)j;
        uint8_t r = 30;
        if ((d.fl & F_LOCKED) && (d.act == A_SET || d.at <= WIN_AFTER)) { d.fl |= F_BEATEN; p.events |= V_PERFECT; r = 10; }
        else if (d.act == A_AIR) r = 20;
        if (r < cd) cd = r;
    }
    if (first < 0) return false;                               // nothing coming: B is a tap
    p.jukeCD = cd;
    if (cd == 30 && ci == (uint8_t)p.human) return false;      // early: only a tap
    const Man &d = p.m[first];
    int32_t fx = d.y - c.y, fy = c.x - d.x;
    if ((fx >> 6) * ((c.x - d.gx) >> 6) + (fy >> 6) * ((c.y - d.gy) >> 6) < 0) { fx = -fx; fy = -fy; }
    if (ci == (uint8_t)p.human && !p.idle) { fx = c.gx - c.x; fy = c.gy - c.y; }   // you steer: along the pad
    shove(c, fx, fy, JUKE_V);
    c.st |= JUKED; c.cool = 12; p.events |= V_JUKE;
    return true;
}

// Debug (the hook's Y): the nearest foe free to go winds up on the carrier now.
void forceSet(Play &p) {
    if (p.phase != 1 || p.carrier < 0) return;
    uint8_t ci = (uint8_t)p.carrier;
    const Man &c = p.m[ci];
    int8_t best = -1; int32_t bd = 0x7FFFFFFF;
    for (uint8_t j = 0; j < N; j++) {
        const Man &d = p.m[j];
        if (sameSide(j, ci) || d.act || j == (uint8_t)p.human || (d.st & (DOWNED | STUN | ENGAGED))) continue;
        int32_t dd = dist(d.x - c.x, d.y - c.y);
        if (dd < bd) { bd = dd; best = (int8_t)j; }
    }
    if (best >= 0) { p.m[best].cool = 0; startSet(p, (uint8_t)best); }
}

static bool outOfBounds(int32_t x) { return x < 0 || x > FIELD_W; }

static void catchBall(Play &p) {
    Ball &b = p.b;
    int8_t t = b.target;
    if (b.target >= 0 && (!p.thrown || b.T <= 8)) {   // a pitch or a snap: always home
        // The snap to the punter or the holder: a defending human keeps the man his
        // call features (not give(), as in snap()).
        if (t == QB && p.humanSide == 1) { b.state = B_HELD; b.holder = p.carrier = t; }
        else give(p, t, t == QB ? 0 : V_HANDOFF);
        return;
    }
    // The pass: the receiver against the nearest defender at the spot.
    int32_t rd = t >= 0 ? dist(p.m[t].x - b.x1, p.m[t].y - b.y1) : 0x7FFFFFF;
    int8_t def = -1; int32_t dd = 0x7FFFFFF;
    for (uint8_t j = 5; j < N; j++) {
        if (p.m[j].st & (DOWNED | STUN)) continue;
        int32_t d = dist(p.m[j].x - b.x1, p.m[j].y - b.y1);
        if (d < dd) { dd = d; def = (int8_t)j; }
    }
    uint8_t r = roll(p);
    if (def >= 0 && dd < YD * 5 / 4 && dd < rd && r < 40 + p.side[1].skill * 6) {
        give(p, def, V_INT); p.turnover = 1; p.intercepted = 1;
        return;
    }
    int16_t cat = (int16_t)(240 - rd / 64);
    if (dd < YD * 3 / 2) cat -= (int16_t)((YD * 3 / 2 - dd) / 48);
    bool drop = rd > YD * 2 || roll(p) >= cat;
    if (drop && dd < YD) p.events |= V_SWAT;
    if (drop || outOfBounds(p.m[t].x)) { dead(p, E_INCOMPLETE, p.ballX, p.los); return; }
    p.m[t].pose = P_CATCH; p.m[t].t = 0;
    p.m[t].vx /= 2; p.m[t].vy /= 2;
    p.crossed = 1;
    give(p, t, V_CATCH);
    if (p.m[t].y >= GOAL_OPP) dead(p, E_TD, p.m[t].x, p.m[t].y);
}

static void flight(Ball &b) {
    if (b.t < b.T) b.t++;
    int32_t s = b.T ? (int32_t)b.t * 256 / b.T : 256;
    b.x = b.x0 + (b.x1 - b.x0) * s / 256; b.y = b.y0 + (b.y1 - b.y0) * s / 256;
    b.z = (int32_t)b.peak * YD * 4 * s / 256 * (256 - s) / 256 + YD;
}

// The kicks: the kicker's foot meets the ball, then its flight and landing.
static void kicks(Play &p) {
    if (!kickPlay(p)) return;
    Ball &b = p.b;
    uint8_t k = p.call == KICKOFF ? RB : p.call == PUNT ? QB : RB;
    Man &km = p.m[k];
    if (!p.kicked) {
        if (p.call == KICKOFF) goal(km, p.ballX, p.los, p.tick > 10 ? 220 : 0);
        if (p.tick < (p.call == FIELDGOAL ? 40 : 36)) return;
        uint8_t q = p.kickPower;
        b.state = B_KICK; b.holder = -1; p.carrier = -1; p.kicked = 1; p.events |= V_KICK;
        b.x0 = b.x = p.call == KICKOFF ? p.ballX : km.x; b.y0 = b.y = p.call == KICKOFF ? p.los : km.y;
        b.t = 0;
        km.pose = P_KICK; km.t = 0;
        if (p.call == FIELDGOAL) {
            // Range grows with the meter; a poor swing hooks it wide.
            int32_t range = (22 + q * 36 / 255) * YD;
            int32_t wide = q < 90 ? (q & 1 ? 5 : -5) * YD : ((int32_t)(rnd(p.rng) % 5) - 2) * YD / 2;
            b.x1 = MID_X + wide; b.y1 = b.y0 + range; b.T = 70; b.peak = 8;
        } else {
            int32_t yards = p.call == KICKOFF ? 40 + q * 28 / 255 : 28 + q * 27 / 255;
            b.x1 = clamp(b.x0 + ((int32_t)(rnd(p.rng) % 17) - 8) * YD, 2 * YD, FIELD_W - 2 * YD);
            b.y1 = b.y0 + yards * YD; b.peak = 18;
            // The hang: 70 + q/4 ticks, but at least the returner's run to the spot (a
            // tick per 512: his top pace under a kick in think() is 537-556 at speed
            // 6-11, and the ball law's start fits in the margin), so he is under it when
            // it comes down (the catch puts him on the ball: a weak kick with the short
            // hang warped him up to 13 yd; test_game's kickCatch pins it). A shank hangs.
            b.T = (uint16_t)clamp(dist(b.x1 - p.m[S].x, b.y1 - p.m[S].y) / 512, 70 + q / 4, 999);
        }
        return;
    }
    if (b.state != B_KICK) return;
    flight(b); b.z -= YD;
    if (p.call == FIELDGOAL) {
        if (b.y >= FIELD_L || b.t >= b.T) {
            bool good = b.y >= FIELD_L && b.x > MID_X - 3 * YD && b.x < MID_X + 3 * YD;
            dead(p, good ? E_FG_GOOD : E_FG_MISS, p.ballX, p.los);
        }
        return;
    }
    if (b.t < b.T) return;
    // Down it comes: the returner fields it (a touchback in the end zone).
    if (b.y >= GOAL_OPP) { dead(p, E_TOUCHBACK, b.x, b.y); return; }
    p.m[S].x = b.x; p.m[S].y = b.y;
    p.turnover = 1;
    give(p, S, V_CATCH);
}

static void human(Play &p, const Pad &pad) {
    if (p.human < 0 || p.humanSide > 1) return;
    uint8_t h = (uint8_t)p.human;
    Man &m = p.m[h];
    bool steering = pad.dx || pad.dy;
    if (steering) p.idle = 0; else if (p.idle < 255) p.idle++;
    // Stuck on a block: mash A to beat it sooner (the back's pickup, else the center's).
    if (m.st & ENGAGED) { uint8_t &k = m.mate == RB ? p.m[RB].t : p.sackT; if (pad.a && k > 10) k -= 6; return; }
    if (m.st & (DOWNED | STUN | DIVING)) return;
    bool carrying = h == (uint8_t)p.carrier;
    // The passer picks his man with the pad, throws with A, tucks it with B.
    if (carrying && passing(p)) {
        if (pad.dx < 0) { p.sel = WL; p.selLock = 1; }
        if (pad.dx > 0) { p.sel = WR; p.selLock = 1; }
        if (pad.dy > 0) { p.sel = RB; p.selLock = 1; }
        if (pad.a && p.sel >= 0) throwTo(p, (uint8_t)p.sel);
        if (pad.b) p.crossed = 1;
        return;
    }
    // The handoff call: A at the mesh gives it now (it goes anyway).
    if (carrying && h == QB && p.call == HANDOFF && !p.crossed) {
        if (pad.a && dist(p.m[RB].x - m.x, p.m[RB].y - m.y) < 3 * YD) pitch(p, RB);
        return;
    }
    if (steering) goal(m, m.x + pad.dx * 6 * YD, m.y - pad.dy * 6 * YD);
    else if (p.idle < 20) goal(m, m.x + m.vx * 6, m.y + (offense(h) ? 6 : -6) * YD, carrying ? 200 : 0);
    // B: with a dive coming at your carrier, the juke; else a tap, a kick the
    // way he faces (the pad; let go, his run). Standing still there is no way
    // to kick him: the tap waits (no meter, no sound).
    int32_t fx = m.vx, fy = m.vy;
    if (steering) { fx = m.gx - m.x; fy = m.gy - m.y; }
    if (pad.b && !(carrying && !p.jukeCD && juke(p, h)) && (fx | fy) && !p.tapCD) {
        if (p.charge >= CH_MIN) release(p, m, fx, fy);             // a charged drift fires with it (an uncharged one charges on)
        shove(m, fx, fy, TAP_V); p.tapCD = TAP_CD; p.events |= V_TURBO;
    }
    if (carrying) return;                                          // A does nothing while he carries
    // On defense: A dives at the carrier (within 5 yd), at once (no wind-up
    // for the human): at where he will be, the pad nudging it (or, pointed
    // away, along the pad), no steering after.
    if (pad.a && p.carrier >= 0) {
        const Man &c = p.m[p.carrier];
        int32_t d = dist(c.x - m.x, c.y - m.y);
        if (d < 5 * YD) {
            int32_t ax = c.x + c.vx * (d / 1024) - m.x, ay = c.y + c.vy * (d / 1024) - m.y, l = dist(ax, ay) + 1, dx = ax, dy = ay;
            if (pad.dx || pad.dy) {
                int32_t px = pad.dx * YD, py = -pad.dy * YD;
                if (pad.dx * ax < pad.dy * ay) { dx = px; dy = py; }
                else { dx = ax * 3 * YD / l + px; dy = ay * 3 * YD / l + py; }
            }
            int32_t f = clamp(l + 3 * YD / 4, 3 * YD / 2, reach(10)) * 256 / (dist(dx, dy) + 1);
            m.gx = m.x + (dx * f >> 8); m.gy = m.y + (dy * f >> 8);
            m.mate = p.carrier;
            m.fl = (uint8_t)(F_HUMAN | (d >= YD && d <= YD * 11 / 5 && !(c.st & JUKED) ? F_PERFECT : 0));   // from the gold ring
            launch(p, h);
            // The carrier may see it coming: too late for anything but a cut.
            sense(p, (int16_t)(12 - sideOf(p, (uint8_t)p.carrier).skill * 2 / 3));   // 2..9 ticks (skill 15..4)
        }
    }
}

void step(Play &p, const Pad &pad) {
    p.events = 0; p.drift = 0;
    if (p.phase != 1) return;
    p.tick++;
    if (p.grace) p.grace--;
    if (p.jukeCD) p.jukeCD--;
    if (p.tapCD) p.tapCD--;
    if (p.boost) p.boost--;
    human(p, pad);
    if (p.qte) p.qte--;                                    // after the human's B: the window is the qte ticks
    // A CPU carrier's planned juke comes due.
    if (p.carrier >= 0 && !p.m[p.carrier].act && p.m[p.carrier].at && !--p.m[p.carrier].at) juke(p, (uint8_t)p.carrier);
    for (uint8_t i = 0; i < N; i++) {
        Man &m = p.m[i];
        if (m.cool && !--m.cool) { m.st &= ~(STUN | JUKED | HELD); m.fl &= ~F_STIFF; }
        think(p, i);
    }
    quarterback(p);
    // The protection: the center holds the rusher until the clock runs out.
    if (p.m[C].st & ENGAGED) {
        uint8_t hold = p.call == PASS ? p.sackT : (p.adv < 0 ? 40 : 90);
        if (p.tick >= hold) {
            p.m[C].st &= ~ENGAGED; p.m[DL].st &= ~ENGAGED; p.m[C].mate = p.m[DL].mate = -1;
            p.m[C].st |= STUN; p.m[C].cool = 30;
        } else {
            p.m[DL].x = p.m[C].x; p.m[DL].y = p.m[C].y + YD * 3 / 4;
        }
    }
    if (p.sack && passing(p)) p.sack--;
    // The back picks up the blitzer: a block that holds a while.
    if (p.call == PASS && !p.thrown && !(p.m[RB].st & ENGAGED) && !p.m[LB].act && !(p.m[LB].st & (ENGAGED | DIVING | DOWNED)) && p.m[RB].t < 2 &&
        dist(p.m[RB].x - p.m[LB].x, p.m[RB].y - p.m[LB].y) < YD * 5 / 4) {
        p.m[RB].st |= ENGAGED; p.m[LB].st |= ENGAGED; p.m[RB].mate = LB; p.m[LB].mate = RB;
        p.m[RB].t = (uint8_t)(70 + p.side[0].power * 4 - p.side[1].power * 3);
    }
    if (p.m[RB].mate == LB && (p.m[RB].st & ENGAGED)) {
        if (--p.m[RB].t <= 1 || p.thrown) { p.m[RB].st &= ~ENGAGED; p.m[LB].st &= ~ENGAGED; p.m[RB].mate = p.m[LB].mate = -1; p.m[RB].t = 2; }
        else { p.m[LB].x = p.m[RB].x; p.m[LB].y = p.m[RB].y + YD * 3 / 4; }
    }
    // The handoff: the exchange at the mesh.
    if (p.call == HANDOFF && p.carrier == QB && !p.crossed && dist(p.m[RB].x - p.m[QB].x, p.m[RB].y - p.m[QB].y) < YD * 3 / 2) pitch(p, RB);
    // Chips: a blocker on a defender slows him while the ball is on the move.
    if (p.carrier >= 0 && p.carrier != QB) {
        bool o = offense((uint8_t)p.carrier);
        for (uint8_t i = 0; i < N; i++) {
            if (offense(i) != o || i == (uint8_t)p.carrier || i == QB || (p.m[i].st & (DOWNED | STUN))) continue;
            for (uint8_t j = 0; j < N; j++) {
                Man &d = p.m[j];
                if (offense(j) == o || d.act || (d.st & (DOWNED | DIVING)) || dist(d.x - p.m[i].x, d.y - p.m[i].y) > YD) continue;
                if (!(d.st & HELD)) { d.st |= HELD; d.cool = (uint8_t)(16 + p.side[o ? 0 : 1].power); }
            }
        }
    }
    for (uint8_t i = 0; i < N; i++) move(p, i);
    kicks(p);
    Ball &b = p.b;
    if (b.state == B_AIR) { flight(b); if (b.t >= b.T) catchBall(p); }
    else if (b.state == B_HELD && b.holder >= 0) { b.x = p.m[b.holder].x; b.y = p.m[b.holder].y; b.z = YD; }
    if (p.phase != 1 || p.carrier < 0) return;
    const Man &c = p.m[p.carrier];
    if (c.y > p.los && offense((uint8_t)p.carrier)) p.crossed = 1;
    bool off = offense((uint8_t)p.carrier);
    if ((off && c.y >= GOAL_OPP) || (!off && c.y <= GOAL_OWN)) { dead(p, E_TD, c.x, c.y); return; }
    if (outOfBounds(c.x)) { downAt(p, clamp(c.x, 0, FIELD_W), c.y); if (p.end == E_TACKLE) p.end = E_OUT; return; }
    contact(p);
    if (p.tick > 1500) dead(p, E_TACKLE, c.x, c.y);
}

// ------------------------------------------------------------------ after the whistle
// The play settles: the victim flies (hit()'s knock), tumbles and lands, the
// tackler rides him down, dives in the air land, the pile goes on, everyone
// else pulls up and looks at it. Never the result (end, endX, endY,
// turnover); no RNG draws (the late hit reads the rng as the play left it).
// The dogpile: men of the tackling side (PILE[tier], 3 on a sack) run in to
// where the victim comes to rest (his g), load and dive on, one every 8 ticks
// from S6, each landing a layer up at his slot (Man.mate; 1/8 yd: beside and
// behind him). When the human is the one tackled, the last may come 18 ticks
// late: a late hit (F_LATE, the only V_LATE; the whistle does not wait for him).
static const uint8_t PILE[4] = {1, 2, 3, 3};                  // by tier 1-4
static const int8_t SLOT[3][2] = {{-4, 2}, {4, 3}, {0, 5}};

static void pileOn(Play &p, uint8_t i, uint8_t late) {
    Man &m = p.m[i];
    m.fl = (uint8_t)(F_COSMETIC | late); m.mate = (int8_t)p.pilers++;
}

void settle(Play &p, const Pad &) {
    p.events = 0;
    if (p.phase != 2) return;
    if (p.after < 250) p.after++;
    uint8_t S = p.after, busy = 0;
    const Man *v = p.victim >= 0 ? &p.m[p.victim] : nullptr;
    if (v) {
        // Who piles on: the nearest free man of the other side (the tackler's)
        // to the rest point, on the schedule (never the human's man), near
        // enough to land by the S56 whistle: 6 yd for the first, 5 the second,
        // 4 the third (a blocked man stays out: his HELD never wears off after
        // the whistle). The whistle waits for the victim to land.
        bool vo = offense((uint8_t)p.victim);
        uint8_t k = p.pilers, mp = p.sacked ? 3 : PILE[p.tier - 1];
        int8_t best = -1; int32_t bd = (12 - 3 * k) * (YD / 2);
        busy = v->act == A_HIT || v->act == A_TUMBLE;
        for (uint8_t j = 0; j < N; j++) {
            const Man &o = p.m[j];
            int32_t d = dist(o.x - v->gx, o.y - v->gy);
            if (offense(j) == vo || o.act || (o.fl & F_COSMETIC) || (o.st & (DOWNED | STUN | ENGAGED | HELD))) continue;
            if (j != (uint8_t)p.human && d < bd) { bd = d; best = (int8_t)j; }
        }
        // The late one, one time in two: the rng's low bit (fixed after the whistle).
        uint8_t late = k + 1 == mp && p.victim == p.human && (p.rng & 1) ? F_LATE : 0;
        if (best >= 0 && k < mp && S == 6 + 8 * k + (late ? 18 : 0)) pileOn(p, (uint8_t)best, late);
    }
    for (uint8_t i = 0; i < N; i++) {
        Man &m = p.m[i];
        bool pile = m.fl & F_COSMETIC;
        if (pile && !(m.fl & F_LATE) && m.act != A_LIE) busy = 1;     // the whistle waits for him
        if (pile && !m.act) {
            // A piler runs in (as in play), and 2.5 yd out loads up: the same tell as a dive.
            goal(m, v->gx, v->gy);
            move(p, i);
            if (dist(v->gx - m.x, v->gy - m.y) < 5 * YD / 2) { m.act = A_SET; m.pose = P_LOAD; }
            continue;
        }
        // Momentum carries: no friction in the air, the fallen dig in, the rest
        // pull up; the scorer rolls on through the end zone (Game.h: ROLL_SLOW,
        // WALL_V), 1/64 a tick while he is fast, then he glides to a stop.
        bool scorer = p.end == E_TD && i == (uint8_t)p.carrier && !m.act;
        slide(m, m.act == A_HIT || m.act == A_TUMBLE ? 64 : (m.st & DOWNED) || m.act ? 52 : !scorer ? 56 : dist(m.vx, m.vy) > ROLL_SLOW ? 63 : 60);
        // At either wall (slide()'s clamp, 3 yd past the end lines: one unsigned compare).
        if (scorer && (uint32_t)(m.y + 3 * YD - 1) >= (uint32_t)(FIELD_L + 6 * YD - 1)) {
            // The wall (where slide() stops everyone): fast enough, BLAMMO. He
            // bounces off at least 320 (head over heels: TUMBLE_KN) on the hit's
            // flight (A_HIT: 14 ticks up to 10 px, the hop, then he lies); else he stops.
            if ((m.vy < 0 ? -m.vy : m.vy) >= WALL_V) {
                p.events |= V_WALL; p.lander = i;
                m.vx = (int16_t)(m.vx / 2); m.vy = (int16_t)(-m.vy / 4 - (m.vy > 0 ? 320 : -320));
                m.act = A_HIT; m.at = 0; m.cool = 0; m.t = 14; m.want = 10; m.pose = P_HIT;
            } else m.vy = 0;
        }
        switch (m.act) {
        case A_SET:
            if (pile) {                               // 4 ticks loaded, then the dive at his slot
                if (++m.at >= 4) {
                    // 13/16 friction over 10 ticks covers 4.67 starts: 3/16 lands him there.
                    const int8_t *s = SLOT[m.mate];
                    m.vx = (int16_t)((v->gx + s[0] * 512 - m.x) * 3 >> 4); m.vy = (int16_t)((v->gy + s[1] * 512 - m.y) * 3 >> 4);
                    m.act = A_AIR; m.at = 0; m.pose = P_DIVE;
                }
            } else { m.act = A_NONE; m.at = 0; m.st &= ~LUNGE; m.pose = P_RUN; }
            break;
        case A_AIR:                                   // a dive finishing (no hitbox), or a piler's at double speed to his layer
            m.z = (int8_t)(AIRZ[m.at] + (p.layers + 1) * m.at * pile / 10);
            if ((m.at = (uint8_t)(m.at + 1 + pile)) >= AIR_T) {
                m.act = A_LIE; m.z = 0;
                if (!pile) land(p, i);
                else {
                    m.z = (int8_t)(2 * ++p.layers); p.lander = i;
                    p.events |= m.fl & F_LATE ? V_PILE | V_LATE : V_PILE;   // the late one (after the whistle): a late hit
                }
            }
            break;
        case A_SKID:
            m.act = A_LIE;
            break;
        case A_HIT:                                   // the hit's frame ends: he flies, head over heels from TUMBLE_KN
            m.act = A_TUMBLE;
            if (dist(m.vx, m.vy) >= TUMBLE_KN) m.pose = P_TUMBLE;
            break;
        case A_TUMBLE: {
            // Up an arc of t ticks to want px (from tick cool), a quarter turn
            // every 3 ticks (P_TUMBLE); he lands on a lying quarter (at / 3
            // even). A flight of 9+ ticks hops once: 6 ticks at half speed,
            // a quarter of the lift, two more quarter turns.
            uint8_t T = m.t, a = (uint8_t)(++m.at - m.cool);
            if (a < T) m.z = (int8_t)(m.want * 4 * a * (T - a) / (T * T));
            else {
                m.z = 0; land(p, i);
                m.at = (uint8_t)((m.at + 3) / 6 * 6);
                if (T >= 9) { m.t = 6; m.want /= 4; m.cool = m.at; m.vx /= 2; m.vy /= 2; }
                else { m.act = A_LIE; if (m.pose == P_HIT) m.pose = P_DOWN; }
            }
            break;
        }
        case A_RIDE:                                  // glued on the victim's back (g: the offset) until he lies
            m.x = v->x + m.gx; m.y = v->y + m.gy; m.vx = v->vx; m.vy = v->vy;
            m.z = (int8_t)(v->z + 2);
            if (v->act == A_LIE) { m.act = A_LIE; m.z = 0; m.pose = P_DOWN; }
            break;
        case A_NONE:                                  // pulled up: stand and look at the pile
            if (m.pose == P_RUN && dist(m.vx, m.vy) < 120) { m.pose = P_STAND; if (v) faceTo(m, v->x - m.x, v->y - m.y); }
            break;
        default: actTick(p, i);
        }
    }
    // The whistle: at once with nobody down, else once he has landed and the
    // pile is on (S56 at the latest).
    if (!p.whistleS && S >= (v ? 18 : 1) && (!busy || S >= 56)) { p.whistleS = S; p.events |= V_WHISTLE; }
}

// ------------------------------------------------------------------ the rulebook
static const int32_t Y100 = 100 * YD;
NOINLINE static int32_t hashX(int32_t x) { return clamp(x, HASH, FIELD_W - HASH); }

int8_t direction(const Game &g, uint8_t side) {
    bool far = g.quarter == 1 || g.quarter == 3 || g.quarter >= 5;
    return (side == 0) == far ? 1 : -1;
}

NOINLINE static void kickoffBy(Game &g, uint8_t side, uint8_t yard) {
    g.next = N_KICKOFF; g.kicker = side; g.poss = side;
    g.spot = yard * YD; g.ballX = MID_X; g.down = 1; g.toGain = Y100; g.running = 0;
}

void start(Game &g, uint8_t qlen, uint8_t receiver) {
    memset(&g, 0, sizeof g);
    g.quarter = 1; g.qlen = qlen; g.clock = (uint16_t)(qlen * 600);
    g.receiver = receiver;
    kickoffBy(g, (uint8_t)(receiver ^ 1), 35);
}

void place(const Game &g, int32_t &los, int32_t &ballX, int32_t &toGain) {
    los = GOAL_OWN + g.spot; ballX = g.ballX; toGain = GOAL_OWN + g.toGain;
}

static void firstDown(Game &g, int32_t spot) {
    g.spot = clamp(spot, YD, Y100 - YD); g.down = 1;
    g.toGain = g.spot + 30 * YD > Y100 ? Y100 : g.spot + 30 * YD;     // thirty yards: the Blitz rule
}

static void change(Game &g, int32_t spotForOld, int32_t x) {
    g.poss ^= 1;
    firstDown(g, Y100 - spotForOld);
    g.ballX = hashX(FIELD_W - x);
    g.running = 0;
}

static void endOfQuarter(Game &g) {
    if (g.clock || g.next == N_PAT) return;
    if (g.quarter == 1 || g.quarter == 3) { g.quarter++; g.clock = (uint16_t)(g.qlen * 600); g.running = 0; }
    else if (g.quarter == 2) g.next = N_HALFTIME;
    else if (g.quarter == 4 && g.score[0] == g.score[1]) {
        g.quarter = 5; g.clock = (uint16_t)(g.qlen * 600);                  // sudden death
        kickoffBy(g, g.receiver, 35);
    } else g.next = N_FINAL;
}

void secondHalf(Game &g) {
    g.quarter = 3; g.clock = (uint16_t)(g.qlen * 600);
    kickoffBy(g, g.receiver, 35);
}

void tick(Game &g) {
    static uint8_t sixth;
    if (g.next == N_PAT || !g.clock || ++sixth < 6) return;
    sixth = 0;
    g.clock--;
}

void runoff(Game &g) {
    if (!g.running || g.next != N_PLAY) return;
    g.clock = g.clock > 100 ? g.clock - 100 : 0;
    g.running = 0;
    endOfQuarter(g);
}

uint8_t toGo(const Game &g) { int32_t y = (g.toGain - g.spot + YD - 1) / YD; return (uint8_t)clamp(y, 1, 99); }
int8_t yardLine(const Game &g) { int32_t y = (g.spot + YD / 2) / YD; return (int8_t)(y <= 50 ? -y : 100 - y); }

NOINLINE static void score(Game &g, uint8_t side, uint8_t pts) {
    g.score[side] = (uint8_t)(g.score[side] + pts); g.lastPoints = pts;
}

void resolve(Game &g, const Play &p) {
    uint8_t off = g.poss, def = off ^ 1;
    int32_t ey = p.endY - GOAL_OWN, ex = p.endX;
    bool pat = g.next == N_PAT;
    g.lastPoints = 0; g.firstDown = 0; g.turnover = 0; g.gained = 0;
    if (!pat) g.next = N_PLAY;
    g.running = 0;
    if (pat) {
        if (p.end == E_FG_GOOD) score(g, off, 1);
        kickoffBy(g, off, 35);
        endOfQuarter(g);
        return;
    }
    switch (p.end) {
    case E_TD: {
        uint8_t side = p.turnover ? def : off;
        score(g, side, 6);
        if (!p.turnover) { g.gained = (int16_t)((Y100 - g.spot) / (YD / 16)); g.yards[off] = (int16_t)(g.yards[off] + (Y100 - g.spot) / YD); }
        else if (!p.kicked) g.takeaways[def]++;                  // (not a kick's return)
        g.poss = side; g.next = N_PAT;
        g.spot = Y100 - 15 * YD; g.ballX = MID_X; g.down = 1; g.toGain = Y100;
        if (g.quarter >= 5) g.next = N_FINAL;                    // sudden death
        break;
    }
    case E_SAFETY:
        score(g, def, 2);
        kickoffBy(g, off, 20);
        if (g.quarter >= 5) g.next = N_FINAL;
        break;
    case E_FG_GOOD:
        score(g, off, 3);
        kickoffBy(g, off, 35);
        if (g.quarter >= 5) g.next = N_FINAL;
        break;
    case E_FG_MISS: {
        int32_t kick = g.spot - 7 * YD;
        if (Y100 - kick < 20 * YD) kick = Y100 - 20 * YD;
        change(g, kick, g.ballX);
        break;
    }
    case E_TOUCHBACK:
        change(g, Y100 - (p.call == KICKOFF ? 25 : 20) * YD, MID_X);
        if (p.intercepted) { g.turnover = 1; g.takeaways[def]++; }
        break;
    case E_INCOMPLETE:
        if (++g.down > 4) { change(g, g.spot, g.ballX); g.turnover = 1; }
        break;
    default:
        if (p.turnover) {                     // a pick, a fumble or a kick return
            change(g, ey, ex);
            if (!p.kicked) { g.turnover = 1; g.takeaways[def]++; }
            break;
        }
        if (p.kicked) {                       // the returner lost it to the kicking side: theirs where they fell on it
            firstDown(g, ey); g.ballX = hashX(ex); g.turnover = 1; g.takeaways[off]++;
            break;
        }
        g.gained = (int16_t)((ey - g.spot) / (YD / 16));
        g.yards[off] = (int16_t)(g.yards[off] + (ey - g.spot) / YD);
        g.ballX = hashX(ex);
        if (ey >= g.toGain) { firstDown(g, ey); g.firstDown = 1; }
        else {
            g.spot = clamp(ey, YD, Y100 - YD);
            if (++g.down > 4) { change(g, g.spot, g.ballX); g.turnover = 1; break; }
        }
        g.running = p.end == E_TACKLE;
    }
    endOfQuarter(g);
}

// ------------------------------------------------------------------ the CPU's calls
static uint8_t habits[2][2][3];      // [human on offense / defense][early downs, late][call]

void resetHabits() { memset(habits, 0, sizeof habits); }
static uint8_t late(const Game &g) { return g.down >= 3; }
void learn(const Game &g, uint8_t call, bool offenseCall) {
    if (call > 2) return;
    uint8_t *h = habits[offenseCall ? 0 : 1][late(g)];
    if (h[call] > 200) { h[0] /= 2; h[1] /= 2; h[2] /= 2; }
    h[call] += 2;
}
// The human's likeliest call here, from habit (ties broken at random).
static uint8_t expect(const uint8_t *h, uint32_t seed) {
    uint8_t best = (uint8_t)(seed % 3);
    for (uint8_t k = 0; k < 3; k++) if (h[k] > h[best]) best = k;
    return best;
}

uint8_t cpuDefense(const Game &g, uint8_t level, uint32_t seed) {
    static const uint8_t COUNTER[3] = {DEEP, RUSH, CLOSE};       // what stops PASS, HANDOFF, QB RUN
    uint32_t r = seed;
    if ((rnd(r) & 255) < 70u + level * 60u) return COUNTER[expect(habits[0][late(g)], rnd(r))];
    return (uint8_t)(rnd(r) % 3);
}

static uint8_t fourth(const Game &g, uint8_t side) {
    int32_t togoal = (Y100 - g.spot) / YD;
    int8_t lead = (int8_t)(g.score[side] - g.score[side ^ 1]);
    bool desperate = g.quarter >= 4 && g.clock < 1200 && lead < 0 && lead < -3;
    if (desperate) return 255;
    if (togoal + 17 <= 50) return FIELDGOAL;
    if (togoal < 45 && toGo(g) <= 10) return 255;
    return PUNT;
}

uint8_t cpuOffense(const Game &g, uint8_t level, uint32_t seed) {
    static const uint8_t BEATS[3] = {PASS, HANDOFF, QBRUN};      // what beats CLOSE, DEEP, RUSH
    uint32_t r = seed;
    if (g.down == 4) { uint8_t f = fourth(g, 1); if (f != 255) return f; }
    if ((rnd(r) & 255) < 70u + level * 60u) return BEATS[expect(habits[1][late(g)], rnd(r))];
    return (uint8_t)(rnd(r) % 3);
}

uint8_t suggest(const Game &g) {
    if (g.down == 4 && g.next == N_PLAY) { uint8_t f = fourth(g, 0); if (f != 255) return f; }
    return (uint8_t)((g.down + g.spot / (7 * YD)) % 3);
}

}  // namespace fb
