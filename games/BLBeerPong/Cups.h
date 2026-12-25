// BLBeerPong: the table, the cups, the ball's flight and the rules (no
// graphics, host-tested).
//
// The world is always seen from the THROWER: they stand behind the near end
// (y < 0) and throw toward +y, where the rack they attack stands. Each
// player's rack keeps its cups in that frame, so whoever throws, the maths
// is the same. Millimetres; x across the table, y along it, z up.
//
//   a turn     two balls; both in = BALLS BACK (two more)
//   a hit      the cup is gone; a BOUNCE SHOT (off the table first) takes
//              a second cup, the nearest one
//   ON FIRE    three hits in a row: keep throwing until you miss
//   re-racks   at 6 and 3 cups the rack closes up into a tighter triangle,
//              the last cup slides to the middle
//   rebuttal   when a rack is emptied, its owner throws back until they miss;
//              if they empty the other rack too: OVERTIME, three cups each
//   the win    the other rack is empty and the rebuttal missed
#pragma once
#include <stdint.h>
#include "src/kit/Fix.h"

namespace cups {

static const int32_t L = 2000, TW = 640;        // table length and width, mm
static const int16_t BR = 20;                   // ball radius
static const int16_t RC = 46, RB = 32, HC = 115;// cup: rim radius, base radius, height
static const int32_t YR = -150, ZR = 380;       // release point (ball centre): behind the near end
static const int32_t DMIN = 725, DMAX = 2300;   // the power meter's reach (to the rim plane)
// The meters' speed, units a tick. Power 3 = 18.5 mm a tick at the marker;
// the meter starts short of the bounce band (850..1000 mm), so a bounce shot
// has to be timed, not tapped.
static const uint8_t PSPEED = 3, ASPEED = 4;
static const int32_t G = 576;                   // gravity, Q8 mm/tick^2 (a little floaty)
static const int32_t BACK = L - 60;             // the back row's y
static const int32_t SP = 94, RS = 82;          // cup spacing across, row step
static const uint8_t NCUPS = 10;

struct Rack {
    int16_t x[NCUPS], y[NCUPS];
    uint16_t alive;             // bit per cup
    uint8_t reracked;           // bit 0: at 6, bit 1: at 3, bit 2: the last cup centred
};

// What a flight did this tick (for the show).
enum EvType : uint8_t { EV_BOUNCE, EV_RIM, EV_WALL, EV_SINK, EV_FLOOR };
struct Event { uint8_t type; int8_t cup; uint16_t speed; int16_t x, y, z; };
static const uint8_t MAX_EV = 6;

enum FlightState : uint8_t { F_IDLE, F_FLYING, F_SUNK, F_MISS };

struct Flight {
    int32_t x, y, z;            // ball centre, Q8 mm
    int32_t vx, vy, vz;         // Q8 mm per tick
    fix::M3 rot;                // the ball's spin (drawn)
    uint8_t state;
    bool rolling;               // on the table, no longer bouncing
    int8_t cup;                 // the cup it went in (F_SUNK)
    uint8_t bounces;            // table bounces before the end
    uint8_t rims;               // rim and cup-side contacts
    uint16_t ticks;
    Event ev[MAX_EV];
    uint8_t nev;
};

// A throw as the meters give it.
struct Throw {
    int16_t aim;                // angle off straight down the table, 65536 per turn (+ = left)
    uint8_t power;              // 0..255: distance to the rim plane, DMIN..DMAX
    uint8_t arc;                // 0..255: launch elevation, low line drive .. high lob
};

struct Game {
    Rack rack[2];               // rack[p]: player p's cups (attacked by the other player)
    uint8_t cupsAtStart;        // 10 or 6
    uint8_t turn;               // who throws
    uint8_t ballsLeft;          // in this turn
    uint8_t pair;               // hits in this pair of balls (bit 0 first, bit 1 second)
    uint8_t thrown;             // balls thrown in this pair
    uint8_t streak[2];
    bool fire;                  // the thrower is ON FIRE
    bool rebut;                 // the thrower is on their rebuttal: a miss loses
    uint8_t bestStreak[2];
    uint16_t throws[2], hits[2];
    Flight f;
};

// The outcome of one ball, after its flight ends (resolve()).
struct Outcome {
    bool hit;
    int8_t cup, bonus;          // cup sunk, second cup a bounce shot takes (-1 none)
    bool bounce;                // it was a bounce shot
    bool fireOn, fireOut;       // the thrower just caught fire / cooled down
    bool ballsBack;             // both balls of the pair went in
    bool turnOver;              // the other player throws next
    bool rebuttal;              // the rack is empty: its owner throws back (turnOver too)
    bool overtime;              // the rebuttal emptied the other rack: three cups each (turnOver too)
    bool win;                   // the match is over: `winner` won
    uint8_t winner;
};

void newGame(Game &g, uint8_t cupsAtStart);
uint8_t count(const Rack &r);
inline Rack &target(Game &g) { return g.rack[g.turn ^ 1]; }
inline const Rack &target(const Game &g) { return g.rack[g.turn ^ 1]; }

// Re-rack the attacked rack if it is due (start of every pair). Returns what
// happened: 0 nothing, 6 or 3 a re-rack, 1 the last cup slid to the middle.
uint8_t rerackDue(Game &g);

// The meters to the world: the distance to the rim plane and the launch
// elevation (65536 per turn).
int32_t distanceOf(uint8_t power);
uint16_t elevationOf(uint8_t arc);
// Where an exact throw crosses the rim plane (mm).
void landing(const Throw &t, int32_t &x, int32_t &y);
// The release wobble a lob adds: the most it can be off, mm (0 below the sweet spot).
int32_t wobbleOf(uint8_t arc);
// Launch: errD (mm along the line) and errX (mm across, at the landing) are
// the release's error (wobble, the AI's scatter).
// The launch velocity (Q8 mm/tick) of a throw from the release point
// (0, YR, ZR); the path is x = vx t, y = YR + vy t, z = ZR + vz t - G t^2 / 2.
void velocity(const Throw &t, int32_t errD, int32_t errX, int32_t &vx, int32_t &vy, int32_t &vz);
void launch(Game &g, const Throw &t, int32_t errD, int32_t errX);
// One 60 Hz tick of the flight. Returns true while it flies.
bool tick(Game &g);
// After the flight ends: the rules. Removes cups, moves the turn on.
Outcome resolve(Game &g);

// The AI's throw at the attacked rack: skill 0..255 shrinks the scatter,
// power (rivals' trait) lowers the arc. errD/errX are its release error.
struct Plan { Throw t; int8_t cup; int16_t errD, errX; };
Plan plan(const Game &g, uint8_t skill, uint8_t power, uint32_t seed);
// The ideal throw at a point on the rim plane (no error).
Throw aimAt(int32_t x, int32_t y, uint8_t arc);

uint32_t rnd(uint32_t &seed);

}  // namespace cups
