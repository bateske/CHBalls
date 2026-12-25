// BLPachinko: the board, the balls, the reels and the rules (no graphics,
// host-tested).
//
// The board stands up: world x runs right, y UP the board (gravity pulls -y),
// z out of the board toward the player. Units are millimetres; positions
// Q8 mm, velocities Q8 mm per 60 Hz tick, like the kit's Phys. The kit's
// phys:: is built for a few balls on a table (every pair, every segment, 8
// sub-steps); a pachinko board has dozens of balls and two hundred nails, so
// this module has its own small solver: gravity, nails found by y band, a
// sorted sweep for ball pairs, walls, the arc, pockets as capture mouths.
//
//   400 x 440 mm "tombstone": straight sides to y = 240, an arc over the top.
//   The launch lane runs up the left side inside a guide; the ball rides the
//   arc and drops into the nails where gravity wins. The knob is the aim:
//   weak comes down on the left, strong over the top to the right (dropX).
//   The top of the board has no nails, so the drop point is the knob's.
//
//   LEFT ROAD  a rail of nails from the left side down to the START pocket
//            (centre, under the reels): pays 2 and spins the reels (up to 4
//            spins held). Three alike: FEVER.
//   RIGHT ROAD runs the other way, from under the reels down to the TULIP
//            (low on the right): shut under a lid, except in FEVER, when it
//            opens for rounds of 6 balls (4 each). A FEVER is played aiming
//            right; the rest of the time the left is where the spins are.
//   SIDE / LOW pockets pay 2 (the far-left low one 6). The GATE (top right)
//            opens the start pocket's wings for 10 s.
#pragma once
#include <stdint.h>

