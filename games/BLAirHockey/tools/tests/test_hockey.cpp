// BLAirHockey host tests: the walls keep the puck, the slots take goals, a
// mallet hands its speed to the puck, nothing escapes under random play, the
// AI finishes matches and the better rival wins.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Hockey.h"

using namespace hockey;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const Pad IDLE[2] = {{0, 0, false}, {0, 0, false}};

static void fresh(Game &g) {
    newMatch(g, 0);
    g.frozen = 0;
    // park the mallets in the far corners, out of the way
    g.mallet[0].x = MR * 256; g.mallet[0].y = MR * 256;
    g.mallet[1].x = (W - MR) * 256; g.mallet[1].y = (L - MR) * 256;
}

static void testWall() {
    Game g;
    fresh(g);
    g.puck.x = 500 * 256; g.puck.y = 850 * 256;
    g.puck.vx = 40 * 256; g.puck.vy = 0;
    int8_t r = -1;
    for (int t = 0; t < 30; t++) r = tick(g, IDLE);
    CHECK(r < 0, "no goal off a side wall");
    CHECK(g.puck.vx < -30 * 256 && g.puck.vx > -40 * 256, "the side wall returns most of the speed: vx %d", g.puck.vx);
    CHECK(g.puck.x <= (W - PR) * 256, "the puck stays inside: x %d", g.puck.x >> 8);
}

static void testGoal() {
    Game g;
    fresh(g);
    g.puck.x = (W / 2) * 256; g.puck.y = 600 * 256;
    g.puck.vx = 0; g.puck.vy = -50 * 256;
    int8_t r = -1;
    int t = 0;
    for (; t < 100 && r < 0; t++) r = tick(g, IDLE);
    CHECK(r == 1 && g.score[1] == 1, "straight into the bottom slot: player 1 scores (r %d after %d ticks)", r, t);
    CHECK(!g.live, "the puck is out of play after a goal");
    // the end wall beside the mouth is a wall
    fresh(g);
    g.puck.x = 250 * 256; g.puck.y = 600 * 256;
    g.puck.vx = 0; g.puck.vy = -50 * 256;
    r = -1;
    for (t = 0; t < 40; t++) if (tick(g, IDLE) >= 0) r = 1;
    CHECK(r < 0 && g.puck.vy > 0, "beside the mouth the end wall bounces it (vy %d)", g.puck.vy);
    // a puck on a post glances off
    fresh(g);
    g.puck.x = (G1 - 10) * 256; g.puck.y = 1200 * 256;
    g.puck.vx = 0; g.puck.vy = 50 * 256;
    bool post = false;
    for (t = 0; t < 30; t++) {
        tick(g, IDLE);
        for (uint8_t i = 0; i < g.nev; i++) if (g.ev[i].type == E_POST) post = true;
    }
    CHECK(post, "a puck dead on the post hits the post");
}

static void testTransfer() {
    Game g;
    fresh(g);
    g.puck.x = (W / 2) * 256; g.puck.y = 500 * 256;
    g.puck.vx = g.puck.vy = 0;
    g.mallet[0].x = (W / 2) * 256; g.mallet[0].y = 300 * 256;
    Pad pads[2] = {{0, 0, true}, {0, 0, false}};
    int32_t best = 0;
    for (int t = 0; t < 20; t++) {
        tick(g, pads);
        pads[0].lunge = false;
        if (speed(g.puck) > best) best = speed(g.puck);
    }
    CHECK(best > LUNGE, "a lunge into a still puck sends it faster than the mallet (%d vs %d)", best, LUNGE);
    CHECK(g.puck.vy > 0, "and up the rink");
    CHECK(g.last == 0 && g.hits[0] == 1, "the touch is counted (last %d hits %d)", g.last, g.hits[0]);
    // a still mallet is a wall to a puck
    fresh(g);
    g.mallet[0].x = (W / 2) * 256; g.mallet[0].y = 300 * 256;
    g.puck.x = (W / 2) * 256; g.puck.y = 600 * 256;
    g.puck.vx = 0; g.puck.vy = -30 * 256;
    for (int t = 0; t < 25; t++) tick(g, IDLE);
    CHECK(g.puck.vy > 20 * 256, "off a still mallet it comes back (vy %d)", g.puck.vy);
}

