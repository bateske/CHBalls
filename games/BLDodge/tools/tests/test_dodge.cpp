// BLDodge host tests: whole matches between the AIs finish and stay legal,
// and the spec's behavioural checks (Super_Dodge_Ball_Recreation_Spec 13.3):
// a catch comes before a hit and needs the catcher to face the ball, the
// original's damage arithmetic, a blast loses 2 power per body, the power
// window is judged at the release, passes and outfielders take no damage,
// and simple human play loses.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../Dodge.h"

using namespace dodge;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const Pad NOPAD = {0, 0, 0, 0, 0, 0};

static Config cfg(uint8_t rival, uint8_t level) {
    static const uint8_t SK[3] = {150, 205, 245};
    Config c = {rival, SK[level], 200, 160, (uint8_t)(120 + level * 25), level};
    return c;
}

static bool legal(const Game &g, int t, uint32_t seed) {
    bool ok = true;
    for (uint8_t i = 0; i < N; i++) {
        const Actor &p = g.a[i];
        int32_t x = ax(p), y = ay(p);
        if (x < -GYM || x > W + GYM || y < -GYM || y > H + GYM) {
            CHECK(false, "seed %u t %d: actor %u at %d,%d out of the gym", seed, t, i, x, y);
            ok = false;
        }
        // an inner player on its feet stays on its half, or walks straight back after a jump
        if (inner(i) && p.act <= DUCK && p.act != JUMP && !p.z) {
            bool side = i < 6 ? x <= MID + 80 || p.vx < 0 : x >= MID - 80 || p.vx > 0;
            if (!side) { CHECK(false, "seed %u t %d: actor %u act %u at %d off its half", seed, t, i, p.act, x); ok = false; }
        }
        if (inner(i) && p.hp > maxHp(g, i)) { CHECK(false, "actor %u hp %u", i, p.hp); ok = false; }
    }
    const Ball &B = g.b;
    if (B.state == HELD && (B.holder < 0 || B.holder >= N)) { CHECK(false, "seed %u t %d: held by %d", seed, t, B.holder); ok = false; }
    int32_t x = B.x >> 4, y = B.y >> 4;
    if (x < -GYM || x > W + GYM || y < -GYM || y > H + GYM || B.z < 0) {
        CHECK(false, "seed %u t %d: ball at %d,%d,%d", seed, t, x, y, B.z >> 4);
        ok = false;
    }
    return ok;
}

// Run to the end; returns ticks. Counts events into the totals.
struct Tally { int specials, passes, catches, hits, fly, kos, throws, steals; };
static int trace = 0;
static void dump(const Game &g, int t) {
    const Ball &B = g.b;
    printf("t %5d ball st %u holder %d from %d to %d shot %u at %d,%d,%d v %d,%d,%d\n", t, B.state, B.holder,
           B.from, B.to, B.shot, B.x >> 4, B.y >> 4, B.z >> 4, B.vx, B.vy, B.vz);
    for (uint8_t i = 0; i < N; i++) {
        const Actor &a = g.a[i];
        printf("   %2u act %2u t %3u at %5d,%5d,%4d hp %2u plan %u aim %d aiT %u run %u\n", i, a.act, a.t, ax(a),
               ay(a), az(a), a.hp, a.plan, a.aim, a.aiT, a.runAge);
    }
}
static int play(Game &g, uint32_t seed, Tally &tl, int limit = 60 * 60 * 6) {
    int t = 0;
    bool ok = true;
    while (g.phase != OVER && t < limit) {
        tick(g, NOPAD);
        t++;
        if (trace && t % trace == 0) dump(g, t);
        for (uint8_t e = 0; e < g.nev; e++) {
            const Event &v = g.ev[e];
            if (v.type == E_THROW) { tl.throws++; if (v.v >= S_BLAST) tl.specials++; }
            if (v.type == E_PASS) tl.passes++;
            if (v.type == E_CATCH) { tl.catches++; if (v.f) tl.steals++; }
            if (v.type == E_HIT) { tl.hits++; if (v.f & 1) tl.fly++; if (v.f & 2) tl.kos++; }
        }
        if (ok && (t & 3) == 0) ok = legal(g, t, seed);
    }
    return t;
}

