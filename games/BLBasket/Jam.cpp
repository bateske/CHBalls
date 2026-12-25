// BLBasket's rules. The possession loop: secure the ball, make space, force
// a defender to commit, choose a finish, contest it, scramble, go again.
#pragma GCC optimize("Os")
#include "Jam.h"
#include <string.h>

namespace jam {
static int ab(int x) { return x < 0 ? -x : x; }
static int clamp(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static int len(int dx, int dy) { return (int)fix::hypot(dx, dy); }
static uint32_t rnd(Game &g) { g.seed = g.seed * 1664525u + 1013904223u; return g.seed >> 8; }
static int roll(Game &g, int n) { return (int)(rnd(g) % (uint32_t)n); }
static bool airborne(const Player &p) { return p.act >= SHOOT && p.act <= AIR; }
static bool down(const Player &p) { return p.act == FALL || p.act == INBOUNDER; }
static int gap(const Player &a, int x, int y) { return len(a.x - x, a.y - y); }
static int toRim(const Game &g, int i) { const Player &p = g.p[i]; return len(rimX(teamOf(i)) - p.x, RIM_Y - p.y); }

int value(int team, int x, int y) { return len(rimX(team) - x, RIM_Y - y) > ARC3 ? 3 : 2; }

static void emit(Game &g, uint8_t e, int who) {
    if (g.nev < 4) { g.ev[g.nev] = e; g.evWho[g.nev] = (uint8_t)who; ++g.nev; }
}
// The nearest upright member of `team` to a point (and how far).
static int nearest(const Game &g, int team, int x, int y, int &dist) {
    int best = -1; dist = 32000;
    for (int k = team * 2; k < team * 2 + 2; k++) {
        if (g.p[k].act == FALL) continue;
        int d = gap(g.p[k], x, y);
        if (d < dist) { dist = d; best = k; }
    }
    return best;
}
// An authored flight: floor and height lerp to the end point, plus an arc.
static void leap(Player &p, uint8_t act, int x1, int y1, int z1, int T, int peak) {
    p.act = act; p.t = 0; p.T = (uint8_t)T;
    p.x0 = p.x; p.y0 = p.y; p.z0 = p.z;
    p.x1 = (int16_t)clamp(x1, 120, W - 120); p.y1 = (int16_t)clamp(y1, 150, H - 150);
    p.z1 = (int16_t)z1; p.peak = (int16_t)peak;
}
static void fly(Player &p) {
    int t = ++p.t, T = p.T;
    if (t > T) t = T;
    p.x = (int16_t)(p.x0 + (p.x1 - p.x0) * t / T);
    p.y = (int16_t)(p.y0 + (p.y1 - p.y0) * t / T);
    p.z = (int16_t)(p.z0 + (p.z1 - p.z0) * t / T + 4 * p.peak * t * (T - t) / (T * T));
}
static void rollBall(Ball &b, int dx, int dy) {
    int d = len(dx, dy);
    if (d) fix::roll(b.rot, -dy * 16384 / d, dx * 16384 / d, clamp(d * 16384 / 120, 0, 7500));
    fix::orthonormalise(b.rot);
}
// Ballistic flight to a point in T ticks (gravity 3 mm/tick^2).
static void launch(Game &g, int x, int y, int z, int T) {
    Ball &b = g.ball;
    b.vx = (int16_t)((x - b.x) / T); b.vy = (int16_t)((y - b.y) / T);
    b.vz = (int16_t)((z - b.z + 3 * T * (T - 1) / 2) / T);
    b.flight = (uint8_t)T; g.owner = -1; g.cool = 8; g.tried = 0;
}
static void knock(Game &g, int victim, int fromFace) {
    Player &v = g.p[victim];
    if (g.owner == victim) {           // the ball squirts loose
        Ball &b = g.ball; b.state = LOOSE; g.owner = -1; g.last = (int8_t)victim; g.cool = 10;
        b.vx = (int16_t)(fromFace * 22); b.vy = (int16_t)(roll(g, 31) - 15); b.vz = 18;
    }
    v.act = FALL; v.t = 0; v.T = 44;
    v.x = (int16_t)clamp(v.x + fromFace * 300, 120, W - 120);
}
static void hold(Game &g);
void give(Game &g, int i) {
    Ball &b = g.ball; Player &p = g.p[i]; int t = teamOf(i);
    if (t != g.team || g.rimTouched) g.shotClock = SHOT_CLOCK;
    g.team = (uint8_t)t; g.owner = (int8_t)i; g.last = (int8_t)i; b.state = HELD;
    g.rimTouched = false; g.target = -1; g.shotValue = 0; g.holdT = 0;
    if (i) g.bufA = g.bufB = 0;        // no stale press carries into a teammate's or a rival's hands
    b.vx = b.vy = b.vz = 0; b.flight = 0;
    if (p.act == SWIPE || p.act == SHOVE) p.act = RUN;
    if (i != 1) g.request = 0;
    hold(g);
}
// ---- scoring, heat and fire ----
static void score(Game &g, int who, int pts, uint8_t e) {
    int t = teamOf(who);
    g.score[t] = (uint8_t)clamp(g.score[t] + pts, 0, 255);
    emit(g, e, who);
    Player &s = g.p[who];
    if (e != E_GOALTEND) {
        if (s.fire) { if (++s.fireMakes >= 4) { s.fire = false; s.heat = 0; emit(g, E_FIREOUT, who); } }
        else if (++s.heat >= 3) { s.fire = true; s.fireMakes = 0; emit(g, E_FIRE, who); }
        else if (s.heat == 2) emit(g, E_HEAT, who);
        g.p[who ^ 1].heat = 0;
    }
    for (int k = (1 - t) * 2; k < (1 - t) * 2 + 2; k++) {
        if (g.p[k].fire) emit(g, E_FIREOUT, k);
        g.p[k].fire = false; g.p[k].heat = 0;
    }
    g.team = (uint8_t)(1 - t); g.phase = SCORED; g.phaseT = 0; g.shotValue = 0;
    g.inbounder = (int8_t)((1 - t) * 2 + 1); g.scorer = (int8_t)who;
    Ball &b = g.ball; b.state = NET; g.owner = -1;
    b.x = rimX(t); b.y = RIM_Y; b.z = RIM_Z; b.vx = b.vy = 0; b.vz = -10;
}
static void missed(Game &g) {
    Player &s = g.p[g.shooter];
    if (!s.fire) s.heat = 0;
}
// ---- the ball's actions ----
static bool pass(Game &g, int from, bool turbo) {
    int to = from ^ 1; Player &p = g.p[from], &r = g.p[to];
    if (r.act == FALL) return false;
    int d = gap(p, r.x, r.y);
    int T = clamp(d / 105, 9, 27);
    if (turbo) T = T * 72 / 100 > 6 ? T * 72 / 100 : 6;
    // Lead the runner a little; never home in on them.
    int x = clamp(r.x + r.mvx * T * 2 / 3, 200, W - 200), y = clamp(r.y + r.mvy * T * 2 / 3, 250, H - 250);
    g.ball.state = PASS; g.target = (int8_t)to; g.last = (int8_t)from;
    launch(g, x, y, 420, T);
    p.poseT = 10; p.pose = THROW;
    if (airborne(p)) p.act = AIR;          // the dish keeps the flight; the score is gone
    else if (p.act != INBOUNDER) p.act = RUN;
    emit(g, E_PASS, from);
    return true;
}
static void release(Game &g, int i) {
    Player &p = g.p[i]; Ball &b = g.ball; int t = teamOf(i), rx = rimX(t), dir = attack(t);
    int d = len(rx - p.x0, RIM_Y - p.y0);
    g.shotValue = (uint8_t)value(t, p.x0, p.y0); g.shooter = (int8_t)i; g.last = (int8_t)i;
    // Region, release timing (the apex of the jump), contest, fire.
    int chance = d < 900 ? 215 : d < ARC3 ? 200 - (d - 900) * 45 / 1500 : d < 3300 ? 128 - (d - ARC3) / 30 : 98 - (d - 3300) / 12;
    int win = t == 0 && g.assist ? 5 : 3, err = ab(p.t - 17);
    chance += err <= win ? 26 : -clamp((err - win) * 7, 0, 30);
    int contest = 0;
    for (int k = (1 - t) * 2; k < (1 - t) * 2 + 2; k++) {
        const Player &o = g.p[k];
        int dd = gap(o, p.x, p.y);
        if (o.act == FALL || dd > 800) continue;
        int c = (800 - dd) * (o.z > 200 ? 110 : 70) / 800;
        if ((o.x - p.x) * dir < 0) c /= 2;          // behind the shooter
        if (c > contest) contest = c;
    }
    chance -= contest;
    if (p.fire) chance += 64;
    if (t) chance += (g.skill - 150) / 3 + (g.shotValue == 3 ? (g.nerve - 128) / 8 : 0);
    else if (g.assist && g.score[1] > g.score[0] + 4) chance += 15;
    chance = clamp(chance, 13, 243);
    g.shotGood = roll(g, 256) < chance;
    b.state = SHOT; b.x = p.x + p.face * 80; b.y = p.y; b.z = p.z + REACH + 100;
    int T = 26 + d / 110;
    g.airball = !g.shotGood && chance < 70 && roll(g, 3) == 0;
    if (g.shotGood) { g.aimX = (int16_t)rx; g.aimY = RIM_Y; g.aimZ = RIM_Z + 20; }
    else if (g.airball) { g.aimX = (int16_t)(rx - dir * 450); g.aimY = (int16_t)(RIM_Y + roll(g, 601) - 300); g.aimZ = RIM_Z - 250; }
    else {
        int side = roll(g, 4);                       // front, back or either side of the rim
        g.aimX = (int16_t)(rx + (side == 0 ? -dir * 190 : side == 1 ? dir * 190 : 0));
        g.aimY = (int16_t)(RIM_Y + (side == 2 ? 190 : side == 3 ? -190 : 0)); g.aimZ = RIM_Z + 30;
    }
    launch(g, g.aimX, g.aimY, g.aimZ, T);
    g.cool = 14; p.act = AIR; p.poseT = 12; p.pose = THROW;
    emit(g, E_SHOT, i);
}
bool dunkable(const Game &g, int i, bool turbo) {
    const Player &p = g.p[i]; int t = teamOf(i);
    int dx = rimX(t) - p.x, dy = RIM_Y - p.y, d = len(dx, dy);
    return dx * attack(t) > 150 && ab(dy) < 1400 && d <= (turbo ? 2300 : 1050);
}
static void dunk(Game &g, int i) {
    Player &p = g.p[i]; int t = teamOf(i), dir = attack(t), rx = rimX(t);
    int d = toRim(g, i);
    leap(p, DUNK, rx - dir * 120, RIM_Y, RIM_Z + 60 - REACH, 22 + d / 80, 250 + d / 4);
    p.face = (int8_t)dir; g.tried = 0; g.shooter = (int8_t)i;
    emit(g, E_FLY, i);
}
static void jump(Player &p, const Pad &in, bool turbo) {
    if (turbo) { leap(p, AIR, p.x + in.dx * 220, p.y + in.dy * 220, 0, 38, 1150); p.turbo = (uint8_t)clamp(p.turbo - 20, 0, TURBO_MAX); }
    else leap(p, AIR, p.x + in.dx * 160, p.y + in.dy * 160, 0, 30, 800);
}
// ---- one athlete, one tick: the same verbs for you and the computer ----
static void act(Game &g, int i, const Pad &in) {
    Player &p = g.p[i]; Ball &b = g.ball;
    bool has = g.owner == i && b.state == HELD;
    bool turbo = in.turbo && (p.turbo >= 20 || p.fire);
    p.boost = in.turbo && (p.turbo > 0 || p.fire) && p.act == RUN && (in.dx || in.dy);
    if (p.boost && !p.fire) --p.turbo;
    else if (!p.boost && p.turbo < TURBO_MAX && (g.ticks & 3)) ++p.turbo;
    if (p.grace) --p.grace;
    if (p.poseT) --p.poseT;
    switch (p.act) {
    case RUN: {
        if (has) {
            if (in.pressB && pass(g, i, turbo)) break;
            if (in.pressA) {
                // Driving at the rim: a dunk. Turbo makes it a flight from far out.
                bool toward = (in.dx * attack(teamOf(i)) > 0) || turbo;
                if (toward && dunkable(g, i, turbo)) { dunk(g, i); break; }
                p.act = GATHER; p.t = 0; break;
            }
        } else {
            if (in.pressA) { jump(p, in, turbo); break; }
            if (in.pressB) {
                if (turbo) { p.act = SHOVE; p.t = 0; p.turbo = (uint8_t)clamp(p.turbo - 40, 0, TURBO_MAX); }
                else { p.act = SWIPE; p.t = 0; }
                break;
            }
        }
        int speed = p.boost ? 44 : 28;
        if (teamOf(i)) speed += (g.skill - 150) / 40;
        int dx = in.dx * 1000, dy = in.dy * 1000, d = len(dx, dy);
        if (d < 8) { p.mvx = p.mvy = 0; break; }
        if (d > speed) { dx = dx * speed / d; dy = dy * speed / d; }
        // An inbounder stepping back in walks in rather than snapping to the line.
        int ox = p.x, oy = p.y;
        p.x = (int16_t)clamp(p.x + dx, ox < 120 ? ox : 120, ox > W - 120 ? ox : W - 120);
        p.y = (int16_t)clamp(p.y + dy, 150, H - 150);
        p.mvx = (int8_t)(p.x - ox); p.mvy = (int8_t)(p.y - oy); p.walk += (uint16_t)(ab(p.mvx) + ab(p.mvy));
        if (p.mvx > 2) p.face = 1; else if (p.mvx < -2) p.face = -1;
        break;
    }
    case SET:
        p.mvx = p.mvy = 0;
        if (in.pressB) pass(g, i, turbo);
        else if (in.pressA) { p.act = GATHER; p.t = 0; }
        break;
    case GATHER:
        if (!has) { p.act = RUN; break; }
        if (in.pressB) { pass(g, i, turbo); break; }
        if (!in.a) { p.act = FAKE; p.t = 0; emit(g, E_FAKE, i); break; }      // let go early: a fake
        if (++p.t >= 6) {
            p.face = (int8_t)attack(teamOf(i));
            leap(p, SHOOT, p.x + in.dx * 150, p.y + in.dy * 150, 0, 34, 560);
        }
        break;
    case FAKE:
        if (in.pressB && has) { pass(g, i, turbo); break; }
        if (++p.t >= 12) p.act = has ? SET : RUN;
        break;
    case SHOOT:
        fly(p);
        if (!has) { p.act = AIR; break; }
        if (in.pressB && pass(g, i, turbo)) break;
        if ((!in.a && p.t > 2) || p.t >= p.T - 6) release(g, i);
        break;
    case DUNK:
        fly(p);
        if (!has) { p.act = AIR; break; }
        if (in.pressB && p.t < p.T && pass(g, i, turbo)) break;     // the dish before delivery
        if (p.t >= p.T) {
            score(g, i, 2, E_DUNK);
            p.act = HANG; p.t = 0; p.poseT = 0;
        }
        break;
    case HANG:
        if (++p.t >= 12) leap(p, AIR, p.x - p.face * 160, p.y, 0, 16, 60);
        break;
    case AIR:
        fly(p);
        if (p.t >= p.T) {
            if (p.z > 0) leap(p, AIR, p.x, p.y, 0, 6 + p.z / 60, 0);
            else { p.z = 0; p.act = RUN; }
        }
        break;
    case SWIPE:
        if (p.t >= 2 && p.t <= 5 && g.owner >= 0 && b.state == HELD && teamOf(g.owner) != teamOf(i) && !(g.tried & 16)) {
            Player &c = g.p[g.owner];
            int hx = p.x + p.face * 190;
            if (!airborne(c) && ab((int)b.x - hx) + ab((int)b.y - p.y) < 260) {
                g.tried |= 16;
                int sk = teamOf(i) ? 40 + g.skill / 3 : 150 - g.skill / 3;
                if (c.act == SET || c.act == FAKE || c.act == GATHER) sk += 40;
                int r = roll(g, 256);
                if (r < sk / 2) { int was = g.owner; give(g, i); emit(g, E_STEAL, i); g.p[was].poseT = 16; g.p[was].pose = HURT; }
                else if (r < sk) {
                    b.state = LOOSE; g.last = (int8_t)i; g.owner = -1; g.cool = 4;
                    b.vx = (int16_t)(p.face * 18); b.vy = (int16_t)(roll(g, 25) - 12); b.vz = 16;
                    emit(g, E_TIP, i);
                } else emit(g, E_WHIFF, i);
            }
        }
        if (p.t == 5) g.tried &= (uint8_t)~16;
        if (++p.t >= 14) p.act = RUN;
        break;
    case SHOVE:
        if (p.t < 7) p.x = (int16_t)clamp(p.x + p.face * 14, 120, W - 120);
        if (p.t >= 3 && p.t <= 6) {
            int hx = p.x + p.face * 210;
            for (int k = 0; k < 4; k++) {
                Player &v = g.p[k];
                if (k == i || v.act == FALL || v.grace || v.z > 300 || v.act == INBOUNDER) continue;
                if (ab(v.x - hx) + ab(v.y - p.y) < 280) { knock(g, k, p.face); emit(g, E_SHOVE, i); p.t = 7; break; }
            }
        }
        if (++p.t >= 20) p.act = RUN;
        break;
    case FALL:
        p.mvx = p.mvy = 0;
        if (p.z > 0) p.z = (int16_t)clamp(p.z - 45, 0, 4000);
        if (++p.t >= p.T) { p.act = RUN; p.grace = 14; }
        break;
    }
    if (p.act != RUN) p.mvx = p.mvy = 0;
}
// The pose the art shows for an action.
static void pose(Game &g, int i) {
    Player &p = g.p[i];
    if (p.poseT) return;
    bool has = g.owner == i && g.ball.state == HELD;
    uint8_t v = STAND;
    switch (p.act) {
    case RUN: v = p.mvx || p.mvy ? (p.walk / 120 % 2 ? RUN1 : RUN2) : STAND; break;
    case SET: case INBOUNDER: v = CATCH; break;
    case GATHER: v = WIND; break;
    case FAKE: v = p.t < 6 ? WIND : CATCH; break;
    case SHOOT: v = WIND; break;
    case DUNK: v = p.t * 3 < p.T * 2 ? CATCH : CHEER; break;
    case HANG: v = CHEER; break;
    case AIR: v = has ? CATCH : CHEER; break;
    case SWIPE: v = p.t >= 2 && p.t < 8 ? CATCH : STAND; break;
    case SHOVE: v = p.t >= 3 ? THROW : DODGE; break;
    case FALL: v = p.t < 10 ? HURT : p.t < 32 ? SIT : DODGE; break;
    }
    p.pose = v;
}
// ---- the ball, free or held ----
static void hold(Game &g) {
    Ball &b = g.ball; const Player &p = g.p[g.owner];
    int z = 380, ahead = 110;
    switch (p.act) {
    case RUN: z = 140 + ab((int)(g.ticks % 20) - 10) * 28; ahead = 130; break;
    case SHOOT: case GATHER: z = REACH + 40; ahead = 50; break;
    case DUNK: z = p.t * 3 < p.T * 2 ? 420 : REACH + 40; ahead = 150; break;
    case FAKE: z = p.t < 6 ? REACH : 380; break;
    case AIR: z = 520; break;
    }
    b.x = p.x + p.face * ahead; b.y = p.y; b.z = p.z + z;
    rollBall(b, p.face * 30, 0);
}
static void resolveShot(Game &g) {
    Ball &b = g.ball; int t = teamOf(g.shooter), dir = attack(t);
    b.x = g.aimX; b.y = g.aimY; b.z = g.aimZ;
    if (g.shotGood) { score(g, g.shooter, g.shotValue, g.shotValue == 3 ? E_THREE : E_TWO); return; }
    missed(g); b.state = LOOSE;
    if (g.airball) { emit(g, E_AIRBALL, g.shooter); return; }
    // Off the iron: a bounded, readable rebound back toward the floor.
    g.rimTouched = true; g.cool = 0;
    b.vx = (int16_t)(-dir * (12 + roll(g, 28))); b.vy = (int16_t)(roll(g, 41) - 20); b.vz = (int16_t)(18 + roll(g, 16));
    emit(g, E_MISS, g.shooter);
}
// A defender's hands meet a released shot: before the peak a block, on the
// way down (untouched by the rim) goaltending.
static void blocks(Game &g) {
    Ball &b = g.ball; int st = teamOf(g.shooter);
    for (int k = (1 - st) * 2; k < (1 - st) * 2 + 2; k++) {
        Player &p = g.p[k];
        if (p.act == FALL || ab((int)b.x - p.x) + ab((int)b.y - p.y) > 250 || ab((int)b.z - (p.z + REACH)) > 220) continue;
        if (b.vz < 0 && !g.rimTouched) { score(g, g.shooter, g.shotValue, E_GOALTEND); return; }
        missed(g);
        b.state = LOOSE; g.last = (int8_t)k; g.cool = 6; g.shotValue = 0;
        b.vx = (int16_t)(attack(teamOf(k)) * 26); b.vy = (int16_t)(roll(g, 31) - 15); b.vz = 14;
        emit(g, E_BLOCK, k); return;
    }
}
// A dunk in flight meets a defender's hands before delivery.
static void contestDunk(Game &g, int i) {
    Player &d = g.p[i]; Ball &b = g.ball;
    for (int k = (1 - teamOf(i)) * 2; k < (1 - teamOf(i)) * 2 + 2; k++) {
        Player &p = g.p[k];
        if ((g.tried & (1 << k)) || !airborne(p) || ab((int)b.x - p.x) + ab((int)b.y - p.y) > 320 || ab((int)b.z - (p.z + REACH)) > 300) continue;
        g.tried |= (uint8_t)(1 << k);
        int power = teamOf(i) ? g.power : 150;
        if (roll(g, 256) < 200 - power / 4) {
            b.state = LOOSE; g.owner = -1; g.last = (int8_t)k; g.cool = 6;
            b.vx = (int16_t)(attack(teamOf(k)) * 28); b.vy = (int16_t)(roll(g, 31) - 15); b.vz = 10;
            leap(d, AIR, d.x - d.face * 200, d.y, 0, 10 + d.z / 70, 40);
            if (!d.fire) d.heat = 0;
            emit(g, E_BLOCK, k);
        } else {                                    // through the block: the defender goes down
            p.act = FALL; p.t = 0; p.T = 44; emit(g, E_POSTER, i);
        }
        return;
    }
}
static void touches(Game &g) {
    Ball &b = g.ball;
    int best = -1, bestD = 32000;
    for (int i = 0; i < 4; i++) {
        Player &p = g.p[i];
        if (down(p) || (i == g.last && g.cool)) continue;
        int d = ab((int)b.x - p.x) + ab((int)b.y - p.y), hz = (int)b.z - p.z;
        if (d > (airborne(p) ? 320 : 280) || hz < -80 || hz > REACH + 120) continue;
        if (b.state == PASS && g.last >= 0 && teamOf(i) != teamOf(g.last)) {
            // A defender standing in the lane gets one chance at it.
            if ((g.tried & (1 << i)) || d > 220) continue;
            g.tried |= (uint8_t)(1 << i);
            int r = roll(g, 256), grab = (airborne(p) || p.act == SWIPE) ? 180 : 70;
            if (teamOf(i)) grab = grab * (g.skill + 100) / 250;
            if (r < grab) { give(g, i); emit(g, E_STEAL, i); return; }
            if (r < grab + 50) {
                b.state = LOOSE; g.last = (int8_t)i; g.cool = 4; g.target = -1;
                b.vx = (int16_t)(-b.vx / 3); b.vy = (int16_t)(b.vy / 3 + roll(g, 21) - 10); b.vz = 14;
                emit(g, E_TIP, i); return;
            }
            continue;
        }
        if (d < bestD) { bestD = d; best = i; }
    }
    if (best < 0) return;
    bool rebound = b.state == LOOSE && g.rimTouched;
    bool steal = teamOf(best) != g.team && !rebound;
    give(g, best);
    emit(g, rebound ? E_REBOUND : steal ? E_STEAL : E_CATCH, best);
}
static void ballTick(Game &g) {
    Ball &b = g.ball;
    if (b.state == HELD) { hold(g); return; }
    b.x += b.vx; b.y += b.vy; b.z += b.vz; b.vz = (int16_t)(b.vz - 3);
    rollBall(b, b.vx, b.vy);
    if (b.flight) --b.flight;
    if (g.cool) --g.cool;
    if (b.state == SHOT) {
        blocks(g);
        if (b.state == SHOT && !b.flight) resolveShot(g);
        return;
    }
    if (b.state == PASS && !b.flight) b.state = LOOSE;
    if (b.z <= 0) {
        b.z = 0; b.vz = b.vz < -6 ? (int16_t)(-b.vz * 11 / 20) : 0;
        b.vx = (int16_t)(b.vx * 9 / 10); b.vy = (int16_t)(b.vy * 9 / 10);
    }
    if (b.x < 80 || b.x > W - 80) { b.x = clamp((int)b.x, 80, W - 80); b.vx = (int16_t)(-b.vx / 2); }
    if (b.y < 100 || b.y > H - 100) { b.y = clamp((int)b.y, 100, H - 100); b.vy = (int16_t)(-b.vy / 2); }
    if (b.state != NET && g.phase == LIVE) touches(g);
}
// Bodies are solid on the floor: a defender in the way has to be gone around.
static void bodies(Game &g) {
    for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) {
        Player &a = g.p[i], &c = g.p[j];
        if (a.z > 150 || c.z > 150 || down(a) || down(c)) continue;
        int dx = c.x - a.x, dy = c.y - a.y, d = ab(dx) + ab(dy);
        if (d >= 210) continue;
        if (!d) dx = 1;
        int push = (210 - d) / 2, s = ab(dx) + ab(dy);
        int px = dx * push / s, py = dy * push / s;
        a.x = (int16_t)clamp(a.x - px, 120, W - 120); a.y = (int16_t)clamp(a.y - py, 150, H - 150);
        c.x = (int16_t)clamp(c.x + px, 120, W - 120); c.y = (int16_t)clamp(c.y + py, 150, H - 150);
    }
}
// ---- the computer: same verbs, with reaction times and a little judgement ----
static void steer(Pad &in, const Player &p, int x, int y) {
    int dx = x - p.x, dy = y - p.y;
    in.dx = (int8_t)(dx > 60 ? 1 : dx < -60 ? -1 : 0);
    in.dy = (int8_t)(dy > 60 ? 1 : dy < -60 ? -1 : 0);
    // Close in on a diagonal goal on one axis: no zigzag.
    if (in.dx && in.dy && ab(dx) > ab(dy) * 3) in.dy = 0;
    if (in.dx && in.dy && ab(dy) > ab(dx) * 3) in.dx = 0;
}
static int skillOf(const Game &g, int i) { return teamOf(i) ? g.skill : 150 + g.assist * 25; }
static void aim(Game &g, Player &p, int sk) {       // when this computer lets a jump shot go
    int spread = 2 + (255 - sk) / 40;
    p.releaseAt = (uint8_t)clamp(17 + roll(g, spread * 2 + 1) - spread, 6, 27);
}
// No opponent within 380 mm of the line between two players.
static bool laneOpen(const Game &g, int from, int to) {
    const Player &a = g.p[from], &b = g.p[to];
    int dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy, l = len(dx, dy);
    for (int k = (1 - teamOf(from)) * 2; k < (1 - teamOf(from)) * 2 + 2; k++) {
        const Player &o = g.p[k];
        int ox = o.x - a.x, oy = o.y - a.y, dot = ox * dx + oy * dy;
        if (o.act == FALL || dot <= 0 || dot >= l2) continue;
        if (ab(ox * dy - oy * dx) < 380 * l) return false;
    }
    return true;
}
static void carry(Game &g, int i, Pad &in) {
    Player &p = g.p[i]; int t = teamOf(i), dir = attack(t), rx = rimX(t), sk = skillOf(g, i);
    if (p.act == GATHER || p.act == FAKE) { in.a = p.releaseAt > 0; return; }
    if (p.act == SHOOT) { in.a = p.t < p.releaseAt; if (i == 1 && g.request == 1) in.pressB = true; return; }
    int gd, guard = nearest(g, 1 - t, p.x, p.y, gd);
    if (p.act == DUNK) {
        // Dish when a defender rises to meet the dunk and the teammate is free.
        if (i == 1 && g.request == 1) in.pressB = true;
        else if (t == 1 && guard >= 0 && airborne(g.p[guard]) && gd < 700 && !(g.tried & (1 << guard))) {
            int md; nearest(g, 1 - t, g.p[i ^ 1].x, g.p[i ^ 1].y, md);
            if (md > 600 && roll(g, 256) < sk / 3) in.pressB = true;
        }
        return;
    }
    if (p.act != RUN && p.act != SET) return;
    if (i == 1 && g.request) {                       // your call, answered at once
        if (g.request == 1) in.pressB = true;
        else {
            in.pressA = true; in.turbo = g.requestTurbo;
            if (dunkable(g, i, g.requestTurbo)) in.dx = (int8_t)dir;
            aim(g, p, sk);
        }
        g.request = 0; return;
    }
    int d = toRim(g, i);
    bool inFront = guard >= 0 && gd < 900 && (g.p[guard].x - p.x) * dir > -100;
    bool late = g.shotClock < 70;
    int md; nearest(g, 1 - t, g.p[i ^ 1].x, g.p[i ^ 1].y, md);
    bool mateOpen = md > 650 && g.p[i ^ 1].act == RUN && laneOpen(g, i, i ^ 1);
    if (p.act == SET) {                              // after a fake: punish a jumper, else move it
        if (guard < 0 || airborne(g.p[guard]) || gd > 600 || late) { in.pressA = true; aim(g, p, sk); }
        else if (mateOpen || roll(g, 4) == 0) in.pressB = true;
        return;
    }
    p.gx = (int16_t)(rx - dir * 700); p.gy = (int16_t)(RIM_Y + (p.y > RIM_Y ? 450 : -450));
    in.turbo = !inFront && d > 1300 && p.turbo > 60;
    if ((g.ticks + i * 3) % 5 == 0) {
        bool dash = (p.turbo >= 20 || p.fire) && (!inFront || gd > 700);
        bool guardUp = guard >= 0 && airborne(g.p[guard]);
        int power = t ? g.power : 160;
        int range = t ? 2000 + g.nerve * 5 : 2500;
        int hd, help = nearest(g, 1 - t, rx - dir * 500, RIM_Y, hd);
        bool rimGuarded = help >= 0 && hd < 650 && !airborne(g.p[help]);
        if (dunkable(g, i, false) && ((!inFront && !rimGuarded) || guardUp || roll(g, 256) < power / 4)) {
            in.pressA = true; in.dx = (int8_t)dir; in.turbo = dash; return;
        }
        if (dash && dunkable(g, i, true) && !inFront && !rimGuarded && roll(g, 256) < 40 + power / 3) {
            in.pressA = true; in.dx = (int8_t)dir; in.turbo = true; return;
        }
        if (late || (d < range && (gd > 620 || guardUp || (d > 1100 && rimGuarded)) && g.holdT > 20 && roll(g, 256) < 130)) {
            in.pressA = true; in.turbo = false; aim(g, p, sk); return;
        }
        // Feed you when you are open and closer (the CPU teammate's job).
        if (i == 1 && mateOpen && toRim(g, 0) < d + 300 && g.holdT > 24 && roll(g, 3) == 0) { in.pressB = true; return; }
        if (inFront && gd < 480) {
            int r = roll(g, 256);
            if (mateOpen && r < 110) { in.pressB = true; return; }
            if (!guardUp && r < 150 && d < range + 400) {          // a pull-up; now and then a fake
                in.pressA = true; aim(g, p, sk);
                if (!(r & 3)) p.releaseAt = 0;
                return;
            }
            p.gy = (int16_t)clamp(p.y + (g.p[guard].y > p.y ? -900 : 900), 400, H - 400);
            p.gx = (int16_t)(p.x + dir * 500);
        }
    }
    if (inFront && gd < 480) in.turbo = p.turbo > 30;
    steer(in, p, p.gx, p.gy);
}
static void support(Game &g, int i, Pad &in) {    // off the ball, my team has it
    Player &p = g.p[i]; int t = teamOf(i), dir = attack(t), rx = rimX(t);
    const Player &c = g.p[i ^ 1];
    int md; int mark = nearest(g, 1 - t, p.x, p.y, md);
    bool behind = mark >= 0 && (g.p[mark].x - p.x) * dir < -200;
    int cd = gap(c, rx, RIM_Y);
    // Space the floor: run ahead on a break, spot up away from the ball when
    // it attacks the rim, cut when my man loses me.
    if ((c.x - rx) * dir < -3200) { p.gx = (int16_t)(rx - dir * 1700); p.gy = (int16_t)(c.y > RIM_Y ? 900 : 2700); }
    else if (cd < 2200) { p.gx = (int16_t)(rx - dir * 1900); p.gy = (int16_t)(c.y > RIM_Y ? 700 : 2900); }
    else if (md > 900 || behind) { p.gx = (int16_t)(rx - dir * 600); p.gy = (int16_t)(RIM_Y + (c.y > RIM_Y ? -450 : 450)); }
    else { p.gx = (int16_t)(rx - dir * 2350); p.gy = (int16_t)(c.y > RIM_Y ? 800 : 2800); }
    in.turbo = gap(p, p.gx, p.gy) > 1600 && p.turbo > 80;
    // A big body clears a defender out of the lane now and then.
    if (t == 1 && mark >= 0 && md < 260 && p.turbo > 60 && (g.ticks + i) % 9 == 0 && roll(g, 256) < g.power / 14) { in.pressB = true; in.turbo = true; }
    steer(in, p, p.gx, p.gy);
}
static void guardBall(Game &g, int i, int c, Pad &in) {
    Player &p = g.p[i]; const Player &cp = g.p[c]; int t = teamOf(i), sk = skillOf(g, i);
    int rx = rimX(teamOf(c));                       // the rim I protect
    int dx = rx - cp.x, dy = RIM_Y - cp.y, d = len(dx, dy);
    if (!d) d = 1;
    // A defender re-reads the driver every few ticks, not every tick: turbo
    // and a change of direction can beat them.
    if ((g.ticks + i) % (3 + (255 - sk) / 40) == 0 || gap(p, cp.x, cp.y) > 900) {
        p.gx = (int16_t)(cp.x + dx * 380 / d); p.gy = (int16_t)(cp.y + dy * 380 / d);
    }
    int near = gap(p, cp.x, cp.y);
    in.turbo = gap(p, p.gx, p.gy) > 800 && p.turbo > 40;
    // Read the gesture, with a reaction time: some bite on the fake.
    if (!airborne(p) && !p.jumpIn && near < 650) {
        int react = 3 + (255 - sk) / 26;
        if (cp.act == GATHER && !cp.t) { p.bite = roll(g, 256) < (280 - sk) / 2; if (p.bite) p.jumpIn = (uint8_t)(react + roll(g, 3)); }
        else if (cp.act == SHOOT && cp.t == 1 && near < 480 && roll(g, 256) < sk / 3) {
            int spread = 2 + (255 - sk) / 30;
            p.jumpIn = (uint8_t)clamp(2 + roll(g, spread * 2 + 1) - spread, 1, 14);
        }
    }
    if (cp.act == DUNK && !airborne(p) && gap(p, rx, RIM_Y) < 1500) {
        // Meet the ball where its flight passes 450 mm in front of the rim.
        int px = cp.x1 - cp.x0, py = cp.y1 - cp.y0, path = len(px, py);
        if (path < 460) path = 460;
        p.gx = (int16_t)(cp.x1 - px * 450 / path); p.gy = (int16_t)(cp.y1 - py * 450 / path);
        if (cp.t == 1) {
            int spread = 1 + (255 - sk) / 28;
            p.jumpIn = (uint8_t)clamp(cp.T - 450 * cp.T / path - 14 + roll(g, spread * 2 + 1) - spread, 1, 60);
        }
    }
    if (p.jumpIn && !--p.jumpIn) { in.pressA = true; return; }
    if (p.act == RUN && (g.ticks + i * 5) % 8 == 0 && !airborne(cp) && cp.act != INBOUNDER) {
        int power = t ? g.power : 140;
        if (near < 300 && (p.turbo > 60 || p.fire) && roll(g, 256) < power / 20) { in.pressB = true; in.turbo = true; return; }
        if (near < 320 && roll(g, 256) < 3 + sk / 24) { in.pressB = true; in.turbo = false; return; }
    }
    steer(in, p, p.gx, p.gy);
}
static void guardMan(Game &g, int i, int man, int c, Pad &in) {
    Player &p = g.p[i]; const Player &m = g.p[man];
    int bx = c >= 0 ? g.p[c].x : (int)g.ball.x, by = c >= 0 ? g.p[c].y : (int)g.ball.y;
    int rx = rimX(teamOf(man));
    p.gx = (int16_t)((m.x * 2 + bx + rx) / 4); p.gy = (int16_t)((m.y * 2 + by + RIM_Y) / 4);
    in.turbo = gap(p, p.gx, p.gy) > 1000 && p.turbo > 60;
    steer(in, p, p.gx, p.gy);
}
static void chase(Game &g, int i, Pad &in) {        // nobody has it
    Player &p = g.p[i]; Ball &b = g.ball; int t = teamOf(i), sk = skillOf(g, i);
    int k = b.state == SHOT ? b.flight + 8 : b.vz > 0 ? 10 : 4;
    int lx = clamp((int)b.x + b.vx * k, 200, W - 200), ly = clamp((int)b.y + b.vy * k, 250, H - 250);
    if (b.state == SHOT) {                           // crash the boards
        int dir = attack(teamOf(g.shooter));
        lx = g.aimX - dir * 520; ly = RIM_Y + (i & 1 ? 380 : -380);
    }
    if (b.state == PASS && g.target == i) { lx = (int)b.x + b.vx * b.flight; ly = (int)b.y + b.vy * b.flight; }
    if (b.state == NET) {                            // a basket: back on defence, or go and inbound
        int scorer = teamOf(g.scorer);
        if (t == scorer) { lx = rimX(1 - t) + attack(t) * 1500 * -1; lx = clamp(lx, 600, W - 600); ly = (i & 1) ? 1200 : 2400; }
        else if (i == g.inbounder) { lx = rimX(scorer) + attack(scorer) * 330; ly = RIM_Y - 700; }
        else { lx = rimX(scorer) - attack(scorer) * 1100; ly = 1300; }
        p.gx = (int16_t)lx; p.gy = (int16_t)ly; in.turbo = gap(p, lx, ly) > 1200 && p.turbo > 80;
        steer(in, p, lx, ly); return;
    }
    int od; nearest(g, t, lx, ly, od);
    bool mine = gap(p, lx, ly) <= od + 1 || g.target == i;
    if (!mine && b.state != SHOT) { lx = (lx + rimX(1 - t)) / 2; ly = (ly + RIM_Y) / 2; }
    p.gx = (int16_t)lx; p.gy = (int16_t)ly;
    in.turbo = mine && gap(p, lx, ly) > 600 && p.turbo > 40;
    // Go up for a rebound or a loose ball on its way down.
    if (b.state == LOOSE && b.vz < 0 && p.act == RUN && ab((int)b.x - p.x) + ab((int)b.y - p.y) < 420) {
        int hz = (int)b.z - REACH;
        if (hz > 150 && hz < 900 && roll(g, 256) < 40 + sk / 2) { in.pressA = true; return; }
    }
    steer(in, p, lx, ly);
}
static void computer(Game &g, int i, Pad &in) {
    memset(&in, 0, sizeof(in));
    Player &p = g.p[i];
    if (g.phase == TIPOFF) {
        if (p.jumpIn && !--p.jumpIn) in.pressA = true;
        return;
    }
    int c = carrier(g), t = teamOf(i);
    if (g.phase == INBOUND) {
        if (i == g.inbounder) return;
        if (teamOf(g.inbounder) == t) { p.gx = (int16_t)(rimX(1 - t) + attack(t) * 1000); p.gy = 1300; steer(in, p, p.gx, p.gy); return; }
        c = g.inbounder ^ 1;
    }
    if (c == i) carry(g, i, in);
    else if (c >= 0 && teamOf(c) == t) support(g, i, in);
    else if (c >= 0) {
        // The nearer defender takes the ball; the other their man, and helps
        // at the rim when the ball gets there.
        int od = gap(g.p[i ^ 1], g.p[c].x, g.p[c].y), me = gap(p, g.p[c].x, g.p[c].y);
        int rimD = gap(p, rimX(teamOf(c)), RIM_Y);
        if (me < od || (me == od && (i & 1)) || g.p[i ^ 1].act == FALL || (g.p[c].act == DUNK && rimD < 1500) ||
            (toRim(g, c) < 1600 && rimD < toRim(g, c))) guardBall(g, i, c, in);
        else guardMan(g, i, c ^ 1, c, in);
    } else chase(g, i, in);
}
// ---- match flow ----
static void place(Player &p, int x, int y, int face) {
    p.x = (int16_t)x; p.y = (int16_t)y; p.z = 0; p.act = RUN; p.t = 0; p.face = (int8_t)face;
    p.mvx = p.mvy = 0; p.poseT = 0; p.jumpIn = 0; p.pose = STAND;
}
static void inbound(Game &g, int team, bool reset) {
    int ib = team * 2 + 1, recv = ib ^ 1, dir = attack(team), base = rimX(1 - team);
    if (reset) for (int i = 0; i < 4; i++) {
        int t = teamOf(i);
        place(g.p[i], t == team ? base + dir * (900 + (i & 1) * 600) : W / 2 - dir * 400 + (i & 1) * dir * 900, 1100 + (i & 1) * 1400, attack(t));
    }
    place(g.p[ib], base - dir * 330, RIM_Y - 700, dir);
    g.p[ib].act = INBOUNDER;
    if (reset) place(g.p[recv], base + dir * 1000, 1300, dir);
    g.inbounder = (int8_t)ib; g.phase = INBOUND; g.phaseT = 0; g.team = (uint8_t)team;
    g.owner = (int8_t)ib; g.ball.state = HELD; g.request = 0; g.shotValue = 0; g.rimTouched = false;
    g.shotClock = SHOT_CLOCK;
}
static void tipoff(Game &g) {
    for (int i = 0; i < 4; i++) {
        int t = teamOf(i), s = t ? 1 : -1;
        if (i & 1) place(g.p[i], W / 2 + s * 900, i == 1 ? 1000 : 2600, -s);
        else place(g.p[i], W / 2 + s * 170, RIM_Y, -s);
    }
    g.phase = TIPOFF; g.phaseT = 0; g.owner = -1; g.ball.state = LOOSE;
    g.ball.x = W / 2; g.ball.y = RIM_Y; g.ball.z = 600; g.ball.vx = g.ball.vy = g.ball.vz = 0;
    g.shotClock = SHOT_CLOCK; g.horn = false;
}
static void period(Game &g) {                       // the horn has gone and nothing is pending
    g.phase = BREAK; g.phaseT = 0;
    if (g.quarter >= 4 && g.score[0] != g.score[1]) g.phase = FINAL;
    else if (g.quarter >= 6) { g.phase = FINAL; g.draw = true; }
    for (int i = 0; i < 4; i++) { Player &p = g.p[i]; if (p.act != FALL) { p.z = 0; p.act = RUN; } }
    g.owner = -1; g.ball.state = LOOSE;
}
static void nextPeriod(Game &g) {
    ++g.quarter; g.horn = false;
    g.clock = g.quarter > 4 ? OVERTIME : QUARTER;
    if (g.quarter > 4) tipoff(g);
    else inbound(g, g.quarter == 3, true);           // Q2, Q4 home; Q3 away
}
void start(Game &g, uint8_t skill, uint8_t power, uint8_t nerve, uint32_t seed) {
    memset(&g, 0, sizeof(g));
    g.skill = skill; g.power = power; g.nerve = nerve; g.seed = seed;
    g.quarter = 1; g.clock = QUARTER; g.owner = -1; g.last = -1; g.target = -1; g.shooter = -1;
    g.ball.rot.identity();
    for (int i = 0; i < 4; i++) g.p[i].turbo = TURBO_MAX;
    tipoff(g);
}
static void human(Game &g, const Pad &pad, Pad &in) {
    in = pad;
    if (in.pressA) g.bufA = 4;
    if (in.pressB) g.bufB = 4;
    // Your teammate has it: B calls for it, A says shoot.
    if (g.owner == 1 && g.ball.state == HELD && g.phase == LIVE) {
        if (g.bufB && !pad.turbo) { g.request = 1; emit(g, E_CALL, 0); g.bufB = 0; in.pressB = false; }
        if (g.bufA) { g.request = 2; g.requestTurbo = pad.turbo; emit(g, E_ORDER, 0); g.bufA = 0; in.pressA = false; }
    }
    if (g.phase == INBOUND && g.inbounder == 1 && in.pressB && g.phaseT > 8) g.request = 1;
    // A press is kept for four ticks through a landing or a catch.
    Player &p = g.p[0];
    bool ready = p.act == RUN || p.act == SET || (g.owner == 0 && (p.act == SHOOT || p.act == DUNK || p.act == GATHER || p.act == FAKE));
    if (ready) { in.pressA = g.bufA > 0; in.pressB = g.bufB > 0; g.bufA = g.bufB = 0; }
    else { if (g.bufA) --g.bufA; if (g.bufB) --g.bufB; in.pressA = in.pressB = false; }
}
void tick(Game &g, const Pad &pad) {
    g.nev = 0;
    if (g.phase == FINAL) return;
    ++g.ticks; ++g.phaseT;
    if (g.holdT < 255) ++g.holdT;
    if (g.phase == BREAK) {
        for (int i = 0; i < 4; i++) { g.p[i].pose = (uint8_t)(g.score[teamOf(i)] >= g.score[1 - teamOf(i)] ? CHEER : STAND); g.p[i].poseT = 0; }
        if (g.phaseT > 170 || (g.phaseT > 45 && pad.pressA)) nextPeriod(g);
        g.prevA = pad.a; return;
    }
    if (g.phase == TIPOFF && g.phaseT == 40) {
        Ball &b = g.ball; b.x = W / 2; b.y = RIM_Y; b.z = 600; b.vz = 75; b.vx = b.vy = 0;
        int sk = g.skill, spread = 1 + (255 - sk) / 30;
        g.p[2].jumpIn = (uint8_t)clamp(19 + roll(g, spread * 2 + 1) - spread, 1, 40);
        if (g.cpu) g.p[0].jumpIn = (uint8_t)(18 + roll(g, 5));
    }
    if (g.phase == INBOUND) {
        int ib = g.inbounder;
        if (g.phaseT > 34 || (g.request == 1 && ib == 1)) { g.request = 0; g.phase = LIVE; g.phaseT = 0; pass(g, ib, false); g.p[ib].act = RUN; }
    }
    if (g.phase == SCORED && g.phaseT > 56) { if (g.horn) { period(g); return; } inbound(g, g.team, false); }
    // Everyone acts: you from the pad, the rest from the computer.
    for (int i = 0; i < 4; i++) {
        Pad in;
        if (i == 0 && !g.cpu) human(g, pad, in); else computer(g, i, in);
        if (g.phase == TIPOFF) {
            if (i & 1) continue;
            in.dx = in.dy = 0; in.pressB = false; in.turbo = false;
            if (g.phaseT < 40 || g.ball.state != LOOSE) in.pressA = false;
        }
        if (g.phase == SCORED || g.phase == INBOUND) { in.pressA = in.pressB = false; }
        act(g, i, in);
        if (g.owner == i && g.ball.state == HELD && g.p[i].act == DUNK) contestDunk(g, i);
        pose(g, i);
    }
    g.prevA = pad.a;
    if (g.phase == SCORED && g.phaseT < 40) { Player &s = g.p[g.scorer]; if (!airborne(s)) { s.pose = CHEER; } }
    bodies(g);
    if (g.phase == TIPOFF) {
        Ball &b = g.ball;
        if (g.phaseT > 40) {
            b.z += b.vz; b.vz = (int16_t)(b.vz - 3);
            for (int i = 0; i < 4; i += 2) {
                Player &p = g.p[i];
                if (airborne(p) && ab((int)b.z - (p.z + REACH)) < 160) {
                    // Tapped to a teammate: possession starts with that catch.
                    g.last = (int8_t)i; g.ball.state = PASS; g.target = (int8_t)(i ^ 1); g.team = (uint8_t)teamOf(i);
                    launch(g, g.p[i ^ 1].x, g.p[i ^ 1].y, 420, 22);
                    g.phase = LIVE; g.phaseT = 0; emit(g, E_JUMPBALL, i); break;
                }
            }
            if (g.phase == TIPOFF && b.z < 400 && b.vz < 0) g.phaseT = 20;   // nobody got it: toss again
        }
        rollBall(b, 6, 0);
        return;
    }
    ballTick(g);
    if (g.phase != LIVE) return;
    // Clocks: the game clock and the shot clock run in live play.
    if (g.clock && !--g.clock) { g.horn = true; emit(g, E_HORN, -1); }
    bool flying = g.ball.state == SHOT;
    if (g.shotClock && !flying) --g.shotClock;
    if (!g.shotClock && g.owner >= 0 && g.ball.state == HELD && !g.horn) {
        int t = 1 - teamOf(g.owner);
        emit(g, E_VIOLATION, g.owner); g.phase = SCORED; g.phaseT = 20; g.team = (uint8_t)t;
        g.inbounder = (int8_t)(t * 2 + 1); g.scorer = (int8_t)((1 - t) * 2);
        g.owner = -1; g.ball.state = NET; return;
    }
    if (g.horn && !flying) period(g);
}
}
