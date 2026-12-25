// BLSkee host tests: the power curve reaches every ring, soft balls roll
// back, the regions score right, every ball ends, a game runs 9 balls a
// side, and the AI scores like its skill says.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Skee.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int runBall(skee::Game &g, uint8_t *allEv = nullptr) {
    int t = 0;
    uint8_t all = 0;
    while (g.state != skee::DONE && t < 3000) { all |= skee::tick(g); t++; }
    if (allEv) *allEv = all;
    return t;
}

static void testPowerCurve() {
    int32_t prev = -1, firstOk = -1, lastOk = -1;
    bool mono = true;
    printf("power -> landing y:");
    for (int p = 0; p <= 255; p += 15) {
        int32_t lx, ly;
        bool ok = skee::predict(0, skee::STRAIGHT, (uint8_t)p, 0, &lx, &ly);
        printf(" %d:%d", p, (int)ly);
        if (ok) {
            if (firstOk < 0) firstOk = p;
            lastOk = p;
            if (ly < prev && prev < skee::BACK_Y - 150) mono = false;
            prev = ly;
        }
    }
    printf("\n");
    CHECK(firstOk > 0, "power 0 should not clear the hump");
    CHECK(firstOk < 90, "the hump needs too much power (%d)", (int)firstOk);
    CHECK(mono, "landing distance should grow with power");
    // every ring is in reach with straight shots
    bool seen[6] = {};
    for (int p = 0; p <= 255; p++) {
        int32_t lx, ly;
        if (!skee::predict(0, skee::STRAIGHT, (uint8_t)p, 0, &lx, &ly)) continue;
        int16_t v = skee::region(lx, ly);
        if (v == 10) seen[0] = true;
        if (v == 20) seen[1] = true;
        if (v == 30) seen[2] = true;
        if (v == 40) seen[3] = true;
        if (v == 50) seen[4] = true;
    }
    for (int i = 0; i < 5; i++) CHECK(seen[i], "no straight power lands in the %d ring", (i + 1) * 10);
    // too hard hits the net and drops into the 10s: full power is no shortcut
    for (int p = 215; p <= 255; p++) {
        skee::Game g;
        skee::newGame(g, 1, 3);
        skee::beginShot(g, 0, skee::STRAIGHT, (uint8_t)p, 0);
        runBall(g);
        CHECK(g.value == 10, "power %d off the net scored %d", p, g.value);
    }
    (void)lastOk;
}

static void testRegions() {
    CHECK(skee::region(0, skee::RING_Y) == 40, "the cup is 40");
    CHECK(skee::region(0, skee::RING_Y - 120) == 30, "30 ring");
    CHECK(skee::region(170, skee::RING_Y) == 20, "20 ring");
    CHECK(skee::region(0, skee::HOLE_Y) == 50, "the 50 hole");
    CHECK(skee::region(0, skee::HOLE_Y + skee::FIFTY_R + 20) == 10, "past the 50 is 10");
    CHECK(skee::region(0, skee::BOARD_Y + 20) == 10, "front of the board is 10");
    CHECK(skee::region(skee::HOLE_X, skee::HOLE_Y) == 100, "right 100");
    CHECK(skee::region(-skee::HOLE_X, skee::HOLE_Y) == 100, "left 100");
    CHECK(skee::region(0, 1000) == 0, "the lane scores nothing");
    int32_t cx, cy;
    CHECK(skee::onRim(0, skee::RING_Y + skee::RINGS[0], &cx, &cy), "40 lip is a rim");
    CHECK(skee::onRim(0, skee::HOLE_Y - skee::FIFTY_R, &cx, &cy) && cy == skee::HOLE_Y, "50 lip is a rim");
    CHECK(!skee::onRim(0, skee::RING_Y, &cx, &cy), "the cup is not a rim");
}

static void testEveryBallEnds() {
    uint32_t s = 99;
    int rattles = 0, scored = 0, gutters = 0, maxT = 0;
    for (int i = 0; i < 400; i++) {
        s = s * 1103515245u + 12345u;
        skee::Game g;
        skee::newGame(g, 1, s);
        int32_t x = (int32_t)((s >> 8) % 500) - 250;
        uint16_t hd = (uint16_t)(skee::STRAIGHT + (int32_t)((s >> 4) % 2801) - 1400);
        uint8_t pw = (uint8_t)(s >> 20);
        int8_t e = (int8_t)((int32_t)((s >> 12) % 7) - 3);
        skee::beginShot(g, x, hd, pw, e);
        uint8_t ev;
        int t = runBall(g, &ev);
        if (t > maxT) maxT = t;
        CHECK(g.state == skee::DONE, "ball %d never finished (%d ticks)", i, t);
        CHECK(g.value >= 0 && g.value <= 100, "ball %d value %d", i, g.value);
        if (ev & skee::EV_RIM) rattles++;
        if (g.value > 0) scored++; else gutters++;
    }
    printf("400 random balls: %d scored, %d gutter, %d rattled, longest %d ticks\n", scored, gutters, rattles, maxT);
    CHECK(maxT < 60 * 12, "a ball took %d ticks", maxT);
    CHECK(rattles > 20, "rim rattles should happen (%d)", rattles);
}

