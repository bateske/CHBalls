// BLFoos: the table drawn in both views.
//
//   strategy view    straight down, the whole table: rods across it, the
//                    men as team-coloured blocks with their feet showing
//                    when they swing, the ball with a speed trail
//   broadcast view   3D from the long side, following the ball like a TV
//                    camera: the neon hall, the table's body and walls, the
//                    goals with their nets, the rods, the little men as
//                    polygons that really spin, the ball a rolling sphere
#pragma once
#include <stdint.h>
#include "Foos.h"
#include "src/kit/View.h"

namespace field {

void topCam(view::Cam &c);
// The broadcast camera looking at (focus, focusY) mm; zoom 256 = normal, more = closer.
void tvCam(view::Cam &c, int32_t focus, int32_t focusY, int32_t zoom);

struct Look {
    uint8_t team[2];        // shirt colours
    uint8_t active[2];      // each side's held rod (index into foos::RODS), 0xFF none
    uint8_t ballGlow;       // 0 none
};

void draw(const view::Cam &c, const foos::Game &g, const Look &look, uint32_t frame);
// Screen position (px) of a world point, for effects.
bool screenOf(const view::Cam &c, int32_t xmm, int32_t ymm, int32_t zmm, int &x, int &y);

sphere::Look ballLook();

}  // namespace field
