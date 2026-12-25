// BLMiniGolf host tests: every hole loads and can be reached, putts settle,
// the cup takes slow balls and refuses fast ones, water costs a stroke and
// sends the ball back, ramps pull, and the AI gets round the course.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Golf.h"

using namespace golf;
using fix::iabs;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int runShot(Game &g, int maxTicks = 3000) {
    int t = 0;
    while (rolling(g) && t < maxTicks) { tick(g); t++; }
    return t;
}

static Game g;
static Search srch;

static void testHoles() {
    for (uint8_t h = 0; h < NHOLES; h++) {
        loadHole(h);
        CHECK(hole.nsegs < MAXSEG, "hole %u: %u segments", h + 1, hole.nsegs);
        uint8_t tt = tileAt(hole.teeX, hole.teeY), ct = tileAt(hole.cupX, hole.cupY);
        CHECK(tt != VOID && tt != WATER, "hole %u: tee on tile %u", h + 1, tt);
        CHECK(ct != VOID && ct != WATER, "hole %u: cup on tile %u", h + 1, ct);
        uint8_t f = hole.field[hole.teeY >> 8][hole.teeX >> 8];
        bool tunnel = false;
        for (uint8_t i = 0; i < hole.nobs; i++) tunnel |= hole.obs[i].type == OB_TUNNEL;
        CHECK(f != 255 || tunnel, "hole %u: no way from the tee to the cup", h + 1);
        CHECK(hole.par >= 2 && hole.par <= 5, "hole %u: par %u", h + 1, hole.par);
        printf("hole %2u %-14s %2ux%-2u par %u segs %2u field %3u\n", h + 1, NAMES[h], hole.w, hole.h, hole.par,
               hole.nsegs, f);
    }
}

static void testSettle() {
    // hard putts in sixteen directions from the tee stop, inside the walls
    int longest = 0;
    for (uint8_t h = 0; h < NHOLES; h++) {
        for (uint16_t a = 0; a < 16; a++) {
            newRound(g, 1, h, 1);
            putt(g, (uint16_t)(a * 4096 + 1000), 255);
            int t = runShot(g);
            if (t > longest) longest = t;
            CHECK(!rolling(g), "hole %u dir %u: still rolling after %d ticks", h + 1, a, t);
            const phys::Ball &b = g.balls[0];
            if (b.flags & phys::ACTIVE) {
                uint8_t tt = tileAt(b.x >> 8, b.y >> 8);
                CHECK(tt != VOID, "hole %u dir %u: ball in the void at %d,%d", h + 1, a, (int)(b.x >> 8), (int)(b.y >> 8));
            }
        }
    }
    printf("settle: longest putt %d ticks\n", longest);
}

static void testCup() {
    // straight at the cup from 3 tiles: soft drops, a little harder drops, very hard does not
    loadHole(0);
    int dropped[4] = {0}, tried[4] = {0};
    static const uint8_t PW[4] = {27, 50, 120, 255};
    for (uint8_t k = 0; k < 4; k++) {
        newRound(g, 1, 0, 1);
        prepareTurn(g);
        // tee is 6 tiles below the cup on hole 1; the post is in the way, so start beside the cup
        phys::place(g.balls[0], hole.cupX, hole.cupY - 2 * T, R, 4);
        putt(g, 16384, PW[k]);
        runShot(g);
        tried[k]++;
        if (g.pl[0].holed && !(g.shotEv & (EV_HOP | EV_LIPOUT))) dropped[k]++;
        if (k == 3) CHECK(g.shotEv & EV_HOP, "a full-power putt should hop the cup");
    }
    printf("cup: power 27 %s, 50 %s, 120 %s, 255 %s\n", dropped[0] ? "in" : "out", dropped[1] ? "in" : "out",
           dropped[2] ? "in" : "out", dropped[3] ? "in" : "out");
    CHECK(dropped[0], "a firm putt straight at the cup should drop");
    CHECK(!dropped[3], "a full-power putt should not drop first time");
}

