// BLLawn host tests: the straight-run predictor matches the physics, curl is
// symmetric, sweeping carries a stone further, the scoring of each game,
// shuffleboard's floor and end limit, croquet's out-of-bounds, the PRO AI
// against a max-power spoiler, and whole AI-vs-AI matches of all four games.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Lawn.h"

using namespace lawn;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Game g;      // big: keep it off the stack

static int run(Game &gg, int maxTicks = 3000) {
    int t = 0;
    while (rolling(gg) && t < maxTicks) { tick(gg); t++; }
    return t;
}

static void testReach() {
    static const char *const NAMES[MODES] = {"bocce", "shuffle", "curling", "croquet"};
    for (uint8_t m = 0; m < MODES; m++) {
        for (int pw = 60; pw <= 255; pw += 65) {
            newMatch(g, m, 0);
            if (m == BOCCE) { prepare(g); throwBall(g, Shot{0, 200, 0, 0}); run(g); judge(g); }
            prepare(g);
            int32_t x0 = g.balls[g.cur].x >> 8;
            int32_t want = reach(g, (uint8_t)pw, 0);
            throwBall(g, Shot{0, (uint8_t)pw, 0, 0});
            int t = run(g);
            int32_t got = (g.balls[g.cur].x >> 8) - x0;
            bool gone = !(g.balls[g.cur].flags & phys::ACTIVE);
            if (pw == 255) printf("%s: full power reaches %d mm in %d ticks\n", NAMES[m], (int)want, t);
            if (!gone && m != CROQUET && m != BOCCE)
                CHECK(fix::iabs(got - want) < 40, "%s power %d: predicted %d, went %d", NAMES[m], pw, (int)want, (int)got);
        }
    }
}

static void testCurl() {
    int32_t y[2];
    for (int k = 0; k < 2; k++) {
        newMatch(g, CURLING, 0);
        prepare(g);
        int32_t want = (reach(g, 200, (int8_t)(k ? -2 : 2)), reachSide);
        throwBall(g, Shot{0, 200, (int8_t)(k ? -2 : 2), 0});
        run(g);
        y[k] = (g.balls[g.cur].y >> 8) - SPECS[CURLING].w / 2;
        printf("curl %+d: predicted %d mm sideways, went %d\n", k ? -2 : 2, (int)want, (int)y[k]);
        CHECK(fix::iabs(want - y[k]) < 60, "the curl marker should land near the stone (%d vs %d)", (int)want, (int)y[k]);
    }
    printf("curl: +2 drifts %d mm, -2 drifts %d mm\n", (int)y[0], (int)y[1]);
    CHECK(y[0] > 100 && y[1] < -100, "curl should drift both ways (%d %d)", (int)y[0], (int)y[1]);
    CHECK(fix::iabs(y[0] + y[1]) < 12, "curl should be symmetric (%d %d)", (int)y[0], (int)y[1]);
    // sweeping carries further
    int32_t x[2];
    for (int k = 0; k < 2; k++) {
        newMatch(g, CURLING, 0);
        prepare(g);
        throwBall(g, Shot{0, 170, 0, 0});
        int t = 0;
        while (rolling(g) && t++ < 3000) { if (k && (t % 6) == 0) g.sweep = (uint8_t)(g.sweep > 215 ? 255 : g.sweep + 40); tick(g); }
        x[k] = g.balls[g.cur].x >> 8;
    }
    printf("sweep: %d mm unswept, %d mm swept\n", (int)x[0], (int)x[1]);
    CHECK(x[1] > x[0] + 150, "sweeping should carry the stone further (%d vs %d)", (int)x[0], (int)x[1]);
}

static void testZones() {
    CHECK(zone(2600, 350) == 10, "apex is 10");
    CHECK(zone(2900, 350) == 8, "middle is 8");
    CHECK(zone(3200, 200) == 7, "base is 7");
    CHECK(zone(3400, 50) == -10, "10 off");
    CHECK(zone(2600, 100) == 0, "outside the triangle");
    CHECK(zone(2000, 350) == 0, "short");
}

static void testBocceScore() {
    newMatch(g, BOCCE, 0);
    prepare(g); throwBall(g, Shot{0, 190, 0, 0}); run(g); judge(g);
    int32_t jx = g.balls[0].x >> 8, jy = g.balls[0].y >> 8;
    CHECK(jx >= JACK_MIN_X, "jack at %d", (int)jx);
    // set the balls by hand: player 1 gets two closest
    for (int i = 0; i < 8; i++) {
        prepare(g);
        uint8_t b = g.cur;
        g.balls[b].flags = phys::ACTIVE | phys::STILL;
        g.left[g.owner[b]]--;
        int32_t off = g.owner[b] == 1 ? 200 + i * 10 : 500 + i * 30;
        phys::place(g.balls[b], jx - off, jy, SPECS[BOCCE].r, 16);
    }
    uint8_t who, pts;
    standing(g, who, pts);
    CHECK(who == 1 && pts == 4, "bocce standing who %d pts %d", who, pts);
}


