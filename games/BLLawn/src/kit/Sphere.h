// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: real-time shaded, textured, ROLLING spheres.
//
// Every pixel of the disc is lit and textured from its own surface normal:
// the normal in camera space comes from the pixel's place in the disc, the
// ball's orientation (Fix.h's M3, updated by fix::roll as it travels) turns
// it into the ball's own coordinates, and a texture rule picks the colour
// there - so the stripe of a pool ball, the holes of a bowling ball or the
// panels of a soccer ball turn as the ball rolls. Shading is three steps of
// the colour's Neon ramp with an ordered dither between them, a specular
// glint, and a single-pixel contour sampled from the sphere itself.
//
// The inner loop runs from SRAM. A ball of radius 20 px is ~1250 pixels.
#pragma once
#include <stdint.h>
#include "Fix.h"

namespace sphere {

enum Kind : uint8_t {
    SOLID,          // one colour; `number` != 0 adds the two number circles (pool)
    STRIPE,         // white with a band of `colour` round the equator (pool 9-15)
    CUE,            // white with six small dots of `colour` (shows the roll)
    PLAIN,          // one colour, no marks (pong, skee-ball, pachinko)
    BOWLING,        // `colour` with three finger holes
    SOCCER,         // white with twelve pentagons of `colour` (dodgeball, foosball)
    GOLF,           // white, dimpled
    MARBLE,         // glassy `colour` with a swirl of `accent`
    BEACH,          // six segments: colour / accent / white (beach-ball, bocce variety)
    SEAM,           // `colour` with a curving seam of `accent` (tennis, baseball-ish)
};

struct Look {
    uint8_t kind;
    uint8_t colour;     // palette index (Neon.h)
    uint8_t accent;     // second colour, where the kind has one
    uint8_t number;     // pool number shown in the circles (0 = none)
};

// Where the light comes from, in camera space (x right, y down, z away from
// the viewer), Q14 unit vector. Default: up-left, toward the viewer.
void setLight(int16_t x, int16_t y, int16_t z);

// Draw a ball. Centre and radius in 1/16 px; the final bounds snap to the
// device pixel grid so small moving balls keep a symmetric silhouette.
// `m` is the camera rotation times the ball's orientation
// (fix::mul(camera, ball)), which turns camera-space normals into the
// ball's own space. glow: 0 = none, else a palette index for a 1 px outline
// (the neon glow on a selected ball).
void draw(int32_t cx16, int32_t cy16, int32_t r16, const fix::M3 &m, const Look &look, uint8_t glow = 0);

// The drop shadow on the surface: an ellipse of `ry/rx` squash, dithered
// darker than the surface under it (surface pixels are mapped through
// DARKER-like `remap`, or filled with `colour` when remap is null).
void shadow(int cx, int cy, int rx, int ry, uint8_t colour, uint8_t phase = 0);

}  // namespace sphere
