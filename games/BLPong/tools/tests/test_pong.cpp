// BLPong host tests: paddles return balls without tunnelling, goals score,
// the prediction matches the physics, whole AI-vs-AI games finish at 11 in
// both modes, the better AI wins, simple ball-tracking loses to CLUB, a
// return can be smashed only by stepping in, and the ball rolls.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Pong.h"

using namespace pong;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const Input NONE[2] = {{0, 0, false}, {0, 0, false}};

// A ball heading straight at a still paddle comes back, at every speed.
static void testReturn() {
    for (uint8_t mode = 0; mode < 2; mode++)
        for (int32_t sp = 9; sp <= 62; sp += 4) {
            Game g;
            newGame(g, mode, 3);
            g.state = RALLY;
            Ball &b = g.b[0];
            b.on = true;
            b.x = (W / 2) * 256; b.y = (L / 2) * 256; b.z = 0;
            b.vx = 0; b.vy = -sp * 256; b.vz = 0; b.curve = 0;
            g.lastHit = 1;
            bool back = false;
            for (int t = 0; t < 400 && g.state == RALLY; t++) {
                step(g, NONE);
                if (g.b[0].vy > 0) { back = true; break; }
            }
            CHECK(back && g.score[1] == 0, "mode %u speed %d: the ball got through a still paddle", mode, sp);
        }
}

// A ball wide of the paddle scores for the other side.
static void testGoal() {
    Game g;
    newGame(g, CLASSIC, 5);
    g.state = RALLY;
    g.p[0].x = 200 * 256;
    Ball &b = g.b[0];
    b.x = (W - 200) * 256; b.y = (L / 2) * 256; b.vx = 0; b.vy = -20 * 256;
    for (int t = 0; t < 400 && g.state == RALLY; t++) step(g, NONE);
    CHECK(g.state == POINT && g.score[1] == 1 && g.server == 0, "goal: state %u score %u-%u server %u", g.state, g.score[0],
          g.score[1], g.server);
    readyServe(g);
    CHECK(g.state == SERVE && g.b[0].on, "ready to serve");
    Input in[2] = {{0, 0, true}, {0, 0, false}};
    for (int t = 0; t < 30; t++) step(g, in);
    CHECK(g.state == RALLY && g.b[0].vy > 0, "P1 served up the court");
}

// predict() lands where the ball does, curve and hops included.
static void testPredict() {
    int worst = 0;
    for (uint32_t seed = 1; seed <= 30; seed++) {
        Game g;
        newGame(g, REMIX, seed);
        g.state = RALLY;
        Ball &b = g.b[0];
        b.x = (300 + seed * 29 % 800) * 256; b.y = 600 * 256; b.z = 0;
        b.vx = ((int32_t)(seed * 37 % 30) - 15) * 256; b.vy = (14 + seed % 20) * 256; b.vz = 1500;
        b.curve = (int16_t)((int32_t)(seed * 13 % 120) - 60);
        g.p[1].x = 100 * 256;                       // out of the way
        g.p[1].half = 10;
        int32_t px, pz, pt;
        bool ok = predict(b, 1700, &px, &pz, &pt, REMIX);
        CHECK(ok, "seed %u: no prediction", seed);
        for (int t = 0; t < 400 && g.state == RALLY; t++) {
            int32_t y0 = g.b[0].y >> 8;
            step(g, NONE);
            if (g.state != RALLY) break;
            if (y0 < 1700 && (g.b[0].y >> 8) >= 1700) {
                int e = (int)fix::iabs((g.b[0].x >> 8) - px);
                if (e > worst) worst = e;
                break;
            }
        }
    }
    printf("predict: worst error %d mm\n", worst);
    CHECK(worst < 40, "prediction off by %d mm", worst);
}

struct MatchResult { uint8_t winner; uint32_t ticks; uint16_t best; uint8_t s0, s1; };

static MatchResult play(uint8_t mode, uint32_t seed, uint8_t sk0, uint8_t sk1, uint8_t pw = 200, uint8_t nv = 200) {
    Game g;
    newGame(g, mode, seed);
    Ai a[2];
    aiReset(a[0], seed * 3 + 1);
    aiReset(a[1], seed * 7 + 2);
    uint32_t t = 0;
    for (; t < 60u * 60u * 20u && g.state != OVER; t++) {
        Input in[2] = {aiThink(g, a[0], 0, sk0, pw, nv), aiThink(g, a[1], 1, sk1, pw, nv)};
        step(g, in);
        for (uint8_t i = 0; i < NBALLS; i++) {
            const Ball &b = g.b[i];
            if (!b.on) continue;
            CHECK(b.x >= R * 256 - 256 && b.x <= (W - R) * 256 + 256, "ball %u off the court x=%d", i, b.x >> 8);
            CHECK(b.z >= 0, "ball %u under the floor", i);
            if (fails > 20) return MatchResult{0, t, 0, 0, 0};
        }
        if (g.state == POINT && g.t > 60) readyServe(g);
        if (g.state == POINT) g.t++;
    }
    return MatchResult{g.winner, t, g.bestRally, g.score[0], g.score[1]};
}