// Shuffleboard: a score never drops below 0; after SHUFFLE_ENDS ends the lead wins.
static void testShuffleRules() {
    newMatch(g, SHUFFLE, 0);
    for (int i = 0; i < 8; i++) {
        prepare(g);
        uint8_t b = g.cur;
        g.left[g.owner[b]]--;
        g.balls[b].flags = phys::ACTIVE | phys::STILL;
        // side 0: one disc in 10 OFF, the rest gone; side 1: one 7
        int32_t x = g.owner[b] == 0 ? (i == 0 ? 3420 : 1000) : (i == 1 ? 3200 : 1000);
        phys::place(g.balls[b], x, 350, SPECS[SHUFFLE].r, 16);
        g.balls[b].flags |= phys::STILL;
        if (g.left[0] + g.left[1]) CHECK(judge(g) == R_NEXT, "shuffle: end over too soon");
    }
    Result r = judge(g);
    CHECK(r == R_END && g.score[0] == 0 && g.score[1] == 7, "shuffle floor: %d %d-%d", r, g.score[0], g.score[1]);
    newMatch(g, SHUFFLE, 0);
    g.end = SHUFFLE_ENDS - 1;
    g.score[0] = 12; g.score[1] = 5;
    for (int i = 0; i < 8; i++) { prepare(g); g.left[g.owner[g.cur]]--; g.balls[g.cur].flags = 0; if (i < 7) judge(g); }
    CHECK(judge(g) == R_OVER && winner(g) == 0, "shuffle: the lead after %d ends wins", SHUFFLE_ENDS);
}

// Croquet: the striker's ball off the lawn ends the turn, even with a stroke in hand.
static void testCroquetOut() {
    newMatch(g, CROQUET, 0);
    prepare(g);
    g.strokes = 2;
    phys::place(g.balls[0], 300, 300, SPECS[CROQUET].r, SPECS[CROQUET].mass);
    throwBall(g, Shot{(uint16_t)49152, 120, 0, 0});        // straight at the near boundary (-y)
    run(g);
    CHECK(judge(g) == R_NEXT && g.turn == 1 && (g.shot & S_OUT), "croquet out: turn %d shot %x", g.turn, g.shot);
}

// Max power every shot (knock everything off, leave a guard) loses to the PRO in shuffleboard.
static void testSpoiler() {
    int won = 0;
    for (uint32_t seed = 1; seed <= 3; seed++) {
        newMatch(g, SHUFFLE, 0);
        Planner p;
        Result r = R_NEXT;
        for (int guard = 0; guard < 200 && r != R_OVER; guard++) {
            prepare(g);
            Shot s = {0, 255, 0, 0};
            if (g.turn == 1) { plan(p, g, 245, 90, seed * 99 + guard); while (!planStep(p, g, 60000)) {} s = best(p, g); }
            throwBall(g, s);
            run(g, 5000);
            r = judge(g);
            if (r == R_END) startEnd(g);
        }
        if (r == R_OVER && winner(g) == 1) won++;
    }
    printf("shuffle: PRO beat max power %d of 3\n", won);
    CHECK(won == 3, "the PRO should beat a max-power spoiler (%d of 3)", won);
}

static bool verbose = false;
static uint32_t work[MODES], workMax[MODES], plans[MODES];
static int playMatch(uint8_t mode, uint32_t seed, int &shots) {
    newMatch(g, mode, 0);
    shots = 0;
    Planner p;
    for (int guard = 0; guard < 400; guard++) {
        if (!prepare(g)) { CHECK(false, "mode %d: prepare failed", mode); return -1; }
        plan(p, g, 230, 128, seed + guard);
        while (!planStep(p, g, 60000)) {}
        work[mode] += p.work; plans[mode]++; if (p.work > workMax[mode]) workMax[mode] = p.work;
        throwBall(g, best(p, g));
        shots++;
        run(g, 5000);
        Result r = judge(g);
        if (verbose) { const phys::Ball &b = g.balls[g.cur]; int x = b.x >> 8, y = b.y >> 8;
            printf("  t%d pw %d sc %d -> %d,%d act %d zone %d shot %x\n", g.turn, p.bestShot.power, (int)p.bestScore, x, y, b.flags & 1, zone(x, y), g.shot);
            if (r != R_NEXT) printf("  END who %d pts %d score %d %d\n", g.endWho, g.endPts, g.score[0], g.score[1]); }
        if (r == R_OVER) return winner(g);
        if (r == R_END) startEnd(g);
    }
    CHECK(false, "mode %d: match did not finish (score %d-%d, end %d)", mode, g.score[0], g.score[1], g.end);
    return -1;
}

static void testMatches() {
    static const char *const NAMES[MODES] = {"bocce", "shuffle", "curling", "croquet"};
    for (uint8_t m = 0; m < MODES; m++) {
        int shots;
        int w = playMatch(m, 7 + m, shots);
        printf("%s: AI v AI won by %d, %d-%d after %d ends, %d shots", NAMES[m], w, g.score[0], g.score[1], g.end, shots);
        if (m == CROQUET) printf(" (hoops %d %d)", g.hoop[0], g.hoop[1]);
        printf("; AI work avg %u max %u", (unsigned)(work[m] / (plans[m] ? plans[m] : 1)), (unsigned)workMax[m]);
        printf("\n");
    }
}

int main(int argc, char **argv) {
    if (argc > 1 && argv[1][0] == 'v') { verbose = true; int shots; playMatch((uint8_t)(argv[1][1] - '0'), 3, shots); return 0; }
    testZones();
    testReach();
    testCurl();
    testBocceScore();
    testShuffleRules();
    testCroquetOut();
    testSpoiler();
    testMatches();
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("all passed\n");
    return 0;
}
