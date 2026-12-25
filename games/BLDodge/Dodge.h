// BLDodge: the court, the bodies, the ball, the rules and the team AI (no
// graphics, host-tested). Super Dodge Ball's exchange, after the clean-room
// recreation spec (Super_Dodge_Ball_Recreation_Spec, NOTES.md has the
// mapping): one ball, hit points, an outfield, power shots earned by a run
// or a running jump, and catches that turn the ball round.
//
// A gym court W x H split by the centre line (x = MID). Each team has six:
// three INNER players with hit points on its own half, and three
// OUTFIELDERS round the OTHER half (one past each sideline, one past the end
// line), so every attack can come from the front, a flank or behind.
// Outfielders have no hit points. Knock all three of a team's inner players
// out (HP 0) to win.
//
// Actors: team * 6 + k; k 0-2 inner, 3 the top (north) outfielder, 4 the
// bottom, 5 the end. Team 0 is yours (left half), team 1 the rival's; the
// rival is actor LEADER.
//
// World units: mm, x right, y north (away from the camera), z up. Bodies and
// the ball keep Q4 mm (1/16 mm) and Q4 mm per tick; a tick is 1/60 s.
#pragma once
#include <stdint.h>

namespace dodge {

static const int32_t W = 6400, H = 3600, MID = W / 2;
static const int32_t LINE = 650;            // the outfielders' line, outside the court
static const int32_t GYM = 1250;            // the gym walls, outside the court
static const int32_t BR = 150;              // ball radius
static const int32_t BODY_R = 260;          // a body's reach for the ball
static const int32_t BODY_H = 1300, DUCK_H = 620;
static const uint8_t N = 12;
static const uint8_t LEADER = 7;
static const uint8_t RELEASE = 8;           // ticks from B to the ball leaving the hand (two NES actor updates)

enum Act : uint8_t {
    STAND, RUN, JUMP, THROW, PASS, CATCH, CAUGHT, DUCK, LAND, HURT, FLY, DOWN, KO, CHEER,
};
// Shots: ordinary ones by context, then the specials (a run or a running jump released in its window).
enum Shot : uint8_t {
    S_PASS, S_NORMAL, S_RUN, S_JUMP, S_BLAST, S_METEOR, S_WAVE, S_ZIGZAG, S_BURST, S_UPPER, SHOTS,
};
enum BallState : uint8_t { HELD, FLIGHT, LOB, LOOSE };     // LOB: a pass
enum Phase : uint8_t { READY, PLAY, DONE, OVER };

struct Spot { int32_t x, y, z; };   // Q4 mm

struct Actor : Spot {       // (z: the feet)
    int16_t vx, vy, vz;     // Q4 mm / tick
    uint8_t act, t;         // what it is doing, ticks in it
    int8_t face;            // +1 right, -1 left
    int8_t run;             // RUN: the direction
    uint8_t runAge;         // ticks since the run began (on through a throw's start-up); 0: not running
    uint8_t hp;             // inner players' hit points; 0: knocked out
    uint8_t kind;           // KINDS row: speed, power, defence, specials
    uint8_t air;            // in the air: 1 a standing jump, 2 a running jump
    uint8_t cool;           // ticks before another catch
    uint8_t touched;        // the throw (Ball::id) that last touched this body
    uint8_t idle;           // ticks standing still (turns to face the ball)
    int8_t aim;             // who it throws at
    int8_t mate;            // who it passes to
    // the AI
    uint8_t plan, aiT, react, dfn, sk;
    int8_t err;
    int16_t gx, gy;         // a goal, mm
};

struct Ball : Spot {        // (z: its bottom)
    int16_t vx, vy, vz;     // Q4 mm / tick
    uint8_t state;
    int8_t holder;          // HELD: who
    int8_t from;            // the thrower / passer
    int8_t to;              // the target (FLIGHT) or the receiver (LOB)
    uint8_t team;           // the thrower's
    uint8_t shot, power;    // power: what the next body it touches takes (2 less per body)
    uint8_t t, ph, id, hits;   // ph: a special's phase (ordinary shots: the human threw it)
    int16_t hx, hy;         // the heading, Q8 unit (the special paths)
};

enum EvType : uint8_t {
    E_THROW,    // v shot
    E_PASS, E_CATCH, E_RECV,
    E_HIT,      // v damage, f: 1 sent flying, 2 knocked out, 4 a special, 8 the last one
    E_THUD,     // a body hits the floor, v its speed
    E_PICK, E_BOUNCE, E_WALL, E_GO, E_END,
};
struct Event {
    uint8_t type, p, v, f;
    int16_t x, y, z;        // mm
};
static const uint8_t MAX_EV = 10;

// One tick of the human's buttons (team 0's selected actor).
struct Pad {
    int8_t dx, dy;          // -1, 0, +1 (dy +1 = north, up the screen)
    uint8_t a, b;           // held
    uint8_t aDown, bDown;   // just pressed
};

struct Config {
    uint8_t rival;          // rivals::Id: the leader's specials
    uint8_t skill;          // the rival's team (rivals::skill at GYM)
    uint8_t power;          // the rival's style (rivals::Rival::power, nerve)
    uint8_t nerve;
    uint8_t mates;          // your AI teammates' skill
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO: the power windows, EASY's catch help
};

struct Game {
    Actor a[N];
    Ball b;
    Config cfg;
    bool cpu[2];            // the team plays itself (team 0: autopilot for tests and demos)
    uint8_t sel;            // team 0's controlled actor
    uint8_t selT;           // ticks since control last moved
    uint8_t phase;
    uint16_t t;             // ticks in this phase
    uint8_t winner;
    uint8_t passes;         // passes since the last throw (the AI stops passing at 3)
    uint16_t hits[2], catches[2], throws[2];
    // the human's input history: a double tap runs, A + B together jumps
    int8_t pdx, tapDir;
    uint8_t tapT, aAge, bAge;
    Event ev[MAX_EV];
    uint8_t nev;
    uint32_t seed;
};

void newMatch(Game &g, const Config &cfg, uint32_t seed);
void tick(Game &g, const Pad &pad);

inline int32_t ax(const Actor &a) { return a.x >> 4; }
inline int32_t ay(const Actor &a) { return a.y >> 4; }
inline int32_t az(const Actor &a) { return a.z >> 4; }
inline bool inner(uint8_t i) { return i % 6 < 3; }
uint8_t alive(const Game &g, uint8_t team);         // inner players with hit points left
uint8_t maxHp(const Game &g, uint8_t i);
// The opponent actor i throws at: the one up or down the court when dy is
// held, else the nearest (max(|dx|, |dy|), as the original). -1: none.
int8_t aimTarget(const Game &g, uint8_t i, int8_t dy);
// The enemy throw heading for actor i: ticks until it arrives, else -1.
int32_t threat(const Game &g, uint8_t i);
// The catch window (ticks after B) against the ball in flight, and whether
// actor i faces it (a catch needs both).
uint8_t catchWindow(const Game &g, uint8_t team);
bool facing(const Game &g, uint8_t i);
// A throw begun now by actor i would leave the hand inside its power window
// (a run, or a running jump near its top): its special. 0: an ordinary throw.
uint8_t powerShot(const Game &g, uint8_t i);
// The display's wrap for a body sent flying round the world: move it dx mm.
void shift(Game &g, uint8_t i, int32_t dx);

}  // namespace dodge