static void testMatches() {
    for (uint8_t level = 0; level < 3; level++) {
        int t1wins = 0, totalT = 0, longest = 0, shortest = 1 << 30;
        Tally tl = {0, 0, 0, 0, 0, 0, 0, 0};
        const int M = 30;
        for (uint32_t seed = 1; seed <= M; seed++) {
            Game g;
            newMatch(g, cfg((uint8_t)(seed % 6), level), seed * 7919);
            g.cpu[0] = true;
            int t = play(g, seed, tl);
            CHECK(g.phase == OVER, "level %u seed %u: not over after %d s (alive %u-%u)", level, seed, t / 60,
                  alive(g, 0), alive(g, 1));
            if (g.winner) t1wins++;
            totalT += t;
            if (t > longest) longest = t;
            if (t < shortest) shortest = t;
        }
        printf("level %u: rival won %d/%d, match %d s (%d-%d); per match %.1f throws (%.1f specials), "
               "%.1f passes (%.1f intercepted), %.1f catches, %.1f hits (%.1f flying), %.1f KOs\n",
               level, t1wins, M, totalT / M / 60, shortest / 60, longest / 60, (double)tl.throws / M,
               (double)tl.specials / M, (double)tl.passes / M, (double)tl.steals / M, (double)tl.catches / M, (double)tl.hits / M,
               (double)tl.fly / M, (double)tl.kos / M);
        CHECK(longest < 60 * 60 * 5, "level %u: a match took %d s", level, longest / 60);
        CHECK(tl.catches > M, "level %u: too few catches (%d)", level, tl.catches);
        CHECK(tl.specials > M, "level %u: too few specials (%d)", level, tl.specials);
        CHECK(tl.passes > M, "level %u: too few passes (%d)", level, tl.passes);
    }
}

// A quiet court: everybody but the named actors stands far off and frozen.
static void freeze(Game &g, uint8_t i) {
    Actor &m = g.a[i];
    m.act = HURT;
    m.t = 0;
    m.vx = m.vy = m.vz = 0;
}
static void place(Game &g, uint8_t i, int32_t x, int32_t y, int8_t face) {
    Actor &m = g.a[i];
    m.x = x * 16; m.y = y * 16; m.z = 0;
    m.vx = m.vy = m.vz = 0;
    m.act = STAND; m.t = 0; m.face = face; m.idle = 0; m.runAge = 0; m.air = 0; m.cool = 0;
}
static Game duel(uint8_t rival) {
    Game g;
    newMatch(g, cfg(rival, 1), 99);
    g.phase = PLAY;
    for (uint8_t i = 0; i < N; i++)
        if (inner(i)) place(g, i, i < 6 ? 800 : W - 800, i % 6 * 1000 + 800, i < 6 ? 1 : -1);
    return g;
}
// Actor `from` throws at `to` now (the release this tick: its events are
// still in g.ev); returns the shot thrown.
static uint8_t throwNow(Game &g, uint8_t from, int8_t to, uint8_t runAge = 0) {
    Ball &B = g.b;
    B.state = HELD; B.holder = (int8_t)from;
    Actor &m = g.a[from];
    m.act = THROW; m.t = RELEASE - 1; m.aim = to; m.runAge = runAge; m.vx = 0;
    m.plan = 1;             // the AI keeps this aim
    tick(g, NOPAD);
    for (uint8_t e = 0; e < g.nev; e++) if (g.ev[e].type == E_THROW) return g.ev[e].v;
    return 255;
}

