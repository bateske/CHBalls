// BLFootball host tests: the rulebook, the matchup table (every call
// against every defense), whole games (CPU against CPU and a masher), and
// after the whistle: settle()'s determinism and invariants, the hit tiers, the flight;
// the dive duel: the perfect juke, the dive token's stagger; the snap keeps
// the human on the man his call features; the human's ball: the B tap, facing
// by intent, a mashed juke, straight is fastest, scripted humans, the drift; the kick catch;
// the end-zone roll and the wall slam.
//   test_game [--quick]
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../Game.h"

using namespace fb;
static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Side avg = {8, 8, 8};
static uint32_t seed = 7;
static uint32_t rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

static Play play;

// 5. The dive token, checked after every tick of every play run here (the
// sides' skill is 8, as `avg`: SET 17 ticks, gap 16, two threats, three in
// the red zone): no more dives coming at the carrier than allowed, SETs on
// one side at least `gap` apart, never two perfect windows open on one side,
// and nobody in an act HELD (its `cool` would cut his time on the turf short).
// The human's own dives (A, at once) are not on the token.
static const int GAP = 16;             // WIN_AFTER: Game.h
static int lastSet[2];
static void stagger(const Play &p) {
    if (p.phase != 1) return;
    int win[2] = {0, 0};
    for (int j = 0; j < N; j++) {
        const Man &d = p.m[j];
        int side = offense((uint8_t)j) ? 0 : 1;
        CHECK(!d.act || !(d.st & HELD), "stagger: man %d in act %u is HELD (tick %u)", j, d.act, p.tick);
        if (d.act == A_SET && d.at == 0) {
            CHECK(p.tick - lastSet[side] >= GAP, "stagger: SETs %d ticks apart (tick %u)", p.tick - lastSet[side], p.tick);
            lastSet[side] = p.tick;
        }
        if ((d.fl & F_LOCKED) && (d.act == A_SET || (d.act == A_AIR && d.at <= WIN_AFTER))) win[side]++;
    }
    CHECK(win[0] <= 1 && win[1] <= 1, "stagger: %d / %d windows open at once (tick %u)", win[0], win[1], p.tick);
    if (p.carrier < 0) return;
    const Man &c = p.m[p.carrier];
    bool off = offense((uint8_t)p.carrier), red = off ? c.y > GOAL_OPP - 20 * YD : c.y < GOAL_OWN + 20 * YD;
    int threats = 0;
    for (int j = 0; j < N; j++) {
        const Man &d = p.m[j];
        if (offense((uint8_t)j) != off && d.mate == p.carrier && !(d.fl & F_HUMAN) && (d.act == A_SET || (d.act == A_AIR && d.at < 10))) threats++;
    }
    CHECK(threats <= 2 + red, "stagger: %d dives at the carrier (tick %u)", threats, p.tick);
}

// Runs the set-up play to its whistle; `mash`: the human (offense) taps A every 20 ticks.
// steerAll (the second pass of determinism() and settleChecks()): the human
// also steers, rolling the pad (every other 96 ticks round and round, a
// step every 10: drifts, charges and boosts), and taps B every 12 ticks.
static bool steerAll;
static long steerBoosts;
static const int8_t ROLL[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};   // pad dx, dy: up first, clockwise
static void run(Play &p, bool mash) {
    snap(p);
    Pad pad = {0, 0, 0, 0, 0, 0};
    lastSet[0] = lastSet[1] = -1000;
    while (p.phase == 1 && p.tick < 1600) {
        pad.a = mash && (p.tick % 20) == 0;
        if (steerAll) {
            pad.dx = (int8_t)((p.tick / 16 + p.rng % 3) % 3 - 1); pad.dy = (int8_t)((p.tick / 24) % 3 ? -1 : 1);
            if (p.tick / 96 & 1) { pad.dx = ROLL[p.tick / 10 & 7][0]; pad.dy = ROLL[p.tick / 10 & 7][1]; }
            pad.b = pad.bHeld = (p.tick % 12) == 0;
        }
        step(p, pad);
        steerBoosts += !!(p.events & V_BOOST);
        stagger(p);
    }
    CHECK(p.phase == 2, "play did not end (call %u def %u tick %u)", p.call, p.defense, p.tick);
}

static void rulesTests() {
    Game g;
    start(g, 2, 0);
    CHECK(g.next == N_KICKOFF && g.poss == 1 && g.spot == 35 * YD, "opening kickoff");
    // A kickoff touchback: the receivers at their 25, first and thirty.
    setup(play, KICKOFF, 0, GOAL_OWN + g.spot, MID_X, 0, avg, avg, 2, 1);
    play.phase = 2; play.end = E_TOUCHBACK; play.call = KICKOFF; play.kicked = 1;
    resolve(g, play);
    CHECK(g.poss == 0 && g.spot == 25 * YD && g.down == 1 && g.toGain == 55 * YD && g.next == N_PLAY, "touchback (poss %u spot %d)", g.poss, (int)(g.spot / YD));
    // A 12-yard run: second and 18.
    setup(play, HANDOFF, 0, GOAL_OWN + g.spot, MID_X, 0, avg, avg, 2, 1);
    play.phase = 2; play.end = E_TACKLE; play.endY = GOAL_OWN + 37 * YD; play.endX = MID_X;
    resolve(g, play);
    CHECK(g.down == 2 && toGo(g) == 18, "2nd and 18 (down %u togo %u)", g.down, toGo(g));
    play.endY = GOAL_OWN + 55 * YD; resolve(g, play);
    CHECK(g.down == 1 && g.firstDown && g.toGain == 85 * YD, "thirty yards: a first down");
    // A touchdown, the try, the kickoff.
    play.endY = GOAL_OWN + 101 * YD; play.end = E_TD; resolve(g, play);
    CHECK(g.score[0] == 6 && g.next == N_PAT, "TD");
    setup(play, FIELDGOAL, 0, 0, MID_X, 0, avg, avg, 2, 1); play.phase = 2; play.end = E_FG_GOOD;
    resolve(g, play);
    CHECK(g.score[0] == 7 && g.next == N_KICKOFF && g.kicker == 0, "PAT then kickoff");
    // Four downs short: the ball goes over.
    start(g, 2, 0); g.next = N_PLAY; g.poss = 0; g.spot = 40 * YD; g.toGain = 70 * YD; g.down = 4;
    setup(play, PASS, 0, GOAL_OWN + g.spot, MID_X, 0, avg, avg, 2, 1); play.phase = 2; play.end = E_INCOMPLETE;
    resolve(g, play);
    CHECK(g.poss == 1 && g.spot == 60 * YD && g.turnover, "turnover on downs");
    // A safety.
    start(g, 2, 0); g.next = N_PLAY; g.poss = 0; g.spot = 2 * YD;
    setup(play, PASS, 0, GOAL_OWN + g.spot, MID_X, 0, avg, avg, 2, 1); play.phase = 2; play.end = E_SAFETY;
    resolve(g, play);
    CHECK(g.score[1] == 2 && g.next == N_KICKOFF && g.kicker == 0 && g.spot == 20 * YD, "safety, free kick");
    // A kick return the kicking side recovers is theirs, where they fell on it.
    start(g, 2, 0);
    setup(play, KICKOFF, 0, GOAL_OWN + g.spot, MID_X, 0, avg, avg, 2, 1); play.phase = 2; play.call = KICKOFF; play.kicked = 1;
    play.end = E_TACKLE; play.endX = MID_X; play.endY = GOAL_OWN + 70 * YD;
    resolve(g, play);
    CHECK(g.poss == 1 && g.spot == 70 * YD && g.down == 1 && g.toGain == 100 * YD && g.next == N_PLAY && g.takeaways[1] == 1 && !g.takeaways[0],
          "a fumbled kick return: the kickers' ball (poss %u spot %d down %u)", g.poss, (int)(g.spot / YD), g.down);
    // ... and one carried all the way is a touchdown, not a takeaway.
    start(g, 2, 0);
    play.turnover = 1; play.end = E_TD; resolve(g, play);
    CHECK(g.score[0] == 6 && g.poss == 0 && g.next == N_PAT && !g.takeaways[0], "a kick returned for a touchdown (takeaways %u)", g.takeaways[0]);
    // A loss takes yards off the total, below zero too (the final screen's bars).
    start(g, 2, 0); g.next = N_PLAY; g.poss = 0; g.spot = 40 * YD; g.toGain = 70 * YD;
    setup(play, HANDOFF, 0, GOAL_OWN + g.spot, MID_X, 0, avg, avg, 2, 1); play.phase = 2; play.end = E_TACKLE; play.endX = MID_X;
    play.endY = GOAL_OWN + 35 * YD; resolve(g, play);
    CHECK(g.yards[0] == -5 && g.down == 2, "a loss of five: %d yards", (int)g.yards[0]);
    // The clock: the half ends on the runoff.
    start(g, 2, 0); g.next = N_PLAY; g.quarter = 2; g.clock = 50; g.running = 1;
    runoff(g);
    CHECK(g.next == N_HALFTIME, "halftime");
}

