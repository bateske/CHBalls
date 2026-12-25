// BLBasket's rules suite: the recreation guide's replay scenarios (T-numbers)
// plus complete matches and simple-play policies. Runs real ticks.
#include <stdio.h>
#include <string.h>
#include "../../Jam.h"
using namespace jam;
static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (line %d)\n", msg, __LINE__); ++fails; } } while (0)
static const Pad NONE = {0, 0, false, false, false, false};
static Pad pad(int dx, int dy, bool a, bool pressA, bool pressB, bool turbo) { Pad p = {(int8_t)dx, (int8_t)dy, a, pressA, pressB, turbo}; return p; }
static bool has(const Game &g, uint8_t e) { for (int k = 0; k < g.nev; k++) if (g.ev[k] == e) return true; return false; }
// A live court with player 0 holding the ball at (x, y); everyone else far away.
static Game court(int x, int y, uint32_t seed = 7) {
    Game g; start(g, 150, 150, 120, seed);
    g.phase = LIVE; g.phaseT = 100;
    for (int i = 0; i < 4; i++) { g.p[i].x = (int16_t)(1000 + i * 300); g.p[i].y = 600; g.p[i].act = RUN; g.p[i].z = 0; }
    g.p[1].x = 3000; g.p[1].y = 3000;
    g.p[0].x = (int16_t)x; g.p[0].y = (int16_t)y; g.p[0].face = 1;
    give(g, 0); tick(g, NONE);
    return g;
}
static void freeze(Game &g, int i) { g.p[i].x = 300; g.p[i].y = 300 + i * 200; g.p[i].act = FALL; g.p[i].t = 0; g.p[i].T = 255; }
static void fake() {   // T06
    Game g = court(3500, 1800);
    tick(g, pad(0, 0, true, true, false, false));
    CHECK(g.p[0].act == GATHER, "A starts the shot gesture at once");
    tick(g, NONE);
    CHECK(g.p[0].act == FAKE && has(g, E_FAKE), "letting go early is a fake");
    for (int i = 0; i < 14; i++) tick(g, NONE);
    CHECK(g.p[0].act == SET, "after a fake the dribble is picked up");
    int x = g.p[0].x;
    for (int i = 0; i < 10; i++) tick(g, pad(1, 0, false, false, false, true));
    CHECK(g.p[0].x == x && g.owner == 0, "a picked-up dribble cannot move, even on turbo");
    tick(g, pad(0, 0, false, false, true, false));
    CHECK(g.ball.state == PASS && g.target == 1, "pass exits the picked-up dribble");
}
static void jumper() {   // T07
    for (int when = 4; when <= 30; when += 13) {
        Game g = court(4000, 1800);
        freeze(g, 2); freeze(g, 3);
        Pad hold = pad(0, 0, true, true, false, false);
        tick(g, hold); hold.pressA = false;
        int n = 0;
        while (g.p[0].act != SHOOT && n++ < 20) tick(g, hold);
        CHECK(g.p[0].act == SHOOT, "holding A takes off");
        for (int i = 0; i < when && g.ball.state == HELD; i++) tick(g, hold);
        tick(g, NONE);
        CHECK(g.ball.state == SHOT && g.shotValue == 2, "release shoots a two from inside the arc");
        int guard = 0;
        while (g.phase == LIVE && g.ball.state == SHOT && guard++ < 200) tick(g, NONE);
        CHECK(g.ball.state != SHOT, "every release reaches a coherent rim, net or floor");
    }
    Game g = court(2400, 1800);
    tick(g, pad(0, 0, true, true, false, false));
    for (int i = 0; i < 40 && g.ball.state == HELD; i++) tick(g, pad(0, 0, true, false, false, false));
    CHECK(g.ball.state == SHOT && g.shotValue == 3, "a held shot auto-releases; outside the arc is three");
}
static Game dunker(uint32_t seed = 7) {
    Game g = court(W - RIM_X - 900, 1800, seed);
    freeze(g, 2); freeze(g, 3);
    tick(g, pad(1, 0, false, true, false, false));
    return g;
}
static void dunks() {
    Game g = dunker();
    CHECK(g.p[0].act == DUNK && has(g, E_FLY), "A driving at the rim in range dunks");
    int guard = 0;
    while (g.phase == LIVE && guard++ < 120) tick(g, NONE);
    CHECK(g.score[0] == 2 && g.phase == SCORED, "a clean dunk scores two");
    for (int i = 0; i < 30; i++) tick(g, NONE);
    CHECK(g.score[0] == 2, "no second basket from the same dunk");   // T12
    // T10: the dish out of a dunk.
    g = dunker();
    g.p[1].x = W - 2400; g.p[1].y = 900;
    for (int i = 0; i < 10; i++) tick(g, NONE);
    tick(g, pad(0, 0, false, false, true, false));
    CHECK(g.ball.state == PASS && g.p[0].act == AIR, "B during the dunk passes out and keeps the flight");
    for (int i = 0; i < 26; i++) tick(g, NONE);
    CHECK(g.score[0] == 0, "a dished dunk never scores");
    // T11: a defender's hands in the path stop it.
    int blocked = 0;
    for (uint32_t s = 1; s <= 20; s++) {
        g = dunker(s);
        Player &d = g.p[2]; d.act = RUN; d.x = (int16_t)(W - RIM_X - 450); d.y = RIM_Y;
        for (int i = 0; i < 60 && g.phase == LIVE; i++) {
            Pad in = NONE;
            tick(g, in);
            if (g.p[0].act == DUNK && g.p[0].t == g.p[0].T - 24 && d.act == RUN) {
                d.act = AIR; d.t = 0; d.T = 30; d.x0 = d.x; d.y0 = d.y; d.z0 = 0; d.x1 = d.x; d.y1 = d.y; d.z1 = 0; d.peak = 800;
            }
        }
        if (g.score[0] == 0) ++blocked;
    }
    CHECK(blocked > 5, "a timed jump in the dunk's path can stop it");
    CHECK(blocked < 20, "a dunker sometimes goes through the block");
    // Not facing the rim, or too far without turbo: a jump shot instead.
    g = court(W - RIM_X - 2000, 1800); freeze(g, 2); freeze(g, 3);
    tick(g, pad(1, 0, false, true, false, false));
    CHECK(g.p[0].act == GATHER, "out of range without turbo: a shot, not a dunk");
    g = court(W - RIM_X - 2000, 1800); freeze(g, 2); freeze(g, 3);
    tick(g, pad(1, 0, false, true, false, true));
    CHECK(g.p[0].act == DUNK, "turbo makes it a dunk from far out");
}
static void goaltend() {   // T15, T16
    Game g = court(3500, 1800); freeze(g, 3);
    g.owner = -1; g.ball.state = SHOT; g.shooter = 0; g.shotValue = 2; g.shotGood = false; g.rimTouched = false;
    g.ball.x = W - RIM_X - 300; g.ball.y = RIM_Y; g.ball.z = REACH + 900; g.ball.vx = 10; g.ball.vy = 0; g.ball.vz = -20; g.ball.flight = 10;
    Player &d = g.p[2]; d.x = (int16_t)(W - RIM_X - 290); d.y = RIM_Y; d.act = AIR; d.t = 10; d.T = 30; d.z = 900;
    d.x0 = d.x1 = d.x; d.y0 = d.y1 = d.y; d.z0 = 0; d.z1 = 0; d.peak = 1000;
    tick(g, NONE);
    CHECK(g.score[0] == 2 && has(g, E_GOALTEND), "touching an untouched shot on its way down is goaltending");
    g = court(3500, 1800); freeze(g, 3);
    g.owner = -1; g.ball.state = LOOSE; g.rimTouched = true; g.shooter = 0; g.last = 0; g.team = 0;
    g.ball.x = W - RIM_X - 300; g.ball.y = RIM_Y; g.ball.z = REACH + 900; g.ball.vx = 0; g.ball.vy = 0; g.ball.vz = -20;
    Player &e = g.p[2]; e.x = (int16_t)(W - RIM_X - 290); e.y = RIM_Y; e.act = AIR; e.t = 10; e.T = 30; e.z = 900;
    e.x0 = e.x1 = e.x; e.y0 = e.y1 = e.y; e.z0 = 0; e.z1 = 0; e.peak = 1000;
    tick(g, NONE);
    CHECK(g.score[0] == 0 && g.owner == 2 && has(g, E_REBOUND), "after the rim it is a rebound, not goaltending");
}
static void lanes() {   // T09
    int caught = 0, cut = 0;
    for (uint32_t s = 1; s <= 40; s++) {
        Game g = court(2000, 1800, s);
        g.p[1].x = 4000; g.p[1].y = 1800; freeze(g, 3);
        g.p[2].x = 3000; g.p[2].y = 1800; g.p[2].act = RUN;
        tick(g, pad(0, 0, false, false, true, false));
        for (int i = 0; i < 40 && g.ball.state == PASS; i++) tick(g, NONE);
        if (g.owner == 1) ++caught; else if (g.owner == 2 || has(g, E_TIP) || g.ball.state == LOOSE) ++cut;
    }
    CHECK(cut > 5 && caught > 5, "a pass through a defender's lane can be cut out, or get through");
}
static void fire() {   // T18, T19
    Game g = court(3500, 1800); freeze(g, 2); freeze(g, 3);
    for (int n = 0; n < 3; n++) {
        g.phase = LIVE; give(g, 0); g.p[0].act = SHOOT; g.p[0].t = 17; g.p[0].T = 34; g.p[0].z = 500;
        g.p[0].x0 = g.p[0].x; g.p[0].y0 = g.p[0].y;
        tick(g, NONE);                                    // released
        g.shotGood = true; g.airball = false;
        g.aimX = W - RIM_X; g.aimY = RIM_Y; g.aimZ = RIM_Z;
        for (int i = 0; i < 90 && g.phase == LIVE; i++) tick(g, NONE);
    }
    CHECK(g.p[0].fire && g.score[0] >= 6, "three straight baskets by one player: on fire");
    g.phase = LIVE; give(g, 1); g.p[1].x = W - RIM_X - 800; g.p[1].y = RIM_Y;
    int t = 0; while (g.phase == LIVE && t++ < 10) tick(g, NONE);
    g.phase = LIVE; give(g, 1); g.p[1].act = DUNK; g.p[1].t = 39; g.p[1].T = 40;
    g.p[1].x0 = g.p[1].x; g.p[1].y0 = g.p[1].y; g.p[1].x1 = g.p[1].x; g.p[1].y1 = g.p[1].y; g.p[1].z0 = 600; g.p[1].z1 = 700; g.p[1].peak = 0;
    for (int i = 0; i < 4 && g.phase == LIVE; i++) tick(g, NONE);
    CHECK(g.p[0].fire, "a teammate's basket keeps the fire");
    g.p[2].x = 1500; g.p[2].y = 1800;
    g.phase = LIVE; give(g, 2); g.p[2].act = DUNK; g.p[2].t = 39; g.p[2].T = 40;
    g.p[2].x0 = g.p[2].x1 = g.p[2].x; g.p[2].y0 = g.p[2].y1 = g.p[2].y; g.p[2].z0 = 600; g.p[2].z1 = 700; g.p[2].peak = 0;
    for (int i = 0; i < 4 && g.phase == LIVE; i++) tick(g, NONE);
    CHECK(!g.p[0].fire && has(g, E_FIREOUT), "an opposing basket puts the fire out");
    g = court(3500, 1800); g.p[0].fire = true; g.p[0].turbo = 0;
    tick(g, pad(1, 0, false, false, false, false));
    CHECK(!g.p[0].boost, "fire does not press turbo for you");
    tick(g, pad(1, 0, false, false, false, true));
    CHECK(g.p[0].boost, "on fire, turbo runs with an empty meter");
}
static void clocks() {
    Game g = court(3000, 1800); g.shotClock = 1; freeze(g, 2); freeze(g, 3);
    tick(g, NONE);
    CHECK(has(g, E_VIOLATION) && g.team == 1, "the shot clock turns the ball over");
    // T20: the horn during a carried dunk: no basket, the quarter ends.
    g = dunker(); g.clock = 5;
    for (int i = 0; i < 80; i++) tick(g, NONE);
    CHECK(g.score[0] == 0 && g.phase == BREAK && g.quarter == 1, "a dunk not delivered by the horn does not count");
    // T21: a jumper released before the horn counts once, then the period ends.
    g = court(3500, 1800); freeze(g, 2); freeze(g, 3);
    g.p[0].act = SHOOT; g.p[0].t = 17; g.p[0].T = 34; g.p[0].z = 500; g.p[0].x0 = g.p[0].x; g.p[0].y0 = g.p[0].y;
    tick(g, NONE); g.shotGood = true; g.airball = false; g.aimX = W - RIM_X; g.aimY = RIM_Y; g.aimZ = RIM_Z; g.clock = 3;
    for (int i = 0; i < 160 && g.phase != BREAK; i++) tick(g, NONE);
    CHECK(g.score[0] == 2 && g.phase == BREAK, "a shot in the air at the horn counts, then the quarter ends");
    // Quarters, possessions and the end.
    g = court(3000, 1800); g.quarter = 4; g.clock = 1; g.score[0] = 10;
    tick(g, NONE);
    CHECK(g.phase == FINAL, "the fourth quarter's horn with a lead ends the match");
    g = court(3000, 1800); g.quarter = 1; g.clock = 1;
    tick(g, NONE); for (int i = 0; i < 180; i++) tick(g, NONE);
    CHECK(g.quarter == 2 && g.phase == INBOUND && g.team == 0, "the second quarter starts with your inbound");
}
static void requests() {   // T04, T27
    Game g = court(3000, 1800); give(g, 1); g.p[1].x = 3500; g.p[1].y = 2400; freeze(g, 2); freeze(g, 3);
    tick(g, pad(0, 0, false, false, true, false));
    CHECK(has(g, E_CALL), "B with your teammate on the ball calls for it");
    for (int i = 0; i < 3; i++) tick(g, NONE);
    CHECK(g.ball.state == PASS && g.target == 0, "your teammate answers the call at once");
    g = court(3000, 1800); give(g, 1); g.p[1].x = 4400; g.p[1].y = 1800; freeze(g, 2); freeze(g, 3);
    int x0 = g.p[0].x;
    tick(g, pad(1, 0, true, true, false, false));
    for (int i = 0; i < 3; i++) tick(g, pad(1, 0, false, false, false, false));
    CHECK(g.p[1].act == GATHER || g.p[1].act == SHOOT, "A tells your teammate to shoot");
    CHECK(g.p[0].x > x0 && g.p[0].act == RUN, "and you keep running");
    g = court(3000, 1800); give(g, 1); g.p[1].x = W - RIM_X - 1800; g.p[1].y = 1800; freeze(g, 2); freeze(g, 3);
    tick(g, pad(0, 0, true, true, false, true));
    for (int i = 0; i < 3; i++) tick(g, NONE);
    CHECK(g.p[1].act == DUNK, "turbo + A asks for the teammate's dunk");
}
static void contact() {   // T05, T14, swipes, T25
    int knocked = 0, loose = 0;
    Game g = court(3000, 1800); give(g, 2); g.p[2].x = 3200; g.p[2].y = 1800; g.p[0].face = 1; g.p[3].x = 5000;
    tick(g, pad(0, 0, false, false, true, true));
    for (int i = 0; i < 8; i++) tick(g, NONE);
    knocked = g.p[2].act == FALL; loose = g.owner != 2;
    CHECK(knocked && loose && g.p[0].turbo < TURBO_MAX - 30, "turbo + B shoves the carrier down and the ball comes loose");
    g = court(3000, 1800); g.p[1].x = 3200; g.p[1].y = 1800; give(g, 2); g.p[2].x = 5000; g.p[2].y = 3000;
    tick(g, pad(0, 0, false, false, true, true));
    for (int i = 0; i < 8; i++) tick(g, NONE);
    CHECK(g.p[1].act == FALL, "a shove can flatten your own teammate");
    int steals = 0;
    for (uint32_t s = 1; s <= 40; s++) {
        g = court(3000, 1800, s); give(g, 2); g.p[2].x = 3280; g.p[2].y = 1800; g.p[2].face = -1; freeze(g, 3);
        tick(g, pad(0, 0, false, false, true, false));
        for (int i = 0; i < 6; i++) tick(g, NONE);
        if (g.owner != 2) ++steals;
    }
    CHECK(steals > 4 && steals < 36, "a swipe at the ball sometimes takes it");
    // T25: a press during a teammate's possession is not replayed into your catch as a shot.
    g = court(3000, 1800); give(g, 2); g.p[2].x = 3150; freeze(g, 3);
    tick(g, pad(0, 0, true, true, false, false));
    give(g, 0); tick(g, NONE);
    CHECK(g.p[0].act != GATHER, "no stale shot after a change of hands");
}
static void tip() {
    Game g; start(g, 150, 150, 120, 3);
    int n = 0;
    while (g.phase == TIPOFF && n++ < 400) tick(g, n > 52 && n < 56 ? pad(0, 0, true, n == 53, false, false) : NONE);
    CHECK(g.phase == LIVE && has(g, E_JUMPBALL), "the tip-off goes to a jumper");
}
struct Tally { int wins, games, points[2]; };
// A simple policy for you: 0 idle, 1 mash A, 2 mash B, 3 right + mash A, 4 chase and mash both, 5 the computer.
static Tally play(int policy, int skill, int games) {
    Tally t = {0, 0, {0, 0}};
    for (int s = 1; s <= games; s++) {
        Game g; start(g, (uint8_t)skill, (uint8_t)(90 + s * 13 % 160), (uint8_t)(40 + s * 29 % 190), (uint32_t)(s * 7919));
        g.cpu = policy == 5;
        for (int k = 0; k < 120000 && g.phase != FINAL; k++) {
            Pad p = NONE;
            bool tap = (k & 7) == 0;
            if (policy == 1) { p.pressA = tap; p.a = tap; }
            if (policy == 2) p.pressB = tap;
            if (policy == 3) { p.dx = 1; p.pressA = tap; p.a = (k & 15) < 10; }
            if (policy == 4) {
                const Player &me = g.p[0];
                int tx = carrier(g) >= 0 ? (carrier(g) == 0 ? W - RIM_X : g.p[carrier(g)].x) : (int)g.ball.x;
                int ty = carrier(g) >= 0 && carrier(g) != 0 ? g.p[carrier(g)].y : carrier(g) == 0 ? RIM_Y : (int)g.ball.y;
                p.dx = (int8_t)(tx > me.x + 80 ? 1 : tx < me.x - 80 ? -1 : 0);
                p.dy = (int8_t)(ty > me.y + 80 ? 1 : ty < me.y - 80 ? -1 : 0);
                p.pressA = tap && (k & 8); p.a = (k & 15) < 12; p.pressB = tap && !(k & 8); p.turbo = (k % 120) < 50;
            }
            tick(g, p);
            if (g.owner < -1 || g.owner > 3 || g.score[0] > 200) { CHECK(false, "legal owner and score"); break; }
        }
        CHECK(g.phase == FINAL, "every match ends");
        ++t.games; t.points[0] += g.score[0]; t.points[1] += g.score[1];
        if (g.score[0] > g.score[1]) ++t.wins;
    }
    return t;
}
static void matches(bool report) {
    static const char *const names[] = {"idle", "mash A", "mash B", "right+A", "chase", "cpu"};
    static const int skills[] = {80, 165, 245};
    for (int pol = 0; pol < 6; pol++) for (int s = 0; s < 3; s++) {
        Tally t = play(pol, skills[s], 12);
        if (report) printf("%-8s skill %3d: won %2d of %d, average %d - %d\n", names[pol], skills[s], t.wins, t.games, t.points[0] / t.games, t.points[1] / t.games);
        if (pol < 4) CHECK(t.wins <= (s ? 1 : 3), "simple play loses");
        if (pol == 5 && s == 0) CHECK(t.wins >= 7, "the computer's play beats EASY");
        if (pol == 5 && s == 2) CHECK(t.wins <= 6, "PRO is hard");
        CHECK(t.points[1] / t.games >= 12, "the rival scores");
    }
}
// What a match is made of: the event mix and how long a possession lasts.
static void anatomy(int skill) {
    long n[E_COUNT] = {}; long poss = 0, possTicks = 0, ticks = 0; int games = 12;
    for (int s = 1; s <= games; s++) {
        Game g; start(g, (uint8_t)skill, (uint8_t)(90 + s * 13 % 160), (uint8_t)(40 + s * 29 % 190), (uint32_t)(s * 104729)); g.cpu = true;
        int team = -1, since = 0;
        for (int k = 0; k < 120000 && g.phase != FINAL; k++) {
            tick(g, NONE); ++ticks; ++since;
            for (int e = 0; e < g.nev; e++) n[g.ev[e]]++;
            if (g.phase == LIVE && g.owner >= 0 && teamOf(g.owner) != team) { if (team >= 0) { ++poss; possTicks += since; } team = teamOf(g.owner); since = 0; }
        }
    }
    static const char *const names[] = {"", "pass", "fake", "jumper", "dunk try", "two", "three", "dunk", "miss", "airball",
        "block", "goaltend", "steal", "tip", "shove", "whiff", "heat", "fire", "fire out", "shot clock", "horn", "rebound", "call", "order", "jump ball", "poster", "catch"};
    printf("skill %d, per match:", skill);
    for (int e = 1; e < E_COUNT; e++) if (n[e]) printf(" %s %.1f", names[e], n[e] / (double)games);
    printf("\n  possession %.1f s average, match %.1f min\n", possTicks / 60.0 / (poss ? poss : 1), ticks / 3600.0 / games);
}
int main(int argc, char **argv) {
    bool report = argc > 1 && !strcmp(argv[1], "report");
    if (report) { anatomy(80); anatomy(165); anatomy(245); }
    fake(); jumper(); dunks(); goaltend(); lanes(); fire(); clocks(); requests(); contact(); tip();
    matches(report);
    printf("%s: %d failures\n", fails ? "FAILED" : "OK", fails);
    return fails ? 1 : 0;
}