static void testWater() {
    // hole 5: water across the green; a putt into it costs a stroke and comes back
    uint8_t h = 4;
    newRound(g, 1, h, 1);
    prepareTurn(g);
    int32_t x0 = g.balls[0].x >> 8, y0 = g.balls[0].y >> 8;
    phys::place(g.balls[0], 1 * T + T / 2, y0, R, 4);
    x0 = g.balls[0].x >> 8;
    putt(g, 16384, 120);
    runShot(g);
    CHECK(g.pl[0].splash, "the ball should have gone in the water");
    Outcome o = endShot(g);
    CHECK(o == O_SPLASH, "outcome %d", o);
    CHECK(g.pl[0].strokes == 2, "strokes %u after a splash", g.pl[0].strokes);
    CHECK(iabs((g.balls[0].x >> 8) - x0) < 4 && iabs((g.balls[0].y >> 8) - y0) < 4, "ball back at %d,%d",
          (int)(g.balls[0].x >> 8), (int)(g.balls[0].y >> 8));
}

static void testRamp() {
    // hole 3: a soft putt up the ramp rolls back down
    newRound(g, 1, 2, 1);
    prepareTurn(g);
    phys::place(g.balls[0], T, 4 * T + T / 2, R, 4);
    int32_t y0 = g.balls[0].y >> 8;
    putt(g, 16384, 45);
    int maxY = 0;
    for (int t = 0; t < 3000 && rolling(g); t++) {
        tick(g);
        if ((g.balls[0].y >> 8) > maxY) maxY = g.balls[0].y >> 8;
    }
    CHECK(maxY > 6 * T, "the putt should reach the ramp (max y %d)", maxY);
    CHECK((g.balls[0].y >> 8) < 6 * T, "a weak putt should roll back off the ramp (y %d)", (int)(g.balls[0].y >> 8));
    (void)y0;
}

static int playHoleAI(uint8_t h, uint8_t skill, uint8_t np) {
    newRound(g, np, h, 1);
    int guard = 0;
    while (!holeOver(g) && guard++ < 30) {
        prepareTurn(g);
        aiBegin(srch, g, skill, g.clock, 1234u + guard * 77u);
        while (!aiStep(srch, g, 5000)) {}
        Plan p = aiResult(srch);
        putt(g, p.angle, p.power);
        runShot(g);
        endShot(g);
    }
    return g.pl[0].card[0];
}

static void testAI() {
    int total = 0, par = 0, aces = 0;
    for (uint8_t h = 0; h < NHOLES; h++) {
        int s = playHoleAI(h, 245, 1);
        total += s; par += parOf(h);
        if (s == 1) aces++;
        printf("AI hole %2u: %d (par %u)\n", h + 1, s, parOf(h));
        CHECK(s >= 1 && s <= MAXSTROKES + 1, "hole %u: score %d", h + 1, s);
    }
    printf("AI round at PRO: %d (par %d), %d holes in one\n", total, par, aces);
    static const uint8_t SK[3] = {110, 165, 205};
    for (uint8_t k = 0; k < 3; k++) {
        int t = 0;
        for (uint8_t h = 0; h < NHOLES; h++) t += playHoleAI(h, SK[k], 1);
        printf("AI round at skill %u: %d\n", SK[k], t);
    }
    CHECK(total <= par + NHOLES, "the AI took %d over a par of %d", total, par);
    // two players alternate and both finish
    for (uint8_t h = 0; h < NHOLES; h++) {
        playHoleAI(h, 180, 2);
        CHECK(holeOver(g), "hole %u: two players did not finish", h + 1);
        CHECK(g.pl[1].card[0] >= 1, "hole %u: player 2 has no score", h + 1);
    }
}

static void testRolling() {
    newRound(g, 1, 0, 1);
    prepareTurn(g);
    g.balls[0].rot.identity();
    putt(g, 16384, 40);
    bool turned = false;
    for (int t = 0; t < 200 && rolling(g); t++) {
        tick(g);
        if (g.balls[0].rot.m[2][2] < 8000) turned = true;
    }
    CHECK(turned, "the ball should roll (orientation unchanged)");
}

// ------------------------------------------------------------------ balance study (test_golf stats)
// Not run by `chgame test`: tools/tests/build/test_golf.exe stats. Rounds of
// nine holes, solo, by the AI at each skill the rivals use and by simple
// policies (always full power; aim at the cup with the power the guide line
// shows, released within +-N of it), several seeds each.

static uint32_t rng = 1;
static int rnd(int n) { rng = rng * 1103515245u + 12345u; return (int)((rng >> 16) % (uint32_t)n); }