namespace pachi {

static const int16_t W = 400, H = 440;
static const int16_t ARC_CX = 200, ARC_CY = 240, ARC_R = 200;
static const int16_t BR = 5;            // ball radius, mm
static const int16_t PR = 2;            // nail radius, mm
static const int16_t LANE = 16;         // the launch guide's x
static const int16_t GUIDE_TOP = 232;   // where the guide leaves the side for the arc
static const int16_t RAIL_X = 57, RAIL_Y = 356;   // where the launch rail ends (the ball flies free)
static const uint8_t MAX_BALLS = 40;
static const uint8_t MAX_PINS = 200;
static const uint8_t BAND = 16;         // mm per nail band
static const uint8_t NBANDS = H / BAND + 1;
static const uint8_t MAX_HOLD = 4;
static const uint8_t FEVER_BONUS = 0;  // paid when a FEVER starts
// The reels' odds, per 1000 spins: FEVER (three alike) and the near-miss
// REACH; a FEVER opens the tulip for FEVER_ROUNDS rounds (7-7-7, the SUPER
// FEVER, for SUPER_ROUNDS).

// The tulip (the attacker) sits low on the right, under the right road: a
// FEVER is played aiming right. Shut, a lid over it rolls the balls off.
// The reel display (an obstacle with a roof), mm.
static const int16_t DISP_X0 = 136, DISP_X1 = 264, DISP_Y0 = 262, DISP_Y1 = 328, DISP_PEAK = 350;

enum PocketKind : uint8_t { K_START, K_SIDE, K_LOW, K_TULIP, K_GATE };
struct Pocket {
    int16_t x, y;           // the mouth's centre
    uint8_t kind;
    uint8_t hw, hwOpen;     // capture half-width for the ball's centre (shut / open)
    uint8_t pay, payOpen;
};
static const uint8_t NPOCKETS = 7;
enum : uint8_t { P_START = 0, P_TULIP = 5, P_GATE = 6 };

struct Seg { int16_t x0, y0, x1, y1; };
extern const Seg WALLS[];
extern const uint8_t NWALLS;

// One cached SD machine; the shell, launch rail and reel display remain fixed.
// Wire layout is little-endian, with no pointers or compiler-packed fields.
static const uint8_t MAX_EXTRA_WALLS=12;
struct Machine {
    char name[16];
    uint16_t id, palette[3];
    uint16_t stash, wingsTicks, feverOdds, reachMiss, roundTicks, targetBase;
    uint8_t feverRounds, superRounds, launchEvery, roundBalls, pins, walls;
    uint8_t sweet, right, leftMax, rightMin;
    uint8_t rivalTulipPay, rivalSidePay;
    Pocket pockets[NPOCKETS];
    Seg extraWalls[MAX_EXTRA_WALLS];
};
extern Machine machine;
bool validMachine();
inline int16_t tulX() { return machine.pockets[P_TULIP].x; }
inline int16_t tulY() { return machine.pockets[P_TULIP].y; }
inline int16_t lidX0() { return tulX()-33; }
inline int16_t lidX1() { return tulX()+33; }

enum : uint8_t { LIVE = 1, INLANE = 2 };

struct Ball {
    int32_t x, y;           // Q8 mm
    int16_t vx, vy;         // Q8 mm/tick
    uint8_t flags;
    uint8_t slow;           // ticks nearly still (a stuck ball gets a nudge)
};

enum EvType : uint8_t {
    E_PIN,          // a hard hit on a nail (a = ball)
    E_POCKET,       // a = pocket, b = payout
    E_OUT,          // a ball left by the out hole
    E_REFUND,       // a weak ball came back down the lane
    E_GATE,         // through the gate: the wings open
    E_SPIN,         // the reels start (a = spins still held)
    E_STOP,         // a reel stops (a = reel 0..2)
    E_REACH,        // two match: the last reel crawls
    E_MISS,         // the spin ends with nothing
    E_FEVER,        // three of a kind (a = symbol)
    E_ROUND,        // a FEVER round opens the tulip (a = round, from 1)
    E_ROUND_END,
    E_FEVER_END,    // a = balls won in the FEVER (/ 8, capped)
    E_LAUNCH,
    E_BUMP,         // ball on ball, hard
};
struct Event { uint8_t type, a, b; int16_t x, y; };
static const uint8_t MAX_EVENTS = 12;

enum ReelState : uint8_t { R_IDLE, R_SPIN, R_SHOW };

struct Game {
    Ball balls[MAX_BALLS];
    uint8_t order[MAX_BALLS];   // live balls sorted by y (the pair sweep)
    uint8_t nlive;
    uint32_t rng;
    uint32_t ticks;
    int32_t stash;              // balls in the tray
    int32_t pending;            // won, still pouring into the tray
    int32_t won, peak;          // totals for the result screen
    uint16_t launched, spins, fevers, starts;
    uint8_t launchCool;
    // the reels
    uint8_t hold;               // spins waiting (0..4)
    uint8_t reelState;
    uint16_t reelT;
    uint8_t target[3];          // the symbols the spin lands on (1..9)
    uint16_t reelPos[3];        // drawn position, 1/16 symbol, 0..9*16
    bool reach, win;
    // fever
    uint8_t roundsLeft, round, roundBalls;
    uint16_t roundT;
    bool tulipOpen, superFever;
    int32_t feverWon;
    uint16_t wingsT;            // the start pocket's wings stay open while > 0
    uint8_t luck;               // 0..255: shifts the odds
    uint8_t rig;                // tests and scripts: the next spin lands on this symbol (0 = fair)
    Event events[MAX_EVENTS];
    uint8_t nevents;
};

// SD nail cache; buildPins() rebuilds its height-band lookup after loading.
extern int16_t pinX[MAX_PINS], pinY[MAX_PINS];
extern uint8_t npins;
extern uint8_t bandStart[NBANDS + 1];
void buildPins();

void newGame(Game &g, uint32_t seed, int32_t stash = machine.stash);
// One 60 Hz tick: the balls, the pockets, the reels, the fever. `fire`
// launches a ball (when the launcher is ready and the tray has one) at
// `power` 0..255. Returns true if a ball was launched.
bool tick(Game &g, bool fire, uint8_t power);
// Move the payout into the tray (call each tick; returns balls moved).
uint8_t pour(Game &g, uint8_t perTick);
bool inFever(const Game &g);
bool busy(const Game &g);       // balls in play, payout pouring, reels turning or fever on
// Pocket mouth half-width now (the start wings and the tulip open and shut).
uint8_t pocketHw(const Game &g, uint8_t k);
// The launch speed for a power, Q8 mm/tick.
int32_t launchSpeed(uint8_t power);
// The knob is the aim: weak drops the balls on the left, strong carries
// them over the top to the right (dropX). machine.sweet aims at the left road
// to the start pocket; machine.right aims at the tulip during FEVER.
// The knob's zones: up to machine.leftMax the balls come down the left road to
// the start pocket; from machine.rightMin they go over the top to the tulip.
// Where a ball at this power comes down into the nails (x mm, measured:
// `chgame test map`): the drop mark on the rim.
int16_t dropX(uint8_t power);

uint32_t rnd(Game &g);

}  // namespace pachi
