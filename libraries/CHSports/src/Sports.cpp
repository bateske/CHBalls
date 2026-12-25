#pragma GCC optimize("Os")
#include "Sports.h"
#include <string.h>

namespace sports {
static int ab(int x) { return x < 0 ? -x : x; }
static int clamp(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static uint32_t random(Game &g) { g.seed = g.seed * 1664525u + 1013904223u; return g.seed >> 8; }
int attack(uint8_t team) { return team ? -1 : 1; }
uint8_t playerTeam(const Game &g, uint8_t p) { return p / g.n; }
static int distance(int x, int y, int xx, int yy) { return ab(x - xx) + ab(y - yy); }
static int near(const Game &g, uint8_t i, int x, int y) { return distance(g.p[i].x, g.p[i].y, x, y); }
static void rollBall(Ball &b, int dx, int dy) {
    int d = fix::hypot(dx, dy);
    if (d) fix::roll(b.rot, -dy * 16384 / d, dx * 16384 / d, clamp(d * 16384 / 120, 0, 7500));
    fix::orthonormalise(b.rot);
}
static void emit(Game &g, Event e, uint8_t t) { g.event = e; g.eventTeam = t; }
static void pose(Player &p, uint8_t v, uint8_t t) { p.pose = v; p.anim = t; }
static void move(Player &p, int x, int y, int speed) {
    if (p.stun) return;
    int dx = x - p.x, dy = y - p.y;
    int d = ab(dx) + ab(dy);
    if (!d) return;
    if (d > speed) { dx = dx * speed / d; dy = dy * speed / d; }
    p.x = clamp(p.x + dx, 170, W - 170); p.y = clamp(p.y + dy, 180, H - 180);
    p.walk += ab(dx) + ab(dy);
    if (!p.anim) p.pose = p.walk / 120 % 2 ? RUN1 : RUN2;
}
static int closest(const Game &g, uint8_t team, int x, int y, int except = -1) {
    int best = -1, dist = 32000;
    for (int i = team * g.n; i < (team + 1) * g.n; i++) {
        if (i == except || g.p[i].stun) continue;
        int d = near(g, i, x, y);
        if (d < dist) { best = i; dist = d; }
    }
    return best;
}
static void take(Game &g, int i) {
    if (g.team != playerTeam(g, i)) g.possession = 0;
    g.owner = i; g.team = playerTeam(g, i); g.cooldown = 20;
    g.ball.vx = g.ball.vy = g.ball.vz = 0;
    g.target = -1; g.flight = 0;
    if (!g.team) g.selected = i;
}
static void send(Game &g, int x, int y, int z, int duration) {
    g.ball.vx = (x - g.ball.x) / duration;
    g.ball.vy = (y - g.ball.y) / duration;
    g.ball.vz = (z - g.ball.z) / duration + (duration * 3) / 2;
    g.flight = duration; g.last = g.owner; g.owner = -1; g.cooldown = 12;
}
static void cheer(Game &g, Event e, int team, int points) {
    g.score[team] = clamp(g.score[team] + points, 0, 255);
    emit(g, e, team); g.phase = CELEBRATE; g.phaseT = 0;
    for (int i = 0; i < g.n * 2; i++) pose(g.p[i], playerTeam(g, i) == team ? CHEER : HURT, 120);
}
void resetPlay(Game &g) {
    g.phase = READY; g.phaseT = 0; g.owner = -1; g.last = -1; g.target = -1;
    g.possession = 0; g.cooldown = 0; g.charge = 0; g.flight = 0;
    g.shot = false;
    for (int i = 0; i < 2 * g.n; i++) {
        Player &p = g.p[i]; memset(&p, 0, sizeof(p));
        int t = i / g.n, j = i % g.n;
        int x = j == 0 ? 450 : 1700 + j * 350;
        p.x = t ? W - x : x; p.y = 500 + j * 820;
        p.homeX = p.x; p.homeY = p.y;
    }
    g.ball = {}; g.ball.x = W / 2; g.ball.y = H / 2; g.ball.rot.identity();
    if (g.kind == BASEBALL) {
        g.swung = g.inPlay = g.extra = g.thrown = false; g.contact = g.advances = 0; g.runT = 0;
        g.ball.x = 3000; g.ball.y = 2050; g.ball.z = 700;
        // Batter at the plate and the catcher clear behind him, then pitcher and two fielders.
        for (int t = 0; t < 2; t++) for (int j = 0; j < g.n; j++) {
            Player &p = g.p[t * g.n + j];
            p.x = j == 0 ? (t == g.half ? 2750 : 3260) : j == 1 ? 3000 : j == 2 ? 1300 : 4700;
            p.y = j == 0 ? (t == g.half ? 350 : 170) : j == 1 ? 2000 : 2900;
            if (t == g.half && j) { p.x = 700 + j * 500; p.y = 200; }
        }
        g.team = g.half; g.owner = (1 - g.half) * g.n + 1;
        g.selected = g.half == 0 ? 0 : 1;
    } else { g.selected = 2; take(g, g.team * g.n + 2); }
}
void start(Game &g, Kind kind, uint8_t skill, uint8_t power, uint8_t nerve, uint32_t seed) {
    memset(&g, 0, sizeof(g)); g.kind = kind; g.skill = skill; g.power = power; g.nerve = nerve; g.seed = seed;
    g.n = 4; g.clock = 90 * 60; g.inning = 1;
    resetPlay(g);
}
static void pass(Game &g) {
    if (g.owner < 0) return;
    int from = g.owner, team = playerTeam(g, from), target = -1, best = -32000;
    for (int i = team * g.n; i < (team + 1) * g.n; i++) {
        if (i == from || g.p[i].stun || i % g.n == 0) continue;
        int mark = closest(g, 1 - team, g.p[i].x, g.p[i].y);
        int value = (g.p[i].x - g.p[from].x) * attack(team) + (mark < 0 ? 1500 : near(g, mark, g.p[i].x, g.p[i].y));
        if (value > best) { best = value; target = i; }
    }
    if (target < 0) return;
    pose(g.p[from], THROW, 18); g.target = target;
    send(g, g.p[target].x, g.p[target].y, 250, 18); emit(g, PASS, team);
}
static void shoot(Game &g) {
    int i = g.owner; if (i < 0) return;
    int t = playerTeam(g, i), dist = ab((t ? 260 : 5740) - g.p[i].x);
    pose(g.p[i], THROW, 32); g.target = -1;
    g.ball.z = 120;
    int y = 1800 + (int)(random(g) % 701) - 350;
    send(g, t ? -200 : W + 200, y, 140, clamp(dist / (120 + g.charge), 12, 40));
    g.shot = true; emit(g, SHOT, t);
    g.charge = 0; g.possession = 0; g.cooldown = 3;
}
static void ballStep(Game &g) {
    Ball &b = g.ball;
    if (g.owner >= 0) {
        const Player &p = g.p[g.owner]; b.x = p.x + attack(playerTeam(g, g.owner)) * 130; b.y = p.y;
        b.z = 100; rollBall(b, 30, 0); return;
    }
    b.x += b.vx; b.y += b.vy; b.z += b.vz; b.vz -= 3;
    rollBall(b, b.vx, b.vy);
    if (b.z <= 0) { b.z = 0; b.vz = ab(b.vz) > 7 ? -b.vz / 2 : 0; b.vx = b.vx * 97 / 100; b.vy = b.vy * 97 / 100; }
    if (g.flight) --g.flight;
    if (g.kind == BASEBALL) return;
    if ((b.x < 80 || b.x > W - 80) && ab(b.y - 1800) < 640 && b.z < 1000) {
        int t = b.x > W / 2 ? 0 : 1; cheer(g, GOAL, t, 1); g.team = 1 - t; return;
    }
    if (b.x < 80 || b.x > W - 80) { b.x = clamp(b.x, 80, W - 80); b.vx = -b.vx * 3 / 4; }
    if (b.y < 100 || b.y > H - 100) { b.y = clamp(b.y, 100, H - 100); b.vy = -b.vy * 3 / 4; }
    if (g.cooldown) return;
    // The nearest player in reach gets the ball, whichever team they are on.
    int i = -1, best = 32000;
    for (int k = 0; k < g.n * 2; k++) {
        // A pass in flight is cut out only by a defender standing in its lane, as it drops.
        bool lane = g.flight && g.target >= 0 && g.last >= 0 && playerTeam(g, k) != playerTeam(g, g.last);
        if (lane && b.z > 500) continue;
        int d = near(g, k, b.x, b.y);
        if (g.p[k].stun || (k == g.last && g.flight) || b.z > 1150 || d > (lane ? 170 : 330) || d >= best) continue;
        i = k; best = d;
    }
    if (i < 0) return;
    int t = playerTeam(g, i);
    // A keeper with a shot in his hands has saved it; any other turnover is a steal.
    if (g.last >= 0 && t != playerTeam(g, g.last)) emit(g, i % g.n == 0 && g.shot ? SAVE : STEAL, t);
    else if (g.target >= 0 && g.last >= 0) {
        // A covered receiver can have the pass knocked away.
        int d = closest(g, 1 - t, b.x, b.y);
        int chance = t ? (330 - g.skill) / 2 : g.skill / 2;
        if (d >= 0 && near(g, d, b.x, b.y) < 420 && (int)(random(g) % 256) < chance) {
            pose(g.p[d], CATCH, 16); b.vx = (int16_t)(-b.vx / 3); b.vy = (int16_t)(b.vy / 3 + 20); b.vz = 22;
            g.target = -1; g.last = (int8_t)d; g.flight = 0; g.cooldown = 10;
            emit(g, BLOCK, 1 - t);
            return;
        }
    }
    take(g, i); g.shot = false;
}
static void teamAI(Game &g, const Pad &pad) {
    int human = g.selected;
    if (g.owner >= 0 && playerTeam(g, g.owner) == 0) human = g.selected = g.owner;
    else if (g.ticks % 24 == 0 && !pad.dx && !pad.dy) {
        int k = closest(g, 0, g.ball.x, g.ball.y); if (k >= 0) human = g.selected = k;
    }
    for (int i = 0; i < g.n * 2; i++) {
        Player &p = g.p[i]; int t = playerTeam(g, i), dir = attack(t);
        bool controlled = !g.cpu && i == human;
        int speed = 32 + (t ? g.skill / 38 : 4);
        int tx = p.homeX, ty = p.homeY;
        if (controlled) { tx = p.x + pad.dx * 1000; ty = p.y + pad.dy * 1000; }
        else if (g.owner == i) {
            tx = t ? 200 : W - 200; ty = 1800;
            if (i % g.n == 0) { if (g.possession > 35) pass(g); }
            else if (g.possession > 22) {
                int guard = closest(g, 1 - t, p.x, p.y);
                if (ab(tx - p.x) < 2200 + g.nerve * 5 || g.possession > 330) { g.charge = 20 + g.power / 16; shoot(g); }
                else if (guard >= 0 && near(g, guard, p.x, p.y) < 850 && g.possession % 12 == 0) pass(g);
            }
        } else if (g.owner < 0) {
            int lx = g.ball.x + g.ball.vx * 3, ly = g.ball.y + g.ball.vy * 3;
            int chase = closest(g, t, lx, ly);
            if (i == chase || g.target == i) { tx = lx; ty = ly; }
        } else if (playerTeam(g, g.owner) != t) {
            int chase = closest(g, t, g.p[g.owner].x, g.p[g.owner].y);
            if (i == chase) { tx = g.p[g.owner].x; ty = g.p[g.owner].y; }
            else { tx = (g.p[g.owner].x + p.homeX) / 2; ty = (g.p[g.owner].y + p.homeY) / 2; }
        } else { tx = clamp(g.p[g.owner].x + dir * 850, 500, 5500); ty = p.homeY; }
        if (i % g.n == 0 && g.owner != i && !controlled) {
            tx = t ? 5580 : 420; ty = clamp(g.ball.y, 1150, 2450);
        }
        move(p, tx, ty, speed);
        // The kick-off is free: nobody may be tackled for the first 45 ticks of a play.
        if (g.owner >= 0 && playerTeam(g, g.owner) != t && !g.cooldown && g.phaseT >= 45 && near(g, i, g.p[g.owner].x, g.p[g.owner].y) < 330) {
            bool tryHit = controlled ? pad.pressA : g.ticks % (30 - g.skill / 16) == 0;
            if (tryHit) {
                // A lunge can miss: the rival's skill sharpens their tackles
                // and protects their ball; a whiff leaves the tackler down.
                int victim = g.owner, chance = t ? g.skill + 30 : 330 - g.skill;
                if ((int)(random(g) % 256) >= chance) {
                    p.stun = 18; pose(p, HURT, 18); emit(g, WHIFF, t); continue;
                }
                pose(p, CATCH, 18); g.p[victim].stun = 28; pose(g.p[victim], HURT, 28);
                take(g, i); g.possession = 0; emit(g, STEAL, t);
            }
        }
    }
}
// Between pitches, once the last one's result has been seen: three outs change
// the sides, and the match ends as soon as the last inning is decided (the
// home side, the rival, does not bat on when it leads).
static void nextPitch(Game &g) {
    if (g.outs >= 3) {
        g.outs = 0; g.bases = 0; g.half = 1 - g.half;
        if (g.half == 0) ++g.inning;
    }
    if (g.half ? g.inning >= 3 && g.score[1] > g.score[0]
               : g.inning > 3 && (g.score[0] != g.score[1] || g.inning > 6)) g.phase = FINAL;
    else resetPlay(g);
}
static void atBatEnd(Game &g, bool out, int bases) {
    if (out) { ++g.outs; emit(g, OUT, 1 - g.half); }
    else {
        int runs = 0; int mask = ((g.bases << 1) | 1) << (bases - 1);
        for (int k = 3; k < 7; k++) if (mask & (1 << k)) runs++;
        g.bases = mask & 7; g.score[g.half] = clamp(g.score[g.half] + runs, 0, 255);
        emit(g, bases == 4 ? HOMER : HIT, g.half);
    }
    g.strikes = 0; g.phase = CELEBRATE; g.phaseT = 0;
    for (int i = 0; i < g.n * 2; i++) pose(g.p[i], playerTeam(g, i) == g.eventTeam ? CHEER : HURT, 100);
}
static void pitch(Game &g) {
    g.phase = LIVE; g.phaseT = 0; g.owner = -1; g.swung = false; g.inPlay = false;
    g.ball.x = 3000 + g.pitchLane; g.ball.y = 2050; g.ball.z = 700;
    g.ball.vx = g.pitchType == 1 ? 5 : g.pitchType == 2 ? -5 : 0;
    g.ball.vy = -(g.pitchType == 2 ? 30 : 40 + g.power / 32); g.ball.vz = 0;
    pose(g.p[(1 - g.half) * g.n + 1], THROW, 24); emit(g, SHOT, 1 - g.half);
}
static void baseball(Game &g, const Pad &pad) {
    bool battingAI = g.half == 1 || g.cpu;
    bool fieldAI = g.half == 0 || g.cpu;
    if (!g.inPlay) {
        g.ball.x += g.ball.vx; g.ball.y += g.ball.vy;
        rollBall(g.ball, g.ball.vx, g.ball.vy);
        int error = ab((int)g.ball.y - 410);
        bool swing = battingAI ? (!g.swung && g.ball.y < 425 + (int)(random(g) % (190 - g.skill / 2))) : pad.pressA || pad.b;
        if (swing && !g.swung) {
            g.swung = true; pose(g.p[g.half * g.n], THROW, 26);
            int window = ((!battingAI && pad.b) ? 320 : 240) + (battingAI ? 0 : g.assist * 100);
            if (error < window) {
                g.inPlay = true; g.contact = clamp(255 - error, 30, 255); g.extra = false;
                if (!battingAI && pad.b) g.contact = 45;
                // No direction held: the ball finds a gap of its own, as the computer's do.
                int spray = battingAI || !pad.dx ? (int)(random(g) % 71) - 35 : pad.dx * 38;
                g.ball.vx = spray; g.ball.vy = 35 + g.contact / 5; g.ball.vz = 12 + g.contact / 5;
                g.ball.z = 350; g.runT = 0; g.owner = -1; emit(g, CONTACT, g.half);
                return;
            }
        }
        if (g.ball.y < 100) {
            if (++g.strikes == 3) atBatEnd(g, true, 0);
            else { emit(g, STRIKE, 1 - g.half); g.phase = CELEBRATE; g.phaseT = 45; }
        }
        return;
    }
    ++g.runT;
    // The batter visibly runs the diamond while fielders chase and throw.
    static const int rx[] = {3000,4400,3000,1600,3000}, ry[] = {300,1500,2750,1500,300};
    int leg = clamp(g.runT / 75, 0, 3), step = clamp(g.runT - leg * 75, 0, 75);     // then safe at home
    Player &runner = g.p[g.half * g.n];
    runner.x = rx[leg] + (rx[leg+1]-rx[leg])*step/75;
    runner.y = ry[leg] + (ry[leg+1]-ry[leg])*step/75;
    runner.pose = g.runT / 6 % 2 ? RUN1 : RUN2;
    if (!battingAI && pad.b) g.extra = true;
    if (g.thrown) {
        ballStep(g);
        if (!g.flight) atBatEnd(g, g.caughtRunner, g.advances);
        return;
    }
    if (g.owner < 0) {
        ballStep(g);
        if (g.ball.y > 3400 && g.ball.z > 400 && ab(g.ball.x - 3000) < 2700) { atBatEnd(g, false, 4); return; }
        if (g.ball.x < 150 || g.ball.x > 5850 || g.ball.y < 50) {
            emit(g, FOUL, g.half); if (g.strikes < 2) ++g.strikes;
            g.phase = CELEBRATE; g.phaseT = 35; return;
        }
        g.ball.y = clamp(g.ball.y, 100, 3450);
        int f = closest(g, 1 - g.half, g.ball.x, g.ball.y);
        if (f >= 0) {
            if (!fieldAI) g.selected = f;
            int tx = g.ball.x, ty = g.ball.y;
            if (!fieldAI && (pad.dx || pad.dy)) { tx = g.p[f].x + pad.dx * 1000; ty = g.p[f].y + pad.dy * 1000; }
            move(g.p[f], tx, ty, !fieldAI && pad.pressA ? 210 : 38 + g.skill / 30);
            if (g.runT > 12 && near(g, f, g.ball.x, g.ball.y) < 360 && g.ball.z < 1000 && (g.ball.z < 150 || g.ball.vz < 0)) {
                if (g.ball.z > 150 && g.ball.vz < 0) {           // caught: the ball is in the glove
                    g.ball.x = g.p[f].x; g.ball.y = g.p[f].y; g.ball.z = 650; atBatEnd(g, true, 0); return;
                }
                g.owner = f; pose(g.p[f], CATCH, 18); g.flight = 25;
            }
        }
    } else {
        if (g.flight) --g.flight;
        if (!g.flight || (!fieldAI && pad.b)) {
            // The throw races the batter to first; B commits to a second base.
            int throwTicks = near(g, g.owner, 4300, 1400) / 100;
            int elapsed = g.runT + throwTicks;
            int advance = elapsed > 155 ? 2 : 1;
            if (g.extra) advance = 2;
            g.advances = advance; g.caughtRunner = elapsed < (advance == 2 ? 150 : 75);
            pose(g.p[g.owner], THROW, 20);
            send(g,advance == 2 ? 3000 : 4400,advance == 2 ? 2750 : 1500,300,20);
            g.thrown = true;
        }
    }
    // Watchdog is a grounded fielding resolution, never a free home run.
    if (g.runT > 450 && g.phase == LIVE) atBatEnd(g, false, g.extra ? 2 : 1);
}
void tick(Game &g, const Pad &pad) {
    g.event = QUIET; if (g.phase == FINAL) return;
    ++g.ticks; ++g.phaseT;
    for (int i = 0; i < g.n * 2; i++) {
        Player &p = g.p[i]; if (p.stun) --p.stun;
        if (p.anim) { if (!--p.anim) p.pose = STAND; } else p.pose = STAND;
    }
    if (g.phase == CELEBRATE) {
        // A ball over the fence flies on into the night.
        if (g.kind == BASEBALL && g.inPlay && g.ball.y > 3400) ballStep(g);
        if (g.phaseT > 120 || (g.phaseT > 45 && pad.pressA)) {
            if (g.kind == BASEBALL) nextPitch(g);
            else if (!g.clock && g.score[0] != g.score[1]) g.phase = FINAL;
            else resetPlay(g);
        }
        return;
    }
    if (g.phase == READY) {
        if (g.kind == BASEBALL) {
            if (g.half == 1 && !g.cpu) {
                if (pad.b) g.pitchType = (g.pitchType + 1) % 3;
                g.pitchLane = clamp(g.pitchLane + pad.dx * 8, -150, 150);
            } else if (g.phaseT == 1) { g.pitchType = random(g) % 3; g.pitchLane = (int)(random(g) % 151) - 75; }
            if ((g.half == 1 && !g.cpu && pad.pressA) || g.phaseT > 80) pitch(g);
        } else if (g.phaseT > 80 || (g.phaseT > 15 && pad.pressA)) { g.phase = LIVE; g.phaseT = 0; }
        return;
    }
    if (g.kind == BASEBALL) { baseball(g, pad); return; }
    if (g.clock) --g.clock;
    else if (++g.overtime > 3600) { g.phase = FINAL; return; }   // a minute of sudden death, then a draw
    if (!g.clock && g.score[0] != g.score[1] && !g.shot) { g.phase = FINAL; return; }
    ++g.possession; if (g.cooldown) --g.cooldown;
    if (!g.cpu && g.owner >= 0 && playerTeam(g, g.owner) == 0) {
        if (pad.b) { pass(g); g.charge = 0; }
        else if (pad.a) { if (g.charge < 60) ++g.charge; pose(g.p[g.owner], WIND, 2); }
        else if (g.charge || pad.pressA) shoot(g);
    }
    teamAI(g, pad); ballStep(g);
}
const char *eventName(uint8_t e) {
    static const char *const names[] = {"", "PASS!", "SHOT!", "STEAL!", "DENIED!", "GOOOAL!", "BLOCKED!",
        "STRIKE!", "OUT!", "BASE HIT!", "HOME RUN!", "FOUL BALL", "WHIFF!", "CRACK!"};
    return e <= CONTACT ? names[e] : "";
}
}
