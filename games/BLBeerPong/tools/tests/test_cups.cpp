// BLBeerPong host tests: exact throws find their cup, flights always end,
// the rival ladder against a model human, lazy policies lose, the rebuttal,
// the rival ladder against a model human, lazy policies lose, the rebuttal,
// the AI's aim gets better with skill, and the rules (balls back, ON FIRE,
// re-racks, bounce shots, the win) hand out turns correctly.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Cups.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

using namespace cups;

static int32_t hyp2(int32_t x, int32_t y) { return fix::isqrt((uint32_t)(x * x + y * y)); }
static int32_t tri(uint32_t &seed, int32_t spread) {
    if (spread <= 0) return 0;
    uint32_t m = (uint32_t)spread + 1;
    return (int32_t)(rnd(seed) % m) + (int32_t)(rnd(seed) % m) - spread;
}

static void fly(Game &g) {
    int t = 0;
    while (tick(g) && t < 1000) t++;
}

// One throw at a fresh target rack: returns the cup sunk or -1.
static int shot(Game &g, const Throw &t, int32_t errD, int32_t errX) {
    launch(g, t, errD, errX);
    fly(g);
    return g.f.state == F_SUNK ? g.f.cup : -1;
}

static void testExact() {
    // every cup of a full rack, at a range of arcs, thrown perfectly
    for (uint8_t arc = 90; arc <= 230; arc += 20) {
        int ok = 0, other = 0, rims = 0;
        for (uint8_t i = 0; i < NCUPS; i++) {
            Game g;
            newGame(g, 10);
            Rack &r = target(g);
            Throw t = aimAt(r.x[i], r.y[i], arc);
            int32_t exact = fix::hypot(r.x[i], r.y[i] - YR) - distanceOf(t.power);
            int c = shot(g, t, exact, 0);
            if (c == i) ok++;
            else if (c >= 0) other++;
            rims += g.f.rims;
        }
        printf("exact arc %3u: %2d/10 own cup, %d another, %d rim touches\n", arc, ok, other, rims);
        if (arc >= 130 && arc <= 210) CHECK(ok >= 9, "arc %u: only %d of 10 perfect throws found their cup", arc, ok);
    }
}

static void testEnds() {
    uint32_t seed = 7;
    int longest = 0, sunk = 0, bounced = 0, bounceIn = 0;
    for (int n = 0; n < 3000; n++) {
        Game g;
        newGame(g, 10);
        Throw t;
        t.aim = (int16_t)((int32_t)(rnd(seed) % 3000) - 1500);
        t.power = (uint8_t)rnd(seed);
        t.arc = (uint8_t)rnd(seed);
        launch(g, t, 0, 0);
        int k = 0;
        while (tick(g) && k < 2000) {
            k++;
            const Flight &f = g.f;
            // never inside a cup's wall below its rim without having dropped in
            CHECK(f.z > -800 * 256, "ball fell through the floor");
        }
        CHECK(g.f.state == F_SUNK || g.f.state == F_MISS, "flight did not end (%d ticks)", k);
        if (k > longest) longest = k;
        if (g.f.state == F_SUNK) { sunk++; if (g.f.bounces) bounceIn++; }
        static int shown = 0;
        if (g.f.state == F_SUNK && g.f.rims && t.arc > 100 && t.arc < 170 && shown < 3) {
            shown++;
            printf("  a rattler: aim %d power %u arc %u (rims %u, cup %d)\n", t.aim, t.power, t.arc, g.f.rims, g.f.cup);
        }
        if (g.f.bounces) bounced++;
    }
    printf("random throws: %d/3000 in a cup, %d bounced, %d bounce shots in, longest %d ticks\n", sunk, bounced,
           bounceIn, longest);
    CHECK(longest <= 421, "a flight lasted %d ticks", longest);
    CHECK(bounceIn > 0, "no bounce shot ever went in");
}

static void testAI() {
    static const uint8_t SKILLS[4] = {80, 150, 205, 245};
    int prev = -1;
    for (uint8_t k = 0; k < 4; k++) {
        int hits = 0, n = 0;
        uint32_t seed = 1234 + k;
        for (int i = 0; i < 400; i++) {
            Game g;
            newGame(g, 10);
            // thin the rack a little so the AI meets every shape
            uint8_t drop = (uint8_t)(i % 7);
            for (uint8_t d = 0; d < drop; d++) target(g).alive &= (uint16_t)~(1u << (rnd(seed) % 10));
            if (!target(g).alive) continue;
            Plan p = plan(g, SKILLS[k], 128, rnd(seed));
            CHECK(p.cup >= 0 && (target(g).alive >> p.cup & 1), "plan picked a gone cup");
            if (shot(g, p.t, p.errD, p.errX) >= 0) hits++;
            n++;
        }
        int pct = hits * 100 / (n ? n : 1);
        printf("AI skill %3u: %d%% in\n", SKILLS[k], pct);
        CHECK(pct + 6 >= prev, "skill %u hits less (%d%%) than the one below (%d%%)", SKILLS[k], pct, prev);
        if (k == 0) CHECK(pct >= 8 && pct <= 55, "skill 80 hit %d%%", pct);
        if (k == 3) CHECK(pct >= 50, "skill 245 hit only %d%%", pct);
        prev = pct;
    }
}