static void testCatch() {
    // the human (actor 1) facing the throw catches it with B pressed just in time
    for (int face = 1; face >= -1; face -= 2) {
        Game g = duel(1);
        g.sel = 1;
        for (uint8_t i = 0; i < N; i++) if (i != 1 && i != 7) freeze(g, i);
        place(g, 1, 2000, 1800, (int8_t)face);
        place(g, 7, 4400, 1800, -1);
        throwNow(g, 7, 1);
        bool caught = false, hurt = false;
        uint8_t hp = g.a[1].hp;
        for (int t = 0; t < 80 && !caught && !hurt; t++) {
            Pad p = NOPAD;
            p.dx = (int8_t)(face < 0 ? -1 : 0);     // looking away: walking off the other way
            int32_t tta = threat(g, 1);
            if (tta >= 0 && tta <= 3 && g.a[1].act != CATCH) p.bDown = p.b = 1;
            for (uint8_t i = 0; i < N; i++) if (i != 1 && i != 7 && g.a[i].act == HURT) g.a[i].t = 0;
            tick(g, p);
            if (getenv("DBG")) printf("t %d tta %d act1 %u t1 %u face %d ball st %u at %d,%d,%d sel %u\n", t, tta, g.a[1].act, g.a[1].t, g.a[1].face, g.b.state, g.b.x >> 4, g.b.y >> 4, g.b.z >> 4, g.sel);
            for (uint8_t e = 0; e < g.nev; e++) {
                if (getenv("DBG")) printf("  ev %u p %u\n", g.ev[e].type, g.ev[e].p);
                if (g.ev[e].type == E_CATCH) caught = true;
                if (g.ev[e].type == E_HIT) hurt = true;
            }
        }
        if (face > 0) {
            CHECK(caught && g.b.state == HELD && g.b.holder == 1, "a timed catch facing the ball failed");
            CHECK(g.a[1].hp == hp, "the catcher lost hit points");
        } else {
            CHECK(!caught && hurt, "a catch looking away should fail (caught %d hurt %d)", caught, hurt);
        }
    }
}

static void testDamage() {
    // a BLAST through three bodies in a line: 16, 14, 12 power, each times its defence / 16
    Game g = duel(1);                       // BLAZE: the ground special is the blast
    g.cpu[0] = true;
    for (uint8_t i = 0; i < N; i++) freeze(g, i);
    place(g, 7, 3500, 1800, -1);
    for (uint8_t k = 0; k < 3; k++) { place(g, k, 2900 - k * 600, 1800, 1); freeze(g, k); }
    uint8_t hp0[3];
    for (uint8_t k = 0; k < 3; k++) hp0[k] = g.a[k].hp;
    uint8_t s = throwNow(g, 7, 0, 28);
    CHECK(s == S_BLAST, "run age 28 + release should be the blast, got %u", s);
    int hits = 0;
    uint8_t dmg[3] = {0, 0, 0};
    for (int t = 0; t < 60; t++) {
        for (uint8_t e = 0; e < g.nev; e++) if (g.ev[e].type == E_HIT && g.ev[e].p < 3) dmg[g.ev[e].p] = g.ev[e].v, hits++;
        for (uint8_t k = 0; k < 3; k++) if (g.a[k].act == HURT) g.a[k].t = 0;
        tick(g, NOPAD);
    }
    static const uint8_t DEF[3] = {16, 16, 11};
    for (uint8_t k = 0; k < 3; k++) {
        int p = 16 - 2 * k, want = (p * DEF[k] + 15) / 16;
        CHECK(dmg[k] == want, "blast body %u: damage %u, want %d", k, dmg[k], want);
        CHECK(g.a[k].hp == (hp0[k] > want ? hp0[k] - want : 0), "body %u hp %u", k, g.a[k].hp);
    }
    CHECK(hits == 3, "the blast should touch three bodies, touched %d", hits);
}

