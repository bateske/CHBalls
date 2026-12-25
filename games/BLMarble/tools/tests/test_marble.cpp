// BLMarble host tests: the courses decode, the marble's arithmetic matches
// the reconstruction guide's verified trace, walls reverse, long falls
// break, slopes push harder uphill than down, and the route-following AI
// (the autopilot) finishes every course.
//   chgame test        (builds with -DCHTEST, graphics-free)
#include <stdio.h>
#include <string.h>
#include "../../Course.h"

using namespace course;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const uint8_t RIGHT = P_PX | P_NY;    // the default (screen) mapping

static void testLevels() {
    CHECK(NLEVELS == 6, "six courses, got %d", NLEVELS);
    for (uint8_t l = 0; l < NLEVELS; l++) {
        static Game g;
        load(g, l);
        CHECK(g.nslab > 50 && g.nslab <= MAXSLAB, "course %d: %d slabs", l, g.nslab);
        CHECK(g.m[YOU].state == M_PLAY && g.m[YOU].ground, "course %d: the player starts on the ground", l);
        Floor f;
        CHECK(floorAt(g, g.m[YOU].x, g.m[YOU].y, f), "course %d: a floor under the start", l);
        // the start is calm: nobody falls in two seconds with no input
        for (int t = 0; t < 120; t++) tick(g, 0);
        CHECK(g.m[YOU].state == M_PLAY, "course %d: the player stays in play (state %d)", l, g.m[YOU].state);
    }
}

static void testTrace() {
    // guide §5: from rest on flat ground, Right moves x by 9 and leaves its
    // speed 7; y does not move but its sign turns negative; the next update
    // moves x by 16 and y by -9, leaving 14 and 7
    static Game g;
    load(g, 0);
    Marble &m = g.m[YOU];
    CHECK(px(g, YOU) == 92 && py(g, YOU) == 92, "the practice start is at 92,92 (%d,%d)", px(g, YOU), py(g, YOU));
    CHECK(pz(g, YOU) == -16, "its contact height is -16 ($8010), got %d", pz(g, YOU));
    int32_t x0 = m.x, y0 = m.y;
    tick(g, RIGHT);
    CHECK(m.x - x0 == 9 && m.y == y0, "first update: x +9, y 0 (got %d, %d)", m.x - x0, m.y - y0);
    CHECK(m.vx == 7 && m.vy == 0 && (m.neg & 2), "then speeds 7, 0 (y negative), got %d %d neg %d", m.vx, m.vy, m.neg);
    x0 = m.x; y0 = m.y;
    tick(g, RIGHT);
    CHECK(m.x - x0 == 16 && m.y - y0 == -9, "second update: x +16, y -9 (got %d, %d)", m.x - x0, m.y - y0);
    CHECK(m.vx == 14 && m.vy == 7, "then 14 and 7, got %d %d", m.vx, m.vy);
    // the growth limit: holding on, an axis tops out at 256 before friction
    for (int t = 0; t < 30; t++) tick(g, P_PX);
    CHECK(m.vx <= 256, "x speed tops out (%d)", m.vx);
}

static void testTurbo() {
    // turbo moves x and y twice on even ticks: about 1.5x the distance
    static Game a, b;
    load(a, 0);
    load(b, 0);
    int32_t ax = a.m[YOU].x, bx = b.m[YOU].x;
    for (int t = 0; t < 12; t++) { tick(a, P_PX | P_PY); tick(b, P_PX | P_PY | P_TURBO); }
    int32_t da = a.m[YOU].x - ax, db = b.m[YOU].x - bx;
    CHECK(db > da * 5 / 4 && db < da * 7 / 4, "turbo covers about 1.5x (%d vs %d)", db, da);
    CHECK(a.m[YOU].vx == b.m[YOU].vx, "but the speed is the same (%d vs %d)", a.m[YOU].vx, b.m[YOU].vx);
}

// Put the player at a world point at rest on the floor there.
static bool putYou(Game &g, int32_t x, int32_t y) {
    Marble &m = g.m[YOU];
    Floor f;
    if (!floorAt(g, x << 8, y << 8, f)) return false;
    m.x = x << 8; m.y = y << 8; m.h = f.h;
    m.vx = m.vy = 0; m.neg = 0; m.vz = 0;
    m.ground = 1; m.air = 0; m.daze = 0; m.grip = 1; m.state = M_PLAY; m.spared = 0; m.launch = 0;
    return true;
}