// Force a result without flying: a hit in cup c (bounces b) or a miss.
static Outcome force(Game &g, int c, uint8_t bounces = 0) {
    g.f.state = c >= 0 ? F_SUNK : F_MISS;
    g.f.cup = (int8_t)c;
    g.f.bounces = bounces;
    return resolve(g);
}

static int firstAlive(const Rack &r) {
    for (int i = 0; i < NCUPS; i++) if (r.alive >> i & 1) return i;
    return -1;
}

static void testRules() {
    Game g;
    newGame(g, 10);
    // miss, miss: turn over
    Outcome o = force(g, -1);
    CHECK(!o.turnOver && g.ballsLeft == 1, "first miss: one ball left");
    o = force(g, -1);
    CHECK(o.turnOver && g.turn == 1 && g.ballsLeft == 2, "two misses: the turn passes");
    // hit, hit: balls back
    o = force(g, firstAlive(target(g)));
    CHECK(o.hit && !o.turnOver, "hit");
    o = force(g, firstAlive(target(g)));
    CHECK(o.ballsBack && g.turn == 1 && g.ballsLeft == 2, "two hits: balls back");
    CHECK(count(g.rack[0]) == 8, "two cups gone (%d left)", count(g.rack[0]));
    // the third hit in a row: ON FIRE, and the ball comes back
    o = force(g, firstAlive(target(g)));
    CHECK(o.fireOn && g.fire && g.ballsLeft == 2, "third hit: on fire (balls %u)", g.ballsLeft);
    o = force(g, firstAlive(target(g)));
    CHECK(g.fire && g.ballsLeft == 2 && !o.turnOver, "on fire: keep throwing");
    CHECK(count(g.rack[0]) == 6, "6 left");
    // a re-rack is due at 6
    CHECK(rerackDue(g) == 6, "re-rack at 6");
    CHECK(rerackDue(g) == 0, "only once");
    // a miss puts the fire out
    o = force(g, -1);
    CHECK(o.fireOut && !g.fire && g.ballsLeft == 1, "a miss cools down");
    o = force(g, -1);
    CHECK(o.turnOver && g.turn == 0, "turn passes back");
    // a bounce shot takes two
    uint8_t before = count(g.rack[1]);
    o = force(g, firstAlive(target(g)), 1);
    CHECK(o.bounce && o.bonus >= 0 && count(g.rack[1]) == before - 2, "bounce shot takes two");
    // play player 0 out against rack 1: the win
    int guard = 0;
    while (!o.win && guard++ < 40) {
        if (g.turn != 0) { o = force(g, -1); continue; }
        uint8_t n = count(target(g));
        uint8_t rr = rerackDue(g);
        if (rr == 3) CHECK(n == 3, "re-rack 3 at %u", n);
        if (rr == 1) {
            const Rack &r = target(g);
            int c = firstAlive(r);
            CHECK(r.x[c] == 0, "the last cup in the middle");
        }
        o = force(g, firstAlive(target(g)));
    }
    CHECK(o.win && o.winner == 0 && count(g.rack[1]) == 0, "player 0 cleared the rack and the rebuttal missed");
    CHECK(g.hits[0] >= 9, "hits counted (%u)", g.hits[0]);
}

static void testSix() {
    Game g;
    newGame(g, 6);
    CHECK(count(g.rack[0]) == 6 && count(g.rack[1]) == 6, "6-cup game");
    CHECK(rerackDue(g) == 0, "no re-rack at the start");
}


