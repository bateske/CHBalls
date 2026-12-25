// BLMarble: the course drawn isometrically, at half the original's scale
// (the whole width of a course on screen, scrolling up and down with the
// marble as the original did) or, closer, at the original's own scale,
// following the marble across as well.
//
//   The slabs (Course.h) are painted far to near in the order tools/levels.py
//   gave them: each one's top (shaded by its slope, its material's colours,
//   a grid on every cell), its two near walls down to the lowest
//   neighbour or into the void (with a neon rim at the edge), then the
//   marbles and hazards far to near, each followed by the slabs in front of
//   it redrawn inside its box (a marble behind a step, falling past an edge).
#pragma once
#include <stdint.h>
#include "Course.h"
#include "src/kit/Sphere.h"

namespace iso {

void begin();
// The view: false the original's framing (half scale, the whole width), true closer (full scale).
void setZoom(bool near);
// The camera: scroll so a marble sits a little above the middle (or below
// it on a course that climbs). snap: jump there now.
void follow(const course::Game &g, uint8_t who, bool snap);
void lookAt(const course::Game &g, int32_t x, int32_t y, int32_t h, bool snap);
// pops: draw the particles into the scene (they move with it, and hide behind it), and light the tiles.
void draw(const course::Game &g, bool pops, uint32_t frame);
// Where a world point lands on screen in the view drawn last (px).
bool screenOf(int32_t x, int32_t y, int32_t h, int &sx, int &sy);

}  // namespace iso
