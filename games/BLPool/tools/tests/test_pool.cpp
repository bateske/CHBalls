// BLPool host tests: the physics settles, breaks spread the rack, balls drop
// in pockets, a slow ball rolls straight, the rules hand out turns (9-ball's
// slop 9 is spotted, a lost 8 says how), the AI pots easy shots softly, and
// whole frames show the rivals' ladder and that smashing loses.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Pool.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int runShot(pool::Game &g, int maxTicks = 3000) {
    int t = 0;
    while (pool::rolling(g) && t < maxTicks) { pool::tick(g); t++; }
    return t;
}

static void testBreak() {
    int totalPotted = 0, maxTicks = 0;
    for (uint32_t seed = 1; seed <= 20; seed++) {
        pool::Game g;
        pool::newRack(g, pool::EIGHT, seed);
        pool::beginShot(g, fix::atan2(pool::H / 2 - pool::H / 2, 1), 24000, 0);
        int t = runShot(g);
        CHECK(!pool::rolling(g), "seed %u: balls still rolling after %d ticks", seed, t);
        if (t > maxTicks) maxTicks = t;
        // every ball stays on the cloth or went down
        for (uint8_t b = 0; b < pool::NBALLS; b++) {
            const phys::Ball &ball = g.balls[b];
            if (!(ball.flags & phys::ACTIVE)) continue;
            int32_t x = ball.x >> 8, y = ball.y >> 8;
            bool nearPocket = false;
            for (uint8_t k = 0; k < pool::NPOCKETS; k++) {
                int32_t dx = x - pool::POCKETS[k].x, dy = y - pool::POCKETS[k].y;
                if (dx * dx + dy * dy < 200 * 200) nearPocket = true;
            }
            CHECK(nearPocket || (x >= pool::R - 2 && x <= pool::W - pool::R + 2 && y >= pool::R - 2 && y <= pool::H - pool::R + 2),
                  "seed %u: ball %u off the cloth at %d,%d", seed, b, x, y);
        }
        // the rack spread: the balls are not all still touching
        int spread = 0;
        for (uint8_t b = 1; b < pool::NBALLS; b++)
            if (!pool::onTable(g, b) || fix::hypot((g.balls[b].x >> 8) - 1620, (g.balls[b].y >> 8) - 495) > 260) spread++;
        CHECK(spread >= 4, "seed %u: break left the rack together (%d moved up the table)", seed, spread);
        totalPotted += __builtin_popcount(g.log.potted & 0xFFFE);
    }
    printf("break: %d balls potted over 20 breaks, longest %d ticks\n", totalPotted, maxTicks);
    CHECK(maxTicks < 60 * 12, "a break took %d ticks (over 12 s)", maxTicks);
}

static void testStraightPot() {
    // a ball in front of a corner pocket, the cue ball behind it on the line
    pool::Game g;
    pool::newRack(g, pool::PRACTICE, 3);
    for (uint8_t b = 1; b < pool::NBALLS; b++) { g.balls[b].flags = 0; g.down |= 1u << b; }
    phys::place(g.balls[1], 300, 300, pool::R, 16);
    g.down &= ~(1u << 1);
    pool::placeCue(g, 700, 700);
    pool::beginShot(g, fix::atan2(-400, -400), 9000, 0);
    runShot(g);
    CHECK(g.log.potted & (1u << 1), "the 1 should drop in the bottom-left corner");
    CHECK(g.log.firstHit == 1, "first hit %u", g.log.firstHit);
}

static void testRules8() {
    pool::Game g;
    pool::newRack(g, pool::EIGHT, 5);
    g.breakShot = false;
    for (uint8_t b = 1; b < pool::NBALLS; b++) { g.balls[b].flags = 0; g.down |= 1u << b; }
    // a stripe in front of a pocket: potting it on an open table makes you stripes
    phys::place(g.balls[11], 300, 300, pool::R, 16); g.down &= ~(1u << 11);
    phys::place(g.balls[3], 1500, 700, pool::R, 16); g.down &= ~(1u << 3);
    phys::place(g.balls[8], 1700, 300, pool::R, 16); g.down &= ~(1u << 8);
    pool::placeCue(g, 700, 700);
    pool::beginShot(g, fix::atan2(-400, -400), 9000, 0);
    runShot(g);
    pool::Result r = pool::judge(g);
    CHECK(r == pool::R_AGAIN, "potting a stripe on an open table: again (got %d)", r);
    CHECK(g.group[0] == pool::STRIPES && g.group[1] == pool::SOLIDS, "groups %d %d", g.group[0], g.group[1]);
    // now hitting the 3 first is a foul
    pool::placeCue(g, 1100, 700);
    pool::beginShot(g, fix::atan2(0, 1), 6000, 0);
    runShot(g);
    r = pool::judge(g);
    CHECK(r == pool::R_FOUL && g.turn == 1 && g.ballInHand, "wrong group first: foul (got %d)", r);
}

