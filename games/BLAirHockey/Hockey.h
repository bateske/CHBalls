// BLAirHockey: the rink, the puck, the mallets and the rival AI (no graphics).
//
// Units as the kit's Phys: positions in Q8 millimetres, velocities in Q8 mm
// per 60 Hz tick. World x runs across the rink (0..W), y along it (0..L):
// player 0 defends the goal at y = 0, player 1 the goal at y = L.
//
// The puck floats on air: almost no friction, lively walls, goal slots in
// the middle of both end walls. The mallets are kinematic (they push, they
// are not pushed): a hit reflects the puck's velocity relative to the
// mallet, so a moving mallet hands its speed to the puck. Each tick runs
// SUB sub-steps so a smash never tunnels through a mallet or a wall.
//
// Graphics-free and host-tested (-DCHTEST).
#pragma once
#include <stdint.h>
#include "src/kit/Fix.h"

namespace hockey {

static const int32_t W = 1000, L = 1700;        // the ice inside the walls, mm
static const int32_t PR = 50;                   // puck radius, mm
static const int32_t MR = 70;                   // mallet radius, mm
static const int32_t GOAL = 340;                // goal mouth, mm
static const int32_t G0 = (W - GOAL) / 2, G1 = (W + GOAL) / 2;
static const int32_t MAXP = 76 * 256;           // the puck's top speed, Q8 mm/tick
static const int32_t MAXM = 20 * 256;           // a mallet's run speed
static const int32_t LUNGE = 36 * 256;          // a lunge's burst speed
static const uint8_t LUNGE_T = 7, LUNGE_COOL = 34;
static const int32_t REACH = 320;               // a lunge homes on a puck this close (centre to centre, mm)
// EASY's assists for the human (player 0), Game::assist: a longer reach for
// the lunge, and the rival's shots come off its mallet slower (more time to
// read them). Rivals at CLUB and PRO play the plain game.
static const int32_t REACH_EASY = 400;
static const int32_t SHOT_EASY = 54 * 256;      // the rival's hits leave at most this fast
static const uint8_t SUB = 8;
static const uint8_t TO_WIN = 7;
static const int32_t SMASH = 36 * 256;          // a lunging mallet's hit this hard is a smash (hitstop, sparks)
static const uint16_t HOLD = 300;               // the possession clock: ticks the puck may stay in one half
static const uint16_t HOLD_SHOW = 180;          // the last ticks of it are counted down on screen
static const int8_t TIME0 = 2, TIME1 = 3;       // tick(): player 0 / 1 held the puck too long

struct Body { int32_t x, y, vx, vy; };          // Q8 mm, Q8 mm/tick

// One player's controls this tick: a stick (-127..127, +y = up the rink
// from player 0's end) and the lunge button.
struct Pad { int8_t ax, ay; bool lunge; };

enum EvType : uint8_t { E_MALLET, E_SMASH, E_WALL, E_POST, E_LUNGE };   // E_SMASH: a hard hit by a lunging mallet
struct Event {
    uint8_t type, who;      // who: the mallet's player (E_MALLET, E_LUNGE)
    uint16_t speed;         // closing speed, Q8 mm/tick
    int16_t x, y;           // where, mm
};
static const uint8_t MAX_EV = 8;

struct Game {
    Body puck;
    Body mallet[2];
    uint8_t lunge[2];       // ticks of lunge left
    uint8_t cool[2];        // ticks before the next lunge
    uint8_t score[2];
    uint8_t last;           // the last player to touch the puck (0xFF: nobody since the serve)
    uint8_t banks;          // walls the puck hit since the last touch
    uint8_t frozen;         // the serve: ticks the puck waits
    uint16_t hold;          // ticks the puck has stayed in one half (the possession clock)
    uint8_t holdSide;       // that half: 0 / 1
    bool live;              // false once a goal is in (until the next serve)
    Event ev[MAX_EV];
    uint8_t nev;            // this tick's (cleared by tick)
    uint16_t hits[2];       // touches
    uint16_t top[2];        // fastest shot, Q8 mm/tick
    uint16_t smashes[2];    // hits over SMASH
    uint32_t ticks;
    bool assist;            // EASY's assists for player 0 (set after newMatch(), which clears it)
};
// How close the puck must be for p's lunge to home on it (mm).
inline int32_t reach(const Game &g, uint8_t p) { return g.assist && !p ? REACH_EASY : REACH; }

void newMatch(Game &g, uint8_t firstServe);
// The puck still on `to`'s side, the mallets home, `frozen` ticks to wait.
void serve(Game &g, uint8_t to, uint8_t frozen = 40);
// One 60 Hz tick: returns the player who scored (0 / 1), TIME0 / TIME1 when
// that player kept the puck in their half for HOLD ticks (it passes to the
// other side), or -1.
int8_t tick(Game &g, const Pad pad[2]);
// Who serves after tick() returned r: the player scored on, or the one the puck passed to.
inline uint8_t serveAfter(int8_t r) { return r == TIME0 ? 1 : r == TIME1 ? 0 : (uint8_t)(1 - r); }
int32_t speed(const Body &b);
// Where a puck at (x, y) mm moving (vx, vy) crosses the line y = yl, walls
// folded in (mm). Returns x unchanged if it is not heading there.
int32_t predictX(int32_t x, int32_t y, int32_t vx, int32_t vy, int32_t yl);

// The rival: reads the rink like a player (late, with errors that shrink
// with skill) and drives its mallet through the same Pad a human uses.
struct Brain {
    uint8_t skill, power, nerve;
    uint8_t wait;           // ticks until the next look
    uint8_t mode;           // DEFEND / ATTACK / CHARGE
    int32_t tx, ty;         // where it is going, mm (its own frame: its goal at y = 0)
    int32_t aimX;           // the shot's target x at the far wall (bank shots aim past the side walls)
    uint16_t shot;          // the shot its misread belongs to
    int16_t err;            // -100..100: the misread, scaled by skill and puck speed
    uint8_t delay;          // reaction time: it sees the puck this many ticks late
    uint32_t seed;
    int16_t seen[16][4];    // the puck's last positions (mm) and velocities (Q8 mm/tick), by tick
};
// A rival's kit skill (rivals::skill, 80..245) as the brain's: squeezed so
// EASY stays beatable for a first-timer and PRO for a good player, keeping
// every rival's order and their home-field edge.
inline uint8_t brainSkill(uint8_t kit) { return (uint8_t)(50 + kit * 5 / 8); }
void brainInit(Brain &b, uint8_t skill, uint8_t power, uint8_t nerve, uint32_t seed);
Pad think(Brain &b, const Game &g, uint8_t who);

}  // namespace hockey
