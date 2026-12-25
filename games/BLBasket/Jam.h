// BLBasket's rules: two on two after NBA Jam's on-court loop (docs: DESIGN.md).
//
// Graphics-free and fixed-integer, 60 ticks a second. World millimetres:
// x along the court (team 0, yours, attacks +x), y across it, z up. Every
// athlete keeps a floor position while airborne; jumps, shots and dunks are
// authored arcs with explicit windows, so a defender can always answer them.
//
// You are player 0 for the whole match; player 1 is your CPU teammate, who
// takes requests (B: pass it to me, A: shoot it). Players 2 and 3 are the rival.
#pragma once
#include <stdint.h>
#include "src/kit/Fix.h"

namespace jam {
static const int W = 6000, H = 3600;
static const int RIM_X = 260, RIM_Y = 1800, RIM_Z = 1350;   // rim centres at x = RIM_X and W - RIM_X
static const int REACH = 700;           // hands above the feet with the arms up
static const int ARC3 = 2400;           // the three-point line about each rim
static const int TURBO_MAX = 240;
// Clocks count 1/20 displayed second, one a tick: the game clock runs three
// times real time, as arcade quarters do. 3:00 quarters, 1:00 overtimes, 24 s.
static const uint16_t QUARTER = 180 * 20, OVERTIME = 60 * 20, SHOT_CLOCK = 24 * 20;

enum Phase : uint8_t { TIPOFF, INBOUND, LIVE, SCORED, BREAK, FINAL };
enum Act : uint8_t {
    RUN,        // on the floor, dribbling when it has the ball
    SET,        // picked up the dribble (after a fake): no feet, pass or shoot
    GATHER,     // the shot gesture's first ticks: let go now and it is a fake
    FAKE,       // the pump fake
    SHOOT,      // in the air with the ball: let go of A to release
    DUNK,       // carrying the ball to the rim on an authored flight
    HANG,       // on the rim after a dunk
    AIR,        // airborne without the ball: a block, a rebound, a landing
    SWIPE,      // a reach for the ball
    SHOVE,      // turbo push: knocks a body down
    FALL,       // knocked down
    INBOUNDER,  // out of bounds with the ball
};
enum BallState : uint8_t { HELD, PASS, SHOT, LOOSE, NET };
// Indices into the shared player art (src/sports/Art.h).
enum Pose : uint8_t { STAND, RUN1, RUN2, WIND, THROW, CATCH, DODGE, HURT, CHEER, SIT };
enum Event : uint8_t {
    E_NONE, E_PASS, E_FAKE, E_SHOT, E_FLY, E_TWO, E_THREE, E_DUNK, E_MISS, E_AIRBALL,
    E_BLOCK, E_GOALTEND, E_STEAL, E_TIP, E_SHOVE, E_WHIFF, E_HEAT, E_FIRE, E_FIREOUT,
    E_VIOLATION, E_HORN, E_REBOUND, E_CALL, E_ORDER, E_JUMPBALL, E_POSTER, E_CATCH,
    E_COUNT
};
struct Pad { int8_t dx, dy; bool a, pressA, pressB, turbo; };
struct Player {
    int16_t x, y, z;
    int16_t x0, y0, z0, x1, y1, z1, peak;   // an airborne path, t of T ticks
    int16_t gx, gy;                         // the computer's goal on the floor
    uint16_t walk;
    uint8_t act, t, T, pose, turbo, heat, fireMakes, grace;
    uint8_t jumpIn, releaseAt;              // the computer's timed reactions
    uint8_t poseT;                          // a pose held for a few ticks (a throw)
    int8_t face;                            // +1 facing +x, -1 facing -x
    int8_t mvx, mvy;                        // last tick's step on the floor
    bool fire, boost, bite;
};
struct Ball {
    int32_t x, y, z;
    int16_t vx, vy, vz;
    fix::M3 rot;
    uint8_t state, flight;
};
struct Game {
    Player p[4]; Ball ball;
    uint8_t phase, quarter, team, skill, power, nerve, assist;
    int8_t owner, last, target, shooter, request, inbounder, scorer;
    uint8_t score[2], shotValue, tried, bufA, bufB, nev, cool, holdT;
    uint8_t ev[4], evWho[4];
    uint16_t clock, shotClock, phaseT, ticks;
    int16_t aimX, aimY, aimZ;               // where the shot in flight arrives
    bool shotGood, airball, rimTouched, horn, prevA, cpu, requestTurbo, draw;
    uint32_t seed;
};

void start(Game &g, uint8_t skill, uint8_t power, uint8_t nerve, uint32_t seed);
void tick(Game &g, const Pad &pad);
inline int teamOf(int i) { return i >> 1; }
inline int attack(int team) { return team ? -1 : 1; }
inline int rimX(int team) { return team ? RIM_X : W - RIM_X; }     // the rim a team attacks
// Points a shot from (x, y) by `team` is worth.
int value(int team, int x, int y);
// Whether player i, holding the ball, may take off for a dunk from here.
bool dunkable(const Game &g, int i, bool turbo);
// The athlete holding the ball, airborne or not, or -1.
inline int carrier(const Game &g) { return g.ball.state == HELD ? g.owner : -1; }
// Test hooks: put the ball in a player's hands mid-play.
void give(Game &g, int i);
}