// Measurement (prints only): the power window that sinks each cup of a full
// rack at a few arcs, exact aim. Width in meter units; the meter moves 2 a tick.
static void testWindow() {
    static const uint8_t ARCS[5] = {40, 90, 130, 150, 190};
    for (uint8_t a = 0; a < 5; a++) {
        int tot = 0, any = 0;
        for (uint8_t i = 0; i < NCUPS; i++) {
            Game g0;
            newGame(g0, 10);
            Throw t = aimAt(target(g0).x[i], target(g0).y[i], ARCS[a]);
            int lo = -1, hi = -1, n = 0, na = 0;
            for (int pw = 0; pw < 256; pw++) {
                Game g;
                newGame(g, 10);
                t.power = (uint8_t)pw;
                int c = shot(g, t, 0, 0);
                if (c == i) { n++; if (lo < 0) lo = pw; hi = pw; }
                if (c >= 0) na++;
            }
            tot += n; any += na;
            if (a == 2 || a == 0) printf("  arc %3u cup %u: own %d units [%d..%d], any cup %d\n", ARCS[a], i, n, lo, hi, na);
        }
        printf("window arc %3u: own cup %d units/cup avg, any cup %d\n", ARCS[a], tot / 10, any / 10);
    }
}

// A model human: snaps the aim to the cup with the most neighbours, stops the
// power meter within +-k ticks (2 units a tick) and the arc meter near 125
// (3 units a tick). Returns the throw's plan.
static Plan human(const Game &g, int k, uint32_t &seed) {
    Plan p = plan(g, 255, 128, rnd(seed));      // the cup choice (best cup)
    const Rack &r = target(g);
    int32_t cx = r.x[p.cup], cy = r.y[p.cup];
    int32_t ea = (int32_t)(rnd(seed) % (uint32_t)(2 * k + 1)) - k;
    int32_t arc = fix::clamp(125 + ea * ASPEED, 0, 255);
    p.t = aimAt(cx, cy, (uint8_t)arc);
    int32_t ep = (int32_t)(rnd(seed) % (uint32_t)(2 * k + 1)) - k;
    p.t.power = (uint8_t)fix::clamp((int32_t)p.t.power + ep * PSPEED, 0, 255);
    int32_t w = wobbleOf(p.t.arc);
    p.errD = (int16_t)(tri(seed, w)); p.errX = (int16_t)(tri(seed, w));
    return p;
}

// One match: player 0 is the model human (k), player 1 the AI (skill, power).
// Returns the winner; *throws counts all balls thrown.
static int match(int k, uint8_t skill, uint8_t power, uint32_t &seed, int *throws) {
    Game g;
    newGame(g, 10);
    int n = 0;
    for (;;) {
        rerackDue(g);
        Plan p = g.turn == 0 ? human(g, k, seed) : plan(g, skill, power, rnd(seed) * 2654435761u + 1);
        launch(g, p.t, p.errD, p.errX);
        int t = 0;
        while (tick(g) && t < 1000) t++;
        n++;
        Outcome o = resolve(g);
        if (o.win) { if (throws) *throws += n; return o.winner; }
        if (n > 2000) return -1;
    }
}

static void testLadder() {
    static const uint8_t SK[3] = {150, 205, 245};
    for (int k = 1; k <= 6; k++) {
        printf("human +-%d ticks:", k);
        for (int l = 0; l < 3; l++) {
            uint32_t seed = 99 + k * 7 + l;
            int wins = 0, throws = 0, N = 200;
            for (int m = 0; m < N; m++) if (match(k, SK[l], 230, seed, &throws) == 0) wins++;
            int pct = wins * 100 / N;
            printf("  sk%u win %3d%% (%d balls)", SK[l], pct, throws / N);
            // the ladder: a newcomer (+-5) can beat EASY, a regular (+-3) CLUB, an expert (+-2) PRO
            if (k == 5 && l == 0) CHECK(pct >= 35 && pct <= 75, "newcomer v EASY won %d%%", pct);
            if (k == 3 && l == 1) CHECK(pct >= 40 && pct <= 80, "regular v CLUB won %d%%", pct);
            if (k == 2 && l == 2) CHECK(pct >= 35 && pct <= 80, "expert v PRO won %d%%", pct);
            if (k == 3 && l == 2) CHECK(pct <= 35, "regular v PRO won %d%%", pct);
        }
        uint32_t seed = 5 + k;
        int hits = 0;
        for (int i = 0; i < 400; i++) {
            Game g; newGame(g, 10);
            Plan p = human(g, k, seed);
            if (shot(g, p.t, p.errD, p.errX) >= 0) hits++;
        }
        printf("  full-rack hit %d%%\n", hits / 4);
    }
}