static void testAI() {
    // the AI pots a simple shot most of the time at full skill
    int potted = 0;
    for (uint32_t seed = 1; seed <= 20; seed++) {
        pool::Game g;
        pool::newRack(g, pool::PRACTICE, seed);
        g.breakShot = false;
        for (uint8_t b = 1; b < pool::NBALLS; b++) { g.balls[b].flags = 0; g.down |= 1u << b; }
        int32_t ox = 400 + (seed * 53) % 1100, oy = 250 + (seed * 37) % 500;
        phys::place(g.balls[5], ox, oy, pool::R, 16); g.down &= ~(1u << 5);
        pool::placeCue(g, 990, 495 + (seed % 3) * 40 - 40);
        pool::Plan p = pool::plan(g, 255, seed * 77);
        CHECK(p.speed < 12000, "seed %u: the AI blasts an easy pot (speed %d)", seed, p.speed);
        pool::beginShot(g, p.angle, p.speed, p.follow);
        runShot(g);
        if (g.log.potted & (1u << 5)) potted++;
    }
    printf("AI at full skill: %d / 20 easy pots\n", potted);
    CHECK(potted >= 12, "the AI potted only %d of 20", potted);
}

static void testRolling() {
    // a rolling ball turns: after rolling 2 pi r its orientation is back near the start
    pool::Game g;
    pool::newRack(g, pool::PRACTICE, 1);
    for (uint8_t b = 1; b < pool::NBALLS; b++) g.balls[b].flags = 0;
    pool::placeCue(g, 200, 495);
    g.balls[0].rot.identity();
    phys::shoot(g.balls[0], 0, 2000);
    int16_t z0 = g.balls[0].rot.m[2][2];
    int quarter = 0;
    for (int t = 0; t < 200 && pool::rolling(g); t++) {
        pool::tick(g);
        if (g.balls[0].rot.m[2][2] < 0) quarter = 1;
    }
    CHECK(quarter, "the ball never turned over (m22 started %d)", z0);
    const fix::M3 &m = g.balls[0].rot;
    // rows stay unit length
    for (int i = 0; i < 3; i++) {
        int32_t l = (m.m[i][0] * m.m[i][0] + m.m[i][1] * m.m[i][1] + m.m[i][2] * m.m[i][2]) >> 14;
        CHECK(l > 15800 && l < 16900, "row %d length^2 %d", i, l);
    }
}


static void testStraightRoll() {
    // a slow ball nearly along the table keeps its line (the cloth rounds; the
    // kit's own slowing truncated the small component and bent it to the axis)
    pool::Game g;
    pool::newRack(g, pool::PRACTICE, 1);
    for (uint8_t b = 1; b < pool::NBALLS; b++) { g.balls[b].flags = 0; g.down |= 1u << b; }
    pool::placeCue(g, 200, 300);
    uint16_t a = 700;                               // about 3.8 degrees
    pool::beginShot(g, a, 3000, 0);
    runShot(g);
    int32_t dx = (g.balls[0].x >> 8) - 200, dy = (g.balls[0].y >> 8) - 300;
    int err = (int16_t)(uint16_t)(pool::aimAt(dx, dy) - a);
    printf("slow roll: %d mm, off line by %d units\n", dx, err);
    CHECK(err > -90 && err < 90, "a slow ball drifted %d units off its line (truncating: about 500)", err);
}

