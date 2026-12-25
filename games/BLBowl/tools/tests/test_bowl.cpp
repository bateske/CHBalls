// BLBowl host tests: the scoring (strikes, spares, the last frame's bonus
// balls, the marks), the pin physics (a pocket hit strikes, a gutter ball
// knocks nothing, everything settles on the deck) and the AI (strikes and
// spares at its best, misses when it is poor).
//   chgame test        (builds with -DCHTEST, graphics-free)
// Analysis modes (tools/tests/build/test_bowl.exe MODE ...), from the design
// pass (DESIGN.md):
//   map / rates / solve X P HOOK TX    pins left by entry; the AI's rates
//   policies           the rivals' mean games; the default line never changed
//   carry HOOK P / carries   strike % by stance and head-pin crossing
//   sweep X ANGLE HOOK one line over the power meter's range
//   leaves X HOOK TX P what a line leaves, power P-24..P+24
//   acc LEVEL          each style's best line with the release press +-T ticks
//   humans LEVEL T PJ AIM SPARE   a modelled human's mean ten-frame game
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../Score.h"
#include "../../Bowl.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void roll(score::Card &c, const char *seq, uint8_t nf = 10) {
    for (const char *s = seq; *s; s++) {
        uint8_t up = score::pinsUp(c, nf);
        uint8_t v = *s == 'X' ? 10 : *s == '/' ? up : *s == '-' ? 0 : (uint8_t)(*s - '0');
        score::add(c, v, nf);
    }
}

static void testScore() {
    score::Card c;
    score::reset(c); roll(c, "XXXXXXXXXXXX");
    CHECK(score::pos(c, 10).done, "perfect game done");
    CHECK(score::total(c, 10) == 300, "perfect game %d", score::total(c, 10));
    CHECK(score::mark(c, 9, 2, 10) == 'X' && score::mark(c, 0, 1, 10) == 'X' && score::mark(c, 0, 0, 10) == ' ', "marks");
    score::reset(c); roll(c, "5/5/5/5/5/5/5/5/5/5/5");
    CHECK(score::total(c, 10) == 150, "all spares %d", score::total(c, 10));
    CHECK(score::mark(c, 3, 1, 10) == '/' && score::mark(c, 9, 2, 10) == '5', "spare marks");
    score::reset(c); roll(c, "9-9-9-9-9-9-9-9-9-9-");
    CHECK(score::pos(c, 10).done && score::total(c, 10) == 90, "nines %d", score::total(c, 10));
    CHECK(score::mark(c, 2, 1, 10) == '-', "dash");
    score::reset(c); roll(c, "--------------------");
    CHECK(score::pos(c, 10).done && score::total(c, 10) == 0, "gutter game");
    // a known game: 133
    score::reset(c); roll(c, "14456/5/X-17/6/X2/6");
    CHECK(score::pos(c, 10).done, "known game done (n=%u)", c.n);
    CHECK(score::total(c, 10) == 133, "known game %d", score::total(c, 10));
    CHECK(score::frameTotal(c, 0, 10) == 5 && score::frameTotal(c, 3, 10) == 49, "frames %d %d",
          score::frameTotal(c, 0, 10), score::frameTotal(c, 3, 10));
    // pending bonuses
    score::reset(c); roll(c, "X");
    CHECK(score::frameTotal(c, 0, 10) == -1 && score::total(c, 10) == 0, "strike pending");
    roll(c, "X7");
    CHECK(score::frameTotal(c, 0, 10) == 27 && score::frameTotal(c, 1, 10) == -1, "double then 7: %d", score::frameTotal(c, 0, 10));
    CHECK(score::pinsUp(c, 10) == 3, "3 up after 7, got %u", score::pinsUp(c, 10));
    // the last frame
    score::reset(c); roll(c, "------------------X");
    CHECK(score::pos(c, 10).ball == 1 && score::pinsUp(c, 10) == 10, "10th after strike: fresh");
    roll(c, "7");
    CHECK(score::pinsUp(c, 10) == 3 && score::pos(c, 10).ball == 2, "10th X7: 3 up");
    roll(c, "/");
    CHECK(score::pos(c, 10).done && score::total(c, 10) == 20, "10th X7/ = 20 got %d", score::total(c, 10));
    CHECK(score::mark(c, 9, 0, 10) == 'X' && score::mark(c, 9, 1, 10) == '7' && score::mark(c, 9, 2, 10) == '/', "10th marks %c%c%c",
          score::mark(c, 9, 0, 10), score::mark(c, 9, 1, 10), score::mark(c, 9, 2, 10));
    score::reset(c); roll(c, "------------------54");
    CHECK(score::pos(c, 10).done && score::total(c, 10) == 9, "10th open: no third ball");
    score::reset(c); roll(c, "------------------5/X");
    CHECK(score::pos(c, 10).done && score::total(c, 10) == 20 && score::mark(c, 9, 2, 10) == 'X', "10th spare strike");
    // a quick game of 5 frames
    score::reset(c); roll(c, "XXXXXXX", 5);
    CHECK(score::pos(c, 5).done && score::total(c, 5) == 150, "quick perfect %d", score::total(c, 5));
    // add() reports frame ends
    score::reset(c);
    CHECK(!score::add(c, 3, 10) && score::add(c, 4, 10) && score::add(c, 10, 10), "frame ends");
}