// AI against AI at equal skill: how often the first thrower wins, how often
// the loser threw at most two balls (a one-turn blowout), the balls per match.
static void testFirst() {
    static const uint8_t SK[4] = {80, 150, 205, 245};
    for (int l = 0; l < 4; l++) {
        uint32_t seed = 4242 + l;
        int first = 0, blow = 0, balls = 0, N = 300, reb = 0, ot = 0;
        for (int m = 0; m < N; m++) {
            Game g; newGame(g, 10);
            int n = 0, by[2] = {0, 0};
            for (;;) {
                rerackDue(g);
                Plan p = plan(g, SK[l], 128, rnd(seed) * 2654435761u + 1);
                launch(g, p.t, p.errD, p.errX);
                int t = 0; while (tick(g) && t < 1000) t++;
                by[g.turn]++; n++;
                Outcome o = resolve(g);
                if (o.rebuttal) reb++;
                if (o.overtime) ot++;
                if (o.win) { if (o.winner == 0) first++; if (by[o.winner ^ 1] <= 2) blow++; break; }
            }
            balls += n;
        }
        printf("AI v AI skill %3u: first thrower wins %d%%, loser threw <=2 balls %d%%, %d balls a match, rebuttals %d%%, overtime %d%%\n",
               SK[l], first * 100 / N, blow * 100 / N, balls / N, reb * 100 / N, ot * 100 / N);
    }
}

// Measurement: bounce shots. For low arcs, the powers (aimed at the cup) that
// put the ball in off the table, per cup row.
static void testBounce() {
    for (int arc = 0; arc <= 120; arc += 20) {
        printf("bounce arc %3d:", arc);
        static const uint8_t CUPS[4] = {9, 7, 5, 1};
        for (uint8_t k = 0; k < 4; k++) {
            uint8_t i = CUPS[k];
            Game g0; newGame(g0, 10);
            Throw t = aimAt(target(g0).x[i], target(g0).y[i], (uint8_t)arc);
            int nb = 0, lo = -1, hi = -1;
            for (int pw = 0; pw < 256; pw++) {
                Game g; newGame(g, 10);
                t.power = (uint8_t)pw;
                if (shot(g, t, 0, 0) >= 0 && g.f.bounces) { nb++; if (lo < 0) lo = pw; hi = pw; }
            }
            printf("  cup%u %2d [%d..%d]", i, nb, lo, hi);
        }
        printf("\n");
    }
}

// Simple policies against a full rack (and a thinned one): every cup snapped,
// the meters stopped in a band.
static void policy(const char *name, int p0, int p1, int a0, int a1) {
    uint32_t seed = 31337;
    int hit = 0, bounce = 0, n = 0, hit6 = 0, n6 = 0;
    for (int it = 0; it < 2000; it++) {
        Game g; newGame(g, 10);
        if (it & 1) { for (int d = 0; d < 4; d++) target(g).alive &= (uint16_t)~(1u << (rnd(seed) % 10)); }
        if (!target(g).alive) continue;
        Rack &r = target(g);
        int c; do c = (int)(rnd(seed) % 10); while (!(r.alive >> c & 1));
        Throw t = aimAt(r.x[c], r.y[c], 0);
        t.power = (uint8_t)(p0 + (int)(rnd(seed) % (uint32_t)(p1 - p0 + 1)));
        t.arc = (uint8_t)(a0 + (int)(rnd(seed) % (uint32_t)(a1 - a0 + 1)));
        int32_t w = wobbleOf(t.arc);
        int s = shot(g, t, tri(seed, w), tri(seed, w));
        if (it & 1) { n6++; if (s >= 0) hit6++; }
        else { n++; if (s >= 0) hit++; }
        if (s >= 0 && g.f.bounces) bounce++;
    }
    printf("policy %-28s full rack %3d%%, thinned %3d%%, bounce shots %d\n", name, hit * 100 / n, hit6 * 100 / n6, bounce);
    // no lazy policy comes near an aimed throw (53% for a regular)
    CHECK(hit * 100 / n <= 25, "%s hits %d%%", name, hit * 100 / n);
}
static void testPolicies() {
    policy("mash (power 0-12, arc 0-24)", 0, 12, 0, 24);
    policy("tap-tap (power 0-12, arc 100-150)", 0, 12, 100, 150);
    policy("max power, arc 150", 250, 255, 145, 150);
    policy("max arc 255", 150, 210, 250, 255);
}