static void testNineRules() {
    pool::Game g;
    pool::newRack(g, pool::NINE, 2);
    g.breakShot = false;
    auto shot = [&](uint8_t first, uint16_t potted, uint8_t nineBy) {
        g.log.firstHit = first; g.log.potted = potted; g.log.nineBy = nineBy; g.log.scratch = false;
        g.log.npotted = 0; g.log.banked = 0;
        g.down |= potted;
        for (uint8_t b = 0; b < pool::NBALLS; b++) if (potted >> b & 1) g.balls[b].flags = 0;
        g.turn = 0;
        return pool::judge(g);
    };
    // the 1 hit first, the 9 knocked in by the 4: a slop, spotted, the turn passes
    pool::Result r = shot(1, 1u << 9, 4);
    CHECK(r == pool::R_SPOT && g.turn == 1 && pool::onTable(g, 9), "slop 9: got %d, turn %d", r, g.turn);
    // the 1 sent into the 9: a combination wins
    r = shot(1, 1u << 9, 1);
    CHECK(r == pool::R_WIN, "combination on the 9: got %d", r);
    // a ball potted after hitting the lowest: shoot again
    pool::newRack(g, pool::NINE, 2);
    g.breakShot = false;
    r = shot(1, 1u << 5, 0xFF);
    CHECK(r == pool::R_AGAIN && g.turn == 0, "legal pot: got %d", r);
    // hitting the 3 first: a foul, ball in hand
    r = shot(3, 0, 0xFF);
    CHECK(r == pool::R_FOUL && g.ballInHand, "wrong ball first: got %d", r);
}

static void testLostEight() {
    pool::Game g;
    pool::newRack(g, pool::EIGHT, 4);
    g.breakShot = false;
    g.group[0] = pool::SOLIDS; g.group[1] = pool::STRIPES;
    g.log.firstHit = 2; g.log.potted = 1u << 8; g.log.scratch = false; g.log.npotted = 0;
    g.down |= 1u << 8; g.balls[8].flags = 0;
    pool::Result r = pool::judge(g);
    CHECK(r == pool::R_LOSE && g.lost == pool::LOST_EARLY, "the 8 early: got %d, lost %d", r, g.lost);
}

// Whole frames between two players: AI at a skill, or max power at the
// nearest legal ball (skill 0). Returns frames won by the first.
static int frames(int mode, int skillA, int skillB, int n) {
    int won = 0;
    for (int i = 0; i < n; i++) {
        pool::Game g;
        pool::newRack(g, (uint8_t)mode, 500 + i);
        uint32_t s = 77 + i;
        bool aFirst = !(i & 1);
        for (int k = 0; k < 250; k++) {
            int sk = (g.turn == 0) == aFirst ? skillA : skillB;
            s = s * 1103515245u + 12345u;
            uint16_t ang; int32_t sp; int16_t f = 0;
            if (sk) {
                if (g.ballInHand) pool::placeBest(g, s);
                pool::Plan p = pool::plan(g, (uint8_t)sk, s);
                ang = p.angle; sp = p.speed; f = p.follow;
            } else {
                int32_t cx = g.balls[0].x >> 8, cy = g.balls[0].y >> 8, bd = 0x7FFFFFFF;
                ang = 0;
                for (uint8_t b = 1; b < pool::NBALLS; b++) {
                    if (!pool::legalTarget(g, b)) continue;
                    int32_t dx = (g.balls[b].x >> 8) - cx, dy = (g.balls[b].y >> 8) - cy, d = fix::hypot(dx, dy);
                    if (d < bd) { bd = d; ang = pool::aimAt(dx, dy); }
                }
                sp = 24800;
            }
            uint8_t shooter = g.turn;
            pool::beginShot(g, ang, sp, f);
            runShot(g);
            pool::Result r = pool::judge(g);
            if (r == pool::R_WIN || r == pool::R_LOSE) {
                uint8_t w = r == pool::R_WIN ? shooter : (uint8_t)(1 - shooter);
                if ((w == 0) == aFirst) won++;
                break;
            }
        }
    }
    return won;
}