static void testMatches() {
    for (uint8_t mode = 0; mode < 2; mode++) {
        int wins0 = 0, longest = 0, best = 0;
        for (uint32_t seed = 1; seed <= 8; seed++) {
            MatchResult r = play(mode, seed, 245, 130);
            CHECK(r.s0 == WIN_SCORE || r.s1 == WIN_SCORE, "mode %u seed %u: match did not finish (%u-%u)", mode, seed, r.s0,
                  r.s1);
            if (r.winner == 0) wins0++;
            if ((int)r.ticks > longest) longest = (int)r.ticks;
            if (r.best > best) best = r.best;
        }
        printf("mode %u: PRO beat EASY %d/8, longest match %d s, best rally %d\n", mode, wins0, longest / 60, best);
        CHECK(wins0 >= 6, "mode %u: the better AI won only %d of 8", mode, wins0);
        // even AIs have rallies
        MatchResult r = play(mode, 99, 205, 205);
        printf("mode %u: CLUB vs CLUB %u-%u, best rally %u, %u s\n", mode, r.s0, r.s1, r.best, r.ticks / 60);
        CHECK(r.best >= 4, "mode %u: no rallies (best %u)", mode, r.best);
    }
}

// A novice (follows the incoming ball 14 ticks late) against a rival at
// `skill`: the number of matches of 6 it wins. `easy`: the EASY level (the
// rival feeds the ball back and the rally is slower).
static int novice(uint8_t mode, uint8_t skill, uint8_t power, uint8_t nerve, bool easy) {
    int wins = 0;
    for (uint32_t seed = 1; seed <= 6; seed++) {
        Game g;
        newGame(g, mode, seed * 131);
        Ai a;
        aiReset(a, seed * 5 + 3);
        a.gentle = easy;
        g.easy = easy;
        readyServe(g);
        int32_t hist[16] = {};
        for (uint32_t t = 0; t < 60u * 60u * 20u && g.state != OVER; t++) {
            Input in[2] = {{0, 0, g.t > 30}, aiThink(g, a, 1, skill, power, nerve)};
            int best = -1;
            for (uint8_t i = 0; i < NBALLS; i++)
                if (g.b[i].on && g.b[i].vy < 0 && (best < 0 || g.b[i].y < g.b[best].y)) best = i;
            hist[t & 15] = best >= 0 ? g.b[best].x >> 8 : W / 2;
            int32_t tx = t >= 14 ? hist[(t - 14) & 15] : W / 2, px = g.p[0].x >> 8;
            in[0].dx = tx > px + 25 ? 1 : tx < px - 25 ? -1 : 0;
            step(g, in);
            if (g.state == POINT && g.t > 60) readyServe(g);
        }
        wins += g.winner == 0;
    }
    return wins;
}

// EASY is beatable by a first-timer; the same play loses to CLUB.
static void testEasy() {
    for (uint8_t mode = 0; mode < 2; mode++) {
        int easy = novice(mode, 80, 90, 40, true) + novice(mode, 150, 200, 230, true);
        int club = novice(mode, 205, 200, 230, false);
        printf("mode %u: novice beat EASY NANA+PIXEL %d/12, CLUB PIXEL %d/6\n", mode, easy, club);
        CHECK(easy >= 3, "mode %u: a novice won only %d of 12 against EASY", mode, easy);
        CHECK(club <= 1, "mode %u: a novice beat CLUB %d of 6", mode, club);
    }
}

// Simple play loses: a paddle that just follows the incoming ball (no lag,
// no aim) against PIXEL at CLUB (skill 205, power 200, nerve 230).
static void testSimple() {
    for (uint8_t mode = 0; mode < 2; mode++) {
        int wins = 0, pts = 0;
        for (uint32_t seed = 1; seed <= 6; seed++) {
            Game g;
            newGame(g, mode, seed * 101);
            Ai a;
            aiReset(a, seed * 7 + 2);
            for (uint32_t t = 0; t < 60u * 60u * 20u && g.state != OVER; t++) {
                Input in[2] = {{0, 0, g.t > 30}, aiThink(g, a, 1, 205, 200, 230)};
                int best = -1;
                for (uint8_t i = 0; i < NBALLS; i++)
                    if (g.b[i].on && g.b[i].vy < 0 && (best < 0 || g.b[i].y < g.b[best].y)) best = i;
                int32_t tx = best >= 0 ? g.b[best].x >> 8 : W / 2, px = g.p[0].x >> 8;
                in[0].dx = tx > px + 25 ? 1 : tx < px - 25 ? -1 : 0;
                step(g, in);
                if (g.state == POINT && g.t > 60) readyServe(g);
            }
            wins += g.winner == 0;
            pts += g.score[0];
        }
        printf("mode %u: ball-tracker vs CLUB PIXEL won %d/6, %d points a match\n", mode, wins, pts / 6);
        CHECK(wins <= 2, "mode %u: simple tracking beat CLUB %d of 6", mode, wins);
    }
}