// Measurement: which distances (mm to the rim plane) sink anything off a
// bounce, any arc 0..160, aimed at each cup of a full rack.
static void testBounceMap() {
    for (int d = 300; d <= 2150; d += 50) {
        int nb = 0, nd = 0, hist[5] = {0, 0, 0, 0, 0};
        for (int arc = 0; arc <= 160; arc += 16)
            for (uint8_t i = 0; i < NCUPS; i++) {
                Game g; newGame(g, 10);
                Throw t = aimAt(target(g).x[i], target(g).y[i], (uint8_t)arc);
                t.power = 0;            // errD shifts the distance: d instead of the cup's
                launch(g, t, d - DMIN, 0);
                int k = 0; while (tick(g) && k < 1000) k++;
                if (g.f.state == F_SUNK) {
                    if (g.f.bounces) { nb++; hist[g.f.bounces > 4 ? 4 : g.f.bounces]++; }
                    else nd++;
                }
            }
        printf("d %4d: bounce-in %3d (1b %2d 2b %2d 3b %2d 4+ %2d), direct %3d\n", d, nb, hist[1], hist[2], hist[3],
               hist[4], nd);
    }
}

// Measurement: the AI's run of throws as the game seeds them (a fixed seed
// xor the frame count, which moves ~200-300 a throw): how streaky is it?
static void testSeeding() {
    static const uint8_t SK[3] = {150, 205, 245};
    for (int l = 0; l < 3; l++) {
        uint32_t r = 77, frame = 1000;
        int hits = 0, n = 0, run = 0, longRuns = 0;
        for (int m = 0; m < 2000; m++) {
            uint32_t seed = 12345 + (uint32_t)(m / 20) * 7919;   // the game's seed changes rarely
            frame += 200 + rnd(r) % 100;
            Game g; newGame(g, 10);
            Plan p = plan(g, SK[l], 230, seed ^ frame);
            int s = shot(g, p.t, p.errD, p.errX);
            n++;
            if (s >= 0) { hits++; run++; } else { if (run >= 5) longRuns++; run = 0; }
        }
        printf("game seeding skill %u: %d%% in, %d runs of 5+ hits\n", SK[l], hits * 100 / n, longRuns);
    }
}

static void testRebuttal() {
    Game g;
    newGame(g, 10);
    target(g).alive = 1;                        // player 0 needs one cup
    Outcome o = force(g, 0);
    CHECK(o.rebuttal && o.turnOver && !o.win && g.turn == 1 && g.rebut && g.ballsLeft == 1, "the last cup: rebuttal");
    // player 1 throws back at a 3-cup rack: hit, hit, then the last one: overtime
    target(g).alive = 7;
    o = force(g, 0);
    CHECK(!o.win && !o.turnOver && g.turn == 1 && g.ballsLeft == 1, "rebuttal hit: throw again");
    o = force(g, 1);
    CHECK(!o.win && !o.turnOver && !o.fireOn, "rebuttal hit 2 (no ON FIRE in a rebuttal)");
    o = force(g, 2);
    CHECK(o.overtime && o.turnOver && g.turn == 0 && !g.rebut && count(g.rack[0]) == 3 && count(g.rack[1]) == 3 &&
          g.ballsLeft == 2, "rebuttal cleared: overtime, 3 cups each, player 0 first");
    // overtime: player 0 clears, player 1's rebuttal misses: player 0 wins
    for (int k = 0; k < 3; k++) o = force(g, firstAlive(target(g)));
    CHECK(o.rebuttal && g.turn == 1, "overtime cleared: rebuttal");
    o = force(g, -1);
    CHECK(o.win && o.winner == 0, "rebuttal missed: player 0 wins");
}

// Measurement: rattlers (in after a rim) near a throw, for the scripts.
static void testFind() {
    static const int16_t AIMS[3] = {35, -254, 0};
    for (int a = 0; a < 3; a++)
        for (int arc = 140; arc <= 170; arc += 2)
            for (int pw = 150; pw <= 215; pw++) {
                Game g; newGame(g, 10);
                Throw t = {AIMS[a], (uint8_t)pw, (uint8_t)arc};
                int c = shot(g, t, 0, 0);
                if (c >= 0 && g.f.rims) printf("rattler X %d %d %d cup %d rims %u ticks %u\n", AIMS[a], pw, arc, c, g.f.rims, g.f.ticks);
            }
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : nullptr;
    struct { const char *name; void (*fn)(); } tests[] = {
        {"exact", testExact}, {"ends", testEnds}, {"ai", testAI}, {"rules", testRules}, {"six", testSix},
        {"rebuttal", testRebuttal}, {"ladder", testLadder}, {"policy", testPolicies},
        // measurements, run only by name: test_cups.exe window|first|bounce|bmap|seeding|find
        {"window", testWindow}, {"first", testFirst}, {"bounce", testBounce}, {"bmap", testBounceMap},
        {"seeding", testSeeding}, {"find", testFind},
    };
    for (unsigned i = 0; i < sizeof tests / sizeof tests[0]; i++)
        if (only ? strstr(tests[i].name, only) != nullptr : i < 8) tests[i].fn();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
