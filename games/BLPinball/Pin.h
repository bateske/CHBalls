// BLPinball: the table, the ball physics and the rules (no graphics, host-tested).
//
// Table data and rules live on SD; all gameplay uses fixed-size state. The
// playfield is millimetres, x right, y up, origin at the bottom-left corner.
// Positions and velocities are Q8; physics advances at 60 Hz with adaptive
// collision substeps. Up to four moving flippers and three simultaneous
// balls share the same physics in firmware and the host profiler.
//
// Single player, three balls per game. Legacy table rules provide lane and
// target progression, virtual scoop locks, three-ball multiball, jackpots
// and six shot challenges. Scripted tables supply their own progression
// and awards through a bounded SD rule interpreter.
#pragma once
#include <stdint.h>
#include "src/kit/Fix.h"
#include "Rules.h"

namespace pin {

static const int32_t W = 600, H = 1180;     // the cabinet's playfield, mm (arch top at H)
static const int16_t R = 15;                // ball radius, mm
static const uint8_t MAXB = 3;              // balls in play at once

// Flippers: pivots, length, the capsule's radii, and the angles (65536 per
// turn; the right flipper mirrors the left's).
static const int16_t FLIP_X[2] = {175, 385};
static const int16_t FLIP_Y = 170;
static const int16_t FLIP_LEN = 90, FLIP_R0 = 11, FLIP_R1 = 6;
static const int16_t FLIP_REST = -5100, FLIP_UP = 5460;
// The bat's swing: angular acceleration and top speed (65536 per turn, per tick).
#ifndef FLIP_ACC
#define FLIP_ACC 4500
#define FLIP_WMAX 9000
#endif
// The tilt bob's ring and the swing one bump gives it (it peaks at ~2/3 ring).
static const int16_t TILT_RING = 1000, TILT_KICK = 125;
#ifndef FLIP_CARRY
#define FLIP_CARRY 2000
#endif

// The plunger lane (ball centre x) and where a ball rests on the plunger.
static const int16_t LANE_X = 580, PLUNGER_Y = 60;

// Pop bumpers, the scoop, the spinner and the ramp's mouth.
static const uint8_t NBUMPERS = 3, MAX_BUMPERS = 5;
static const uint8_t NTARGETS = 3, NLANES = 3;

enum SegKind : uint8_t {
    WALL,           // the cabinet and guides
    RUBBER,         // livelier bounce
    SLING_L, SLING_R,   // slingshot faces: kick
    GATE,           // one-way: solid only from its left-hand side
    TARGET0,        // TARGET0 + i: drop target i (solid while up)
    GUIDE = 8,      // preserve version-one segment numbers
    PLUNGER,        // the plunger's face
    TARGET3 = 10,   // kinds10..14 are targets3..7
};
struct Seg { int16_t x0, y0, x1, y1; uint8_t kind; };
static const uint8_t MAX_SEGS = 64;
#ifdef CHTEST
extern uint32_t segmentContacts[MAX_SEGS]; // host-only collision coverage
#endif

// The ramp's path, in the air (drawn by the board; the ball rides it as a ghost).
struct P3 { int16_t x, y, z; };
static const uint8_t NRAMP = 10;

// The arch's corners (for drawing the playfield): 13 points.
static const uint8_t NARCH = 13;


// Six legacy shot challenges: loops, bumpers, ramps, targets, lanes, slings.
static const uint8_t NMODES = 6;
extern const char *const MODE_NAME[NMODES];
// All fields are little-endian and two-byte aligned on disk (no pointers).
struct Machine {
    uint8_t id, nsegs;
    char name[16];
    uint16_t palette[6], gravity, saveTicks[3], modeTicks;
    uint8_t modeGoal[6], modeOrder[6], scorePercent, aiAim[5];
    int16_t bumpX[3], bumpY[3], bumpR, scoopX, scoopY, spinY, loopY, loopX;
    int16_t rampX0, rampX1, rampY0, rampY1, laneCX[3], lanesY, lanesY0, lanesY1;
    Seg segs[MAX_SEGS];
    P3 ramp[NRAMP];
    int16_t arch[NARCH][2];
};
static const uint8_t MAX_FLIPPERS=4, MAX_TARGETS=8, MAX_ROUTES=3;
struct FlipperDef {
    int16_t x,y,rest,up;
    uint8_t length,mirror,key,reserved;
};
struct RouteDef {
    int16_t x0,x1,y0,y1,exitVx,exitVy;
    P3 path[NRAMP];
};
struct KickbackDef { int16_t x,y,vx,vy; };
// Extension after the unchanged854-byte geometry and124-byte rule program.
struct DeviceSet {
    uint8_t nFlippers,nTargets,nBanks,nRoutes,rulesMode,nLanes,bankMask[2];
    FlipperDef flippers[MAX_FLIPPERS];
    RouteDef routes[MAX_ROUTES-1]; // route0 uses Machine::ramp
    KickbackDef kickbacks[2];
    int16_t extraLaneX;
};
// v6 extension in previously unused machine-record padding. No lamp timers:
// lit state is derived directly from existing progression and SD rule flags.
static const uint8_t MAX_INSERTS=16;
enum InsertControl : uint8_t { I_FLAGS,I_LANES,I_TARGETS,I_COUNTER0,I_COUNTER1,I_COUNTER2,I_COUNTER3,I_MULTIBALL,I_BONUS,I_ROLLOVER,I_LOCKS,I_MODE };
struct InsertDef { int16_t x,y; uint8_t control,arg,style,colour; };
struct Features { uint8_t magic,count; int16_t spinnerX; InsertDef inserts[MAX_INSERTS]; };
// v8 uses explicit new padding, preserving every older field offset.
// V9 uses one previously reserved byte for calibrated automatic serve power.
// Zero retains legacy full power; manual player plunges keep their full range.
struct LayoutExtra { uint8_t magic,bumperCount,autoLaunchPower,reserved; int16_t extraX[2],extraY[2]; };
// Saucers and kickers besides the scoop, in the record's old zero padding
// (magic 0: none, so every older pack still reads). Each catches a slow ball
// within 18 mm, holds it `hold` ticks and kicks it out at (vx, vy).
static const uint8_t MAX_KICKERS=3;
struct KickerDef { int16_t x,y,vx,vy; uint8_t hold,reserved; };
struct Kickers { uint8_t magic,count,reserved[2]; KickerDef k[MAX_KICKERS]; };
struct Table {
    Machine machine;
    RuleProgram program;
    uint8_t rating,ratingKind;
    DeviceSet devices;
    Features features;
    LayoutExtra layout;
    Kickers kickers;
};
static_assert(sizeof(DeviceSet)==218 && sizeof(LayoutExtra)==12 && sizeof(Kickers)==34 && sizeof(Table)==1376,"SD v8 table; legacy device offsets unchanged");
bool validateKickers();
extern Table table;
extern Machine &machine;
extern DeviceSet &devices;
inline uint8_t bumperCount() { return table.layout.magic?table.layout.bumperCount:NBUMPERS; }
inline int16_t bumperX(uint8_t i) { return i<3?machine.bumpX[i]:table.layout.extraX[i-3]; }
inline int16_t bumperY(uint8_t i) { return i<3?machine.bumpY[i]:table.layout.extraY[i-3]; }
bool validateLayoutExtra();
inline int16_t spinnerX() { return table.features.magic?table.features.spinnerX:machine.loopX/2; }
bool validateFeatures();
void defaultDevices(); // synthesize the version-one device arrangement
bool validateDevices();
inline uint8_t targetIndex(uint8_t kind) {
    return kind>=TARGET0 && kind<GUIDE ? kind-TARGET0 :
        kind>=TARGET3 && kind<TARGET3+5 ? kind-TARGET3+3 : 255;
}
inline int16_t laneX(uint8_t i) { return i<3 ? machine.laneCX[i] : devices.extraLaneX; }
// SD10 optional refined route sector. Legacy ten-point records remain intact.
static const uint8_t MAX_ROUTE_POINTS=24;
const P3 *routePath(uint8_t route);
uint8_t routePointCount(uint8_t route);
bool loadRefinedRoutes(const uint8_t *sector); // nullptr clears to legacy paths
// Call only after a complete machine has passed card validation.
void resetLayout();
bool validateMachine();
enum : uint8_t { NO_MODE = 0xFF };

// Input for one tick (the human's buttons or the AI's).
// K_NUDGE bumps the cabinet: straight up the table, or (with K_SIDE_L/R
// held) from the side, shoving balls left or right.
enum Key : uint8_t { K_LEFT = 1, K_RIGHT = 2, K_PLUNGE = 4, K_NUDGE = 8, K_SIDE_L = 16, K_SIDE_R = 32 };

enum BallState : uint8_t { OFF, PLAY, ON_RAMP, HELD };

struct Ball {
    int32_t x, y;           // Q8 mm
    int32_t vx, vy;         // Q8 mm/tick
    int16_t drag[2];        // signed fractional drag, /512 of one Q8 velocity unit
    int16_t z;              // mm off the playfield (on the ramp)
    int16_t entryOffset;    // lateral offset from the centre of the flared lip, mm
    uint8_t state;
    uint8_t t;              // HELD: ticks left
    uint8_t plunged;        // launched and not yet off a flipper (its orbit is no loop)
    uint8_t releasingTargets; // let this ball clear a pressure trip before rearming
    uint16_t insertInside; // debounce per ball, including simultaneous multiball
    uint8_t route;          // ON_RAMP: captured at entry (diverters cannot move a riding ball); HELD: 0 scoop, 1+i kicker i
    int32_t s;              // ON_RAMP: distance along the path, Q8 mm
};

struct Flipper {
    int16_t a;              // angle in the left flipper's frame (FLIP_REST .. FLIP_UP)
    int16_t w;              // angular speed this tick, same units (+ = going up)
    uint8_t eos;            // ticks left since it reached the top (a ball arriving now is caught)
};

// Progression persists between balls and resets when a new game starts.
struct Player {
    uint32_t score;
    uint32_t bonus;
    uint8_t bonusX;         // 1..5
    uint8_t ball;           // 1..3, the ball being played (4 = done)
    uint16_t inserts;       // collected SD rollover inserts
    uint8_t lanes;          // bit per lit top lane
    uint8_t targets;        // bit per dropped target
    uint8_t locks;          // locks lit (0..2)
    uint8_t locked;         // balls locked (0..2)
    uint8_t modeLit;
    uint8_t modesDone;      // bit per challenge completed
    uint8_t modeNext;       // where the next mode starts looking in MODE_ORDER
    RuleState rules;        // SD progression: lasts all game
    uint8_t routeOverride, kickbackMask, targetResetT;
    uint32_t jackpot;
};

enum EvType : uint8_t {
    E_BUMPER, E_SLING, E_TARGET, E_BANK, E_LANE, E_LANES, E_SPIN, E_LOOP, E_RAMP, E_RAMP_FAIL,
    E_SCOOP, E_LOCK, E_MULTIBALL, E_JACKPOT, E_MODE_START, E_MODE_DONE, E_MODE_FAIL, E_CHAMPION,
    E_SKILL, E_LAUNCH, E_DRAIN, E_SAVE, E_WARN, E_TILT, E_FLIP, E_WALL, E_KICKOUT, E_MODE_LIT,
    E_KICKER,           // a kicker caught the ball (arg: which)
};
struct Ev {
    uint8_t type, arg;      // arg: bumper/target/lane index, flipper side, mode ...
    int16_t x, y;           // where, mm
    int32_t pts;            // points scored (0: none), or the wall hit's speed
};
static const uint8_t MAXEV = 12;

struct Game {
    Ball balls[MAXB];
    Flipper fl[MAX_FLIPPERS];
    Player p;
    uint8_t level;          // 0..2: ball save length
    uint8_t keys, prevKeys;
    // the table's moving bits (for the show)
    uint8_t bumpFlash[MAX_BUMPERS], slingFlash[2], targetFlash;
    uint16_t spinAngle;     // the spinner's flap, 65536 per turn
    int16_t spinSpeed;
    uint8_t plunger;        // pull 0..255
    // the ball in play
    uint16_t ballSave;      // ticks left (0: off)
    bool saveArmed;         // starts when the ball leaves the plunger lane
    uint8_t serve;          // balls waiting to be served into the plunger lane
    bool serveAuto;         // ... and launched by themselves (a save, multiball)
    uint8_t autoLaunch;     // ticks until a served ball launches itself (0: the player plunges)
    uint8_t ejectT;         // ticks until the scoop ejects a waiting extra ball
    uint8_t ejects;         // extra balls waiting in the scoop
    bool multiball;
    uint8_t mode;           // shot challenge running, or NO_MODE
    uint16_t modeT;         // ticks left
    uint8_t modeCount;
    // The tilt bob: a plumb pendulum (x side to side, y up and down the
    // table) that every bump sets swinging; touching its ring is a warning.
    int16_t bob[2], bobV[2];
    uint8_t bumpT;          // ticks while the last bump is still "just now" (a flurry rattles the bob harder)
    uint8_t ringT;          // ticks before another touch of the ring counts as a new warning
    uint8_t warnings;
    bool tilted;
    uint8_t drains;         // balls drained this ball (stats)
    uint16_t still[MAXB];   // ticks each ball has sat still (ball search)
    uint32_t rng;
    uint32_t ticks;
    Ev ev[MAXEV];
    uint8_t nev;
};

void newGame(Game &g, uint8_t level, uint32_t seed);
// Prepare the next ball to be served into the plunger lane.
void startBall(Game &g);
// One 60 Hz tick: flippers, physics, the rules. `keys` is a Key mask.
void tick(Game &g, uint8_t keys);
// All balls gone (and none waiting): the ball is over.
bool ballOver(const Game &g);
// End of the ball: adds the bonus (none after a tilt) and returns it.
uint32_t endBall(Game &g);
// Advance the ball counter; false when the game is over. Call startBall to serve.
bool nextBall(Game &g);

uint8_t ballsInPlay(const Game &g);
// The next shot challenge (and, given `advance`, move past it).
uint8_t nextMode(const Player &p, uint8_t *advance = nullptr);
// Start multiball now (tests, the debug hook).
void multiball(Game &g);
bool inLane(const Ball &b);                         // resting in the plunger lane
// A ball about to drain (for the slow-motion save): returns its index or -1.
int8_t draining(const Game &g);
// The flipper's tip and direction in world mm (side 0 left, 1 right).
void flipperEnds(const Game &g, uint8_t side, int32_t &px, int32_t &py, int32_t &tx, int32_t &ty);
// A point on the ramp at distance s (Q8 mm); returns false past the end.
bool rampPoint(int32_t s, int32_t &x, int32_t &y, int32_t &z, uint8_t route=0, int32_t *height16=nullptr);
int32_t rampLength(uint8_t route=0);                 // Q8 mm

// Deterministic autopilot for host profiling and debug builds.
struct Ai {
    uint8_t hold[2];        // ticks left holding a flipper up
    uint8_t rest[2];        // ticks before it may flip again
    uint8_t react[2];       // ticks until it reacts to the ball coming down (1: holding up)
    uint8_t pull;           // plunger target
    uint8_t wait;           // ticks before it plunges
    uint16_t tired;         // ticks into this ball: a long ball wears the hands down
    uint8_t settle;         // ticks the ball has sat cradled
    uint8_t aimSide, aimAt; // a shot from the cradle: flip when the ball has rolled aimAt mm past the pivot (0: none)
    uint32_t rng;
};
void aiReset(Ai &ai, uint32_t seed);
// skill 0..255 (how well it plays); nerve 0..255 (playing style: a
// patient hand traps the ball and aims, a reckless one plays it on the fly)
uint8_t aiKeys(const Game &g, Ai &ai, uint8_t skill, uint8_t nerve = 128);

}  // namespace pin

namespace pin { bool insertOn(const Game &g,const InsertDef &lamp,uint8_t index); }