// 6. Every call against every defense, the CPU on both sides. Each row keeps
// its rock-paper-scissors shape (NOTES.md): its best and its worst call.
static void matchups(int reps, bool check) {
    static const char *const CN[3] = {"PASS", "HANDOFF", "QB RUN"};
    static const uint8_t BEST[3] = {CLOSE, DEEP, RUSH}, WORST[3] = {DEEP, RUSH, CLOSE};
    printf("            CLOSE          DEEP           RUSH      (avg yards, TD%%, turnovers%%)\n");
    for (uint8_t c = 0; c < 3; c++) {
        printf("%-8s", CN[c]);
        double avgY[3];
        for (uint8_t d = 0; d < 3; d++) {
            long yards = 0; int td = 0, to = 0;
            for (int r = 0; r < reps; r++) {
                int32_t los = GOAL_OWN + 30 * YD;
                setup(play, c, d, los, MID_X, los + 30 * YD, avg, avg, 2, rnd());
                run(play, false);
                if (play.turnover) to++;
                else if (play.end == E_TD) { td++; yards += 80; }
                else if (play.end != E_INCOMPLETE) yards += (play.endY - los) / YD;
            }
            avgY[d] = (double)yards / reps;
            printf("  %5.1f %3d%% %2d%%", avgY[d], td * 100 / reps, to * 100 / reps);
        }
        printf("\n");
        if (!check) continue;
        for (uint8_t d = 0; d < 3; d++) {
            CHECK(d == BEST[c] || avgY[d] < avgY[BEST[c]], "matchup: %s against %u beats its best call", CN[c], d);
            CHECK(d == WORST[c] || avgY[d] > avgY[WORST[c]], "matchup: %s against %u is below its worst call", CN[c], d);
        }
    }
}

// Whole games: the CPU calls both sides (side 0 on level 1, side 1 on level 1).
// Returns the points a team (CPU against CPU should score 6-11 a team); side
// 0's yards a scrimmage play in *yds0 (the masher's must be 0 or more).
// `bot` plays side 0 on offense: the CPU; the masher (A every 15 ticks: the
// throw in the pocket, the dive on kick coverage, nothing while he carries);
// and three who do the same but carry it themselves: the timing bot (up the
// field, B every 8 ticks, no taps while a dive winds up on him, B on the tick
// after its lock), the sprinter (up, B every 10, never stops) and the drifter
// (B every 10, zigzagging off the nearest foe ahead within 6 yd).
enum Bot { CPU, MASHER, TIMER, SPRINTER, DRIFTER };
static double pts0;                    // the last games(): side 0's points a game
static double games(int n, int bot, double *yds0 = nullptr) {
    static const char *const BN[5] = {"cpu    ", "masher ", "timer  ", "sprint ", "drifter"};
    bool mash = bot != CPU;
    long pts = 0, p0 = 0, plays = 0, ticks = 0, yds[2] = {0, 0}, ply[2] = {0, 0};
    for (int k = 0; k < n; k++) {
        Game g; start(g, 2, (uint8_t)(rnd() & 1));
        resetHabits();
        int guard = 0;
        while (g.next != N_FINAL && guard++ < 400) {
            runoff(g);
            if (g.next == N_HALFTIME) { secondHalf(g); continue; }
            if (g.next == N_FINAL) break;
            uint8_t call, d = 0;
            if (g.next == N_KICKOFF) call = KICKOFF;
            else if (g.next == N_PAT) call = FIELDGOAL;
            else {
                call = g.poss ? cpuOffense(g, 1, rnd()) : suggest(g);
                d = cpuDefense(g, 1, rnd());
                if (!g.poss && call < 3) learn(g, call, true);
            }
            int32_t los, x, tg;
            place(g, los, x, tg);
            setup(play, call, d, los, x, tg, avg, avg, mash && !g.poss ? 0 : 2, rnd());
            play.kickPower = (uint8_t)(150 + rnd() % 100);
            snap(play);
            Pad pad = {0, 0, 0, 0, 0, 0};
            lastSet[0] = lastSet[1] = -1000;
            bool lockNext = false;
            while (play.phase == 1 && play.tick < 1600) {
                pad.dx = pad.dy = 0; pad.b = 0;
                pad.a = mash && (play.tick % 15) == 0;
                bool pocket = play.carrier == QB && play.call == PASS && !play.crossed && !play.thrown;
                if (bot >= TIMER && play.carrier >= 0 && play.carrier == play.human && !pocket) {
                    const Man &c = play.m[play.carrier];
                    pad.dy = -1;
                    if (bot == TIMER) {
                        bool set = false;
                        for (int j = 0; j < N; j++) set |= play.m[j].act == A_SET && play.m[j].mate == play.carrier;
                        pad.b = lockNext || (!set && play.tick % 8 == 0);
                    } else pad.b = play.tick % 10 == 0;
                    if (bot == DRIFTER) {
                        int32_t bd = 6 * YD; int fx = 0;
                        for (int j = 5; j < N; j++) {
                            const Man &d = play.m[j];
                            int32_t dd = dist(d.x - c.x, d.y - c.y);
                            if (!(d.st & (DOWNED | STUN)) && dd < bd && d.y > c.y) { bd = dd; fx = d.x > c.x ? -1 : 1; }
                        }
                        if (fx) { pad.dx = (int8_t)fx; pad.dy = (int8_t)((play.tick / 8) % 2 ? 0 : -1); }
                    }
                }
                pad.bHeld = pad.b;
                step(play, pad); ticks++;
                lockNext = (play.events & V_LOCK) && play.qte;
                stagger(play);
                if (call != KICKOFF) tick(g);
            }
            CHECK(play.phase == 2, "stuck play %u", call);
            if (call < 3) { plays++; ply[g.poss]++; }      // the scrimmage plays, counted here
            resolve(g, play);
        }
        CHECK(guard < 400, "game did not end");
        pts += g.score[0] + g.score[1]; p0 += g.score[0];
        for (int s = 0; s < 2; s++) yds[s] += (int16_t)g.yards[s];
    }
    printf("%s games %d: %.1f points a team, %.1f plays a team, %.0f live seconds a game; yards a play %.2f (side 0) %.2f (side 1)\n",
           BN[bot], n, pts / 2.0 / n, plays / 2.0 / n, ticks / 60.0 / n, (double)yds[0] / ply[0], (double)yds[1] / ply[1]);
    if (yds0) *yds0 = (double)yds[0] / ply[0];
    pts0 = (double)p0 / n;
    return pts / 2.0 / n;
}

// ------------------------------------------------------------------ after the whistle
// A play for the settle checks, run to its whistle: every call against every
// defense and the kicks, from all over the field, mostly the CPU on both
// sides. One scrimmage play in four the human has the ball: a passer who
// never throws (sacks), or a masher (A does nothing while he carries).
static void anyPlay(Play &p, uint32_t k, uint32_t s) {
    uint8_t sel = (uint8_t)(k % 12);
    uint8_t call = sel < 9 ? sel % 3 : sel == 9 ? KICKOFF : sel == 10 ? PUNT : FIELDGOAL;
    int32_t los = GOAL_OWN + (call == KICKOFF ? 35 : 5 + (int32_t)(k * 7 % 90)) * YD;
    bool human = (k / 12 % 4 == 3 || (steerAll && k % 2)) && call < PUNT;
    setup(p, call, sel < 9 ? sel / 3 : 0, los, MID_X, los + 30 * YD, avg, avg, human ? 0 : 2, s);
    p.kickPower = (uint8_t)(150 + s % 100);
    run(p, human && call != PASS);
}

// The men's x, y, z and act over `ticks` settle() ticks, hashed.
static uint32_t settleHash(Play &p, int ticks) {
    Pad pad = {0, 0, 0, 0, 0, 0};
    uint32_t h = 2166136261u;
    for (int s = 0; s < ticks; s++) {
        settle(p, pad);
        for (int i = 0; i < N; i++) {
            const Man &m = p.m[i];
            const uint32_t v[4] = {(uint32_t)m.x, (uint32_t)m.y, (uint32_t)(uint8_t)m.z, m.act};
            for (int k = 0; k < 4; k++) h = (h ^ v[k]) * 16777619u;
        }
    }
    return h;
}