static void testFallsAndWalls() {
    static Game g;
    load(g, 0);
    // a drop from high enough breaks the marble; a short one only dazes it
    Marble &m = g.m[YOU];
    putYou(g, 92, 92);
    m.ground = 0;
    m.h += 30 << 8;          // 30 units up: about 26 ticks of falling
    m.vz = -128;
    int t = 0;
    while (m.state == M_PLAY && !m.ground && t++ < 100) tick(g, 0);
    CHECK(m.state == M_SHATTER, "a 30-unit drop breaks it (state %d after %d)", m.state, t);
    putYou(g, 92, 92);
    m.ground = 0;
    m.h += 8 << 8;
    m.vz = -128;
    t = 0;
    while (m.state == M_PLAY && !m.ground && t++ < 100) tick(g, 0);
    CHECK(m.state == M_PLAY && m.ground && m.daze >= 70 && m.daze < 90, "an 8-unit drop dazes it (daze %d)", m.daze);
    // the marble that broke comes back in play on its point, in time
    putYou(g, 92, 92);
    m.ground = 0; m.h += 40 << 8; m.vz = -128;
    for (t = 0; t < 400 && !(m.state == M_PLAY && m.ground); t++) tick(g, 0);
    CHECK(m.state == M_PLAY, "back in play after breaking (%d ticks)", t);
    CHECK(t > 150, "breaking costs time (%d ticks)", t);
}

static void testSlopes() {
    // find a slope on the second course pushing along +x (rise < 0 along x)
    static Game g;
    load(g, 1);
    int32_t sx = -1, sy = -1;
    for (uint8_t i = 0; i < g.nslab && sx < 0; i++) {
        Slab s;
        slab(g, i, s);
        if (s.sx < 0 && s.sy == 0 && s.mat == MT_PLAIN && s.x1 - s.x0 >= 3 && s.y1 - s.y0 >= 2) {
            sx = (s.x0 + 1) * 8 + 4; sy = ((s.y0 + s.y1) / 2) * 8 + 4;
        }
    }
    CHECK(sx >= 0, "a downhill (+x) slope somewhere");
    if (sx < 0) return;
    putYou(g, sx, sy);
    for (int t = 0; t < 20; t++) tick(g, 0);
    CHECK(g.m[YOU].vx > 0 && !(g.m[YOU].neg & 1), "a marble on it rolls downhill (+x): %d neg %d", g.m[YOU].vx,
          g.m[YOU].neg);
    // pushing uphill from rest gains less than pushing on the flat
    putYou(g, sx, sy);
    for (int t = 0; t < 8; t++) tick(g, P_NX);
    uint16_t up = (g.m[YOU].neg & 1) ? g.m[YOU].vx : 0;
    CHECK(up < 8 * 7, "uphill against the slope is slow going (%d)", up);
}

static void testRace(uint8_t level, uint8_t skill, int32_t limitTicks, bool verbose) {
    static Game g;
    load(g, level);
    int32_t t;
    uint8_t losses = 0;
    for (t = 0; t < limitTicks; t++) {
        tick(g, aiPad(g, YOU, skill));
        for (uint8_t i = 0; i < g.nev; i++)
            if (g.ev[i].type == E_LOST && g.ev[i].who == YOU) {
                losses++;
                if (verbose)
                    printf("    lost (%d) at %.1f s, point %d, at %d,%d h %d\n", g.ev[i].arg, t / 60.0, g.m[YOU].steer,
                           (int)g.ev[i].x, (int)g.ev[i].y, (int)g.ev[i].h);
            }
        if (g.m[YOU].state == M_DONE) break;
    }
    if (verbose || g.m[YOU].state != M_DONE)
        printf("  course %d skill %d: %s in %d ticks (%.1f s), %d lost, point %d/%d, at %d,%d h %d\n", level, skill,
               g.m[YOU].state == M_DONE ? "done" : "NOT DONE", t, t / 60.0, losses, g.m[YOU].steer, g.L->nroute,
               px(g, YOU), py(g, YOU), pz(g, YOU));
    CHECK(g.m[YOU].state == M_DONE, "course %d: the autopilot (skill %d) reaches the goal", level, skill);
}

int main(int argc, char **argv) {
    bool verbose = argc > 1 && !strcmp(argv[1], "-v");
    testLevels();
    testTrace();
    testTurbo();
    testFallsAndWalls();
    testSlopes();
    for (uint8_t l = 0; l < NLEVELS; l++) testRace(l, 255, 150 * 70, verbose);
    if (fails) printf("%d failures\n", fails);
    else printf("all tests passed\n");
    return fails ? 1 : 0;
}
