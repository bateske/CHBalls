// BLMarble's rules: the courses, the marbles rolling on them, the hazards,
// the autopilot. Graphics-free and host-tested.
//
// A clean-room take on the original marble race's rules, from the
// reconstruction guide (out/game guides): its numbers, its order of events,
// its hazards and its course layouts (tools/levels.py), with the game's own
// names, pictures and sounds.
//
// The world is in native units: a cell is 8 x 8, x runs down-right on
// screen, y down-left, height up; positions and speeds are Q8. The screen
// shows a band 256 wide (|x - y| < 128), the whole width of a course.
//
// The marble (per the guide): each axis has a speed magnitude and a sign
// kept even at zero; the D-pad adds 9 a tick to each axis it names (in the
// order +y, +x, -y, -x, never normalised), opposite input brakes and a
// reversal discards the remainder; flat ground takes 2 off each axis after
// the move; A (turbo) moves x and y a second time on even ticks. Slopes push
// downhill by 2 x their rise per cell, a quarter of that once you already
// roll their way. A grounded marble probes 4 down and takes a floor from 4
// above to 3 below; higher is a wall (the move is undone and the axis it
// crossed reverses); lower, it flies: down at 0.5 a tick, 10/256 more each
// tick (up to 3); rising slows 25/256 and the apex snaps to falling at
// 240/256. A landing after 24 ticks in the air breaks the marble; shorter
// ones daze it (70 + ticks; the pad works again below 80).
#pragma once
#include <stdint.h>
#include "src/kit/Fix.h"

