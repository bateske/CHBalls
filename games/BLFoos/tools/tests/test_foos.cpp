// BLFoos host tests: kicks move the ball (harder when wound up), a wound
// rod lets the ball under, goals count, dead balls are served again, AI
// matches finish, deterministically, and the better AI wins more; the
// goalie's roll clears a ball behind him, a back heel is soft, an own shot
// passes under the own men in front; simple play (standing still, mashing
// or holding A) loses to CLUB and PRO, and the rivals form a ladder.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Foos.h"

using namespace foos;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void idleCmds(Game &g) {
    for (uint8_t i = 0; i < NRODS; i++) { g.cmd[i].track = false; g.cmd[i].dir = 0; g.cmd[i].kick = false; }
}

static void setBall(Game &g, int32_t x, int32_t y, int32_t vx = 0, int32_t vy = 0) {
    phys::place(g.balls[0], x, y, R, 4);
    g.balls[0].vx = vx; g.balls[0].vy = vy;
    if (vx || vy) g.balls[0].flags = phys::ACTIVE;
    g.phase = P_PLAY;
    g.phaseT = 0;
}

// A still ball just in front of side 0's midfield centre man; kick after `wind` ticks of wind-up.
static int32_t kickSpeed(int wind) {
    Game g;
    newMatch(g, 5, 7);
    idleCmds(g);
    setBall(g, RODS[3].x + 40, H / 2);
    int32_t best = 0, far = 0;
    for (int t = 0; t < 80; t++) {
        g.cmd[3].kick = t < wind;
        tick(g);
        int32_t s = phys::speed(g.balls[0]);
        if (s > best) best = s;
        if ((g.balls[0].x >> 8) > far) far = g.balls[0].x >> 8;
    }
    CHECK(far > RODS[3].x + 60, "wind %d: the ball should go forward", wind);
    return best;
}

static void testKick() {
    int32_t tap = kickSpeed(1), full = kickSpeed(20);
    printf("kick: tap %d, full wind %d (Q8 mm/tick)\n", tap, full);
    CHECK(tap > 2500, "a tap kick is too soft (%d)", tap);
    CHECK(full > tap + 2500, "winding up should kick harder (%d vs %d)", full, tap);
    CHECK(full <= 12800, "kick speed above the cap (%d)", full);
    // a ball just behind side 0's attack: the rod spins the other way and heels it back
    Game g;
    newMatch(g, 5, 7);
    idleCmds(g);
    setBall(g, RODS[5].x - 40, H / 2);
    int32_t minX = 0x7FFF;
    for (int t = 0; t < 40; t++) {
        g.cmd[5].kick = t < 6;
        tick(g);
        if ((g.balls[0].x >> 8) < minX) minX = g.balls[0].x >> 8;
    }
    CHECK(minX < RODS[5].x - 90, "a back heel should send the ball back (min x %d)", minX);
}

static void testUnder() {
    // side 1's midfield (rod 4) wound up: a ball rolling at it passes under
    Game g;
    newMatch(g, 5, 9);
    idleCmds(g);
    g.cmd[4].kick = true;
    for (int t = 0; t < 20; t++) tick(g);
    CHECK(!feetDown(g.rods[4]), "rod 4 should be wound up");
    setBall(g, RODS[4].x - 120, H / 2, 2400, 0);
    for (int t = 0; t < 30; t++) { g.cmd[4].kick = true; tick(g); }
    CHECK((g.balls[0].x >> 8) > RODS[4].x + 30, "the ball should roll under the raised men (x %d)", g.balls[0].x >> 8);
    // the same with the feet down: blocked by the centre man
    newMatch(g, 5, 9);
    idleCmds(g);
    setBall(g, RODS[4].x - 120, H / 2, 2400, 0);
    for (int t = 0; t < 30; t++) tick(g);
    CHECK((g.balls[0].x >> 8) < RODS[4].x, "the ball should bounce off the men (x %d)", g.balls[0].x >> 8);
}

static void testGoal() {
    Game g;
    newMatch(g, 5, 3);
    idleCmds(g);
    // move side 1's goalie out of the way, then roll into its goal
    for (uint8_t i = 0; i < NRODS; i++) { g.rods[i].y = (H / 2 + RODS[i].travel) * 256; }
    setBall(g, W - 150, H / 2 - 60, 3000, 0);
    bool scored = false;
    for (int t = 0; t < 120 && !scored; t++) {
        tick(g);
        if (g.ev & EV_GOAL) scored = true;
    }
    CHECK(scored && g.score[0] == 1 && g.scorer == 0, "side 0 should score (score %d-%d)", g.score[0], g.score[1]);
    // the match goes on: a serve comes
    bool served = false;
    for (int t = 0; t < 400 && !served; t++) { idleCmds(g); tick(g); if (g.ev & EV_SERVE) served = true; }
    CHECK(served && g.phase == P_PLAY, "a serve should follow a goal");
    // into side 0's goal
    newMatch(g, 5, 3);
    idleCmds(g);
    for (uint8_t i = 0; i < NRODS; i++) { g.rods[i].y = (H / 2 + RODS[i].travel) * 256; }
    setBall(g, 150, H / 2 - 60, -3000, 0);
    for (int t = 0; t < 120; t++) tick(g);
    CHECK(g.score[1] == 1, "side 1 should score");
}