static void testLadder() {
    const int N = 24;
    int proEasy = frames(pool::EIGHT, 245, 80, N);
    int smashClub = frames(pool::EIGHT, 0, 205, N);
    int smashEasy = frames(pool::EIGHT, 0, 150, N);
    printf("8-ball frames of %d: PRO beats the weakest %d, smashing beats CLUB VEX %d, EASY VEX %d\n", N, proEasy,
           smashClub, smashEasy);
    CHECK(proEasy >= N * 2 / 3, "the ladder is flat: PRO won %d of %d against the weakest", proEasy, N);
    CHECK(smashClub <= N / 4, "max power at the nearest ball won %d of %d against CLUB VEX", smashClub, N);
    CHECK(smashEasy <= N / 3, "max power at the nearest ball won %d of %d against EASY VEX", smashEasy, N);
}

// EASY's assist (Screens.cpp): the player's cue starts lined up on the
// easiest pot (plan at skill 255, no position play) and the power bar marks
// the power that sends it. Positions from real frames; the shot is the
// player's first press, against the old start (the nearest ball's centre).
static int32_t speedOf(int pw) { return 1800 + (int32_t)pw * pw * 23 / 65; }
static int powerFor(int32_t speed) {
    int32_t p = (int32_t)fix::isqrt((uint32_t)fix::clamp(speed - 1800, 0, 23000) * 65 / 23);
    return fix::clamp(p, 20, 255);
}
static bool pots(const pool::Game &from, uint16_t ang, int pw) {
    pool::Game g = from;
    g.world.balls = g.balls;                // the copy simulates its own balls
    pool::beginShot(g, ang, speedOf(pw), 0);
    runShot(g);
    return pool::judge(g) == pool::R_AGAIN;
}
static void testEasyAssist() {
    int n = 0, centre = 0, lined = 0, marked = 0;
    for (uint32_t i = 0; i < 120; i++) {
        pool::Game g;
        pool::newRack(g, pool::EIGHT, 900 + i);
        bool over = false;
        for (uint32_t k = 0; k <= i % 9 && !over; k++) {
            if (g.ballInHand) pool::placeBest(g, i + k);
            pool::Plan p = pool::plan(g, 150, i * 31 + k);
            pool::beginShot(g, p.angle, p.speed, p.follow);
            runShot(g);
            pool::Result r = pool::judge(g);
            over = r == pool::R_WIN || r == pool::R_LOSE;
        }
        if (over) continue;
        if (g.ballInHand) pool::placeBest(g, i);
        int32_t cx = g.balls[0].x >> 8, cy = g.balls[0].y >> 8, bd = 0x7FFFFFFF;
        uint16_t near = 0;
        for (uint8_t b = 1; b < pool::NBALLS; b++) {
            if (!pool::legalTarget(g, b)) continue;
            int32_t dx = (g.balls[b].x >> 8) - cx, dy = (g.balls[b].y >> 8) - cy, d = fix::hypot(dx, dy);
            if (d < bd) { bd = d; near = pool::aimAt(dx, dy); }
        }
        pool::Plan e = pool::plan(g, 255, i, 128, false);
        uint16_t easy = e.score > -32000 ? e.angle : near;
        n++;
        // "any hold": a soft, a medium and a firm press, averaged
        for (int pw = 96; pw <= 224; pw += 64) { centre += pots(g, near, pw); lined += pots(g, easy, pw); }
        marked += pots(g, easy, e.score > -32000 ? powerFor(e.speed) : 160);
    }
    printf("EASY assist, %d positions: pots on the first press: nearest ball's centre %d%%, lined up %d%%, "
           "lined up at the mark %d%%\n", n, centre * 100 / (3 * n), lined * 100 / (3 * n), marked * 100 / n);
    CHECK(lined > centre * 3 / 2, "the lined-up aim pots no more than the old start (%d vs %d)", lined, centre);
    CHECK(marked * 3 >= lined, "the power mark does worse than any hold (%d of %d vs %d of %d)", marked, n, lined, 3 * n);
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : nullptr;
    struct { const char *name; void (*fn)(); } tests[] = {
        {"break", testBreak}, {"straight", testStraightPot}, {"rules8", testRules8}, {"ai", testAI},
        {"rolling", testRolling}, {"roll-line", testStraightRoll}, {"nine", testNineRules}, {"lost8", testLostEight},
        {"ladder", testLadder}, {"easy", testEasyAssist},
    };
    for (auto &t : tests)
        if (!only || strstr(t.name, only)) t.fn();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