// 1. The same seed: the same result and the same aftermath.
static void determinism() {
    for (uint32_t k = 0; k < 60; k++) {
        uint32_t s = k * 2654435761u + 1;
        anyPlay(play, k, s);
        uint8_t end = play.end; int32_t ex = play.endX, ey = play.endY;
        uint32_t h = settleHash(play, 120);
        anyPlay(play, k, s);
        CHECK(play.end == end && play.endX == ex && play.endY == ey && settleHash(play, 120) == h, "settle not deterministic (play %u)", k);
    }
}

// 2. settle() never changes the result; everyone stays near the field, the
// whistle sounds once, and by S150 all are still, nobody running in place.
// Every fifth play forces its first contact's tier (the debug override), so
// the perfect hit's long tumble is in the mix. The pile: the whistle waits
// for it (a body landing after it that is not the late one is a straggler),
// and the only late hit is the deliberate one: on the human, after the
// whistle.
static void settleChecks() {
    Pad pad = {0, 0, 0, 0, 0, 0};
    int tackles = 0, plays = 0, maxS = 0, tiers[5] = {0}, sacks = 0, piles = 0, bodies = 0, lates = 0, early = 0;
    int strays = 0, wrongLate = 0, multi = 0, flySum[5] = {0}, flyMax[5] = {0}, flyN[5] = {0}, landLate = 0, landed = 0, restErr = 0;
    for (uint32_t k = 0; tackles < 500 && k < 5000; k++) {
        forceTier = k % 5 ? 0 : (uint8_t)(4 - k / 5 % 4);
        anyPlay(play, k, rnd());
        forceTier = 0;
        plays++;
        bool tackled = play.victim >= 0;
        static Play before;
        before = play;
        int whistles = 0, whistleS = 0;
        bool inField = true, layers = true, clamp3 = true;
        int landS = 0;
        for (int s = 1; s <= 150; s++) {
            settle(play, pad);
            // A body landing in the whistle's own tick is before it (settle() blows it last).
            if (play.events & V_PILE) {
                bodies++;
                if (play.events & V_LATE) { lates++; early += !whistles; wrongLate += play.victim != play.human; }
                else strays += whistles;
            }
            if (play.events & V_WHISTLE) { whistles++; whistleS = s; }
            // The victim's landings (the flight, the hop): before the whistle.
            if ((play.events & V_LAND) && play.lander == (uint8_t)play.victim) { landS = s; landed++; landLate += whistles > 0; }
            if (play.layers > 3) layers = false;
            for (int i = 0; i < N; i++) {
                const Man &m = play.m[i];
                if (m.x < -5 * YD || m.x > FIELD_W + 5 * YD || m.y < -5 * YD || m.y > FIELD_L + 5 * YD) inField = false;
                // The track: 3 yd past the sidelines (a rider is glued a third of a yard off his man).
                if (m.act != A_RIDE && (m.x < -3 * YD || m.x > FIELD_W + 3 * YD)) clamp3 = false;
            }
        }
        // The rulebook sees the same play before and after.
        Game ga, gb;
        start(ga, 2, 0); ga.next = N_PLAY; ga.spot = before.los - GOAL_OWN; ga.toGain = ga.spot + 30 * YD;
        gb = ga;
        resolve(ga, before); resolve(gb, play);
        CHECK(play.end == before.end && play.endX == before.endX && play.endY == before.endY && play.turnover == before.turnover &&
              ga.score[0] == gb.score[0] && ga.score[1] == gb.score[1] && ga.spot == gb.spot && ga.down == gb.down && ga.poss == gb.poss,
              "settle changed the result (play %u)", k);
        CHECK(inField, "settle: a man left the field (play %u)", k);
        CHECK(clamp3, "settle: a man past the 3-yd clamp (play %u)", k);
        CHECK(!tackled || landS <= 40, "settle: the victim landed at S%d (play %u)", landS, k);
        CHECK(layers, "settle: more than 3 layers (play %u)", k);
        CHECK(whistles == 1 && whistleS <= 56, "settle: %d whistles, at S%d (play %u)", whistles, whistleS, k);
        bool rest = true, running = false;
        for (int i = 0; i < N; i++) {
            const Man &m = play.m[i];
            if (m.vx || m.vy || (m.act != A_NONE && m.act != A_LIE)) rest = false;
            if (m.pose == P_RUN) running = true;
        }
        CHECK(rest, "settle: not at rest by S150 (play %u)", k);
        CHECK(!tackled || !running, "settle: running in place after a tackle (play %u)", k);
        if (whistleS > maxS) maxS = whistleS;
        if (tackled) { tackles++; tiers[before.tier]++; sacks += before.sacked; piles += play.layers > 0; multi += play.layers > 1; }
        if (tackled) {
            // The flight (contact to rest, px at 6.4 a yard), and the rest point's miss (the pile's aim).
            const Man &a = before.m[before.victim], &b = play.m[before.victim];
            int px = (int)(dist(b.x - a.x, b.y - a.y) / 640), t = before.tier, e = (int)(dist(b.x - a.gx, b.y - a.gy) / 640);
            flySum[t] += px; flyN[t]++; if (px > flyMax[t]) flyMax[t] = px; if (e > restErr) restErr = e;
        }
    }
    // The dogpile: bodies land on the victim of most tackles, two or three on
    // some; a late hit only on the human, after the whistle; the whistle waits
    // for the rest (a straggler: a man who could not land by the S48 cap).
    CHECK(early == 0, "settle: %d late hits before the whistle", early);
    CHECK(wrongLate == 0, "settle: %d late hits on the CPU's man", wrongLate);
    CHECK(strays * 50 <= bodies, "settle: %d of %d bodies landed after the whistle", strays, bodies);   // was 11 %
    CHECK(piles * 4 > tackles && multi * 20 > tackles, "settle: only %d piles (%d of 2+) in %d tackles", piles, multi, tackles);
    printf("pile: %d of %d tackles piled on (%d of 2+), %d bodies, %d late hits, %d stragglers\n", piles, tackles, multi, bodies, lates, strays);
    printf("flight px by tier (avg/max): T1 %d/%d T2 %d/%d T3 %d/%d T4 %d/%d; rest point off by %d px at most; %d of %d landings after the whistle\n",
           flySum[1] / (flyN[1] + !flyN[1]), flyMax[1], flySum[2] / (flyN[2] + !flyN[2]), flyMax[2], flySum[3] / (flyN[3] + !flyN[3]), flyMax[3],
           flySum[4] / (flyN[4] + !flyN[4]), flyMax[4], restErr, landLate, landed);
    CHECK(landLate * 50 <= landed, "settle: %d of %d victims landed after the whistle", landLate, landed);
    CHECK(restErr <= 6, "settle: a victim came to rest %d px off his rest point", restErr);
    for (int t = 1; t < 5; t++) CHECK(flyMax[t] <= 36, "settle: tier %d flew %d px", t, flyMax[t]);
    CHECK(tackles >= 500, "settle: only %d tackles", tackles);
    CHECK(!tiers[0], "settle: %d tackles of tier 0 (the carrier's own dive is gone)", tiers[0]);
    printf("settle: %d plays, %d tackles (tiers %d %d %d %d, sacks %d), 150 ticks each; whistle by S%d\n", plays, tackles,
           tiers[1], tiers[2], tiers[3], tiers[4], sacks, maxS);
}

// 3. How hard the CPU's tackles hit: about 70 / 24 / 6 % (Game.cpp's HIT_BIG, HIT_CRUSH).
static void tierShares(int want, bool check) {
    // Its own seed: the one step a's run reached here (the human sections before
    // it draw a different number of seeds), so the shares compare across builds.
    seed = 2510833392u;
    int n = 0, t[5] = {0}, brk = 0, fum = 0, sacks = 0;
    for (uint32_t k = 0; n < want; k++) {
        int32_t los = GOAL_OWN + 30 * YD;
        setup(play, (uint8_t)(k % 3), (uint8_t)(k / 3 % 3), los, MID_X, los + 30 * YD, avg, avg, 2, rnd());
        snap(play);
        Pad pad = {0, 0, 0, 0, 0, 0};
        while (play.phase == 1 && play.tick < 1600) {
            step(play, pad);
            if (play.events & V_BREAK) brk++;
            if (play.events & V_TACKLE) { n++; t[play.tier]++; fum += !!(play.events & V_FUMBLE); sacks += !!(play.events & V_SACK); }
        }
    }
    double s1 = t[1] * 100.0 / n, s2 = t[2] * 100.0 / n, s3 = t[3] * 100.0 / n, f = fum * 100.0 / n;
    printf("tiers: %d tackles: T1 %.1f%% T2 %.1f%% T3 %.1f%% T4 %.1f%%; %d sacks; fumbles %.2f%%; %d broken (%.1f%% of contacts)\n",
           n, s1, s2, s3, t[4] * 100.0 / n, sacks, f, brk, brk * 100.0 / (brk + n));
    if (!check) return;
    CHECK(s1 >= 65 && s1 <= 75 && s2 >= 20 && s2 <= 28 && s3 >= 4 && s3 <= 9 && !t[4], "tier shares off: retune HIT_BIG / HIT_CRUSH");
    CHECK(f >= 0.7 && f <= 1.5, "fumbles %.2f%% of tackles, want 1.1 +- 0.4", f);
}