static void testWindow() {
    // CLUB's ground window is run age 20..38 at the release (B pressed RELEASE earlier)
    static const struct { uint8_t age; bool special; } CASES[] = {
        {19, false}, {20, true}, {38, true}, {39, false}, {0, false},
    };
    for (auto &c : CASES) {
        Game g = duel(1);
        g.cpu[0] = true;
        for (uint8_t i = 0; i < N; i++) if (i != 7) freeze(g, i);
        place(g, 7, 4400, 1800, -1);
        uint8_t s = throwNow(g, 7, 1, c.age ? (uint8_t)(c.age - 1) : 0);
        CHECK((s >= S_BLAST) == c.special, "release at run age %u: shot %u", c.age, s);
    }
}

static void testPassAndOutfield() {
    // a pass reaches its receiver and hurts nobody; an outfielder has no hit points
    Game g = duel(1);
    g.cpu[0] = true;
    for (uint8_t i = 0; i < N; i++) if (i != 7 && i != 9) freeze(g, i);
    place(g, 7, 4400, 1800, -1);
    place(g, 9, 1600, H + LINE, 1);
    g.b.state = HELD; g.b.holder = 7;
    Actor &m = g.a[7];
    m.act = PASS; m.t = 3; m.aim = 9; m.plan = 4; m.mate = 9;
    bool recv = false, hurt = false;
    for (int t = 0; t < 80 && !recv; t++) {
        tick(g, NOPAD);
        if (getenv("DBG")) printf("t %d 7 act %u t %u aim %d ball st %u holder %d to %d at %d,%d,%d  9 at %d,%d act %u\n", t, g.a[7].act, g.a[7].t, g.a[7].aim, g.b.state, g.b.holder, g.b.to, g.b.x >> 4, g.b.y >> 4, g.b.z >> 4, ax(g.a[9]), ay(g.a[9]), g.a[9].act);
        for (uint8_t e = 0; e < g.nev; e++) {
            if (g.ev[e].type == E_RECV && g.ev[e].p == 9) recv = true;
            if (g.ev[e].type == E_HIT) hurt = true;
        }
    }
    CHECK(recv && g.b.state == HELD && g.b.holder == 9, "the pass to the top outfielder did not arrive");
    CHECK(!hurt, "a pass hurt somebody");
    for (uint8_t i = 0; i < N; i++) if (!inner(i)) CHECK(g.a[i].hp == 0, "outfielder %u has hp", i);
}

static void testFinish() {
    // the last inner player's knock-out ends the match once; the ball stays harmless after
    Game g = duel(1);
    g.cpu[0] = true;
    for (uint8_t i = 0; i < N; i++) freeze(g, i);
    g.a[1].hp = g.a[2].hp = 0;
    g.a[1].act = g.a[2].act = KO;
    place(g, 0, 2900, 1800, 1);
    freeze(g, 0);
    g.a[0].hp = 1;
    place(g, 7, 3500, 1800, -1);
    throwNow(g, 7, 0);
    int ends = 0;
    for (int t = 0; t < 400 && g.phase != OVER; t++) {
        for (uint8_t e = 0; e < g.nev; e++) if (g.ev[e].type == E_END) ends++;
        if (g.a[0].act == HURT) g.a[0].t = 0;
        tick(g, NOPAD);
    }
    CHECK(ends == 1 && g.winner == 1 && g.phase == OVER, "the finish: %d ends, winner %u, phase %u", ends, g.winner,
          g.phase);
    CHECK(g.a[0].act == KO, "the last one should be knocked out (act %u)", g.a[0].act);
}