static int playHolePolicy(uint8_t h, int policy, int noise) {
    newRound(g, 1, h, 1);
    int guard = 0;
    while (!holeOver(g) && guard++ < 30) {
        prepareTurn(g);
        int32_t bx = g.balls[0].x >> 8, by = g.balls[0].y >> 8;
        uint16_t a = fix::atan2(hole.cupY - by, hole.cupX - bx);
        int pw = 255;
        if (policy == 1) {
            int32_t d = fix::hypot(hole.cupX - bx, hole.cupY - by) + 150;
            pw = (int)(d * 255 / DMAX) + (noise ? rnd(2 * noise + 1) - noise : 0);
            if (pw < 6) pw = 6;
            if (pw > 255) pw = 255;
        }
        putt(g, a, (uint8_t)pw);
        runShot(g);
        endShot(g);
    }
    return g.pl[0].card[0];
}

// The design pass's guarantees: simple play loses and the rival ladder is a ladder.
static void testBalance() {
    int full = 0, par = 0;
    for (uint8_t h = 0; h < NHOLES; h++) { full += playHolePolicy(h, 0, 0); par += parOf(h); }
    CHECK(full > par + 2 * NHOLES, "full power at the cup took %d (par %d)", full, par);
    CHECK(playHolePolicy(1, 0, 0) > 1, "full power at the cup aces the dogleg");
    // CHIP at home: EASY 150, CLUB 205, PRO 245, six rounds each
    static const uint8_t SK[3] = {150, 205, 245};
    int mean[3];
    for (uint8_t k = 0; k < 3; k++) {
        int t = 0;
        for (int r = 0; r < 6; r++)
            for (uint8_t h = 0; h < NHOLES; h++) {
                newRound(g, 1, h, 1);
                int guard = 0;
                while (!holeOver(g) && guard++ < 30) {
                    prepareTurn(g);
                    aiBegin(srch, g, SK[k], g.clock, 977u * r + 31u * h + guard * 7919u + 1);
                    while (!aiStep(srch, g, 5000)) {}
                    Plan p = aiResult(srch);
                    putt(g, p.angle, p.power);
                    runShot(g);
                    endShot(g);
                }
                t += g.pl[0].card[0];
            }
        mean[k] = t / 6;
    }
    printf("ladder: EASY %d, CLUB %d, PRO %d (par %d)\n", mean[0], mean[1], mean[2], par);
    CHECK(mean[0] >= mean[1] + 2 && mean[1] >= mean[2] + 2, "the ladder %d / %d / %d", mean[0], mean[1], mean[2]);
}

// Which putts from the tee hole in one: angle offsets from the cup x powers.
static void aceMap(uint8_t h) {
    printf("hole %u aces (rows: offset -800..800 by 100; cols: power 40..255 by 15)\n", h + 1);
    for (int da = -800; da <= 800; da += 100) {
        printf("%5d ", da);
        for (int pw = 40; pw <= 255; pw += 15) {
            newRound(g, 1, h, 1);
            prepareTurn(g);
            int32_t bx = g.balls[0].x >> 8, by = g.balls[0].y >> 8;
            putt(g, (uint16_t)(fix::atan2(hole.cupY - by, hole.cupX - bx) + da), (uint8_t)pw);
            runShot(g);
            printf("%c", g.pl[0].holed ? '#' : g.pl[0].splash ? '~' : '.');
        }
        printf("\n");
    }
}