// 4. The perfect juke: the human's carrier (the QB on a QB run, straight up
// the field) against one diver (the linebacker, 8 yd ahead and a little to
// the side), everyone else stunned. Each seed runs three times from the same
// start: no B, he is tackled (at least 45 of 50); B on the tick after the
// lock (the first tick of the window, the earliest a player can answer the
// click), never tackled by him (50 of 50); B ten ticks before the lock, early:
// the 30-tick cooldown. `every`: B again every so many ticks after bAt (a masher).
static bool sawPerfect;
static int jukeRun(uint32_t s, int bAt, bool &tackled, int &cdAfter, int every = 0) {
    int32_t los = GOAL_OWN + 30 * YD;
    setup(play, QBRUN, CLOSE, los, MID_X, los + 30 * YD, avg, avg, 0, s);
    snap(play);
    for (int i = 0; i < N; i++) {
        Man &m = play.m[i];
        m.mate = -1;
        m.st = i == QB || i == LB ? 0 : STUN;
    }
    Man &d = play.m[LB];
    const Man &c = play.m[QB];
    d.x = c.x + (int32_t)((s * 2654435761u) >> 12) % (4 * YD) - 2 * YD; d.y = c.y + 8 * YD;
    play.tick = 100;
    int lock = 0;
    tackled = false; cdAfter = -1; sawPerfect = false;
    Pad pad = {0, -1, 0, 0, 0, 0};
    while (play.phase == 1 && play.tick < 400 && d.act != A_GETUP) {
        pad.b = pad.bHeld = every ? play.tick + 1 >= bAt && (play.tick + 1 - bAt) % every == 0 : play.tick + 1 == bAt;
        step(play, pad);
        if (play.events & V_PERFECT) sawPerfect = true;
        if (play.tick == bAt) cdAfter = play.jukeCD;
        if ((play.events & V_LOCK) && !lock) lock = play.tick;
        if ((play.events & V_TACKLE) && play.hitter == LB) tackled = true;
    }
    return lock;
}

static void perfectJuke() {
    int noB = 0, locks = 0, beaten = 0, early = 0;
    for (uint32_t k = 0; k < 50; k++) {
        uint32_t s = k * 2654435761u + 11;
        bool t; int cd;
        int lock = jukeRun(s, 0, t, cd);
        noB += t;
        if (!lock) continue;
        locks++;
        jukeRun(s, lock + 1, t, cd);
        beaten += !t;
        CHECK(!t, "juke: B in the window, still tackled (seed %u)", k);
        jukeRun(s, lock - 10, t, cd);
        early += cd == 30;
        CHECK(cd == 30, "juke: B ten ticks early gives jukeCD %d, want 30 (seed %u)", cd, k);
    }
    printf("juke: 50 runs, %d locks; no B: tackled %d; B in the window: escaped %d; B early: cooldown 30 in %d\n", locks, noB, beaten, early);
    CHECK(noB >= 45, "juke: without B only %d of 50 tackled", noB);
    CHECK(locks == 50, "juke: only %d of 50 dives locked", locks);
}

// 7. A hit's hitstop never survives into the next play: Screens.cpp's
// setPlay() (graphics: no host build) clears it. A check of its source.
static void hitstopReset() {
    char path[600];
    const char *f = __FILE__, *t = nullptr;
    for (const char *q = strstr(f, "tools"); q; q = strstr(q + 1, "tools")) t = q;
    if (!t || t - f > 500) { printf("hitstop: no path to Screens.cpp, skipped\n"); return; }
    memcpy(path, f, (size_t)(t - f));
    strcpy(path + (t - f), "Screens.cpp");
    FILE *fp = fopen(path, "rb");
    CHECK(fp, "hitstop: cannot open %s", path);
    if (!fp) return;
    static char src[65536];
    size_t n = fread(src, 1, sizeof src - 1, fp);
    fclose(fp);
    src[n] = 0;
    const char *a = strstr(src, "static void setPlay()"), *e = a ? strstr(a, "\n}") : nullptr, *h = a ? strstr(a, "hitstop = 0") : nullptr;
    CHECK(a && e && h && h < e, "hitstop: setPlay() does not clear the hitstop");
    if (a && e && h && h < e) printf("hitstop: setPlay() clears it\n");
}

// 8. The snap keeps the human on his man: on defense the one his call
// features (the linebacker against CLOSE and RUSH, the safety on DEEP), on
// offense the QB, through the snap and the first 30 ticks, every call against
// every defense (until the ball changes hands: a handoff, a catch, a pick or
// a fumble moves him with it, as give() does). It used to hand a defending
// human the lineman, stuck in the center's block.
static void snapTest() {
    static const char *const CN[3] = {"PASS", "HANDOFF", "QB RUN"}, *const DN[3] = {"CLOSE", "DEEP", "RUSH"};
    int held = 0, plays = 0;
    for (uint8_t hs = 0; hs < 2; hs++)
        for (uint8_t c = 0; c < 3; c++)
            for (uint8_t d = 0; d < 3; d++)
                for (uint32_t k = 0; k < 8; k++) {
                    int32_t los = GOAL_OWN + 30 * YD;
                    setup(play, c, d, los, MID_X, los + 30 * YD, avg, avg, hs, k * 2654435761u + 5);
                    int8_t want = hs ? (int8_t)(d == DEEP ? S : LB) : (int8_t)QB;
                    snap(play);
                    CHECK(play.human == want && play.carrier == QB, "snap: %s v %s side %u: the human is man %d after the snap (want %d)", CN[c], DN[d], hs, play.human, want);
                    Pad pad = {0, 0, 0, 0, 0, 0};
                    int t = 0;
                    for (; t < 30 && play.phase == 1; t++) {
                        step(play, pad);
                        if (play.events & (V_HANDOFF | V_CATCH | V_INT | V_FUMBLE)) break;
                        CHECK(play.human == want, "snap: %s v %s side %u: tick %u the human is man %d (want %d)", CN[c], DN[d], hs, play.tick, play.human, want);
                        if (play.human != want) break;
                    }
                    held += t >= 30; plays++;
                }
    printf("snap: the human keeps his man in %d plays (%d of them all 30 ticks, the rest until a handoff)\n", plays, held);
    // The kicks against a defending human (the defense is 0, as setPlay() sets it):
    // the safety returns the punt, the linebacker rushes the field goal. The snap
    // reaches the punter or the holder through catchBall(), which used to give()
    // the human our man nearest the kicker until the ball came down.
    int kicks = 0;
    for (uint8_t c = PUNT; c <= FIELDGOAL; c++)
        for (uint32_t k = 0; k < 8; k++) {
            int32_t los = GOAL_OWN + 30 * YD;
            setup(play, c, 0, los, MID_X, los + 30 * YD, avg, avg, 1, k * 2654435761u + 5);
            int8_t want = (int8_t)(c == PUNT ? S : LB);
            snap(play);
            Pad pad = {0, 0, 0, 0, 0, 0};
            bool kicked = false;
            while (play.phase == 1 && play.tick < 400) {
                CHECK(play.human == want, "snap: %s side 1: tick %u the human is man %d (want %d)", c == PUNT ? "PUNT" : "FIELD GOAL", play.tick, play.human, want);
                if (play.human != want || (play.events & V_CATCH)) break;   // the punt comes down: the returner has it
                step(play, pad);
                kicked |= play.kicked;
            }
            if (play.human == want) CHECK(kicked, "snap: %s side 1 (seed %u): no kick", c == PUNT ? "PUNT" : "FIELD GOAL", k);
            kicks += kicked && play.human == want;
        }
    printf("snap: on the punt and the field goal the human keeps his man until the ball comes down in %d of 16 kicks\n", kicks);
}