// One tick of an attentive human: sees a throw 12 ticks after it leaves the
// hand, then turns to face it and presses B `err` ticks off the middle of
// the catch window; with the ball, throws at once (power: walks back, runs
// at the line and lets go on the flash). `go` is its run-up's state.
static Pad attentive(const Game &g, int t, int err, bool power, int &go) {
    Pad p = NOPAD;
    const Actor &m = g.a[g.sel];
    int32_t tta = threat(g, g.sel);
    if (tta >= 0) {
        if (g.b.t < 12) return p;
        if (!facing(g, g.sel)) p.dx = (int8_t)((g.b.x >> 4) > ax(m) ? 1 : -1);
        else if (tta == 3 + err && m.act != CATCH) p.b = p.bDown = 1;
        return p;
    }
    if (g.b.state != HELD || g.b.holder != (int8_t)g.sel) { go = 0; return p; }
    if (!power || g.sel >= 3) { p.b = p.bDown = (t & 1); return p; }
    if (m.act == RUN) { if (powerShot(g, g.sel)) p.b = p.bDown = 1; return p; }
    if (!go && ax(m) > 700) { p.dx = -1; return p; }
    go = 1;
    p.dx = (int8_t)((t & 4) ? 1 : 0);       // tap, tap: a run
    return p;
}

// Simple human play loses; attentive play makes a ladder of the levels.
static void testPolicies() {
    const char *NAME[6] = {"standing still", "mashing B", "holding A", "throwing at once", "attentive +-4",
                           "attentive +-4, power"};
    for (int policy = 0; policy < 6; policy++) {
        int won[3] = {0, 0, 0};
        const int M = policy < 4 ? 8 : 16;
        for (uint8_t level = 0; level < (policy < 4 ? 1 : 3); level++)
            for (uint32_t seed = 1; seed <= (uint32_t)M; seed++) {
                Game g;
                newMatch(g, cfg(5, level), seed * 31);
                uint32_t r = seed;
                int t = 0, err = 0, go = 0;
                while (g.phase != OVER && t < 60 * 60 * 6) {
                    Pad p = NOPAD;
                    if (policy == 1) p.b = p.bDown = (t & 7) == 0;
                    if (policy == 2) { p.a = 1; p.aDown = (t % 90) == 0; }
                    if (policy == 3) p.b = p.bDown = g.b.state == HELD && g.b.holder == (int8_t)g.sel && (t & 1);
                    if (policy >= 4) {
                        if (g.b.state != FLIGHT) { r = r * 1103515245u + 12345u; err = (int)((r >> 16) % 9) - 4; }
                        p = attentive(g, t, err, policy == 5, go);
                    }
                    tick(g, p);
                    t++;
                }
                if (g.phase == OVER && !g.winner) won[level]++;
            }
        if (policy < 4) {
            printf("policy %s: won %d/%d on EASY\n", NAME[policy], won[0], M);
            CHECK(won[0] <= M / 4, "%s should lose (won %d/%d)", NAME[policy], won[0], M);
        } else {
            printf("policy %s: won %d / %d / %d of %d (EASY / CLUB / PRO)\n", NAME[policy], won[0], won[1], won[2], M);
            CHECK(won[0] > M / 2 && won[0] >= won[2], "%s: the levels should make a ladder", NAME[policy]);
        }
    }
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : nullptr;
    if (argc > 2) {
        // trace a match: test_dodge trace <ticks between dumps> [seed] [level]
        trace = atoi(argv[2]);
        Game g;
        uint32_t seed = argc > 3 ? (uint32_t)atoi(argv[3]) : 1;     // as testMatches numbers them
        newMatch(g, cfg((uint8_t)(seed % 6), argc > 4 ? (uint8_t)atoi(argv[4]) : 1), seed * 7919);
        g.cpu[0] = true;
        Tally tl = {0, 0, 0, 0, 0, 0, 0, 0};
        int t = play(g, 1, tl, 60 * 60 * 6);
        printf("ticks %d throws %d hits %d\n", t, tl.throws, tl.hits);
        return 0;
    }
#define RUN(f) if (!only || strstr(#f, only)) f()
    RUN(testCatch);
    RUN(testDamage);
    RUN(testWindow);
    RUN(testPassAndOutfield);
    RUN(testFinish);
    RUN(testMatches);
    RUN(testPolicies);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
