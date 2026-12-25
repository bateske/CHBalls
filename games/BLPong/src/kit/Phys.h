// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: deterministic integer ball physics on a surface.
//
// Units: positions in 1/256 mm (Q8 millimetres), so a 9 ft pool table is
// 2540 x 1270 mm and fits easily; velocities in Q8 mm per 60 Hz tick.
// Each tick runs SUBSTEPS sub-steps so a fast ball never tunnels through a
// cushion or another ball. World x runs right, y up (north), z up off the
// surface.
//
// What it does: ball-ball collisions with mass and restitution, balls
// against fixed segments (cushions, rails, walls, pins, with their corners),
// rolling and sliding friction, an optional sideways curl (bowling hook,
// curling), height with gravity and bounces (airborne balls skip the
// surface rules), and each ball's ROLLING orientation for Sphere.h. Pockets,
// gutters, holes are the game's: it removes or parks a ball by clearing
// ACTIVE. Every collision is queued as an Event for sounds and effects.
//
// Graphics-free and host-tested (-DCHTEST).
#pragma once
#include <stdint.h>
#include "Fix.h"

namespace phys {

static const uint8_t SUBSTEPS = 8;

enum : uint8_t {
    ACTIVE = 1,     // simulated and drawn
    STILL  = 2,     // at rest (set by the sim when it stops)
    GHOST  = 4,     // moves but collides with nothing (an aim preview, a ball in a return chute)
};

struct Ball {
    int32_t x, y, z;        // Q8 mm (z: height of the ball's bottom above the surface)
    int32_t vx, vy, vz;     // Q8 mm per tick
    int16_t r;              // radius, mm
    uint8_t mass;           // relative mass (pool ball 16, cue ball 16, bowling ball 64 ...)
    uint8_t flags;
    int16_t follow;         // pool: top spin (+) / draw (-), Q8 of the speed it adds after the first hit
    int16_t curl;           // sideways acceleration, Q8 mm/tick^2 * 1/64, + = to the left of travel
    fix::M3 rot;            // orientation: world = rot * body
    uint8_t hits;           // collisions with other balls since the shot (for the rules)
};

struct Seg { int16_t x0, y0, x1, y1; };        // mm; balls bounce off both sides and its ends

struct Params {
    int16_t rollDecel;      // Q8 mm/tick^2 taken off a rolling ball's speed each tick
    uint8_t drag;           // speed *= (256 - drag) / 256 each tick (0 = none)
    uint8_t ballE;          // restitution ball-ball, /256
    uint8_t wallE;          // restitution against segments, /256
    int16_t gravity;        // Q8 mm/tick^2 (9.8 m/s^2 = 694)
    uint8_t bounceE;        // restitution off the surface for airborne balls, /256
    int16_t stopSpeed;      // below this (Q8 mm/tick) a rolling ball stops
};

enum EventType : uint8_t { HIT_BALL, HIT_WALL, BOUNCE, STOPPED };

struct Event {
    uint8_t type;
    uint8_t a, b;           // ball indices (b: the segment for HIT_WALL)
    uint16_t speed;         // closing speed, Q8 mm/tick (for loudness, shake)
    int16_t x, y;           // where, mm
};

static const uint8_t MAX_EVENTS = 16;

struct World {
    Ball *balls;
    uint8_t n;
    const Seg *segs;
    uint8_t nsegs;
    Params p;
    Event events[MAX_EVENTS];
    uint8_t nevents;        // this tick's (cleared by step)
    uint32_t ticks;
};

void place(Ball &b, int32_t xmm, int32_t ymm, int16_t r, uint8_t mass);   // at rest, identity orientation
void step(World &w);                    // one 60 Hz tick
bool moving(const World &w);            // any active ball not at rest
int32_t speed(const Ball &b);           // |v| in Q8 mm/tick
void shoot(Ball &b, uint16_t angle, int32_t speed);   // angle 65536/turn, 0 = +x

// The first thing a ball travelling from (x, y) at `angle` would hit within
// `range` mm: returns the ball index, 0xFE for a segment, 0xFF for nothing;
// *t is the distance travelled (mm) to contact. `skip` is the moving ball.
uint8_t cast(const World &w, int32_t xmm, int32_t ymm, int16_t r, uint16_t angle, int32_t range, uint8_t skip,
             int32_t *t);

}  // namespace phys