static void testDead() {
    Game g;
    newMatch(g, 5, 4);
    idleCmds(g);
    // between side 0's goalie and defence, out of their feet's reach in y
    for (uint8_t i = 0; i < NRODS; i++) g.rods[i].y = (H / 2 + RODS[i].travel) * 256;
    setBall(g, 137, 40);
    bool dead = false;
    for (int t = 0; t < 420 && !dead; t++) { tick(g); if (g.ev & EV_DEAD) dead = true; }
    CHECK(dead, "a ball nobody can reach should be called dead");
}

static void testHeading() {
    Game g;
    newMatch(g, 5, 4);
    setBall(g, 500, H / 2, -2000, 0);
    int32_t y;
    CHECK(heading(g, 0, y) && fix::iabs(y - H / 2) < 3, "straight at goal 0 (y %d)", y);
    CHECK(!heading(g, 1, y), "not heading to goal 1");
    // off the side wall: up at 45 degrees from y = H/2, 500 mm away: folds back
    setBall(g, 500, H / 2, -2000, 2000);
    CHECK(heading(g, 0, y) && y >= R && y <= H - R, "folded y %d", y);
}

struct MatchResult { uint8_t s0, s1; int ticks; int shots, saves; };

static MatchResult aiMatch(uint8_t sk0, uint8_t sk1, uint32_t seed, uint8_t target) {
    Game g;
    Ai a0, a1;
    aiReset(a0); aiReset(a1);
    newMatch(g, target, seed);
    int t = 0;
    int maxOut = 0;
    while (g.phase != P_OVER && t < 60 * 60 * 15) {
        ai(g, 0, sk0, 200, a0);
        ai(g, 1, sk1, 200, a1);
        tick(g);
        t++;
        if (ballLive(g)) {
            int32_t x = g.balls[0].x >> 8, y = g.balls[0].y >> 8;
            int out = 0;
            if (y < R - 3 || y > H - R + 3) out = 1;
            if ((x < R - 3 || x > W - R + 3) && !(y > GOAL_Y0 && y < GOAL_Y1)) out = 1;
            if (out) maxOut++;
        }
    }
    CHECK(maxOut == 0, "seed %u: the ball left the table %d times", seed, maxOut);
    MatchResult r = {g.score[0], g.score[1], t, g.shots[0] + g.shots[1], g.saves[0] + g.saves[1]};
    return r;
}

static void testMatches() {
    int totalTicks = 0, longest = 0, w0 = 0, goals = 0, shots = 0, saves = 0;
    for (uint32_t seed = 1; seed <= 8; seed++) {
        MatchResult r = aiMatch(200, 200, seed, 5);
        CHECK(r.s0 == 5 || r.s1 == 5, "seed %u: the match did not finish (%d-%d after %d ticks)", seed, r.s0, r.s1, r.ticks);
        totalTicks += r.ticks;
        if (r.ticks > longest) longest = r.ticks;
        if (r.s0 > r.s1) w0++;
        goals += r.s0 + r.s1;
        shots += r.shots; saves += r.saves;
    }
    printf("ai vs ai: 8 matches to 5, avg %d s, longest %d s, side 0 won %d, %d goals, %d shots, %d saves\n",
           totalTicks / 8 / 60, longest / 60, w0, goals, shots, saves);
    CHECK(totalTicks / 8 < 60 * 60 * 6, "matches are too long (avg %d s)", totalTicks / 8 / 60);
    // determinism
    MatchResult a = aiMatch(180, 220, 42, 5), b = aiMatch(180, 220, 42, 5);
    CHECK(a.s0 == b.s0 && a.s1 == b.s1 && a.ticks == b.ticks, "not deterministic");
    // skill matters
    int proGoals = 0, easyGoals = 0;
    for (uint32_t seed = 11; seed <= 16; seed++) {
        MatchResult r = aiMatch(245, 110, seed, 5);
        proGoals += r.s0; easyGoals += r.s1;
    }
    printf("pro vs easy: %d - %d goals\n", proGoals, easyGoals);
    CHECK(proGoals > easyGoals, "the better AI should score more (%d vs %d)", proGoals, easyGoals);
}

