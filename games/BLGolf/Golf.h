// BLGolf: clubs, the swing, the ball in the air and on the ground, and the
// rivals' brains (no graphics, host-tested).
//
// The ball lives in Q16 decimetres (Course.h's world times 65536) and moves
// once per 60 Hz tick: in the air under gravity, a little drag, the wind
// and the curl a mistimed swing put on it, through trees if it is low
// enough; it lands, bounces and rolls by what is under it (the green
// rolls fast and tilts, the rough grabs, the sand plugs, the water drowns),
// and drops into the cup if it is slow enough when it gets there.
//
// The swing meter gives a power (0..1000 full, up to 1100 overswung) and an
// accuracy error (meter units: 0 = on the mark, + early = slice right,
// - late = hook left). Power maps to distance roughly linearly (the speed
// is the club's top speed times sqrt(power)), so 70% is about 70% of the
// club's distance.
#pragma once
#include <stdint.h>
#include "Course.h"

namespace golf {

using course::Hole;

static const int32_t Q = 65536;
static const int16_t POWER_FULL = 1000, POWER_MAX = 1100, ERR_MAX = 160;
// The swing meter by level (EASY, CLUB, PRO): meter units per tick on the
// way up (the way back runs 5/4 as fast), and the half width of the
// PERFECT window round the mark (snapped to no error).
static const int16_t METER_SPEED[3] = {15, 19, 24}, PERFECT_WIN[3] = {20, 11, 12};
// The scanner on the way up eases like Golf Sunday's: top * (1 - |cos|) of a
// phase that advances SCAN_STEP a tick (65536 per turn). It leaves the bottom
// slowly, runs fastest into the top and bounces there. The return to the mark
// steps on whole multiples of METER_SPEED * 5 / 4, so it always meets it.
static const uint16_t SCAN_STEP[3] = {190, 230, 270};
inline int16_t scanMeter(uint16_t phase, int16_t top) {
    return (int16_t)(top - (fix::iabs(fix::cos16(phase)) * top >> 14));
}

enum Club : uint8_t { DR, W3, I3, I5, I7, I9, PW, SW, PT, CLUBS };

struct ClubInfo {
    char name[3];
    uint16_t loft;          // launch angle, 65536 per turn
    int32_t speed;          // top speed, Q16 dm per tick
    uint8_t keep;           // horizontal speed kept by the first bounce, /256 (spin)
    uint8_t curve;          // how much a mistimed swing curls the ball
    uint16_t yards;         // full shot, carry and roll on the fairway, calm (for the AI and the HUD)
};
#ifdef GOLF_TUNE
extern ClubInfo CLUB[CLUBS];        // the host test's tune mode rewrites the speeds
#else
extern const ClubInfo CLUB[CLUBS];
#endif

enum Mode : uint8_t { REST, FLY, ROLL, HOLED, SPLASH, OUT, PUTTING };

enum : uint16_t {
    EV_LAND = 1,        // first touchdown
    EV_BOUNCE = 2,
    EV_TREE = 4,
    EV_SPLASH = 8,
    EV_OUT = 16,
    EV_HOLED = 32,
    EV_LIP = 64,
    EV_STOP = 128,
    EV_SAND = 256,      // touched down in a bunker
};

struct Ball {
    int32_t x, y, z;        // Q16 dm (z: height of the ball's bottom)
    int32_t vx, vy, vz;     // Q16 dm per tick
    int32_t curl;           // sideways pull while in the air (+ right)
    uint8_t mode, club, bounces;
    uint8_t lipped;         // over the cup without dropping (one lip-out per pass)
    uint16_t ticks;
};

struct Wind { int32_t ax, ay; };    // Q16 dm per tick^2
Wind wind(const Hole &h);

// Power kept from a lie, /256; and whether a club can be played from it.
uint8_t lieMult(uint8_t terrain, uint8_t club);
bool clubAllowed(uint8_t club, uint8_t terrain);
// The club's full distance from this lie (dm).
int32_t clubReach(uint8_t club, uint8_t lie);
// The putter's meter scale for a putt of `d` dm with the putter's `reach`:
// the bar shrinks to the shortest of the reach, 1/2, 1/4, 1/8 that still
// covers the putt (+25%), so a short putt uses the whole bar. Meter power m
// strikes the putt at m >> putShift().
inline uint8_t putShift(int32_t reach, int32_t d) {
    uint8_t k = 0;
    while (k < 3 && reach >> (k + 1) > d + d / 4) k++;
    return k;
}

void place(Ball &b, int32_t xdm, int32_t ydm);
void launch(Ball &b, uint8_t club, uint16_t aim, int16_t power, int16_t err, uint8_t lie);
uint16_t step(Ball &b, const Hole &h, const Wind &w);     // EV_* bits
inline bool moving(const Ball &b) { return b.mode == FLY || b.mode == ROLL || b.mode == PUTTING; }
inline int32_t dmX(const Ball &b) { return b.x >> 16; }
inline int32_t dmY(const Ball &b) { return b.y >> 16; }
int32_t cupDist(const Hole &h, int32_t xdm, int32_t ydm);     // dm
// Green putting: timing decides the result once; step only animates it.
int16_t puttTarget(int32_t distance);
int16_t puttWindow(int32_t distance, uint8_t level);
uint8_t puttChance(int32_t distance, int16_t power, uint8_t level);
void putt(Ball &b, const Hole &h, int16_t power, uint8_t level, uint32_t seed);
// Loose dispersion hint in dm, not a simulated landing boundary.
int32_t aimSpread(int32_t distance, uint8_t club, uint8_t lie, uint8_t mph, uint8_t level);

struct Outcome {
    int32_t x, y;           // where it came to rest (dm)
    int32_t cx, cy;         // where it first touched down (dm)
    uint8_t mode, terrain;
    uint8_t trees;
};
Outcome simulate(const Hole &h, int32_t xdm, int32_t ydm, uint8_t club, uint16_t aim, int16_t power, int16_t err,
                 uint8_t lie, const Wind &w);

// After water or out of bounds: back along the line toward where the shot
// came from, to the first dry, playable ground (and a little more).
void dropPoint(const Hole &h, int32_t x, int32_t y, int32_t fromX, int32_t fromY, int32_t &ox, int32_t &oy);

// The club a player would reach for first: the shortest that gets there.
uint8_t autoClub(const Hole &h, int32_t xdm, int32_t ydm, uint8_t lie);
// Default aim: at the flag, or down the fairway when the flag is out of reach.
uint16_t autoAim(const Hole &h, int32_t xdm, int32_t ydm, uint8_t club, uint8_t lie);

// Strokes still to come (x100) from a resting place: the AI's yardstick.
int32_t expect(const Hole &h, const Outcome &o);

// The AI's shot: club, aim and power, searched a step per tick (begin, then
// call step until it returns true). skill 0..255: how carefully it guards
// against its own misses. Deterministic.
struct Plan { uint8_t club; uint16_t aim; int16_t power; int32_t score; };
struct Planner {
    const Hole *h;
    Wind w;
    int32_t x, y;
    uint8_t lie, skill, nerve;
    uint8_t stage, n, i;
    uint8_t clubs[5];
    Plan best;
};
void planBegin(Planner &p, const Hole &h, int32_t xdm, int32_t ydm, uint8_t lie, uint8_t skill, uint8_t nerve);
bool planStep(Planner &p);
Plan plan(const Hole &h, int32_t xdm, int32_t ydm, uint8_t lie, uint8_t skill, uint8_t nerve);
// The rival's hands: what they actually swing for a plan (power and accuracy errors by skill).
void scatter(const Plan &p, uint8_t skill, uint32_t seed, int32_t distDm, int16_t &power, int16_t &err);

// Score names by strokes against par: "ALBATROSS!" .. "TRIPLE+".
const char *scoreName(int8_t toPar, uint8_t strokes);

}  // namespace golf