static int runRoll(bowl::Game &g, int maxTicks = 1200) {
    int t = 0;
    while (bowl::rolling(g) && t < maxTicks) { bowl::tick(g); t++; }
    return t;
}

// Roll with the angle solved so the ball crosses the head pin's line at tx.
static uint16_t solve(int32_t x, uint8_t power, int8_t hook, int32_t tx, int32_t ty = bowl::L) {
    uint16_t lo = bowl::STRAIGHT - 1800, hi = bowl::STRAIGHT + 1800;
    for (int k = 0; k < 14; k++) {
        uint16_t mid = (uint16_t)((lo + hi) / 2);
        int32_t ex;
        bowl::predict(x, mid, power, hook, ty, nullptr, nullptr, 0, 1, &ex);
        if (ex > tx) lo = mid; else hi = mid;
    }
    return (uint16_t)((lo + hi) / 2);
}

static uint16_t throwAt(bowl::Game &g, uint16_t mask, int32_t x, uint8_t power, int8_t hook, int32_t tx, int *ticks = nullptr) {
    bowl::rack(g, mask);
    bowl::release(g, x, solve(x, power, hook, tx), power, hook);
    int t = runRoll(g);
    if (ticks) *ticks = t;
    return bowl::standing(g);
}

static void testPredict() {
    // the prediction is the ball's path exactly, up to the pins
    bowl::Game g;
    bowl::rack(g, 0);
    int16_t xs[64], ys[64];
    int32_t ex;
    uint16_t a = bowl::STRAIGHT - 200;
    uint8_t n = bowl::predict(200, a, 200, 3, bowl::L - 400, xs, ys, 64, 4, &ex);
    bowl::release(g, 200, a, 200, 3);
    int maxErr = 0;
    for (uint8_t k = 1; k + 1 < n; k++) {
        for (int t = 0; t < 4; t++) bowl::tick(g);
        int ex2 = (g.balls[0].x >> 8) - xs[k], ey2 = (g.balls[0].y >> 8) - ys[k];
        int e = (ex2 < 0 ? -ex2 : ex2) + (ey2 < 0 ? -ey2 : ey2);
        if (e > maxErr) maxErr = e;
    }
    CHECK(n > 20 && maxErr <= 1, "prediction off by %d mm (%u points)", maxErr, n);
    CHECK(ex > -bowl::HALF && ex < bowl::HALF, "prediction end %d", ex);
}