static void testHuman() {
    // the assist: an untouched human side still follows the ball with its other rods
    Game g;
    newMatch(g, 5, 5);
    setBall(g, 300, 120, 0, 0);
    for (int t = 0; t < 120; t++) { human(g, 0, 2, 0, false, 50); tick(g); }
    int32_t gy = manY(g, 0, 0);
    CHECK(fix::iabs(gy - (g.balls[0].y >> 8)) < 60, "the goalie should follow the ball (goalie %d ball %d)", gy, g.balls[0].y >> 8);
    // the active rod slides on the d-pad
    int32_t y0 = g.rods[3].y;
    for (int t = 0; t < 10; t++) { human(g, 0, 2, 1, false, 50); tick(g); }
    CHECK(g.rods[3].y > y0, "the active rod should slide up");
    // auto rod: the ball just in front of the attack rod picks it
    setBall(g, RODS[5].x + 40, H / 2);
    CHECK(autoRod(g, 0, 0) == 3, "auto rod %d", autoRod(g, 0, 0));
    setBall(g, RODS[0].x + 30, H / 2);
    CHECK(autoRod(g, 0, 3) == 0, "auto rod near goal %d", autoRod(g, 0, 3));
}


// ------------------------------------------------------------------ simple play against the rivals
// Side 0 is played through the human controls (the rod auto-picked, the
// others on the 45 % assist) by a simple policy; side 1 is the rival AI.
// TRACK is a reflex bot (slides its rod onto the ball, taps A when the ball
// is in reach, in front or just behind); LAG8 does the same seeing the ball
// as it was 8 ticks ago (a first-timer's reactions, without anticipation).
enum Policy { STILL, MASH, HOLD_A, TRACK, LAG8, NPOL };
static const char *const POLNAME[NPOL] = {"still", "mash A", "hold A", "track+tap", "lag 8"};

struct PolBot { uint8_t active; int hold; int32_t hx[16], hy[16]; };

static void policy(Game &g, Policy p, PolBot &b, int t) {
    const Rod &r = g.rods[SIDE_RODS[0][b.active]];
    if (r.state != K_WIND && r.state != K_SWING && r.state != K_ROLL) b.active = autoRod(g, 0, b.active);
    uint8_t rod = SIDE_RODS[0][b.active];
    int8_t dir = 0;
    bool kick = false, live = ballLive(g);
    b.hx[t & 15] = g.balls[0].x >> 8;
    b.hy[t & 15] = g.balls[0].y >> 8;
    int lag = p == LAG8 && t >= 8 ? 8 : 0;
    int32_t bx = b.hx[(t - lag) & 15], by = b.hy[(t - lag) & 15];
    int32_t ahead = bx - RODS[rod].x;
    switch (p) {
    case MASH: kick = (t & 7) < 3; break;
    case HOLD_A: kick = true; break;
    case TRACK:
    case LAG8: {
        if (!live) break;
        int32_t best = 0x7FFF;
        for (uint8_t k = 0; k < RODS[rod].men; k++) {
            int32_t e = by - manY(g, rod, k);
            if (fix::iabs(e) < fix::iabs(best)) best = e;
        }
        dir = (int8_t)(best > 6 ? 1 : best < -6 ? -1 : 0);
        if (b.hold > 0) { kick = true; b.hold--; }
        else if (((ahead > 0 && ahead < 70) || (ahead < -8 && ahead > -70)) && dir == 0 && r.state == K_IDLE) {
            b.hold = p == LAG8 && phys::speed(g.balls[0]) < 600 ? 14 : 1;
            kick = true;
        }
        break;
    }
    default: break;
    }
    human(g, 0, b.active, dir, kick, 45);
}

struct PolStats { int wins, gf, ga, ticks; };

static PolStats polRow(Policy p, uint8_t skill, int n, bool gentle = false) {
    PolStats st = {0, 0, 0, 0};
    for (int i = 1; i <= n; i++) {
        Game g;
        Ai a1;
        aiReset(a1);
        a1.gentle = gentle;
        newMatch(g, 5, (uint32_t)i * 7);
        PolBot b = {2, 0, {0}, {0}};
        int t = 0;
        while (g.phase != P_OVER && t < 60 * 60 * 10) {
            policy(g, p, b, t);
            ai(g, 1, skill, 255, a1);
            tick(g);
            t++;
        }
        st.gf += g.score[0]; st.ga += g.score[1]; st.ticks += t;
        if (g.score[0] > g.score[1]) st.wins++;
    }
    return st;
}

