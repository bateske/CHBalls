// BLPachinko host tests: the nails, balls that stay on the board and never
// stick, weak shots refunded, the start pocket reachable at the sweet power,
// the reels' odds, FEVER rounds paying out.
//   chgame test            (graphics-free, -DCHTEST)
//   chgame test sweep      also prints a power sweep (tuning)
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "../../Pachi.h"

using namespace pachi;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static bool onBoard(const Ball &b) {
    int32_t x = b.x / 256, y = b.y / 256;
    if (x < BR - 2 || x > W - BR + 2 || y < 0) return false;
    if (y > ARC_CY) {
        int32_t dx = x - ARC_CX, dy = y - ARC_CY;
        if (dx * dx + dy * dy > (ARC_R - BR + 3) * (ARC_R - BR + 3)) return false;
    }
    // never inside the display
    if (x > DISP_X0 + 2 && x < DISP_X1 - 2 && y > DISP_Y0 + 2 && y < DISP_Y1 - 2) return false;
    return true;
}

struct Stats {
    int launched, refunds, outs, starts, pockets[NPOCKETS], spins, fevers, gates;
    int32_t paid;
    int maxLive, stuckTicks;
};

// Fire n balls at a power and run until the board is empty.
static Stats session(uint8_t power, int n, uint32_t seed, bool checkBoard, int32_t stash = 100000) {
    Game g;
    newGame(g, seed, stash);
    Stats s;
    memset(&s, 0, sizeof s);
    int fired = 0, t = 0;
    while ((fired < n || g.nlive) && t < n * 60 + 6000) {
        bool f = fired < n;
        if (tick(g, f, power)) fired++;
        pour(g, 50);
        t++;
        for (uint8_t i = 0; i < g.nevents; i++) {
            const Event &e = g.events[i];
            if (e.type == E_REFUND) s.refunds++;
            if (e.type == E_OUT) s.outs++;
            if (e.type == E_POCKET) { s.pockets[e.a]++; s.paid += e.b; }
            if (e.type == E_SPIN) s.spins++;
            if (e.type == E_FEVER) s.fevers++;
            if (e.type == E_GATE) s.gates++;
        }
        if (g.nlive > s.maxLive) s.maxLive = g.nlive;
        if (checkBoard) {
            for (uint8_t i = 0; i < MAX_BALLS; i++) {
                const Ball &b = g.balls[i];
                if (!(b.flags & LIVE)) continue;
                if (!onBoard(b)) {
                    CHECK(false, "power %u seed %u: ball %u off the board at %d,%d (t %d)", power, seed, i, b.x / 256,
                          b.y / 256, t);
                    return s;
                }
            }
        }
    }
    s.launched = fired;
    s.starts = s.pockets[P_START];
    CHECK(g.nlive == 0, "power %u: %d balls still on the board after %d ticks", power, g.nlive, t);
    for (uint8_t i = 0; i < MAX_BALLS && g.nlive; i++)
        if (g.balls[i].flags & LIVE)
            printf("  stuck at %d,%d v %d,%d\n", g.balls[i].x / 256, g.balls[i].y / 256, g.balls[i].vx, g.balls[i].vy);
    return s;
}

static void testPins() {
    buildPins();
    printf("nails: %u\n", npins);
    CHECK(npins > 100 && npins <= MAX_PINS, "nail count %u", npins);
    for (uint8_t i = 1; i < npins; i++) CHECK(pinY[i - 1] <= pinY[i], "nails not sorted at %u", i);
    for (uint8_t b = 0; b < NBANDS; b++)
        for (uint8_t p = bandStart[b]; p < bandStart[b + 1]; p++)
            CHECK(pinY[p] / BAND == b, "nail %u in band %u has y %d", p, b, pinY[p]);
    // no two nails closer than a ball can pass ... or touching
    for (uint8_t i = 0; i < npins; i++)
        for (uint8_t j = i + 1; j < npins; j++) {
            int32_t dx = pinX[i] - pinX[j], dy = pinY[i] - pinY[j];
            // 12 mm or more leaves room to pass or roll off; the roads' nails stand
            // 9-10 mm apart on purpose (a rail a ball rolls along)
            int32_t d2 = dx * dx + dy * dy;
            CHECK(d2 >= 12 * 12 || (d2 >= 9 * 9 && d2 <= 10 * 10), "nails %u and %u too close (%d,%d) (%d,%d)", i, j, pinX[i], pinY[i],
                  pinX[j], pinY[j]);
        }
}