static void testGutter() {
    bowl::Game g;
    bowl::rack(g, bowl::ALL);
    bowl::release(g, 400, bowl::STRAIGHT - 900, 180, 0);
    bool sawGutter = false;
    int t = 0;
    while (bowl::rolling(g) && t < 1200) { if (bowl::tick(g) & bowl::EV_GUTTER) sawGutter = true; t++; }
    CHECK(sawGutter && g.gutter, "the ball should drop in the right gutter");
    CHECK(bowl::standing(g) == bowl::ALL, "a gutter ball knocks nothing (left %x)", bowl::standing(g));
}

static void testPocket() {
    // the 1-3 pocket at a good pace and hook strikes more often than not;
    // the head pin full on leaves something
    bowl::Game g;
    int strikes = 0, tries = 0, maxTicks = 0;
    for (int32_t tx = 40; tx <= 90; tx += 10)
        for (int8_t hook = 2; hook <= 3; hook++) {
            int t;
            uint16_t left = throwAt(g, bowl::ALL, 150 + hook * 60, 210, hook, tx, &t);
            if (t > maxTicks) maxTicks = t;
            tries++;
            if (!left) strikes++;
            // nothing left the deck's bounds while standing
            for (uint8_t i = 0; i < bowl::NPINS; i++) {
                const phys::Ball &b = g.balls[1 + i];
                if (g.pins[i].state == bowl::GONE) continue;
                int32_t x = b.x >> 8;
                CHECK(x >= -bowl::KICK - 10 && x <= bowl::KICK + 10, "pin %u outside the walls at %d", i + 1, x);
            }
        }
    printf("pocket: %d strikes of %d, longest %d ticks\n", strikes, tries, maxTicks);
    CHECK(strikes * 2 >= tries, "the pocket should strike at least half the time (%d of %d)", strikes, tries);
    CHECK(maxTicks < 60 * 10, "a roll took %d ticks", maxTicks);
    int heads = 0;
    for (int8_t hook = 0; hook <= 1; hook++) if (throwAt(g, bowl::ALL, 0, 200, hook, 0)) heads++;
    CHECK(heads >= 1, "head-on hits should leave pins");
    // a light ball through the nose knocks a lot but leaves something often
    uint16_t brooklyn = throwAt(g, bowl::ALL, 100, 220, 2, -300);
    CHECK(__builtin_popcount(bowl::standing(g)) < 10 || brooklyn == 0, "left of the head pin still knocks pins");
}

static void testSpares() {
    bowl::Game g;
    // the 10 pin and the 7 pin, shot straight at
    CHECK(!throwAt(g, 1u << 9, -150, 190, 0, 457), "the 10 pin straight on (left %x)", bowl::standing(g));
    CHECK(!throwAt(g, 1u << 6, 150, 190, 0, -457), "the 7 pin straight on (left %x)", bowl::standing(g));
    // splits
    CHECK(bowl::isSplit((1u << 6) | (1u << 9)), "7-10 is a split");
    CHECK(!bowl::isSplit((1u << 5) | (1u << 9)), "6-10 is not");
    CHECK(!bowl::isSplit((1u << 0) | (1u << 9)), "with the head pin up it is not");
    CHECK(bowl::isSplit((1u << 3) | (1u << 5)), "4-6 is");
}

static void testAI() {
    bowl::Game g;
    int strikes = 0, spares = 0, spareTries = 0, poorStrikes = 0;
    for (uint32_t s = 1; s <= 24; s++) {
        bowl::Plan p = bowl::plan(bowl::ALL, 250, 240, s);
        bowl::rack(g, bowl::ALL);
        bowl::release(g, p.x, p.angle, p.power, p.hook);
        runRoll(g);
        uint16_t left = bowl::standing(g);
        if (!left) { strikes++; continue; }
        spareTries++;
        bowl::Plan q = bowl::plan(left, 250, 240, s * 7);
        bowl::rack(g, left);
        bowl::release(g, q.x, q.angle, q.power, q.hook);
        runRoll(g);
        if (!bowl::standing(g)) spares++;
    }
    for (uint32_t s = 1; s <= 24; s++) {
        bowl::Plan p = bowl::plan(bowl::ALL, 80, 120, s);
        bowl::rack(g, bowl::ALL);
        bowl::release(g, p.x, p.angle, p.power, p.hook);
        runRoll(g);
        if (!bowl::standing(g)) poorStrikes++;
    }
    printf("AI: pro %d strikes of 24, %d of %d spares; poor %d strikes\n", strikes, spares, spareTries, poorStrikes);
    CHECK(strikes >= 10, "a pro should strike often (%d)", strikes);
    CHECK(spareTries == 0 || spares * 2 >= spareTries, "a pro picks up most spares (%d/%d)", spares, spareTries);
    CHECK(poorStrikes < strikes, "a poor bowler strikes less (%d vs %d)", poorStrikes, strikes);
}

