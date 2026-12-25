// BLBowl: the lane, the ball, the pins and the AI (no graphics, host-tested).
//
// A regulation lane in millimetres: x across (0 = the middle board, + to
// the right as the bowler sees it), y from the foul line toward the pins,
// z up. 1066 mm of lane between two 235 mm gutters, the head pin 18,288 mm
// (60 ft) from the foul line, the pins on a 305 mm (12 in) triangle.
//
// The ball and the pins are all kit balls (phys::World) so the kit does
// ball-pin and pin-pin collisions with mass; what pins do beyond that is
// here: a hit pin wobbles or topples in the direction it was knocked,
// sweeps its neighbours down as it falls, flies and tumbles off a hard hit,
// slides on the deck once down, bounces off the kickbacks, drops into the
// gutters or the pit. The oil pattern decides the hook: the ball's curl
// barely bites on the front 12 m, then comes in hard on the dry backend.
#pragma once
#include <stdint.h>
#include "src/kit/Phys.h"

namespace bowl {

static const int32_t L = 18288;             // foul line to the head pin
static const int32_t HALF = 533;            // half the lane's width
static const int32_t GUTTER = 235;          // each gutter's width
static const int32_t KICK = 800;            // the kickback walls, |x|
static const int32_t PIT = L + 1000;        // past this a pin or the ball drops into the pit
static const int32_t OIL = 12000;           // the oil ends here; the hook bites after
static const int16_t BALL_R = 108, PIN_R = 60, PIN_H = 381;
static const uint8_t NPINS = 10;
static const uint16_t ALL = 0x3FF;          // every pin standing
static const uint16_t STRAIGHT = 16384;     // the aim angle straight down the lane

extern const int16_t PIN_X[NPINS], PIN_Y[NPINS];    // spots, PIN_Y from the head pin

enum PinState : uint8_t { STAND, WOBBLE, TOPPLE, DOWN, GONE };

struct Pin {
    uint8_t state;
    uint8_t wobT;
    uint16_t yaw;           // the way it falls (65536 per turn)
    uint16_t tilt;          // 0 upright, 16384 lying; tumbles round in the air
    int16_t tiltV;          // per tick
    int16_t wob;            // wobble amplitude (tilt units)
    int16_t spin;           // yaw per tick while it slides
    uint8_t gutter;         // lying in a gutter
    uint8_t air;            // was flying (lands flat)
};

// What tick() saw, as bits.
enum : uint8_t {
    EV_IMPACT = 1,          // the ball's first pin
    EV_GUTTER = 2,          // the ball dropped into a gutter
    EV_CLACK = 4,           // pins on pins
    EV_FALL = 8,            // a pin hit the deck
    EV_WALL = 16,           // something off a kickback
    EV_PIT = 32,            // the ball went into the pit
};

struct Game {
    phys::Ball balls[1 + NPINS];    // 0: the ball, 1..10: the pins
    phys::World world;
    Pin pins[NPINS];
    int32_t hookCurl;       // the ball's curl once the hook bites
    bool gutter;            // the ball is in a gutter
    bool touched;           // the ball reached the pins
    uint16_t impactSpeed;   // the first ball-pin hit
    int16_t impactX, impactY;
    uint16_t ticks;         // since the throw
};

// Power 0..255 to the ball's speed (Q8 mm per tick, 4.7 to 9 m/s: even the
// softest ball reaches the pins).
int32_t speedOf(uint8_t power);
// The release: the accuracy press `ticks` early (+) or late (-) of the mark
// turns the line right (early) or left (late) by this many angle units; a
// press on the mark rolls the line as aimed. Level 0..2 (EASY..PRO) widens
// the error. Every ball goes through it, so no line repeats for free.
static const int8_t ACC_LATE = -6;          // the marker runs this far past the mark, then the ball goes
int16_t pull(int8_t ticks, uint8_t level);
// Hook setting -2..4 to the ball's curl at full bite.
int32_t curlOf(int8_t hook);

// Stand the pins in `mask` (bit n = pin n+1) on their spots, clear the rest
// and park the ball at the foul line.
void rack(Game &g, uint16_t mask);
// Roll from x at the foul line along `angle` (STRAIGHT = down the lane).
void release(Game &g, int32_t x, uint16_t angle, uint8_t power, int8_t hook);
// One 60 Hz tick of a roll in progress; returns the EV_ bits.
uint8_t tick(Game &g);
bool rolling(const Game &g);
uint16_t standing(const Game &g);           // STAND or WOBBLE
// A split: the head pin down and the pins left in more than one group.
bool isSplit(uint16_t mask);

// The ball's path without the pins (exact: the same integration as the
// kit). Writes up to `max` points (mm), one every `every` ticks, ending
// at y = yEnd or the gutter; returns the count. *endX: x at yEnd (a
// gutter ball: +-2000).
uint8_t predict(int32_t x, uint16_t angle, uint8_t power, int8_t hook, int32_t yEnd, int16_t *xs, int16_t *ys,
                uint8_t max, uint8_t every, int32_t *endX);

// The AI's ball at the pins in `mask`: skill 0..255 (aim, line and speed
// noise shrink as it grows), style from the rival's power (hook and pace).
struct Plan { int16_t x; uint16_t angle; uint8_t power; int8_t hook; };
Plan plan(uint16_t mask, uint8_t skill, uint8_t style, uint32_t seed);

}  // namespace bowl
