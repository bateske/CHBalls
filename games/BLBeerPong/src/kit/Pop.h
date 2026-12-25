// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: pops, the collection's signature particle.
//
// Every particle is a round dot that comes in 3 or 4 px across, flashes
// white on its first tick, and shrinks (4, 3, 2, 1 px) as it lives out.
// Major moments use RAINBOW: each dot runs through hot, orange, gold, aqua
// and violet, each one a step apart, so a burst shimmers. Minor moments use
// one colour.
//
// Positions are pixels; speeds are 1/16 px per tick, like Sizzle's. The
// pool replaces Sizzle's particles: a game sets SIZZLE_NO_PARTICLES 1 in
// its Fx.h, calls pop::update() once per logic tick (beside fx::update())
// and pop::draw() where it drew fx::drawParticles(), before the shake.
#pragma once
#include <stdint.h>

namespace pop {

static const uint8_t RAINBOW = 0x80;    // as a colour: cycle the neon hues

// Fine control: one dot. size 1..4 px; gravity in 1/16 px per tick per tick.
void spawn(int x, int y, int vx16, int vy16, uint8_t life, uint8_t colour,
           uint8_t size = 4, uint8_t gravity = 0);

// n dots flying out from a point at up to speed16, slowing as they go.
void burst(int x, int y, uint8_t n, int speed16, uint8_t colour);

// The big one: rainbow debris plus a short expanding light front and impact
// rays, for a goal, strike, pot or win. Only the latest light front persists.
void rainbow(int x, int y, uint8_t n = 24);

// A rainbow fountain thrown up from a point and falling back (a result).
void fountain(int x, int y, uint8_t n);

// Dots peeling off a moving thing (a trail): small, short, drifting.
void trail(int x, int y, uint8_t colour);

void update();          // once per logic tick
void draw();            // on top of the scene, before fx::applyShake()
// Apply camera displacement in pixels to dots and their impact front.
// Existing effects keep their world anchors when a playfield scrolls.
void scroll(int dy);
void scrollX(int dx);   // the same across (a playfield that follows sideways)
// The box round everything in flight (false: nothing is), so a game can
// draw the dots into its scene and hide them behind what stands in front.
bool bounds(int &x0, int &y0, int &x1, int &y1);
bool alive();           // any dot still flying
void clear();           // all gone (a new screen)

}  // namespace pop