// ------------------------------------------------------------------ the ball (the human's man)
// A free runner: the human's QB on a QB run, past the line, everyone else
// stunned for good (no dives, no arm tackles), running up the field at vy.
static void freeRunner(uint32_t s, int16_t vy) {
    int32_t los = GOAL_OWN + 20 * YD;
    setup(play, QBRUN, CLOSE, los, MID_X, los + 30 * YD, avg, avg, 0, s);
    snap(play);
    for (int i = 0; i < N; i++) { Man &m = play.m[i]; m.mate = -1; m.cool = 0; m.st = i == QB ? 0 : STUN; }
    play.tick = 100; play.crossed = 1;
    play.m[QB].vx = 0; play.m[QB].vy = vy;
}
static const int16_t QB_TOP = (22 * 26 + 8 * 4) * 15 / 16;     // topSpeed(): the QB carrying, speed 8

// 9. The B tap (free: no meter, the infinite mushroom): from top speed up the
// field a press kicks him on at least 200 along the pad; another within TAP_CD
// ticks does nothing; 30 taps on, every one still kicks; standing still a press
// does nothing. B every 10 from a standstill: 2.5 times top by tick 120, and
// never past VMAX (every tick of 600, put back down the field as he nears the
// goal). Prints his speed every 30 ticks with no taps, B every 10, 20 and 4.
static int zoomRun(int every, int ticks, int *speeds, int *over) {
    freeRunner(5, 0);
    int maxSp = 0;
    *over = 0;
    for (int t = 0; t < ticks; t++) {
        uint8_t b = every && t % every == 0;
        Pad pad = {0, -1, 0, 0, b, b};
        step(play, pad);
        Man &m = play.m[QB];
        if (m.y > GOAL_OPP - 12 * YD) m.y -= 60 * YD;
        int sp = (int)dist(m.vx, m.vy);
        if (sp > maxSp) maxSp = sp;
        if (sp > VMAX + 40) (*over)++;        // the pad's own CAP on top of a tap at VMAX (at most 12 + speed + VMAX/40)
        if (speeds && t % 30 == 29) speeds[t / 30] = sp;
    }
    return maxSp;
}
static void tapTest() {
    Pad up = {0, -1, 0, 0, 0, 0}, upB = {0, -1, 0, 0, 1, 1};
    freeRunner(5, QB_TOP);
    for (int t = 0; t < 30; t++) step(play, up);
    int top = play.m[QB].vy;
    step(play, upB);
    int kick = play.m[QB].vy - top;
    CHECK(kick >= 200 && (play.events & V_TURBO), "tap: a press adds %d along the pad", kick);
    int extra = 0;
    for (int t = 1; t < TAP_CD; t++) { step(play, upB); extra += !!(play.events & V_TURBO); }
    CHECK(!extra, "tap: %d more taps inside TAP_CD", extra);
    int taps = 0;
    for (int k = 0; k < 31; k++) {
        step(play, upB); taps += !!(play.events & V_TURBO);
        for (int t = 1; t < TAP_CD; t++) { step(play, up); if (play.m[QB].y > GOAL_OPP - 12 * YD) play.m[QB].y -= 60 * YD; }
    }
    CHECK(taps == 31, "tap: only %d of 31 taps after TAP_CD kicked (a meter?)", taps);
    // Standing still with the pad let go there is no way to kick him: no tap,
    // no cooldown, no sound.
    freeRunner(5, 0);
    Pad stillB = {0, 0, 0, 0, 1, 1};
    step(play, stillB);
    CHECK(!(play.events & V_TURBO) && !play.tapCD, "tap: standing still a press still taps");
    static const int EVERY[4] = {0, 10, 20, 4};
    int sp[4][10], over[4], peak[4];
    for (int k = 0; k < 4; k++) peak[k] = zoomRun(EVERY[k], k == 1 ? 600 : 300, sp[k], &over[k]);
    printf("tap: +%d along the pad, 31 of 31 taps kick; speed every 30 ticks (top %d, VMAX %d):\n", kick, QB_TOP, VMAX);
    for (int k = 0; k < 4; k++) {
        printf("  %s", k ? (k == 1 ? "B every 10" : k == 2 ? "B every 20" : "B every 4 ") : "no taps   ");
        for (int j = 0; j < 10; j++) printf(" %5d", sp[k][j]);
        printf("  (peak %d)\n", peak[k]);
    }
    CHECK(sp[1][3] >= QB_TOP * 5 / 2, "tap: B every 10 from a standstill reaches %d by tick 120, want 2.5 x top (%d)", sp[1][3], QB_TOP * 5 / 2);
    CHECK(!over[1] && !over[3], "tap: past VMAX on %d / %d ticks (peak %d / %d)", over[1], over[3], peak[1], peak[3]);
}

// 9b. Heavy and strong: from a standstill with no taps, 90 % of top not
// before tick 45; at 1,500 up the field, RIGHT alone for 30 ticks keeps his
// speed within 10 % of UP's for those ticks (the drag of 1/DRAG a tick slows
// both: the turf turns him, it does not brake him) and turns his run at
// least 20 degrees; DOWN (against his run) brakes him to under half.
static void heavyTest() {
    Pad up = {0, -1, 0, 0, 0, 0}, right = {1, 0, 0, 0, 0, 0};
    freeRunner(5, 0);
    int at = -1;
    for (int t = 0; t < 300 && at < 0; t++) { step(play, up); if (dist(play.m[QB].vx, play.m[QB].vy) * 10 >= QB_TOP * 9) at = t + 1; }
    CHECK(at >= 45, "heavy: 90 %% of top at tick %d, want 45 or later", at);
    Pad down = {0, 1, 0, 0, 0, 0};
    freeRunner(5, 1500);
    for (int t = 0; t < 30; t++) step(play, up);
    int coast = (int)dist(play.m[QB].vx, play.m[QB].vy);
    freeRunner(5, 1500);
    for (int t = 0; t < 30; t++) step(play, down);
    int brake = (int)dist(play.m[QB].vx, play.m[QB].vy);
    freeRunner(5, 1500);
    for (int t = 0; t < 30; t++) step(play, right);
    const Man &m = play.m[QB];
    int sp = (int)dist(m.vx, m.vy);
    double deg = m.vy > 0 ? (m.vx * 1.0 / m.vy) : 99;   // tan of the turn
    printf("heavy: 90 %% of top at tick %d; from 1500 up, RIGHT for 30 ticks: speed %d (UP %d, DOWN %d), vx %d vy %d\n", at, sp, coast, brake, m.vx, m.vy);
    CHECK(sp * 10 >= coast * 9 && sp * 10 <= coast * 11, "heavy: RIGHT at 1500 left him at %d, UP at %d", sp, coast);
    CHECK(brake * 2 < sp, "heavy: DOWN at 1500 left him at %d, RIGHT at %d", brake, sp);
    CHECK(deg >= 0.364, "heavy: RIGHT at 1500 turned him only to vx %d vy %d", m.vx, m.vy);
}