static void testClear() {
    // the whole knob is aim: even the weakest shot clears the rail
    Stats s = session(0, 30, 3, true);
    printf("power 0: %d refunds of %d\n", s.refunds, s.launched);
    CHECK(s.refunds == 0, "the weakest ball should clear the rail (%d of %d came back)", s.refunds, s.launched);
}

static void testBoard() {
    for (int p = 40; p <= 255; p += 43) {
        Stats s = session((uint8_t)p, 150, (uint32_t)p, true);
        CHECK(s.refunds + s.outs + s.pockets[0] + s.pockets[1] + s.pockets[2] + s.pockets[3] + s.pockets[4] +
                      s.pockets[5] == s.launched,
              "power %d: balls lost track of", p);
    }
}

static void testSweet() {
    Stats s = session(machine.sweet, 600, 11, false);
    double ret = (double)(s.paid - 6 * s.pockets[P_TULIP]) / (s.launched - s.refunds);
    printf("sweet power %u: %d balls, %d starts (1 in %.1f), paid %d (%.2f a ball), gates %d, refunds %d, max live %d\n",
           machine.sweet, s.launched, s.starts, s.starts ? (double)s.launched / s.starts : 0.0, s.paid, ret, s.gates, s.refunds,
           s.maxLive);
    CHECK(s.starts * 40 > s.launched, "the start pocket is too hard to reach at the sweet power (%d in %d)", s.starts,
          s.launched);
    CHECK(s.starts * 5 < s.launched, "the start pocket is too easy (%d in %d)", s.starts, s.launched);
    CHECK(s.refunds * 10 < s.launched, "too many refunds at the sweet power (%d)", s.refunds);
}

static void sweep() {
    for (int p = 0; p <= 255; p += 15) {
        Stats s = session((uint8_t)p, 400, (uint32_t)p + 5, false);
        int played = s.launched - s.refunds;
        printf("power %3d: refund %3d start %3d side %3d/%3d low %3d/%3d gate %3d tulip %3d base/ball %.2f\n", p,
               s.refunds, s.pockets[0], s.pockets[1], s.pockets[2], s.pockets[3], s.pockets[4], s.gates, s.pockets[5],
               played ? (double)(s.paid - 6 * s.pockets[5]) / played : 0.0);
    }
}

static void testReels() {
    // force spins and count the outcomes
    Game g;
    newGame(g, 99, 0);
    int fevers = 0, reaches = 0, spins = 0;
    for (int k = 0; k < 3000; k++) {
        g.hold = 1;
        g.roundsLeft = 0;
        int t = 0;
        do {
            tick(g, false, 0);
            for (uint8_t i = 0; i < g.nevents; i++) {
                if (g.events[i].type == E_FEVER) fevers++;
                if (g.events[i].type == E_REACH) reaches++;
                if (g.events[i].type == E_SPIN) spins++;
            }
            t++;
        } while ((g.reelState != R_IDLE || g.hold) && t < 1000);
        CHECK(t < 1000, "the reels never stopped");
        // the reels show the target
        for (int r = 0; r < 3; r++)
            CHECK(g.reelPos[r] == (g.target[r] - 1) * 16, "reel %d stopped off its symbol", r);
        if (g.target[0] == g.target[1] && g.target[1] == g.target[2]) {
            CHECK(g.roundsLeft == (g.target[0] == 7 ? machine.superRounds : machine.feverRounds), "a FEVER should give its rounds");
        }
    }
    printf("reels: %d spins, %d reach, %d fever (1 in %.1f)\n", spins, reaches, fevers, (double)spins / fevers);
    CHECK(fevers * 1000 > spins * (machine.feverOdds - 25) && fevers * 1000 < spins * (machine.feverOdds + 25), "FEVER odds off: %d in %d", fevers, spins);
    CHECK(reaches * 3 < spins && reaches * 5 > spins, "REACH odds off: %d in %d", reaches, spins);
}