// One line rolled with power P+-8 and the release press -T..T ticks off at
// level: strikes out of 5 * (2T + 1).
static int lineRate(int16_t x, int8_t hook, int32_t tx, uint8_t level, int T, int *n = nullptr) {
    bowl::Game g;
    uint16_t a = solve(x, 210, hook, tx);
    int s = 0, k = 0;
    for (int d = -8; d <= 8; d += 4)
        for (int t = -T; t <= T; t++) {
            bowl::rack(g, bowl::ALL);
            bowl::release(g, x, (uint16_t)(a + bowl::pull((int8_t)t, level)), (uint8_t)(210 + d), hook);
            runRoll(g);
            s += !bowl::standing(g); k++;
        }
    if (n) *n = k;
    return s;
}

static void testRelease() {
    // the press on the mark rolls the line as aimed; early pushes right
    // (a smaller angle), late pulls left, and PRO punishes more than EASY
    CHECK(bowl::pull(0, 1) == 0, "on the mark");
    CHECK(bowl::pull(2, 1) < 0 && bowl::pull(-2, 1) > 0, "early right, late left");
    CHECK(bowl::pull(-2, 2) > bowl::pull(-2, 0), "PRO wider than EASY");
    // the design pass's exploit: a straight ball through the 1-2 pocket
    // ignores power, so a repeated line struck 23 of 25. With the release
    // press at CLUB (+-2 ticks) it must not beat a hook through the pocket.
    int n;
    int straight = lineRate(100, 0, -60, 1, 2, &n);
    int hook = lineRate(250, 2, 62, 1, 2);
    printf("release at CLUB +-2 ticks: straight 1-2 pocket %d/%d, hook 1-3 pocket %d/%d\n", straight, n, hook, n);
    CHECK(straight * 10 <= n * 7, "the straight line should not be a sure strike (%d/%d)", straight, n);
    CHECK(hook >= straight, "the hook should carry at least as well (%d vs %d)", hook, straight);
}

static void map() {
    bowl::Game g;
    for (int8_t hook = 0; hook <= 4; hook += 2) {
        printf("hook %d:", hook);
        for (int32_t tx = -150; tx <= 250; tx += 20) {
            uint16_t left = throwAt(g, bowl::ALL, hook ? 150 + hook * 60 : tx, 210, hook, tx);
            printf(" %d", __builtin_popcount(left));
        }
        printf("\n");
    }
}

static void rates() {
    bowl::Game g;
    static const uint8_t SK[5] = {245, 205, 165, 130, 80};
    for (int k = 0; k < 5; k++) {
        int strikes = 0, spares = 0, tries = 0, pins = 0;
        for (uint32_t s = 1; s <= 60; s++) {
            bowl::Plan p = bowl::plan(bowl::ALL, SK[k], 240, s);
            bowl::rack(g, bowl::ALL);
            bowl::release(g, p.x, p.angle, p.power, p.hook);
            runRoll(g);
            uint16_t left = bowl::standing(g);
            pins += 10 - __builtin_popcount(left);
            if (!left) { strikes++; continue; }
            tries++;
            bowl::Plan q = bowl::plan(left, SK[k], 240, s * 7);
            bowl::rack(g, left);
            bowl::release(g, q.x, q.angle, q.power, q.hook);
            runRoll(g);
            if (!bowl::standing(g)) spares++;
        }
        printf("skill %d: %d/60 strikes, %d/%d spares, %d pins first ball\n", SK[k], strikes, spares, tries, pins);
    }
}