static void stats() {
    for (uint8_t h = 0; h < NHOLES; h++) aceMap(h);
    static const uint8_t SK[9] = {80, 110, 130, 150, 165, 185, 205, 215, 245};
    int par = 0;
    for (uint8_t h = 0; h < NHOLES; h++) par += parOf(h);
    printf("par %d\n", par);
    for (uint8_t k = 0; k < 9; k++) {
        int sum = 0, lo = 99, hi = 0, holes[NHOLES] = {0};
        const int N = 24;
        for (int r = 0; r < N; r++) {
            int t = 0;
            for (uint8_t h = 0; h < NHOLES; h++) {
                newRound(g, 1, h, 1);
                int guard = 0;
                while (!holeOver(g) && guard++ < 30) {
                    prepareTurn(g);
                    aiBegin(srch, g, SK[k], g.clock, 977u * r + 31u * h + guard * 7919u + 1);
                    while (!aiStep(srch, g, 5000)) {}
                    Plan p = aiResult(srch);
                    putt(g, p.angle, p.power);
                    runShot(g);
                    endShot(g);
                }
                t += g.pl[0].card[0];
                holes[h] += g.pl[0].card[0];
            }
            sum += t; if (t < lo) lo = t; if (t > hi) hi = t;
        }
        printf("skill %3u: mean %5.1f  range %d..%d  per hole", SK[k], sum / (double)N, lo, hi);
        for (uint8_t h = 0; h < NHOLES; h++) printf(" %.1f", holes[h] / (double)N);
        printf("\n");
    }
    static const char *const PN[3] = {"full power at the cup", "guide, exact", "guide, +-8"};
    for (int pol = 0; pol < 3; pol++) {
        int sum = 0;
        const int N = pol == 2 ? 12 : 1;
        int holes[NHOLES] = {0};
        for (int r = 0; r < N; r++)
            for (uint8_t h = 0; h < NHOLES; h++) {
                int s = playHolePolicy(h, pol ? 1 : 0, pol == 2 ? 8 : 0);
                sum += s; holes[h] += s;
            }
        printf("%-22s: mean %5.1f  per hole", PN[pol], sum / (double)N);
        for (uint8_t h = 0; h < NHOLES; h++) printf(" %.1f", holes[h] / (double)N);
        printf("\n");
    }
}

// EASY's cup pull for the human (golf::assist): what it gives a sloppy putter,
// and that it does not turn "full power at the cup" into a winning policy.

// Putts on BUMPER ALLEY's open green, 300..800 mm east of the cup, aimed up
// to 16 degrees off and weighted 45% short to 15% long: how many drop (of 1014).
static int sloppyPutts() {
    int sunk = 0;
    for (int d = 300; d <= 800; d += 100)
        for (int da = -3000; da <= 3000; da += 500)
            for (int e = -45; e <= 15; e += 5) {
                newRound(g, 1, 5, 1);
                prepareTurn(g);
                phys::place(g.balls[0], hole.cupX + d, hole.cupY, R, 4);
                int pw = (d + 150) * 255 / DMAX * (100 + e) / 100;
                putt(g, (uint16_t)(32768 + da), (uint8_t)(pw > 255 ? 255 : pw));
                runShot(g);
                sunk += g.pl[0].holed;
            }
    return sunk;
}

static void assistStats() {
    static const uint8_t A[3] = {0, 16, 24};
    for (uint8_t k = 0; k < 3; k++) {
        assist = A[k];
        int aces = 0, cells = 0;
        for (uint8_t h = 0; h < NHOLES; h++)
            for (int da = -800; da <= 800; da += 100)
                for (int pw = 40; pw <= 255; pw += 15, cells++) {
                    newRound(g, 1, h, 1);
                    prepareTurn(g);
                    int32_t bx = g.balls[0].x >> 8, by = g.balls[0].y >> 8;
                    putt(g, (uint16_t)(fix::atan2(hole.cupY - by, hole.cupX - bx) + da), (uint8_t)pw);
                    runShot(g);
                    aces += g.pl[0].holed;
                }
        int full = 0;
        for (uint8_t h = 0; h < NHOLES; h++) full += playHolePolicy(h, 0, 0);
        printf("assist %2u: sloppy putts sunk %d/1014, aces from the tee %d/%d, full power at the cup %d\n", A[k],
               sloppyPutts(), aces, cells, full);
    }
    assist = 0;
}

static void testAssist() {
    assist = 16;
    int full = 0, par = 0;
    for (uint8_t h = 0; h < NHOLES; h++) { full += playHolePolicy(h, 0, 0); par += parOf(h); }
    CHECK(full > par + 2 * NHOLES, "EASY's pull: full power at the cup took %d (par %d)", full, par);
    CHECK(playHolePolicy(1, 0, 0) > 1, "EASY's pull: full power at the cup aces the dogleg");
    int with = sloppyPutts();
    assist = 0;
    int without = sloppyPutts();
    printf("EASY's pull: sloppy putts sunk %d -> %d of 1014\n", without, with);
    CHECK(with >= without + 100, "EASY's pull barely helps (%d vs %d)", with, without);
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "stats")) { stats(); assistStats(); return 0; }
    if (argc > 1 && !strcmp(argv[1], "assist")) { assistStats(); return 0; }
    testHoles();
    testSettle();
    testCup();
    testWater();
    testRamp();
    testRolling();
    testAI();
    testBalance();
    testAssist();
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("all passed\n");
    return 0;
}