// REMIX: at any rally speed, and hit from any height, a return comes down
// just in front of the far paddle's home line (low there: safe) after
// rising high over its step box (step in to smash it); a smash skims.
static void testArc() {
    for (int k = 0; k < 6; k++) {
        bool smash = k == 5;
        Game g;
        newGame(g, REMIX, 4);
        g.state = RALLY;
        g.speed = smash ? SPEED0 : (k & 1 ? SPEED_MAX : SPEED0);
        g.p[0].fire = smash;
        g.p[1].x = 100 * 256; g.p[1].half = 10;     // out of the way
        Ball &b = g.b[0];
        b.on = true;
        b.x = (W / 2) * 256; b.y = 600 * 256; b.z = (k >= 2 ? 90 : 0) * 256;
        b.vx = 0; b.vy = -30 * 256; b.vz = 0; b.curve = 0;
        int32_t top = 0, home = -1;
        int32_t homeY = L - BASE - PT / 2 - R;
        for (int t = 0; t < 200 && g.state == RALLY; t++) {
            int32_t y0 = g.b[0].y >> 8;
            step(g, NONE);
            int32_t y = g.b[0].y >> 8, z = g.b[0].z >> 8;
            if (g.b[0].vy <= 0) continue;
            if (y > L - (BASE + STEP_MAX) && y < homeY - 80 && z > top) top = z;
            if (y0 < homeY && y >= homeY) home = z;
        }
        printf("arc %d: %s, top over the step box %d mm, at home %d mm\n", k, smash ? "smash" : "return", (int)top,
               (int)home);
        if (smash) {
            CHECK(top < SMASH_Z, "a smash rose to %d mm", (int)top);
        } else {
            CHECK(top >= SMASH_Z + 40, "case %d: never smashable over the step box (%d mm)", k, (int)top);
            CHECK(home >= 0 && home < SMASH_Z - 40, "case %d: %d mm at home: a smash without stepping in", k, (int)home);
        }
    }
}

static void testRolling() {
    Game g;
    newGame(g, CLASSIC, 1);
    g.state = RALLY;
    Ball &b = g.b[0];
    b.rot.identity();
    b.x = (W / 2) * 256; b.y = 300 * 256; b.vx = 0; b.vy = 20 * 256;
    bool over = false;
    for (int t = 0; t < 40; t++) { step(g, NONE); if (g.b[0].rot.m[2][2] < 0) over = true; }
    CHECK(over, "the ball never turned over");
    for (int i = 0; i < 3; i++) {
        const fix::M3 &m = g.b[0].rot;
        int32_t l = (m.m[i][0] * m.m[i][0] + m.m[i][1] * m.m[i][1] + m.m[i][2] * m.m[i][2]) >> 14;
        CHECK(l > 15800 && l < 16900, "row %d length^2 %d", i, l);
    }
}

static void testPowers() {
    // a ball through a power-up hands it to the last hitter
    Game g;
    newGame(g, REMIX, 11);
    g.state = RALLY;
    g.lastHit = 0;
    g.pu = P_MULTI; g.pux = W / 2; g.puy = L / 2; g.puT = 0;
    Ball &b = g.b[0];
    b.x = (W / 2) * 256; b.y = (L / 2 - 300) * 256; b.z = 0; b.vx = 0; b.vy = 20 * 256; b.vz = 0;
    for (int t = 0; t < 30; t++) step(g, NONE);
    CHECK(ballsOn(g) == 3, "multi-ball: %u balls", ballsOn(g));
    newGame(g, REMIX, 12);
    g.state = RALLY; g.lastHit = 1;
    g.pu = P_WIDE; g.pux = W / 2; g.puy = L / 2;
    g.b[0].x = (W / 2) * 256; g.b[0].y = (L / 2 + 300) * 256; g.b[0].vx = 0; g.b[0].vy = -20 * 256; g.b[0].vz = 0;
    for (int t = 0; t < 60; t++) step(g, NONE);
    CHECK(g.p[1].half == HALF_WIDE, "wide paddle: %d", g.p[1].half);
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : nullptr;
    struct { const char *name; void (*fn)(); } tests[] = {
        {"return", testReturn}, {"goal", testGoal}, {"predict", testPredict}, {"rolling", testRolling},
        {"powers", testPowers}, {"matches", testMatches}, {"simple", testSimple}, {"easy", testEasy}, {"arc", testArc},
    };
    for (auto &t : tests)
        if (!only || strstr(t.name, only)) t.fn();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