// Simple policies over whole ten-frame games (the design pass's checks):
// a player who keeps one line and only times the power meter.
static uint32_t prng = 1;
static int rnd(int amp) {       // uniform -amp..amp
    prng = prng * 1103515245u + 12345u;
    return (int)((prng >> 16) % (uint32_t)(2 * amp + 1)) - amp;
}

struct Line { int16_t x; uint16_t angle; uint8_t power; int8_t hook; };

// One ten-frame game: every ball from `first` (spares too when `spare` is null),
// power jittered by +-jit; skill > 0 uses the AI's plan for spares instead.
static int playGame(const Line &first, int jit, uint8_t spareSkill, uint32_t seed, int *strikes = nullptr) {
    bowl::Game g;
    score::Card c;
    score::reset(c);
    prng = seed;
    uint16_t mask = bowl::ALL;
    int st = 0;
    while (!score::pos(c, 10).done) {
        uint8_t up = score::pinsUp(c, 10);
        if (up == 10) mask = bowl::ALL;
        Line l = first;
        if (mask != bowl::ALL && spareSkill) {
            bowl::Plan q = bowl::plan(mask, spareSkill, 200, prng);
            l.x = q.x; l.angle = q.angle; l.power = q.power; l.hook = q.hook;
        }
        int p = l.power + (jit ? rnd(jit) : 0);
        bowl::rack(g, mask);
        bowl::release(g, l.x, l.angle, (uint8_t)(p < 0 ? 0 : p > 255 ? 255 : p), l.hook);
        runRoll(g);
        uint16_t left = bowl::standing(g);
        uint8_t knocked = (uint8_t)(__builtin_popcount(mask) - __builtin_popcount(left));
        if (mask == bowl::ALL && !left) st++;
        score::add(c, knocked, 10);
        mask = left;
    }
    if (strikes) *strikes = st;
    return score::total(c, 10);
}

static int aiGame(uint8_t skill, uint8_t style, uint32_t seed) {
    bowl::Game g;
    score::Card c;
    score::reset(c);
    uint16_t mask = bowl::ALL;
    uint32_t s = seed;
    while (!score::pos(c, 10).done) {
        if (score::pinsUp(c, 10) == 10) mask = bowl::ALL;
        bowl::Plan p = bowl::plan(mask, skill, style, s = s * 7 + 13);
        bowl::rack(g, mask);
        bowl::release(g, p.x, p.angle, p.power, p.hook);
        runRoll(g);
        uint16_t left = bowl::standing(g);
        score::add(c, (uint8_t)(__builtin_popcount(mask) - __builtin_popcount(left)), 10);
        mask = left;
    }
    return score::total(c, 10);
}

static void policies() {
    // the rivals' games (BLAZE's style 200; others vary)
    static const uint8_t SK[6] = {150, 205, 245, 80, 130, 185};
    for (int k = 0; k < 6; k++) {
        int sum = 0, lo = 999, hi = 0;
        for (uint32_t s = 1; s <= 40; s++) { int v = aiGame(SK[k], 200, s); sum += v; lo = v < lo ? v : lo; hi = v > hi ? v : hi; }
        printf("AI skill %3d: mean %d (%d..%d)\n", SK[k], sum / 40, lo, hi);
    }
    // the defaults, never changed: stance 180, aim STRAIGHT-100, hook 2
    for (int pw = 0; pw <= 255; pw += 15) {
        int st;
        int v = playGame({180, (uint16_t)(bowl::STRAIGHT - 100), (uint8_t)pw, 2}, 0, 0, 1, &st);
        printf("defaults power %3d: %3d (%d strikes)\n", pw, v, st);
    }
}

