// BLPong: the court, the balls, the paddles and the rules (no graphics, host-tested).
//
// A vertical court seen from above: side 0 (you, P1) defends the bottom end
// (y = 0), side 1 (the rival, P2) the top end (y = L). World units are mm,
// positions Q8 mm, velocities Q8 mm per 60 Hz tick, as the kit's Phys.
//
//   CLASSIC   pure pong: a flat ball, the angle off the paddle comes from
//             where it hits, the rally speeds up a little each return.
//   REMIX     the ball has height and hops on the floor (its shadow shows
//             where); paddle motion at contact adds curve; you may step in
//             and out of your box (hit the ball high for a SMASH); the rally
//             speeds up faster; power-ups appear on the court (MULTI-BALL,
//             WIDE paddle, FIRE: the next return is a smash).
//
// First to 11. The player who lost the point serves.
#pragma once
#include <stdint.h>
#include "src/kit/Fix.h"

namespace pong {

static const int32_t W = 1400, L = 2000;    // court, mm (x across, y along)
static const int16_t R = 60;                // ball radius, mm
static const int32_t PT = 50;               // paddle thickness, mm
static const int32_t PH = 64;               // paddle height (drawn), mm
static const int32_t HALF = 190;            // paddle half width, mm
static const int32_t HALF_WIDE = 300;
static const int32_t BASE = 110;            // a paddle's centre from its end line, mm
static const int32_t STEP_MAX = 380;        // REMIX: how far a paddle may step in
static const int32_t SMASH_Z = 110;         // REMIX: a ball hit this high (its bottom, mm) is smashed
static const uint8_t NBALLS = 3;
static const uint8_t TRAIL = 6;
static const uint8_t WIN_SCORE = 11;
static const int32_t SPEED0 = 26 * 256;     // the serve's speed
static const int32_t SPEED_MAX = 58 * 256;
static const int32_t EASY_SPEED0 = 21 * 256;  // EASY: the old, gentler rally
static const int32_t EASY_MAX = 50 * 256;
static const int32_t EASY_REACH = 30;        // EASY: side 0's paddle catches a ball this far past its ends, mm

enum Mode : uint8_t { CLASSIC, REMIX };
enum State : uint8_t { SERVE, RALLY, POINT, OVER };
enum Power : uint8_t { P_NONE, P_MULTI, P_WIDE, P_FIRE, P_COUNT };

struct Ball {
    int32_t x, y, z;            // Q8 mm (z: the ball's bottom above the floor)
    int32_t vx, vy, vz;         // Q8 mm / tick
    int16_t curve;              // sideways acceleration, Q8 mm / tick^2
    int16_t grav;               // REMIX: its gravity, Q8 mm / tick^2 (scaled with its speed: every return hops the same arc)
    bool on;
    fix::M3 rot;                // rolling orientation (Sphere.h)
    int16_t tx[TRAIL], ty[TRAIL], tz[TRAIL];   // the trail, mm, newest first
    uint8_t ntrail;
};

struct Paddle {
    int32_t x;                  // Q8 mm (centre)
    int32_t d;                  // Q8 mm: centre's distance from its own end line
    int32_t vx, vd;             // Q8 mm / tick
    int32_t half;               // mm
    uint16_t wideT;             // ticks of WIDE left
    bool fire;                  // the next return is a smash
};

// One tick's controls for a side.
struct Input {
    int8_t dx;                  // -1 left, +1 right (screen/world x)
    int8_t dd;                  // REMIX: +1 step in (toward the net), -1 back
    bool serve;
};

enum EventType : uint8_t { E_PADDLE, E_WALL, E_BOUNCE, E_GOAL, E_POWER, E_SERVE, E_SPAWN };

struct Event {
    uint8_t type;
    uint8_t side;               // paddle / scorer / collector
    uint8_t ball;
    uint8_t flags;              // E_PADDLE: 1 smash, 2 curve; E_POWER: the Power
    uint16_t speed;             // Q8 mm / tick
    int16_t x, y, z;            // mm
};

static const uint8_t MAX_EVENTS = 12;

struct Game {
    Ball b[NBALLS];
    Paddle p[2];
    uint8_t mode;
    uint8_t state;
    uint8_t score[2];
    uint8_t server;             // who serves (SERVE)
    uint8_t lastHit;            // who touched the ball last (0xFF: nobody yet)
    uint16_t t;                 // ticks in this state
    uint16_t hits;              // returns this rally
    uint16_t bestRally;
    uint16_t smashes[2];
    int32_t speed;              // the rally's speed, Q8 mm / tick
    // the power-up on the court
    uint8_t pu;                 // Power (P_NONE: none)
    int32_t pux, puy;           // mm
    uint16_t puT;               // ticks it has been up / ticks until the next
    uint8_t winner;             // OVER: 0 / 1; POINT: who scored
    bool easy;                  // EASY level: a slower serve and ramp (set after newGame)
    uint32_t seed;
    Event ev[MAX_EVENTS];
    uint8_t nev;
};

static const int32_t PU_R = 80;             // power-up pickup radius, mm

void newGame(Game &g, uint8_t mode, uint32_t seed);
// Start the next serve (after a point's pause): the server's ball sits on their paddle.
void readyServe(Game &g);
// One 60 Hz tick: paddles, balls, power-ups, scoring. Fills g.ev.
void step(Game &g, const Input in[2]);

// A paddle's centre in world mm.
int32_t paddleY(const Game &g, uint8_t side);
// The paddle's front face (the side facing the court), world y mm.
int32_t faceY(const Game &g, uint8_t side);
uint8_t ballsOn(const Game &g);
bool matchPoint(const Game &g);             // someone is one point from winning

// Where a ball crosses world y = `y` (mm), following walls and curve:
// returns false if it never gets there (moving away). *x gets the x (mm),
// *z the height there, *ticks how long it takes.
bool predict(const Ball &b, int32_t y, int32_t *x, int32_t *z, int32_t *ticks, uint8_t mode);

// The rival's hands: who plays `side` at `skill` 0..255 with a style
// (power: steps in for smashes; nerve: swings the paddle for curve and
// aims for the corners).
struct Ai {
    int32_t aimX, aimD;         // where it is going (mm)
    uint8_t watch;              // the ball it tracks
    uint8_t react;              // ticks until it re-reads the play
    int8_t swing;               // REMIX: the swing it puts on at contact
    uint16_t serveAt;           // when it serves
    uint32_t seed;
    bool gentle;                // EASY: feeds the ball back toward you, no curve, no smash
};
void aiReset(Ai &a, uint32_t seed);
Input aiThink(const Game &g, Ai &a, uint8_t side, uint8_t skill, uint8_t power, uint8_t nerve);

}  // namespace pong