static void testClock() {
    // a puck left in your half passes to the other side after HOLD ticks
    Game g;
    newMatch(g, 0);
    int t = 0;
    int8_t r = -1;
    for (; t < 1000 && r < 0; t++) r = tick(g, IDLE);
    CHECK(r == TIME0, "a puck left on your side: TIME0 (got %d)", r);
    CHECK(t == 60 + HOLD, "after the serve wait and HOLD ticks (%d)", t);
    CHECK(!g.live && g.score[0] == 0 && g.score[1] == 0, "no goal, puck out of play");
    CHECK(serveAfter(r) == 1, "the other side serves");
    // crossing the line restarts the clock
    serve(g, 1, 0);
    g.puck.vy = -3 * 256;
    r = -1;
    for (t = 0; t < 1000 && r < 0; t++) r = tick(g, IDLE);
    CHECK(r == TIME0 || r == 1, "drifting into your half, the clock is yours (got %d)", r);
    CHECK(t > HOLD + 20, "and it restarted at the line (%d)", t);
}

static uint32_t rng = 1;
static int32_t rnd(int32_t n) { rng = rng * 1103515245u + 12345u; return (int32_t)((rng >> 16) % (uint32_t)n); }

static void testContain() {
    int escapes = 0, goals = 0;
    for (int run = 0; run < 40; run++) {
        Game g;
        newMatch(g, (uint8_t)(run & 1));
        g.frozen = 0;
        g.puck.vx = (rnd(110) - 55) * 256;
        g.puck.vy = (rnd(110) - 55) * 256;
        Pad pads[2];
        for (int t = 0; t < 3000; t++) {
            for (int p = 0; p < 2; p++) {
                pads[p].ax = (int8_t)(rnd(3) * 127 - 127);
                pads[p].ay = (int8_t)(rnd(3) * 127 - 127);
                pads[p].lunge = rnd(30) == 0;
            }
            int8_t r = tick(g, pads);
            if (r >= 0) { goals += r < 2; serve(g, serveAfter(r), 0); }
            int32_t x = g.puck.x >> 8, y = g.puck.y >> 8;
            bool inSlot = x >= G0 && x <= G1 && y >= -PR && y <= L + PR;
            if (!inSlot && (x < PR - 1 || x > W - PR + 1 || y < PR - 1 || y > L - PR + 1)) {
                if (escapes < 5) printf("  escape run %d t %d at %d,%d\n", run, t, x, y);
                escapes++;
            }
            for (int p = 0; p < 2; p++) {
                int32_t mx = g.mallet[p].x >> 8, my = g.mallet[p].y >> 8;
                bool ok = mx >= MR && mx <= W - MR && (p ? (my >= L / 2 + MR && my <= L - MR) : (my >= MR && my <= L / 2 - MR));
                if (!ok) { if (escapes < 5) printf("  mallet %d out at %d,%d\n", p, mx, my); escapes++; }
            }
            CHECK(speed(g.puck) <= MAXP + 256, "puck over the top speed: %d", speed(g.puck));
        }
    }
    printf("contain: %d goals in 40 random runs\n", goals);
    CHECK(escapes == 0, "%d escapes", escapes);
}

// One whole match, both sides played by the AI. Returns the winner, -1 if it ran out of time.
static int playMatch(uint8_t s0, uint8_t s1, uint32_t seed, int *ticks, int *touches) {
    Game g;
    newMatch(g, 0);
    Brain b[2];
    brainInit(b[0], s0, 200, 150, seed);
    brainInit(b[1], s1, 200, 150, seed * 7 + 3);
    int wait = 0, smashes = 0;
    for (int t = 0; t < 60 * 60 * 6; t++) {
        if (wait) {
            if (--wait == 0) {
                if (g.score[0] >= TO_WIN || g.score[1] >= TO_WIN) { *ticks = t; *touches = g.hits[0] + g.hits[1]; return g.score[0] >= TO_WIN ? 0 : 1; }
            }
            continue;
        }
        Pad pads[2] = {think(b[0], g, 0), think(b[1], g, 1)};
        int8_t r = tick(g, pads);
        for (uint8_t i = 0; i < g.nev; i++) if (g.ev[i].type == E_MALLET && g.ev[i].speed > 20 * 256) smashes++;
        if (r >= 0) { serve(g, serveAfter(r)); wait = 30; }
    }
    *ticks = -1;
    *touches = g.hits[0] + g.hits[1];
    printf("  stalled: %d smashes, %d touches, %d-%d puck %d,%d v %d,%d\n", smashes, g.hits[0] + g.hits[1], g.score[0], g.score[1], g.puck.x >> 8, g.puck.y >> 8, g.puck.vx, g.puck.vy);
    return -1;
}