// leaves X HOOK TX P: the line solved through TX at P, then each power P-24..P+24: what stands, and the entry
static void leaves(int x, int hook, int tx, int P) {
    bowl::Game g;
    uint16_t a = solve(x, (uint8_t)P, (int8_t)hook, tx);
    int cnt[10] = {0}, strikes = 0;
    for (int d = -24; d <= 24; d += 2) {
        int p = P + d; if (p > 255) p = 510 - p;
        bowl::rack(g, bowl::ALL); bowl::release(g, x, a, (uint8_t)p, (int8_t)hook);
        int t = 0, ex = 0, evx = 0, evy = 0;
        while (bowl::rolling(g) && t < 1200) {
            int vx = g.balls[0].vx, vy = g.balls[0].vy, bx = g.balls[0].x >> 8;
            if (bowl::tick(g) & bowl::EV_IMPACT) { ex = bx; evx = vx; evy = vy; }
            t++;
        }
        uint16_t l = bowl::standing(g);
        if (!l) strikes++;
        for (int i = 0; i < 10; i++) if (l >> i & 1) cnt[i]++;
        printf("p%3d x%4d entry %4d/1000 left %03x\n", p, ex, evy ? evx * 1000 / evy : 0, l);
    }
    printf("strikes %d/25; pins left:", strikes);
    for (int i = 0; i < 10; i++) printf(" %d:%d", i + 1, cnt[i]);
    printf("\n");
}

// carry HOOK P: strike % by entry board (x) and head-pin crossing (tx), power P+-24
static int carry(int hook, int P, bool quiet = false) {
    bowl::Game g;
    if (!quiet) printf("hook %d P %d, rows x, columns tx -120..140 step 20 (strike %% over P+-24)\n", hook, P);
    int bestAll = 0, sum = 0, cells = 0;
    for (int x = -300; x <= 400; x += 100) {
        if (!quiet) printf("x%4d:", x);
        for (int tx = -120; tx <= 140; tx += 20) {
            uint16_t a = solve(x, (uint8_t)P, (int8_t)hook, tx);
            int s = 0, n = 0;
            for (int d = -24; d <= 24; d += 4) {
                int p = P + d; if (p > 255) p = 510 - p;
                bowl::rack(g, bowl::ALL); bowl::release(g, x, a, (uint8_t)p, (int8_t)hook); runRoll(g);
                s += !bowl::standing(g); n++;
            }
            if (!quiet) printf(" %3d", s * 100 / n);
            if (s * 100 / n > bestAll) bestAll = s * 100 / n;
            sum += s * 100 / n; cells++;
        }
        if (!quiet) printf("\n");
    }
    printf("hook %d P %d: best %d%%, mean %d%%\n", hook, P, bestAll, sum / cells);
    return bestAll;
}

// The release model (design pass): a player who found the best line for a
// style at power 210 (searched over stance and head-pin crossing), then
// rolls it with power +-8 and the accuracy press uniformly +-T ticks off the
// mark at LEVEL. Prints each style's best strike rate.
static void accModel(uint8_t level, int hookLo, int hookHi) {
    bowl::Game g;
    for (int T = 0; T <= 3; T++) {
        printf("level %u T %d:", level, T);
        for (int hook = hookLo; hook <= hookHi; hook++) {
            int best = 0;
            for (int x = -300; x <= 400; x += 100)
                for (int tx = -100; tx <= 120; tx += 10) {
                    uint16_t a = solve(x, 210, (int8_t)hook, tx);
                    int s = 0, n = 0;
                    for (int d = -8; d <= 8; d += 4)
                        for (int t = -T; t <= T; t++) {
                            bowl::rack(g, bowl::ALL);
                            bowl::release(g, x, (uint16_t)(a + bowl::pull((int8_t)t, level)), (uint8_t)(210 + d), (int8_t)hook);
                            runRoll(g);
                            s += !bowl::standing(g); n++;
                        }
                    if (s * 100 / n > best) best = s * 100 / n;
                }
            printf("  hook %d %3d%%", hook, best);
        }
        printf("\n");
    }
}