static void testPolicies() {
    // rival skills: EASY far / home, CLUB home, PRO home
    static const uint8_t SK[4] = {80, 150, 205, 245};
    const int N = 6;
    int wins[NPOL][4];
    for (int p = 0; p < NPOL; p++) {
        printf("%-10s", POLNAME[p]);
        for (int s = 0; s < 4; s++) {
            PolStats st = polRow((Policy)p, SK[s], N);
            wins[p][s] = st.wins;
            printf("  sk%3d %d/%d %2d-%2d %3ds", SK[s], st.wins, N, st.gf, st.ga, st.ticks / N / 60);
        }
        printf("\n");
    }
    for (int p = STILL; p <= HOLD_A; p++)
        CHECK(wins[p][2] == 0 && wins[p][3] == 0, "%s should lose to CLUB and PRO (%d, %d of %d)", POLNAME[p], wins[p][2], wins[p][3], N);
    CHECK(wins[TRACK][1] >= wins[TRACK][3] + 2, "the ladder: the reflex bot should do better against EASY than PRO");
    // EASY is the gentle rival (any rival, any skill): a slow player wins about half, simple play loses
    int gw[NPOL];
    const int NG = 18;
    printf("gentle    ");
    for (int p = 0; p < NPOL; p++) {
        PolStats st = polRow((Policy)p, 150, NG, true);
        gw[p] = st.wins;
        printf("  %s %d/%d %2d-%2d %3ds", POLNAME[p], st.wins, NG, st.gf, st.ga, st.ticks / NG / 60);
    }
    printf("\n");
    CHECK(gw[LAG8] >= NG * 3 / 10 && gw[LAG8] <= NG * 7 / 10, "a slow player should win about half against EASY (%d/%d)", gw[LAG8], NG);
    CHECK(gw[TRACK] > gw[LAG8], "a quicker player should do better against EASY");
    for (int p = STILL; p <= HOLD_A; p++)
        CHECK(gw[p] * 3 < NG, "%s should lose most matches to EASY (%d/%d)", POLNAME[p], gw[p], NG);
}

// The goalie with the ball just behind him rolls the rod over the top and clears it forward.
static void testRoll() {
    Game g;
    newMatch(g, 5, 7);
    idleCmds(g);
    setBall(g, RODS[0].x - 30, H / 2);
    int32_t maxX = 0;
    bool rolled = false;
    for (int t = 0; t < 60; t++) {
        g.cmd[0].kick = t < 2;
        tick(g);
        if (g.rods[0].state == K_ROLL) rolled = true;
        if ((g.balls[0].x >> 8) > maxX) maxX = g.balls[0].x >> 8;
        CHECK(!(g.ev & EV_GOAL), "the roll should not score an own goal");
    }
    CHECK(rolled, "a kick with the ball behind the goalie should roll the rod");
    CHECK(maxX > RODS[0].x + 60, "the roll should clear the ball forward (max x %d)", maxX);
    // the back heel is a soft pass: it never reaches more than a gentle pace
    newMatch(g, 5, 7);
    idleCmds(g);
    setBall(g, RODS[5].x - 40, H / 2);
    int32_t top = 0;
    for (int t = 0; t < 40; t++) {
        g.cmd[5].kick = t < 20;                     // even fully wound
        tick(g);
        int32_t s = phys::speed(g.balls[0]);
        if (s > top) top = s;
    }
    CHECK(top < 4500, "a back heel should be soft (%d)", top);
}

// A hard ball from your own rod goes under your men in front of it.
static void testLift() {
    Game g;
    newMatch(g, 5, 7);
    idleCmds(g);
    for (uint8_t i = 0; i < NRODS; i++) g.rods[i].y = (H / 2 + (RODS[i].side ? RODS[i].travel : 0)) * 256;
    setBall(g, RODS[0].x + 40, H / 2);
    int32_t maxX = 0;
    for (int t = 0; t < 70; t++) {
        g.cmd[0].kick = t < 12;
        for (uint8_t q = 1; q < 4; q++) { g.cmd[SIDE_RODS[0][q]].track = true; g.cmd[SIDE_RODS[0][q]].speed = 100; g.cmd[SIDE_RODS[0][q]].target = g.rods[SIDE_RODS[0][q]].y; }
        tick(g);
        if ((g.balls[0].x >> 8) > maxX) maxX = g.balls[0].x >> 8;
    }
    // side 0's centred defence (206), midfield (481) and attack (756) all stand on the ball's line
    CHECK(maxX > RODS[5].x + 40, "a goalie's shot should pass the own men in front (max x %d)", maxX);
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : nullptr;
    struct T { const char *name; void (*fn)(); } tests[] = {
        {"kick", testKick}, {"under", testUnder}, {"goal", testGoal}, {"dead", testDead},
        {"heading", testHeading}, {"human", testHuman}, {"matches", testMatches}, {"roll", testRoll}, {"lift", testLift}, {"policy", testPolicies},
    };
    for (auto &t : tests) {
        if (only && strcmp(only, t.name)) continue;
        t.fn();
    }
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("all foos tests passed\n");
    return 0;
}