namespace course {

// ------------------------------------------------------------------ course data (Levels.cpp)

enum Mat : uint8_t { MT_PLAIN, MT_SLICK, MT_GOAL, MT_STICKY, MT_GROOVE, MT_DRIFT, MT_PISTON, MT_SPECIAL };
enum Special : uint8_t { SP_PIPE, SP_CATAPULT, SP_PANEL, SP_RETRACT };
// The retracting floor's lower plane (the guide's fallback contact Z $8054).
static const int16_t RETRACT_LOW = -84;
enum LevelFlag : uint8_t { LF_SET = 1, LF_REVERSE = 2, LF_UP = 4 };
enum EntType : uint8_t { T_INKY, T_ZIG, T_GOO, T_VACUUM, T_HAMMER, T_BIRD, T_MINI, T_FLAG };

struct Level {
    const uint8_t *slab;        // nslab records, 5 bytes, painting order (tools/levels.py)
    const uint8_t *special;     // nspecial pairs: slab index, kind << 5 | param
    const uint8_t *route;       // nroute waypoints: cell x | speed bit 0, cell y | speed bit 1
    const uint8_t *ents;        // nents records: type | selector << 4, x / 4, y / 4, (h + 512) / 4, param
    int16_t hbase;              // the height of slab level 0
    uint8_t nslab, nspecial, nroute, nents;
    uint8_t time;               // seconds (CLUB)
    uint8_t flags;              // LevelFlag
    uint8_t sx2, sy2;           // the second player's start (cells): the vacuum's slip reads it
    const char *name;
};
extern const Level LEVELS[];
extern const uint8_t NLEVELS;

// A pipe: where it lets the marble out, how fast, after how long.
struct Pipe { uint8_t x4, y4; int16_t h; int8_t vx2, vy2; uint8_t hold, cp; };
extern const Pipe PIPES[];
extern const uint8_t *const SCRIPTS;        // patrol scripts: 1 -x, 2 -y, 3 +y, 4 +x; 0x80 | n back n
extern const uint8_t *const PISTON_XY;      // 36 cells (x, y)
extern const uint8_t *const PISTON_PROG[3]; // 0-35 raise, 0x40 | n wait, 0x80 | n repeat, 0xC0 end, 0xFF restart
extern const uint8_t *const PISTON_RECT;    // 3 groups: x0, x1, y0, y1 (cells, half open)
extern const uint8_t *const PISTON_H;       // 16 heights by phase
extern const uint8_t *const RETRACT;        // 21 groups: phases [start, end) the segment is down
extern const uint8_t *const WAVE_CREST;     // 32 samples (255 the ridge)
extern const uint8_t *const WAVE_AMP;       // 16
extern const uint16_t *const BIRD_END;      // 6 selectors: x where a bird turns
extern const uint8_t *const BIRD_MASK;      // 6
extern const uint8_t *const MINI_HOME;      // 6 selectors: x, y low bytes
extern const uint8_t *const MINI_MASK;      // 16 columns x 2 bytes (set bits block)
extern const uint16_t *const INKY_HOME;     // 4 anchors: x, y
extern const uint8_t *const HAMMER_AT;      // 16: frame & 127 a hammer starts on
extern const uint8_t *const CONTACT_DIR;    // 8 x 8: the knock's direction
extern const uint8_t *const LAUNCH;         // launch edges: level, x0, y0, x1, y1 (cells) ...; 0xFF

static const uint8_t MAXSLAB = 192;
static const uint8_t NENTS = 16;
static const uint8_t NPISTON = 36;

// A decoded slab: cells [x0, x1] x [y0, y1], its height at (8 x0, 8 y0) and its rise per cell.
struct Slab {
    uint8_t x0, y0, x1, y1;
    uint8_t mat;
    int8_t sx, sy;
    int16_t h0;
};

// ------------------------------------------------------------------ the marbles

// Who a marble is.
enum : uint8_t { YOU = 0, INKY = 1, NMARBLES = 2 };

enum MState : uint8_t {
    M_OFF,
    M_PLAY,         // rolling or flying (ground says which)
    M_SHATTER,      // broken on a landing (pieces)
    M_SWEEP,        // the pieces swept away
    M_FALL,         // off the course into the void
    M_EATEN,        // goo dissolving it
    M_SUCKED,       // in a vacuum
    M_PECKED,       // a bird took it
    M_REFORM,       // coming back on its point
    M_PIPE,         // inside a pipe
    M_THROWN,       // riding the catapult's arm
    M_DONE,         // at the goal
    M_GONE          // (INKY) knocked off for good
};

struct Marble {
    int32_t x, y, h;            // Q8; h is the contact height (where its floor is)
    uint16_t vx, vy;            // speed magnitudes, Q8 a tick
    int16_t vz;                 // Q8 a tick, + up
    uint8_t neg;                // 1: x speed negative, 2: y negative (kept at zero speed)
    uint8_t state;              // MState
    uint8_t ground;             // on the floor
    uint8_t air;                // ticks unsupported
    uint8_t daze;               // daze (the pad is dead while >= 80)
    uint8_t timer, timer2;      // state clocks
    uint8_t grip;               // the last floor had traction
    uint8_t launch;             // ticks a launch keeps turbo in the air
    uint8_t spared;             // the next landing cannot break it (a launch)
    uint8_t cp;                 // the route point it comes back on
    uint8_t steer;              // INKY: its steering (bits +y +x -y -x); the player: the route point ahead
    uint8_t hit;                // INKY: ticks it may be knocked off an edge
    uint8_t why;                // how it was lost (Lost)
    uint8_t fails;              // lost again and again on the same point (the autopilot moves on)
    uint8_t slab;               // the slab it was last over (a guess for the next query)
    int16_t ax, ay;             // where it is being pulled to (goo, vacuum), units
    fix::M3 rot;                // its rolling (the drawing)
};

// Why a marble was lost (the show).
enum Lost : uint8_t { L_SHATTER, L_FALL, L_EATEN, L_SUCKED, L_PECKED };

// The pad: bits as the guide's world axes, plus turbo.
enum : uint8_t { P_PY = 1, P_PX = 2, P_NY = 4, P_NX = 8, P_TURBO = 16 };

// ------------------------------------------------------------------ the hazards

struct Ent {
    uint8_t type, sel, prm;     // EntType, selector, param (the spawn record's)
    uint8_t state;
    int16_t x, y, h;            // units
    int16_t hx, hy;             // home
    int16_t tx, ty;             // where it hops to (a coil) / its step's start (goo)
    uint8_t t, t2;              // clocks
    uint8_t pc;                 // script cursor / steps
    int8_t dx, dy;              // moving (units a service)
    uint8_t who;                // its victim / target
    uint16_t vx;                // birds: speed
};

// What happened this tick, for sounds and effects.
enum EvType : uint8_t {
    E_LOST, E_LAND, E_WALL, E_KNOCK, E_GOAL, E_RESPAWN, E_PIPE, E_POP,
    E_STUN, E_STRUCK, E_BONUS, E_INKY_OFF, E_STAR, E_STAR_END, E_THROW
};
struct Ev { uint8_t type, who, arg; int16_t x, y, h; };
static const uint8_t MAX_EV = 10;

struct Game {
    uint8_t level;
    const Level *L;
    uint8_t nslab;
    uint8_t edge[MAXSLAB];      // per slab: the void past its edge: 1 +x, 2 +y, 4 -x, 8 -y; 16 rimmed (near the start or goal)
    uint8_t wall[2][MAXSLAB];   // per slab: its +x / +y wall's depth (units / 2; 0 none)
    int16_t lowH, topH;         // the course's lowest and highest floor (units)
    Marble m[NMARBLES];
    bool inky;
    Ent ents[NENTS];
    uint8_t nents;
    uint8_t piston[NPISTON];    // phases (0 rest)
    uint8_t pgPc[3], pgWait[3], pgRep[3], pgBody[3];
    uint8_t pgOff[3];           // a group with nobody in its rectangle
    uint8_t catapult;           // the catapult's phase (0 idle)
    uint8_t catWho;
    uint8_t retract;            // the retracting floor's phase (0-22)
    uint8_t wave, wave2;        // the wave's phase and its second crest's latch
    uint8_t hammerPhase;
    uint8_t star;               // the time star: ticks left of its freeze (0 none)
    uint8_t starsGame, starHere;// stars this game (max 3) / this course
    uint8_t pad;                // the player's pad this tick
    uint32_t ticks;
    uint32_t rng;
    int32_t cam;                // the camera's scroll ((x + y) / 4 - h / 2 at the screen's centre), units / 4
    int8_t waveOff;             // the wave lifting the marble (drawing)
    Ev ev[MAX_EV];
    uint8_t nev;
};

// Set up course `level`: the marble on its start, the hazards.
void load(Game &g, uint8_t level);
void slab(const Game &g, uint8_t i, Slab &s);

// The floor (contact height, units Q8) under world point x, y (units, Q8)
// and the slab it belongs to; false over the void.
struct Floor { int32_t h; uint8_t slab, mat, sp; int8_t sx, sy; };
bool floorAt(const Game &g, int32_t x, int32_t y, Floor &f, uint8_t hint = 0xFF);

// One 60 Hz tick with the player's pad (P_ bits).
void tick(Game &g, uint8_t pad);

// The autopilot's pad (scripts, tests): follow the route at a skill (0-255).
uint8_t aiPad(Game &g, uint8_t who, uint8_t skill);

// The route point x, y (units, the cell's centre).
inline int32_t routeX(const Game &g, uint8_t i) { return (g.L->route[i * 2] & 127) * 8 + 4; }
inline int32_t routeY(const Game &g, uint8_t i) { return (g.L->route[i * 2 + 1] & 127) * 8 + 4; }

// Seconds a course gives at a difficulty (0 EASY .. 2 PRO).
uint8_t courseTime(uint8_t level, uint8_t difficulty);

// A piston's / the retracting floor's / a panel's lift now, units.
int16_t specialLift(const Game &g, uint8_t slabIndex, int32_t x, int32_t y);
uint8_t specialOf(const Game &g, uint8_t slabIndex);   // kind << 5 | param, 0xFF none
int8_t pistonAt(int32_t x, int32_t y);                  // the piston cell at a point (-1 none)

inline int32_t px(const Game &g, uint8_t who) { return g.m[who].x >> 8; }
inline int32_t py(const Game &g, uint8_t who) { return g.m[who].y >> 8; }
inline int32_t pz(const Game &g, uint8_t who) { return g.m[who].h >> 8; }
inline bool playing(const Marble &m) { return m.state == M_PLAY; }
uint8_t rnd(Game &g);

}  // namespace course