// Whole games by a modelled human at LEVEL (the release press +-T ticks,
// power +-PJ, the line's crossing of the head pin's row off the pocket by
// +-AIM mm, hook 2; spares by the AI's plan at SPARE skill): the mean score
// over 40 games, to set against the rivals' (policies).
static int humanGames(uint8_t level, int T, int PJ, int AIM, uint8_t spare) {
    bowl::Game g;
    int sum = 0;
    for (uint32_t gs = 1; gs <= 40; gs++) {
        score::Card c;
        score::reset(c);
        prng = gs * 977u;
        uint16_t mask = bowl::ALL;
        while (!score::pos(c, 10).done) {
            if (score::pinsUp(c, 10) == 10) mask = bowl::ALL;
            int16_t x; uint16_t a; uint8_t p; int8_t h;
            if (mask == bowl::ALL) {
                x = 250; h = 2; p = (uint8_t)(210 + rnd(PJ));
                a = solve(x, 210, h, 62 + rnd(AIM));
            } else {
                bowl::Plan q = bowl::plan(mask, spare, 200, prng);
                x = q.x; a = q.angle; p = q.power; h = q.hook;
            }
            a = (uint16_t)(a + bowl::pull((int8_t)rnd(T), level));
            bowl::rack(g, mask);
            bowl::release(g, x, a, p, h);
            runRoll(g);
            uint16_t left = bowl::standing(g);
            score::add(c, (uint8_t)(__builtin_popcount(mask) - __builtin_popcount(left)), 10);
            mask = left;
        }
        sum += score::total(c, 10);
    }
    return sum / 40;
}

int main(int argc, char **argv) {
    if (argc > 6 && !strcmp(argv[1], "humans")) {
        // humans LEVEL T PJ AIM SPARE
        printf("%d\n", humanGames((uint8_t)atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), (uint8_t)atoi(argv[6])));
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "acc")) { accModel((uint8_t)atoi(argv[2]), 0, 4); return 0; }
    if (argc > 3 && !strcmp(argv[1], "carry")) { carry(atoi(argv[2]), atoi(argv[3])); return 0; }
    if (argc > 1 && !strcmp(argv[1], "carries")) {
        for (int h = 0; h <= 4; h++) carry(h, 200, true);
        carry(0, 140, true); carry(2, 250, true); carry(3, 250, true);
        return 0;
    }
    if (argc > 5 && !strcmp(argv[1], "leaves")) { leaves(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5])); return 0; }
    if (argc > 1 && !strcmp(argv[1], "map")) { map(); return 0; }
    if (argc > 1 && !strcmp(argv[1], "policies")) { policies(); return 0; }
    if (argc > 4 && !strcmp(argv[1], "sweep")) {
        // sweep X ANGLE HOOK: pins left by power (one fixed line, the power meter's whole range)
        bowl::Game g;
        int x = atoi(argv[2]), a = atoi(argv[3]), hook = atoi(argv[4]), strikes = 0;
        for (int pw = 0; pw <= 255; pw += 8) {
            bowl::rack(g, bowl::ALL); bowl::release(g, x, (uint16_t)a, (uint8_t)pw, (int8_t)hook); runRoll(g);
            int left = __builtin_popcount(bowl::standing(g));
            if (!left) strikes++;
            printf("%d ", g.gutter ? -1 : left);
        }
        printf(" (%d strikes of 32)\n", strikes);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "rates")) { rates(); return 0; }
    if (argc > 5 && !strcmp(argv[1], "solve")) {
        // solve X POWER HOOK TX: the angle that crosses the head pin's line at TX, and what it leaves
        bowl::Game g;
        int x = atoi(argv[2]), pw = atoi(argv[3]), hook = atoi(argv[4]), t = atoi(argv[5]);
        uint16_t a = solve(x, (uint8_t)pw, (int8_t)hook, t);
        uint16_t left = throwAt(g, bowl::ALL, x, (uint8_t)pw, (int8_t)hook, t);
        printf("angle %u leaves %x\n", a, left);
        return 0;
    }
    testScore();
    testPredict();
    testGutter();
    testPocket();
    testSpares();
    testAI();
    testRelease();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