static void testAiMatches() {
    int done = 0, longest = 0, total = 0, touch = 0;
    for (uint32_t s = 1; s <= 10; s++) {
        int t, h;
        int w = playMatch(205, 205, s, &t, &h);
        if (w >= 0) { done++; total += t; touch += h; if (t > longest) longest = t; }
    }
    printf("ai v ai: %d/10 finished, mean %d s, longest %d s, %d touches per match\n", done, done ? total / done / 60 : 0,
           longest / 60, done ? touch / done : 0);
    CHECK(done == 10, "only %d of 10 even matches finished in 6 minutes", done);
    CHECK(done == 0 || total / done > 60 * 20, "matches are too short (%d s): the AI is not defending", total / (done ? done : 1) / 60);
    int strong = 0;
    for (uint32_t s = 1; s <= 10; s++) {
        int t, h;
        if (playMatch(245, 80, s + 100, &t, &h) == 0) strong++;
    }
    printf("pro (245) v easy (80): %d/10\n", strong);
    CHECK(strong >= 8, "the strong AI won only %d of 10", strong);
}

static void testPredict() {
    // straight down: same x
    CHECK(predictX(300, 1000, 0, -10 * 256, 200) == 300, "straight");
    // a bank: from x=900 heading left and down steeply enough to fold once
    int32_t x = predictX(500, 1000, -20 * 256, -20 * 256, 200);
    // unfolded: 500 - 800 = -300 -> folds at PR=50: 50 + (50 - -300)... = 400
    CHECK(x >= PR && x <= W - PR, "folded inside the ice (%d)", x);
    CHECK(x == 400, "one bank off the left wall lands at 400 (got %d)", x);
}

// ------------------------------------------------------------------ simple policies v the rivals
//
// The design pass's check "simple play loses": a human driving the D-pad
// (digital stick, diagonals at 181/256) with one dumb rule, against each
// rival at each level. Prints win rates and goal difference.

static int8_t dig(int32_t v) { return v > 8 ? 127 : v < -8 ? -127 : 0; }

enum Policy { P_STILL, P_MASH, P_HOLDUP, P_GOALIE, P_CHASE, P_ATTENTIVE, P_SKILLED, P_CASUAL, P_COUNT };
static const char *const POLICY[P_COUNT] = {"still", "mash", "holdup", "goalie", "chase", "ai220", "skilled", "casual"};

// A human model: the AI's reading on what the rink looked like `delay`
// ticks ago (reaction time), driving a digital D-pad.
static const int DELAY_MAX = 24;
static Game past[DELAY_MAX];
static Pad humanModel(Brain &self, const Game &g, uint32_t t, int delay) {
    past[t % DELAY_MAX] = g;
    const Game &seen = past[(t + DELAY_MAX - (t < (uint32_t)delay ? t : delay)) % DELAY_MAX];
    Game view = seen;
    view.mallet[0] = g.mallet[0];       // you know where your own mallet is
    view.cool[0] = g.cool[0];
    Pad p = think(self, view, 0);
    p.ax = dig(p.ax * 2); p.ay = dig(p.ay * 2);
    if (p.ax && p.ay) { p.ax = (int8_t)(p.ax * 181 / 256); p.ay = (int8_t)(p.ay * 181 / 256); }
    return p;
}


static Pad policyPad(int pol, const Game &g, Brain &self, uint32_t t) {
    Pad p = {0, 0, false};
    // the simple policies see the puck with a human's reaction time too (12 ticks)
    past[t % DELAY_MAX] = g;
    const Game &seen = past[(t + DELAY_MAX - (t < 12u ? t : 12u)) % DELAY_MAX];
    const Body &m = g.mallet[0], &b = seen.puck;
    int32_t mx = m.x >> 8, my = m.y >> 8, px = b.x >> 8, py = b.y >> 8;
    switch (pol) {
    case P_STILL: break;
    case P_MASH: p.lunge = (t & 3) == 0; break;      // a press every 4 ticks
    case P_HOLDUP: p.ay = 127; p.lunge = (t & 3) == 0; break;
    case P_GOALIE: p.ax = dig(px - mx); p.ay = dig(150 - my); break;
    case P_CHASE: p.ax = dig(px - mx); p.ay = dig(py - 60 - my); p.lunge = (t & 3) == 0 && py < L / 2 + 100; break;
    case P_ATTENTIVE: return think(self, g, 0);
    case P_SKILLED: return humanModel(self, g, t, 12);
    case P_CASUAL: return humanModel(self, g, t, 18);
    }
    if (p.ax && p.ay) { p.ax = (int8_t)(p.ax * 181 / 256); p.ay = (int8_t)(p.ay * 181 / 256); }
    return p;
}

struct RivalDef { const char *name; uint8_t power, nerve, sk[3]; };
static const RivalDef RIVALS[6] = {
    {"VEX", 150, 70, {110, 165, 215}},   {"BLAZE", 240, 200, {80, 130, 185}}, {"BIRDIE", 120, 90, {80, 130, 185}},
    {"PIXEL", 200, 230, {150, 205, 245}}, {"NANA", 90, 40, {80, 130, 185}},   {"BRICK", 255, 160, {80, 130, 185}},
};