static void testGameFlow() {
    skee::Game g;
    skee::newGame(g, 2, 5);
    int balls = 0;
    uint8_t seq[18];
    while (!skee::over(g) && balls < 30) {
        seq[balls < 18 ? balls : 17] = g.turn;
        skee::beginShot(g, 0, skee::STRAIGHT, 150, 0);
        runBall(g);
        skee::finishBall(g);
        balls++;
    }
    CHECK(balls == 18, "two players throw 18 balls (%d)", balls);
    for (int i = 0; i < 18; i++) CHECK(seq[i] == (i & 1), "ball %d should be player %d's", i, i & 1);
    CHECK(skee::ballsLeft(g, 0) == 0 && skee::ballsLeft(g, 1) == 0, "no balls left");
    skee::newGame(g, 1, 5);
    balls = 0;
    while (!skee::over(g) && balls < 30) { skee::beginShot(g, 0, skee::STRAIGHT, 150, 0); runBall(g); skee::finishBall(g); balls++; }
    CHECK(balls == 9, "solo throws 9 balls (%d)", balls);
}

static int aiGame(uint8_t skill, uint8_t nerve, uint32_t seed, int *hundreds) {
    skee::Game g;
    skee::newGame(g, 1, seed);
    for (int b = 0; b < skee::BALLS; b++) {
        skee::Plan p = skee::plan(g, skill, nerve, seed * 31 + b);
        skee::beginShot(g, p.x, p.heading, p.power, p.english);
        runBall(g);
        skee::finishBall(g);
    }
    *hundreds += g.hundreds[0];
    return g.score[0];
}

static void testAI() {
    int lo = 0, hi = 0, h1 = 0, h2 = 0;
    for (uint32_t s = 1; s <= 20; s++) { lo += aiGame(110, 40, s, &h1); hi += aiGame(245, 40, s, &h2); }
    int h3 = 0, bold = 0;
    for (uint32_t s = 1; s <= 20; s++) bold += aiGame(245, 240, s, &h3);
    printf("AI average game: skill 110 %d, skill 245 %d, skill 245 bold %d (%d hundreds)\n", lo / 20, hi / 20, bold / 20, h3);
    CHECK(hi > lo, "skill should score more");
    CHECK(hi / 20 >= 300, "a pro should average 300+ (%d)", hi / 20);
    CHECK(h3 > 0, "a bold pro should hit some 100s");
    // the AI's plan is a function of its seed
    skee::Game g;
    skee::newGame(g, 1, 3);
    skee::Plan a = skee::plan(g, 200, 100, 77), b = skee::plan(g, 200, 100, 77);
    CHECK(a.power == b.power && a.heading == b.heading && a.x == b.x, "plan not deterministic");
    // the levels are a ladder for a far-from-home rival (cast skill 80/130/185)
    // and for the home rival (150/205/245)
    static const uint8_t CAST[2][3] = {{80, 130, 185}, {150, 205, 245}};
    for (int c = 0; c < 2; c++) {
        int avg[3];
        for (int lv = 0; lv < 3; lv++) {
            int t = 0, h = 0;
            for (uint32_t s = 1; s <= 40; s++) t += aiGame(skee::levelSkill(CAST[c][lv], (uint8_t)lv), 160, s * 13, &h);
            avg[lv] = t / 40;
        }
        printf("ladder %s: EASY %d, CLUB %d, PRO %d\n", c ? "home" : "far", avg[0], avg[1], avg[2]);
        CHECK(avg[0] + 30 < avg[1] && avg[1] + 30 < avg[2], "levels too close");
        CHECK(avg[2] > 360, "PRO should beat a steady 40 every ball (%d)", avg[2]);
        CHECK(avg[0] < 310, "EASY should be beatable (%d)", avg[0]);
    }
}

// Not part of the run: `test_skee probe` prints the shots at a 100 hole.
static void probe() {
    for (int x0 = 80; x0 <= 160; x0 += 40) {
        uint16_t hd = fix::atan2(skee::HOLE_Y - skee::START_Y, skee::HOLE_X - x0);
        for (int p = 170; p <= 230; p += 4) {
            int32_t lx, ly;
            skee::predict(x0, hd, (uint8_t)p, 0, &lx, &ly);
            printf("x0 %d hd %u p %d -> %d,%d = %d\n", x0, hd, p, (int)lx, (int)ly, skee::region(lx, ly));
        }
    }
}

// A human model: a perfect line to `tx,ty` from (x0), released up to `err`
// meter ticks off the right moment.
static int humanBall(int32_t x0, int32_t tx, int32_t ty, int err, uint32_t &s) {
    uint16_t hd = fix::atan2(ty - skee::START_Y, tx - x0);
    int32_t lo = 0, hi = 255;
    for (int it = 0; it < 9; it++) {
        int32_t mid = (lo + hi) / 2, lx, ly;
        skee::predict(x0, hd, (uint8_t)mid, 0, &lx, &ly);
        if (ly < ty) lo = mid; else hi = mid;
    }
    int32_t pw = (lo + hi + 1) / 2;
    s = s * 1103515245u + 12345u;
    // off by up to `err` ticks either way, at any phase of the meter's steps
    int span = skee::METER_STEP * err + skee::METER_STEP / 2;
    int e = (int)((s >> 16) % (uint32_t)(2 * span + 1)) - span;
    pw = fix::clamp(pw + e, 0, 255);
    skee::Game g;
    skee::newGame(g, 1, s | 1);
    skee::beginShot(g, x0, hd, (uint8_t)pw, 0);
    runBall(g);
    return g.value;
}

