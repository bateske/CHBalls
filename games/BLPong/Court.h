// BLPong: the court drawn in both views.
//
//   strategy view   straight down, the whole court: neon lines, the step
//                   boxes, paddles, the balls with their trails and shadows
//   arena cam       3D, tilted, from behind your paddle: the neon hall's
//                   floor grid, the court and its rails, the paddles as neon
//                   blocks, the balls as rolling spheres hopping over their
//                   shadows
#pragma once
#include <stdint.h>
#include "Pong.h"
#include "src/kit/View.h"

namespace court {

void topCam(view::Cam &c);
extern int32_t camT, camCy, camPitch, camDist, camFocal;   // the arena cam's framing (tunable)
// Behind side 0's paddle, following it a little.
void arenaCam(view::Cam &c, const pong::Game &g);

sphere::Look look(uint8_t ball);
uint8_t powerColour(uint8_t kind);

struct Style {
    uint8_t colour[2];          // each side's neon
    uint8_t glowSide;           // 0xFF none: the side whose paddle flashes (a hit)
    bool grid;                  // the hall floor's neon grid (arena cam)
};

void draw(const view::Cam &c, const pong::Game &g, const Style &st, uint32_t frame);
// Screen position (px) of a world point, for effects.
bool screenOf(const view::Cam &c, int32_t xmm, int32_t ymm, int32_t zmm, int &x, int &y);

}  // namespace court