static bool assistOn = true;     // EASY's assists (`policy noassist` turns them off)

// One match, policy v rival; returns goals for - against; *won set.
static int policyMatch(int pol, const RivalDef &r, uint8_t level, uint32_t seed, bool *won, int *secs) {
    Game g;
    newMatch(g, 0);
    g.assist = level == 0 && assistOn;
    Brain b[2];
    brainInit(b[0], pol == P_CASUAL ? 150 : pol == P_SKILLED ? 250 : 220, 200, pol == P_CASUAL ? 60 : 160, seed * 13 + 5);
    brainInit(b[1], brainSkill(r.sk[level]), r.power, r.nerve, seed);
    int wait = 0;
    uint32_t t = 0;
    for (; t < 60 * 60 * 8; t++) {
        if (wait) { --wait; continue; }
        if (g.score[0] >= TO_WIN || g.score[1] >= TO_WIN) break;
        Pad pads[2] = {policyPad(pol, g, b[0], t), think(b[1], g, 1)};
        int8_t s = tick(g, pads);
        if (s >= 0) { serve(g, serveAfter(s)); wait = 30; }
    }
    *won = g.score[0] > g.score[1];
    *secs = (int)(t / 60);
    return g.score[0] - g.score[1];
}

static void testPolicies() {
    static const char *const LV[3] = {"EASY", "CLUB", "PRO"};
    for (int pol = 0; pol < P_COUNT; pol++) {
        for (uint8_t lv = 0; lv < 3; lv++) {
            printf("%-7s %-4s", POLICY[pol], LV[lv]);
            for (int r = 0; r < 6; r++) {
                int wins = 0, diff = 0, secs = 0;
                for (uint32_t s = 1; s <= 20; s++) {
                    bool w; int sec;
                    diff += policyMatch(pol, RIVALS[r], lv, s * 31 + r, &w, &sec);
                    wins += w; secs += sec;
                }
                printf("  %s %2d/20 %+4d %3ds", RIVALS[r].name, wins, diff, secs / 20);
            }
            printf("\n");
        }
    }
}

// The design pass's checks, kept: simple play loses to the CLUB rivals, a
// good player (12 ticks' reaction) beats EASY and CLUB and takes games off PRO.
// EASY runs with its assists on, as the game plays it.
static void testLadder() {
    struct Want { int pol; uint8_t lv; int lo, hi; const char *what; };
    static const Want WANT[] = {
        {P_MASH, 1, 0, 30, "mashing the lunge"},     {P_HOLDUP, 1, 0, 30, "holding up and mashing"},
        {P_CHASE, 1, 0, 45, "chasing the puck and mashing"}, {P_STILL, 0, 0, 25, "standing still v EASY"}, {P_STILL, 1, 0, 15, "standing still v CLUB"},
        {P_SKILLED, 0, 75, 100, "a good player v EASY"}, {P_SKILLED, 1, 60, 100, "a good player v CLUB"},
        {P_SKILLED, 2, 20, 75, "a good player v PRO"},
        // the sizzle pass: EASY's assists (Game::assist) let a first-timer
        // win more often than not, and simple play still loses there
        {P_CASUAL, 0, 52, 100, "a casual player v EASY"},  {P_MASH, 0, 0, 30, "mashing the lunge v EASY"},
        {P_GOALIE, 0, 0, 50, "a goalie v EASY"},           {P_CHASE, 0, 0, 50, "chasing and mashing v EASY"},
    };
    for (const Want &w : WANT) {
        int wins = 0, n = 0;
        for (int r = 0; r < 6; r++)
            for (uint32_t s = 1; s <= 6; s++, n++) {
                bool won; int sec;
                policyMatch(w.pol, RIVALS[r], w.lv, s * 31 + r, &won, &sec);
                wins += won;
            }
        int pct = wins * 100 / n;
        printf("ladder: %-30s %3d%%\n", w.what, pct);
        CHECK(pct >= w.lo && pct <= w.hi, "%s wins %d%% (want %d..%d)", w.what, pct, w.lo, w.hi);
    }
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : nullptr;
    if (argc > 2 && !strcmp(argv[2], "noassist")) assistOn = false;
    struct T { const char *name; void (*fn)(); } tests[] = {
        {"wall", testWall}, {"goal", testGoal}, {"transfer", testTransfer}, {"contain", testContain},
        {"predict", testPredict}, {"clock", testClock}, {"ai", testAiMatches}, {"ladder", testLadder}, {"policy", testPolicies},
    };
    for (auto &t : tests) {
        if (only ? !strstr(t.name, only) : t.fn == testPolicies) continue;     // the policy table only on request
        t.fn();
    }
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("all passed\n");
    return 0;
}