// 9c. The end-zone roll and the wall (cosmetic: the touchdown is scored at
// the line). A free runner crosses the goal line at v (UP held, no taps after)
// and the play settles 200 ticks: at top (566) he rolls 3-8 yd deep and rests
// by S90, no slam; at 1,300 exactly one V_WALL, at the wall, and he lies by 30
// ticks after it; at 1,150 (about 1,106 at the line) he reaches the wall under
// WALL_V: no slam, he stops there (the window is narrow: about 1,090-1,160 at
// the line). The near wall the same, the play mirrored end for end (a pick-six's
// roll). The result (end, endX, endY, turnover; the rulebook's score, spot,
// down and possession) is the same before and after, and settling a copy
// twice gives the same hash.
struct Roll { int walls, wallS, lieS, restS, lineV; int32_t deep, wallY; bool same, det, onWall; };
static Roll rollRun(int16_t v, bool near) {
    Roll r = {0, 0, 0, 0, 0, 0, 0, true, true, false};
    freeRunner(5, v);
    play.m[QB].y = GOAL_OPP - YD;
    Pad up = {0, -1, 0, 0, 0, 0}, none = {0, 0, 0, 0, 0, 0};
    while (play.phase == 1 && play.tick < 400) step(play, up);
    CHECK(play.end == E_TD && play.carrier == QB, "roll: the run at %d did not score (end %u)", v, play.end);
    r.lineV = play.m[QB].vy;
    if (near) for (int i = 0; i < N; i++) { Man &m = play.m[i]; m.y = FIELD_L - m.y; m.vy = (int16_t)-m.vy; m.gy = FIELD_L - m.gy; }
    static Play before, copy;
    before = play;
    copy = play; uint32_t h = settleHash(copy, 200);
    copy = play; r.det = settleHash(copy, 200) == h;
    int32_t wall = near ? -3 * YD : FIELD_L + 3 * YD;
    for (int s = 1; s <= 200; s++) {
        settle(play, none);
        const Man &m = play.m[QB];
        if (play.events & V_WALL) { r.walls++; r.wallS = s; r.wallY = m.y; CHECK(play.lander == QB, "roll: V_WALL's lander %u", play.lander); }
        if (!r.lieS && m.act == A_LIE) r.lieS = s;
        if (m.vx || m.vy) r.restS = s + 1;
    }
    const Man &m = play.m[QB];
    r.deep = near ? GOAL_OWN - m.y : m.y - GOAL_OPP;
    r.onWall = m.y == wall;
    if (r.walls) r.same = r.wallY == wall;
    Game ga, gb;
    start(ga, 2, 0); ga.next = N_PLAY; ga.spot = 97 * YD; ga.toGain = 100 * YD;
    gb = ga;
    resolve(ga, before); resolve(gb, play);
    r.same = r.same && play.end == before.end && play.endX == before.endX && play.endY == before.endY && play.turnover == before.turnover &&
             ga.score[0] == gb.score[0] && ga.score[1] == gb.score[1] && ga.spot == gb.spot && ga.down == gb.down && ga.poss == gb.poss;
    return r;
}
static void zoomTest() {
    for (int near = 0; near < 2; near++) {
        Roll a = rollRun(QB_TOP, near), b = rollRun(1300, near), c = rollRun(1150, near);
        printf("roll (%s wall): at %d rests S%d %.1f yd deep; at %d BLAMMO x%d at S%d, lies at S%d; at %d %d slams, at rest S%d on the wall: %s\n",
               near ? "near" : "far", a.lineV < 0 ? -a.lineV : a.lineV, a.restS, a.deep / (double)YD, b.lineV < 0 ? -b.lineV : b.lineV, b.walls, b.wallS, b.lieS,
               c.lineV < 0 ? -c.lineV : c.lineV, c.walls, c.restS, c.onWall ? "yes" : "no");
        CHECK(!a.walls && a.restS <= 90 && a.deep >= 3 * YD && a.deep <= 8 * YD, "roll: at top %d walls, rest S%d, %d yd deep", a.walls, a.restS, (int)(a.deep / YD));
        CHECK(b.walls == 1 && b.lieS > b.wallS && b.lieS <= b.wallS + 30, "roll: at 1300 %d walls at S%d, lies at S%d", b.walls, b.wallS, b.lieS);
        CHECK(!c.walls && c.onWall, "roll: at 1150 %d walls, rests %d yd deep off the wall", c.walls, (int)(c.deep / YD));
        CHECK(a.same && b.same && c.same, "roll: the slam or the roll changed the result (or slammed off the wall)");
        CHECK(a.det && b.det && c.det, "roll: settle not deterministic");
    }
}

// 10. Facing by intent: at top speed up the field with RIGHT held he shows
// the side pose (face 1) while he still slides up, for 10 ticks or more;
// UP+RIGHT while running up shows it too (the turn). The CPU's men face their
// goal; the eighth of hysteresis keeps their face changes a second, over 100
// CPU plays, within 1.5 times today's (face by velocity: FLIPS_TODAY).
static const double FLIPS_TODAY = 1.1325;  // faceFlips() on step b's build (face by velocity)
static double faceFlips() {
    long flips = 0, ticks = 0;
    for (uint32_t k = 0; k < 100; k++) {
        int32_t los = GOAL_OWN + 30 * YD;
        setup(play, (uint8_t)(k % 3), (uint8_t)(k / 3 % 3), los, MID_X, los + 30 * YD, avg, avg, 2, k * 2654435761u + 3);
        snap(play);
        uint8_t f[N];
        for (int i = 0; i < N; i++) f[i] = play.m[i].face;
        Pad pad = {0, 0, 0, 0, 0, 0};
        while (play.phase == 1 && play.tick < 1600) {
            step(play, pad);
            for (int i = 0; i < N; i++) { flips += play.m[i].face != f[i]; f[i] = play.m[i].face; }
            ticks += N;
        }
    }
    return flips * 60.0 / ticks;
}
static void faceTest() {
    Pad up = {0, -1, 0, 0, 0, 0}, right = {1, 0, 0, 0, 0, 0}, upRight = {1, -1, 0, 0, 0, 0};
    freeRunner(9, QB_TOP);
    for (int t = 0; t < 30; t++) step(play, up);
    int side = 0, wrong = 0;
    for (int t = 0; t < 40; t++) {
        step(play, right);
        if (play.m[QB].vy > 0) { if (play.m[QB].face == 1) side++; else wrong++; }
    }
    CHECK(side >= 10 && !wrong, "face: RIGHT while running up: face 1 for %d ticks, not for %d", side, wrong);
    freeRunner(9, QB_TOP);
    for (int t = 0; t < 30; t++) step(play, up);
    step(play, upRight);
    CHECK(play.m[QB].face == 1, "face: UP+RIGHT while running up faces %u", play.m[QB].face);
    double fl = faceFlips();
    printf("face: RIGHT while running up: the side pose for %d ticks of the slide; the CPU's men change face %.3f times a second (%.3f by velocity)\n", side, fl, FLIPS_TODAY);
    CHECK(fl <= FLIPS_TODAY * 1.5, "face: the CPU's men flicker, %.3f face changes a second", fl);
}

// 11. Mashing B at a diver: B every 4 ticks from 24 ticks before his lock. The
// first press is early (a tap, and the juke waits 30 ticks), so never ANKLES,
// and he still tackles most of the time.
static void mashJuke() {
    int tackled = 0, perfect = 0;
    for (uint32_t k = 0; k < 50; k++) {
        uint32_t s = k * 2654435761u + 11;
        bool t; int cd;
        int lock = jukeRun(s, 0, t, cd);
        jukeRun(s, lock - 24, t, cd, 4);
        tackled += t; perfect += sawPerfect;
    }
    printf("mash: B every 4 ticks at a diver: tackled %d of 50, ANKLES %d\n", tackled, perfect);
    CHECK(perfect == 0, "mash: mashing B got %d perfect jukes", perfect);
    CHECK(tackled >= 30, "mash: mashing B beat the diver %d of 50 times", 50 - tackled);
}