// `test_skee policy`: simple policies and the AI ladder (not part of the run).
static void policy() {
    // fixed shots, every power
    int best = 0, bestP = 0;
    for (int p = 0; p <= 255; p++) {
        skee::Game g;
        skee::newGame(g, 1, 3);
        skee::beginShot(g, 0, skee::STRAIGHT, (uint8_t)p, 0);
        runBall(g);
        if (p % 15 == 0 || p == 255) printf("straight p%d=%d ", p, g.value);
        if (g.value > best) { best = g.value; bestP = p; }
    }
    printf("\nbest straight %d at %d\n", best, bestP);
    for (int err = 0; err <= 6; err++) {
        int t40 = 0, t50 = 0, t100 = 0;
        uint32_t s = 11;
        for (int i = 0; i < 900; i++) {
            t40 += humanBall(0, 0, skee::RING_Y, err, s);
            t50 += humanBall(0, 0, skee::HOLE_Y, err, s);
            t100 += humanBall(116, skee::HOLE_X, skee::HOLE_Y, err, s);
        }
        printf("human err +-%d ticks: aim 40 -> %d/game, aim 50 -> %d, aim 100 -> %d\n", err, t40 / 100, t50 / 100,
               t100 / 100);
    }
    // the cast at each level (the kit's Rivals: skill by distance from home, nerve)
    static const char *const NAME[6] = {"VEX", "BLAZE", "CHIP", "LIAM", "NANA", "CHAZ"};
    static const uint8_t RSK[6][3] = {{110, 165, 215}, {80, 130, 185}, {80, 130, 185},
                                      {150, 205, 245}, {80, 130, 185}, {80, 130, 185}};
    static const uint8_t RNV[6] = {70, 200, 90, 230, 40, 160};
    struct { const char *name; int32_t x0, tx, ty; int err; } HUM[4] = {
        {"novice 40 +-6", 0, 0, skee::RING_Y, 6}, {"safe 40 +-3", 0, 0, skee::RING_Y, 3},
        {"50s +-2", 0, 0, skee::HOLE_Y, 2}, {"100s +-1", 116, skee::HOLE_X, skee::HOLE_Y, 1}};
    for (int lv = 0; lv < 3; lv++) {
        printf("level %d:", lv);
        for (int r = 0; r < 6; r++) {
            printf(" %s", NAME[r]);
            for (int h = 0; h < 4; h++) {
                int wins = 0, n = 200, hh = 0;
                uint32_t s = 5 + h;
                for (int i = 0; i < n; i++) {
                    int me = 0;
                    for (int b = 0; b < skee::BALLS; b++) me += humanBall(HUM[h].x0, HUM[h].tx, HUM[h].ty, HUM[h].err, s);
                    int ai = aiGame(skee::levelSkill(RSK[r][lv], (uint8_t)lv), RNV[r], (uint32_t)(i * 7919 + 1), &hh);
                    wins += me > ai ? 2 : me == ai ? 1 : 0;
                }
                printf(" %d%%", wins * 100 / (2 * n));
            }
        }
        printf("\n");
    }
    for (int h = 0; h < 4; h++) printf("human %d = %s\n", h, HUM[h].name);
    static const uint8_t SK[] = {80, 110, 130, 150, 165, 185, 205, 215, 245};
    static const uint8_t NV[] = {40, 70, 90, 160, 200, 230};
    for (uint8_t si = 0; si < sizeof SK; si++) {
        printf("skill %3d:", SK[si]);
        for (uint8_t ni = 0; ni < sizeof NV; ni++) {
            int tot = 0, h = 0;
            for (uint32_t s = 1; s <= 60; s++) tot += aiGame(SK[si], NV[ni], s * 7919, &h);
            printf("  n%d %d", NV[ni], tot / 60);
        }
        printf("\n");
    }
}

static void testTickets() {
    CHECK(skee::tickets(0, 0) == 0, "no score no tickets");
    CHECK(skee::tickets(450, 1) > skee::tickets(450, 0), "a 100 pays a bonus");
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : nullptr;
    struct { const char *name; void (*fn)(); } tests[] = {
        {"power", testPowerCurve}, {"regions", testRegions}, {"ends", testEveryBallEnds},
        {"flow", testGameFlow}, {"ai", testAI}, {"tickets", testTickets},
    };
    if (only && !strcmp(only, "probe")) { probe(); return 0; }
    if (only && !strcmp(only, "policy")) { policy(); return 0; }
    for (auto &t : tests)
        if (!only || strstr(t.name, only)) t.fn();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