static void testFever() {
    Game g;
    newGame(g, 5, 2000);
    g.roundsLeft = machine.feverRounds;
    g.roundT = 0;
    int rounds = 0, tulip = 0, t = 0;
    bool ended = false;
    int32_t before = g.stash;
    while (!ended && t < 60 * 120) {
        tick(g, true, machine.right);
        pour(g, 4);
        for (uint8_t i = 0; i < g.nevents; i++) {
            if (g.events[i].type == E_ROUND) rounds++;
            if (g.events[i].type == E_POCKET && g.events[i].a == P_TULIP) tulip++;
            if (g.events[i].type == E_FEVER_END) ended = true;
        }
        t++;
    }
    printf("fever: %d rounds, %d tulip balls, %d ticks, net %+d balls\n", rounds, tulip, t,
           (int)(g.stash + g.pending - before));
    CHECK(ended && rounds == machine.feverRounds, "the FEVER should run its rounds (%d)", rounds);
    CHECK(tulip >= machine.feverRounds * 4, "the open tulip should catch balls (%d)", tulip);
    CHECK(g.stash + g.pending > before, "a FEVER should win balls");
}

// "econ L R S [n]": whole sessions from 100 balls, aiming at power L, at R
// while a FEVER is on, S = 1 holding fire while the tulip is shut in a FEVER.
// A high-score session plays to bust (or 3000 balls); a race plays 120 s.
struct Policy { uint8_t left, right; bool stop; uint8_t gate; };
// A hand on the knob: it reacts after 20 ticks and turns 3 a tick (the knob's held speed).
static int knobPos, knobWant, knobDelay;
static void knobReset(uint8_t p) { knobPos = knobWant = p; knobDelay = 0; }
static bool policyFire(const Game &g, const Policy &p, uint8_t &power) {
    int want = inFever(g) ? p.right : (p.gate && !g.wingsT) ? p.gate : p.left;
    if (want != knobWant) { knobWant = want; knobDelay = 20; }
    if (knobDelay) knobDelay--;
    else if (knobPos < knobWant) knobPos = knobPos + 3 > knobWant ? knobWant : knobPos + 3;
    else if (knobPos > knobWant) knobPos = knobPos - 3 < knobWant ? knobWant : knobPos - 3;
    power = (uint8_t)knobPos;
    if (p.stop && g.roundsLeft && !g.tulipOpen) return false;
    return true;
}
static int cmpInt(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static const int MAXS = 1000;
static int peaks[MAXS], races[MAXS];
// Optional beginner's luck for economy probes.
static uint8_t firstRig;
static void econ(const Policy &pol, int sessions, bool quiet = false) {
    long launched = 0, fevers = 0, reach[4] = {0, 0, 0, 0}, played = 0, paid = 0;
    static const int LV[4] = {200, 250, 300, 400};
    int race[400];
    for (int k = 0; k < sessions; k++) {
        Game g;
        newGame(g, (uint32_t)k * 77 + 1);
        g.rig = firstRig;
        knobReset(pol.left);
        int peak = 0, t = 0;
        while ((g.stash > 0 || g.nlive || g.pending) && g.launched < 3000 && t < 400000 && !(quiet && peak >= 500)) {
            uint8_t pw;
            bool f = policyFire(g, pol, pw);
            tick(g, f, pw);
            pour(g, 4);
            for (uint8_t i = 0; i < g.nevents; i++) {
                if (g.events[i].type == E_REFUND) played--;
                if (g.events[i].type == E_POCKET) paid += g.events[i].b;
            }
            if (g.stash + g.pending > peak) peak = g.stash + g.pending;
            t++;
        }
        for (int l = 0; l < 4; l++) reach[l] += peak >= LV[l];
        launched += g.launched;
        played += g.launched;
        fevers += g.fevers;
        // the race: 120 s of fire, then the board drains
        newGame(g, (uint32_t)k * 77 + 1);
        g.rig = firstRig;
        knobReset(pol.left);
        t = 0;
        while (t < 7200 || g.nlive || g.pending) {
            uint8_t pw;
            bool f = policyFire(g, pol, pw) && t < 7200;
            tick(g, f, pw);
            pour(g, 4);
            t++;
            if (t > 7200 + 6000) break;
        }
        if (k < 400) race[k] = g.stash + g.pending;
        if (k < MAXS) { races[k] = g.stash + g.pending; peaks[k] = peak; }
    }
    int n = sessions < 400 ? sessions : 400;
    qsort(race, n, sizeof race[0], cmpInt);
    if (quiet) return;
    printf("econ L%u R%u%s G%u: %.0f balls/session, 1 FEVER per %.0f balls, return %.2f; peak>=200 %ld%% 250 %ld%% 300 %ld%% 400 "
           "%ld%%; race q25/50/75 %d/%d/%d\n",
           pol.left, pol.right, pol.stop ? " stop" : "", pol.gate, (double)launched / sessions,
           fevers ? (double)launched / fevers : 0.0, (double)paid / played, reach[0] * 100 / sessions,
           reach[1] * 100 / sessions, reach[2] * 100 / sessions, reach[3] * 100 / sessions, race[n / 4], race[n / 2],
           race[3 * n / 4]);
}

// "dump P": the nails and every ball position at power P, for tools/plot.py.
static void dump(uint8_t power) {
    FILE *f = fopen("out/dump.txt", "w");
    if (!f) return;
    buildPins();
    for (uint8_t i = 0; i < npins; i++) fprintf(f, "N %d %d\n", pinX[i], pinY[i]);
    Game g;
    newGame(g, 1, 100000);
    for (int t = 0; t < 60 * 60; t++) {
        tick(g, t < 60 * 50, power);
        pour(g, 50);
        for (uint8_t i = 0; i < MAX_BALLS; i++)
            if (g.balls[i].flags & LIVE) fprintf(f, "B %d %d\n", g.balls[i].x / 256, g.balls[i].y / 256);
    }
    fclose(f);
}

// "map [n]": what each power does, with the reels held still: the start
// pocket shut and with the wings open, the gate, the open tulip, where the
// ball turns over at the top (apex x, mm), and how long a ball takes to
// reach the start pocket. The knob's meaning, in numbers.
struct MapRow { int fired, refunds, start, gate, tulip, side, low, apexN, flightN; long apexX, apexX2, flight, entryT, life, paid; int lifeN; };
static MapRow mapPower(uint8_t power, int n, int mode) {
    // mode 0: as is; 1: wings held open; 2: tulip held open
    MapRow m;
    memset(&m, 0, sizeof m);
    Game g;
    newGame(g, (uint32_t)power * 31 + 7, 100000);
    int32_t born[MAX_BALLS];
    bool apexSeen[MAX_BALLS], wasLive[MAX_BALLS] = {};
    int32_t lastX[MAX_BALLS] = {}, lastY[MAX_BALLS] = {};
    int t = 0;
    while ((m.fired < n || g.nlive) && t < n * 60 + 6000) {
        g.wingsT = mode == 1 ? 200 : 0;          // shut unless held open (every gate pass counts)
        if (mode == 2) g.tulipOpen = true;
        bool f = m.fired < n;
        int32_t prevVy[MAX_BALLS];
        for (uint8_t i = 0; i < MAX_BALLS; i++) prevVy[i] = g.balls[i].vy;
        if (tick(g, f, power)) m.fired++;
        g.hold = 0;
        pour(g, 50);
        t++;
        for (uint8_t i = 0; i < g.nevents; i++) {
            const Event &e = g.events[i];
            if (e.type == E_LAUNCH) { born[e.a] = t; apexSeen[e.a] = false; }
            if (e.type == E_REFUND) m.refunds++;
            if (e.type == E_GATE) m.gate++;
            if (e.type == E_POCKET) {
                m.paid += e.b;
                if (e.a == P_START) m.start++;
                else if (e.a == P_TULIP) m.tulip++;
                else if (e.a <= 2) m.side++;
                else m.low++;
            }
        }
        for (uint8_t i = 0; i < MAX_BALLS; i++) {
            const Ball &b = g.balls[i];
            if (!(b.flags & LIVE) || apexSeen[i]) continue;
            // where the ball comes down into the field (crosses y = 330 falling)
            if (b.y < 365 * 256 && b.x > 40 * 256 && b.vy < 0 && lastY[i] >= 365) {
                apexSeen[i] = true;
                m.apexX += b.x / 256;
                m.apexX2 += (long)(b.x / 256) * (b.x / 256);
                m.entryT += t - born[i];
                m.apexN++;
            }
        }
        for (uint8_t i = 0; i < MAX_BALLS; i++) {
            if (wasLive[i] && !(g.balls[i].flags & LIVE)) { m.life += t - born[i]; m.lifeN++; }
            // a ball gone from beside the start pocket was caught by it
            if (wasLive[i] && !(g.balls[i].flags & LIVE) && lastX[i] > 186 && lastX[i] < 214 && lastY[i] > 180 &&
                lastY[i] < 204) { m.flight += t - born[i]; m.flightN++; }
            wasLive[i] = g.balls[i].flags & LIVE;
            lastX[i] = g.balls[i].x / 256; lastY[i] = g.balls[i].y / 256;
        }
    }
    return m;
}

static void mapLeft(int n, int lo, int hi, int step) {
    for (int p = lo; p <= hi; p += step) {
        MapRow a = mapPower((uint8_t)p, n, 0);
        int pa = a.fired - a.refunds;
        printf("power %3d: start 1 in %5.1f (%.1f%%), base return %.2f\n", p, a.start ? (double)pa / a.start : 0.0,
               100.0 * a.start / pa, (double)a.paid / pa);
    }
}

// The knob is the aim: the left feeds the start pocket, the right the
// tulip, and the drop mark tells the truth.
static void testAim() {
    MapRow l = mapPower(machine.sweet, 600, 0), r = mapPower(machine.right, 600, 0), lt = mapPower(machine.sweet, 600, 2), rt = mapPower(machine.right, 600, 2);
    printf("aim: start pocket 1 in %.1f at machine.sweet, 1 in %.1f at machine.right; open tulip %.0f%% at machine.sweet, %.0f%% at machine.right\n",
           (double)l.fired / (l.start ? l.start : 1), (double)r.fired / (r.start ? r.start : 1), 100.0 * lt.tulip / lt.fired,
           100.0 * rt.tulip / rt.fired);
    CHECK(l.start > 4 * r.start, "aiming left should feed the start pocket (%d vs %d)", l.start, r.start);
    CHECK(rt.tulip * 10 > rt.fired * 6 && lt.tulip * 10 < lt.fired, "the tulip should be fed from the right (%d / %d)",
          rt.tulip, lt.tulip);
    for (int p = 0; p <= 255; p += 51) {
        MapRow m = mapPower((uint8_t)p, 200, 0);
        int x = m.apexN ? (int)(m.apexX / m.apexN) : -1;
        CHECK(x > dropX((uint8_t)p) - 16 && x < dropX((uint8_t)p) + 16, "power %d: balls come down at %d, the mark says %d", p,
              x, dropX((uint8_t)p));
    }
}

static void mapAll(int n) {
    printf("power  refund  start%%  wings%%  gate%%  tulip%%  side%%  low%%  entryX  sd  flight  entryT  life\n");
    for (int p = 0; p <= 255; p += 10) {
        MapRow a = mapPower((uint8_t)p, n, 0), w = mapPower((uint8_t)p, n, 1), tu = mapPower((uint8_t)p, n, 2);
        int pa = a.fired - a.refunds, pw = w.fired - w.refunds, pt = tu.fired - tu.refunds;
        if (pa <= 0) { printf("%5d  %6d   (all refunded)\n", p, a.refunds); continue; }
        printf("%5d  %6d  %6.1f  %6.1f  %5.1f  %6.1f  %5.1f  %4.1f  %6ld  %3d  %5ld  %5ld  %5ld\n", p, a.refunds, 100.0 * a.start / pa,
               pw > 0 ? 100.0 * w.start / pw : 0.0, 100.0 * a.gate / pa, pt > 0 ? 100.0 * tu.tulip / pt : 0.0,
               100.0 * a.side / pa, 100.0 * a.low / pa, a.apexN ? a.apexX / a.apexN : -1,
               a.apexN ? (int)sqrt((double)a.apexX2 / a.apexN - (double)(a.apexX / a.apexN) * (a.apexX / a.apexN)) : 0,
               w.flightN ? w.flight / w.flightN : -1, a.apexN ? a.entryT / a.apexN : -1, a.lifeN ? a.life / a.lifeN : -1);
    }
}

extern void loadTestMachine();
static void testMachineData() {
    const Machine original=machine;
    machine.stash=137;
    machine.launchEvery=99;
    machine.pockets[P_START]={150,180,K_START,3,11,7,9};
    CHECK(validMachine(),"valid relocated pocket rejected");
    Game g;
    newGame(g,7);
    CHECK(g.stash==137,"machine starting stash ignored");
    g.balls[0]={150*256,181*256,0,-256,LIVE,0}; g.nlive=1;
    tick(g,false,40);
    CHECK(g.starts==1 && g.pending==7 && g.won==7,"relocated SD pocket/payout ignored");
    newGame(g,7);tick(g,true,40);
    CHECK(g.launchCool==99,"machine launch cadence ignored");
    machine.pins=1; pinX[0]=200;pinY[0]=380;
    machine.walls=1;machine.extraWalls[0]={80,80,120,80};buildPins();
    newGame(g,7);g.balls[0]={100*256,85*256,0,-300,LIVE,0};g.nlive=1;
    tick(g,false,40);
    CHECK(g.balls[0].vy>0,"SD extra wall did not bounce ball");
    machine=original;loadTestMachine();
}
int main(int argc, char **argv) {
    loadTestMachine();
    testMachineData();
    if (argc > 5 && !strcmp(argv[1], "left")) {
        mapLeft(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]));
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "map")) { mapAll(argc > 2 ? atoi(argv[2]) : 400); return 0; }
    if (argc > 2 && !strcmp(argv[1], "econ")) {
        Policy p = {(uint8_t)atoi(argv[2]), (uint8_t)(argc > 3 ? atoi(argv[3]) : atoi(argv[2])),
                    argc > 4 && atoi(argv[4]) != 0, (uint8_t)(argc > 5 ? atoi(argv[5]) : 0)};
        econ(p, argc > 6 ? atoi(argv[6]) : 60);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "dump")) { dump((uint8_t)atoi(argv[2])); return 0; }
    bool doSweep = argc > 1 && !strcmp(argv[1], "sweep");
    testPins();
    testClear();
    testBoard();
    testSweet();
    testAim();
    testReels();
    testFever();
    if (doSweep) sweep();
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("all passed\n");
    return 0;
}