// 12. Straight is fastest: from a standstill with B every 8 ticks, straight
// up the field crosses 20 yd sooner than any rolled path to the same line
// (zigzags, weaves and S-curves, the pad rolled every 4 to 24 ticks).
static int to20(const int8_t (*pat)[2], int n, int every) {
    freeRunner(13, 0);
    int32_t y0 = play.m[QB].y;
    for (int t = 0; t < 600 && play.phase == 1; t++) {
        const int8_t *d = pat[t / every % n];
        uint8_t b = t % 8 == 0;
        Pad pad = {d[0], d[1], 0, 0, b, b};
        step(play, pad);
        if (play.m[QB].y - y0 >= 20 * YD) return t + 1;
    }
    return 9999;
}
static void straightTest() {
    static const int8_t UP[1][2] = {{0, -1}};
    static const int8_t ZIG[2][2] = {{-1, -1}, {1, -1}};
    static const int8_t WEAVE[4][2] = {{0, -1}, {1, -1}, {0, -1}, {-1, -1}};
    static const int8_t ESS[8][2] = {{1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
    int straight = to20(UP, 1, 1), best = 9999;
    for (int every = 4; every <= 24; every += 2) {
        int a = to20(ZIG, 2, every), b = to20(WEAVE, 4, every), c = to20(ESS, 8, every);
        if (a < best) best = a;
        if (b < best) best = b;
        if (c < best) best = c;
    }
    printf("straight: 20 yd from a standstill tapping every 8 ticks in %d ticks; the best rolled path %d\n", straight, best);
    CHECK(straight < best, "straight: a rolled path reached 20 yd in %d ticks, straight %d", best, straight);
}

// 14. The drift. From top speed up the field the pad rolls clockwise a step
// (45 degrees) every `every` ticks for `steps` steps, then holds (cutback:
// after the last step it snaps two steps back; yank: all the way back, to
// the pad opposite his slide; tapAt: B on that tick). Returns the boosts and
// fills the largest charge, the top speed, the drift ticks and the boost's push.
struct Arc { int boosts, maxCharge, peak, green, rainbow, boostAt, slipMax, chargeAfterYank, withTap; int32_t pushX, pushY; };
static Arc arcRun(int every, int steps, int ticks, int mode = 0, int tapAt = -1) {
    freeRunner(21, QB_TOP);
    Pad up = {0, -1, 0, 0, 0, 0};
    for (int t = 0; t < 30; t++) step(play, up);
    Arc a = {0, 0, 0, 0, 0, -1, 0, -1, 0, 0, 0};
    for (int t = 1; t <= ticks && play.phase == 1; t++) {
        int k = 1 + (t - 1) / every; if (k > steps) k = steps;
        if (!steps) k = 0;
        if (mode == 1 && t > steps * every) k = steps - 2;           // the cutback
        if (mode == 2 && t > steps * every) k = steps + 4;           // the yank: opposite his last step
        uint8_t b = t == tapAt;
        Pad q = {ROLL[k & 7][0], ROLL[k & 7][1], 0, 0, b, b};
        int16_t vx = play.m[QB].vx, vy = play.m[QB].vy;
        step(play, q);
        int sp = dist(play.m[QB].vx, play.m[QB].vy);
        if (sp > a.peak) a.peak = sp;
        if (play.charge > a.maxCharge) a.maxCharge = play.charge;
        if (play.m[QB].slip > a.slipMax) a.slipMax = play.m[QB].slip;
        a.green += play.drift == 1; a.rainbow += play.drift == 2;
        if (mode == 2 && t == steps * every + 1) a.chargeAfterYank = play.charge;
        if (play.events & V_BOOST) {
            if (!a.boosts++) { a.boostAt = t; a.pushX = play.m[QB].vx - vx; a.pushY = play.m[QB].vy - vy; }
            a.withTap += !!(play.events & V_TURBO);
        }
    }
    return a;
}
static void driftTest() {
    // A straight run: no charge, next to no slip.
    Arc s = arcRun(1, 0, 90);
    CHECK(!s.maxCharge && !s.boosts && s.slipMax < 6 && !s.green, "drift: a straight run charged %d, slipped %d", s.maxCharge, s.slipMax);
    // The dust is a skid: a straight run tapped every 10 from a standstill,
    // then the pad pulled straight back (braking along his line): never green.
    {
        freeRunner(21, 0);
        int dusty = 0, peak = 0;
        for (int t = 0; t < 160; t++) {
            uint8_t b = t < 100 && t % 10 == 0;
            Pad q = {0, (int8_t)(t < 100 ? -1 : 1), 0, 0, b, b};
            step(play, q);
            dusty += play.drift != 0;
            int sp = dist(play.m[QB].vx, play.m[QB].vy);
            if (sp > peak) peak = sp;
        }
        CHECK(!dusty && peak > 2 * QB_TOP, "drift: a tapped straight run and its brake kicked up dust %d ticks (peak %d)", dusty, peak);
    }
    // ...but a hard cut at a tapped breakaway's speed (about 1,850; the
    // heavy man turns under 2 degrees a tick) is green from its first tick.
    {
        freeRunner(21, 0);
        for (int t = 0; t < 150; t++) {
            uint8_t b = t % 10 == 0;
            Pad q = {0, -1, 0, 0, b, b};
            step(play, q);
            if (play.m[QB].y > GOAL_OPP - 30 * YD) play.m[QB].y -= 40 * YD;   // (the field is short: keep him in it)
        }
        int sp = dist(play.m[QB].vx, play.m[QB].vy), first = -1, green = 0;
        Pad right = {1, 0, 0, 0, 0, 0};
        for (int t = 0; t < 20; t++) {
            step(play, right);
            if (play.drift == 1) { green++; if (first < 0) first = t; }
        }
        CHECK(sp > 1700 && first == 0 && green >= 10, "drift: a hard cut at %d speed: first green tick %d, %d green", sp, first, green);
    }
    // A held 90-degree snap (RIGHT from a run up the field): green, no boost.
    Arc snap90 = arcRun(1, 2, 90);
    CHECK(snap90.maxCharge < CH_MIN && !snap90.boosts, "drift: a 90-degree snap charged %d, %d boosts", snap90.maxCharge, snap90.boosts);
    // A U-turn rolled every 12 ticks: one boost, past top speed.
    Arc u = arcRun(12, 4, 150);
    CHECK(u.boosts == 1 && u.maxCharge >= CH_MIN && u.peak > QB_TOP, "drift: a U-turn rolled every 12: %d boosts, charge %d, peak %d (top %d)", u.boosts, u.maxCharge, u.peak, QB_TOP);
    // A 135-degree arc rolled every 10, then the cutback: one boost along the
    // new line (the pad up-right: +x and +y).
    Arc c = arcRun(10, 3, 120, 1);
    CHECK(c.boosts == 1 && c.boostAt > 30 && c.pushX > 0 && c.pushY > 0, "drift: the cutback: %d boosts at tick %d, push %d %d", c.boosts, c.boostAt, (int)c.pushX, (int)c.pushY);
    // The same arc yanked all the way back: a skid, the charge lost, no boost.
    Arc y = arcRun(10, 3, 120, 2);
    CHECK(y.maxCharge >= CH_MIN && !y.boosts && y.chargeAfterYank == 0, "drift: a yank out of a charged arc: %d boosts, charge %d after (had %d)", y.boosts, y.chargeAfterYank, y.maxCharge);
    // Rolled too quickly (every 4 ticks), round and round: no boost farm. The
    // heavy man (GRIP 20) lags his pad, so a full circle may charge an arc
    // once (it never did at GRIP 12): at most one boost a run.
    int qMax = 0, qBoosts = 0, qWorst = 0;
    for (int steps = 2; steps <= 8; steps++) {
        Arc q = arcRun(4, steps, 120);
        if (q.maxCharge > qMax) qMax = q.maxCharge;
        qBoosts += q.boosts;
        if (q.boosts > qWorst) qWorst = q.boosts;
    }
    CHECK(qWorst <= 1, "drift: rolling every 4 ticks charged %d, %d boosts in one run", qMax, qWorst);
    // A tap on a charged arc: one boost, with the tap (the slingshot).
    Arc t = arcRun(12, 4, 150, 0, 37);
    CHECK(t.boosts == 1 && t.withTap == 1 && t.boostAt == 37, "drift: a tap on a charged arc: %d boosts, %d with the tap, at %d", t.boosts, t.withTap, t.boostAt);
    // give() clears the charge: a charge that holds (his slide across the pad
    // too slow to drift), then the ball pitched to the back that tick.
    for (int pitchIt = 0; pitchIt < 2; pitchIt++) {
        freeRunner(23, 0);
        play.m[QB].vx = 200; play.charge = 30;
        if (pitchIt) {
            Ball &b = play.b;
            play.carrier = -1; b.state = B_AIR; b.holder = -1; b.target = RB; b.t = 7; b.T = 8; b.peak = 1;
            b.x0 = b.x1 = play.m[RB].x; b.y0 = b.y1 = play.m[RB].y;
        }
        Pad up = {0, -1, 0, 0, 0, 0};
        step(play, up);
        if (pitchIt) CHECK(play.human == RB && !play.charge && !(play.events & V_BOOST), "drift: give() kept the charge (%d, human %d)", play.charge, play.human);
        else CHECK(play.charge == 30, "drift: the slow slide did not hold the charge (%d)", play.charge);
    }
    printf("drift: straight slip %d; a 90-degree snap: charge %d, %d green ticks; a U-turn every 12: charge %d, %d green + %d rainbow, peak %d %% of top, boost at %d (push %d); "
           "the cutback: boost at %d; rolling every 4: charge %d, %d boosts in 7 runs; the slingshot: push %d\n",
           s.slipMax, snap90.maxCharge, snap90.green, u.maxCharge, u.green, u.rainbow, u.peak * 100 / QB_TOP, u.boostAt, (int)dist(u.pushX, u.pushY),
           c.boostAt, qMax, qBoosts, (int)dist(t.pushX, t.pushY));
}

// 13. The kick catch: kickoffs and punts at every power, returners of speed
// 6-11. kicks() puts the safety on the ball as it comes down; the hang (at
// least his run to the spot at a tick per 512) must have him there already,
// within a yard on that tick (his place before the warp: where he was plus
// the step he took), so the catch never visibly warps him.
static void kickCatch() {
    int kicks = 0, far = 0; int32_t worst = 0;
    for (uint8_t c = PUNT; c <= KICKOFF; c = (uint8_t)(c + KICKOFF - PUNT))
        for (uint8_t sp = 6; sp <= 11; sp++)
            for (int q = 0; q < 256; q++) {
                Side ret = {sp, 8, 8};
                int32_t los = GOAL_OWN + (c == KICKOFF ? 35 : 25) * YD;
                setup(play, c, 0, los, MID_X, los + 30 * YD, avg, ret, 2, (uint32_t)q * 2654435761u + sp);
                play.kickPower = (uint8_t)q;
                snap(play);
                Pad pad = {0, 0, 0, 0, 0, 0};
                int32_t px = 0, py = 0;
                while (play.phase == 1 && play.tick < 1600) {
                    px = play.m[S].x; py = play.m[S].y;
                    step(play, pad);
                    if (!(play.events & V_CATCH)) continue;
                    const Man &s = play.m[S];
                    int32_t d = dist(px + s.vx - play.b.x1, py + s.vy - play.b.y1);
                    kicks++;
                    if (d > worst) worst = d;
                    if (d > YD) far++;
                    break;
                }
            }
    printf("kick catch: %d kicks fielded (kickoffs and punts, power 0-255, speed 6-11); the returner at most %.2f yd off the ball, %d over a yard\n",
           kicks, worst / (double)YD, far);
    CHECK(kicks > 2800 && !far, "kick catch: %d of %d kicks fielded with the returner over a yard off (worst %.2f yd)", far, kicks, worst / (double)YD);
}

// 14. The flight: one dive at the carrier, the tier forced, at closing speeds
// from about 150 (from behind) to 1650 (head on): the flight grows with the
// closing speed (head on always farther than from behind), at most 36 px; a
// crush head on at 1200+ at least 24 px (two sprites); the spot is where they
// met, unmoved by the flight; he is at rest by S40, about at his rest point g.
struct Flight { int px, restS, err, rider; bool spot; };
static Flight flightRun(int16_t cvy, int16_t dvy, uint8_t tier) {
    Flight f = {-1, 0, 0, 0, false};
    for (uint32_t s = 1; s < 60; s++) {
        int32_t los = GOAL_OWN + 30 * YD;
        setup(play, QBRUN, CLOSE, los, MID_X, los + 30 * YD, avg, avg, 2, s);
        snap(play);
        for (int i = 0; i < N; i++) { Man &m = play.m[i]; m.mate = -1; m.cool = 0; m.st = i == QB || i == LB ? 0 : STUN; }
        play.tick = 100; play.crossed = 1;
        Man &c = play.m[QB], &d = play.m[LB];
        c.x = MID_X; c.y = los + 10 * YD; c.vx = 0; c.vy = cvy;
        d.act = A_AIR; d.at = 5; d.mate = QB; d.fl = 0; d.st = DIVING | LUNGE; d.vx = 0; d.vy = dvy;
        d.x = c.x; d.y = c.y + cvy - dvy * 15 / 16 * 3;      // his hands (2 ticks ahead) on the carrier next tick
        forceTier = tier;
        Pad pad = {0, 0, 0, 0, 0, 0};
        step(play, pad);
        forceTier = 0;
        if (!(play.events & V_TACKLE) || play.tier != tier) continue;
        int32_t cx = c.x, cy = c.y, gx = c.gx, gy = c.gy, ex = play.endX, ey = play.endY;
        uint8_t end = play.end;
        f.rider = d.act == A_RIDE;
        for (int t = 1; t <= 150; t++) {
            settle(play, pad);
            if (!f.restS && c.act == A_LIE && !c.vx && !c.vy) f.restS = t;
        }
        f.px = (int)(dist(c.x - cx, c.y - cy) / 640);
        f.err = (int)(dist(c.x - gx, c.y - gy) / 640);
        // The spot: where they met (his x; his y on with his run, up to a yard), the same after the flight.
        f.spot = play.end == end && play.endX == ex && play.endY == ey && ex == cx && ey - cy <= YD && cy - ey <= YD;
        return f;
    }
    return f;
}
static void flightTest() {
    static const int16_t PAIR[5][2] = {{500, 650}, {300, 900}, {0, 920}, {-200, 1050}, {-500, 1150}};   // the carrier's vy, the diver's
    printf("flight: px, S at rest, px off the rest point (r: the tackler rides him)\n");
    printf("  closing about       150         600         920         1250        1650\n");
    for (uint8_t tier = 1; tier <= 4; tier++) {
        printf("  tier %u      ", tier);
        int last = -1;
        for (int k = 0; k < 5; k++) {
            Flight f = flightRun(PAIR[k][0], PAIR[k][1], tier);
            int cl = PAIR[k][1] - PAIR[k][0];
            printf("  %2d S%-2d %d%s  ", f.px, f.restS, f.err, f.rider ? "r" : " ");
            CHECK(f.px >= 0, "flight: tier %u closing %d: no tackle", tier, cl);
            CHECK(f.px >= last, "flight: tier %u closing %d flies %d px, less than %d slower", tier, cl, f.px, last);
            CHECK(f.px <= 36 && f.restS && f.restS <= 40 && f.spot, "flight: tier %u closing %d: %d px, at rest S%d, spot %d", tier, cl, f.px, f.restS, f.spot);
            if (k >= 3 && tier >= 3) CHECK(f.px >= 24, "flight: a tier %u crush head on at %d flies %d px", tier, cl, f.px);
            if (k == 4) CHECK(f.px > 0 && f.px > flightRun(PAIR[0][0], PAIR[0][1], tier).px, "flight: tier %u head on no farther than from behind", tier);
            last = f.px;
        }
        printf("\n");
    }
}

int main(int argc, char **argv) {
    // --trace CALL DEFENSE [seed]: one play, positions every 4 ticks (tools/trace.py draws it).
    if (argc > 3 && !strcmp(argv[1], "--trace")) {
        int32_t los = GOAL_OWN + 30 * YD;
        setup(play, (uint8_t)atoi(argv[2]), (uint8_t)atoi(argv[3]), los, MID_X, los + 30 * YD, avg, avg, 2, argc > 4 ? (uint32_t)atoi(argv[4]) : 99u);
        printf("LOS %d %d\n", (int)(los / 256), (int)(MID_X / 256));
        snap(play);
        Pad pad = {0, 0, 0, 0, 0, 0};
        unsigned ev = play.events;
        while (play.phase == 1 && play.tick < 1600) {
            printf("T %d %d %d %d %d %d %u", play.tick, (int)(play.b.x / 256), (int)(play.b.y / 256), (int)(play.b.z / 256), play.b.state, play.carrier, ev);
            for (int i = 0; i < N; i++) printf(" %d %d %d %d", (int)(play.m[i].x / 256), (int)(play.m[i].y / 256), play.m[i].pose, play.m[i].st);
            printf("\n");
            ev = 0;
            for (int k = 0; k < 4 && play.phase == 1; k++) { step(play, pad); ev |= play.events; }
        }
        printf("END %d %d %d turnover %d\n", play.end, (int)(play.endX / 256), (int)(play.endY / 256), play.turnover);
        return 0;
    }
    bool quick = argc > 1 && !strcmp(argv[1], "--quick");
    rulesTests();
    matchups(quick ? 30 : 200, !quick);
    double cpuYds, mashYds, timerYds, sprintYds, driftYds;
    double cpu = games(quick ? 4 : 40, CPU, &cpuYds);
    CHECK(quick || (cpu >= 6 && cpu <= 11), "CPU against CPU scores %.1f points a team, want 6-11", cpu);
    games(quick ? 4 : 20, MASHER, &mashYds);
    CHECK(quick || mashYds >= 0, "the masher's side gains %.2f yards a play, want 0 or more", mashYds);
    // The scripted humans: timing beats the CPU's own carrier, sprinting the
    // masher; the zigzag beats the CPU's straight-line dive aim (free taps: by a lot).
    games(quick ? 4 : 40, TIMER, &timerYds);
    games(quick ? 4 : 40, SPRINTER, &sprintYds);
    printf("zoomBot: the sprinter (up, B every 10) scores %.1f points a game, the CPU %.1f a team\n", pts0, cpu);
    games(quick ? 4 : 40, DRIFTER, &driftYds);
    CHECK(quick || timerYds >= cpuYds, "the timing bot gains %.2f yards a play, the CPU's carrier %.2f", timerYds, cpuYds);
    CHECK(quick || sprintYds >= mashYds, "the sprinter gains %.2f yards a play, the masher %.2f", sprintYds, mashYds);
    // Free taps break the drifter away (B every 10 and his zigzag's boosts): the
    // bound only catches a runaway (it was under 12 with the tap meter).
    CHECK(quick || (driftYds >= sprintYds && driftYds < 45), "the drifter gains %.2f yards a play, want the sprinter's %.2f to 45", driftYds, sprintYds);
    snapTest();
    perfectJuke();
    tapTest();
    heavyTest();
    zoomTest();
    faceTest();
    mashJuke();
    straightTest();
    driftTest();
    kickCatch();
    flightTest();
    hitstopReset();
    determinism();
    settleChecks();
    // Again with a human who steers and taps B in half the plays.
    steerAll = true;
    printf("(steering, tapping humans) ");
    determinism();
    settleChecks();
    printf("(steering) the human's drift fired %ld boosts\n", steerBoosts);
    CHECK(steerBoosts > 0, "the steering human never drifted to a boost");
    steerAll = false;
    tierShares(quick ? 1000 : 6000, !quick);
    printf(failures ? "FAILED %d\n" : "OK\n", failures);
    return failures ? 1 : 0;
}
