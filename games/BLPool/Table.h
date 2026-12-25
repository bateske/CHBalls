// BLPool: the table drawn in both views.
//
//   strategy view   straight down, the whole table, aim line with the ghost
//                   ball and where the object ball will go
//   cue cam         3D: the neon hall's floor grid, the table's body, rails,
//                   cloth and pockets, the balls as rolling spheres sorted by
//                   depth, the cue stick
#pragma once
#include <stdint.h>
#include "Pool.h"
#include "src/kit/View.h"

namespace table {

// The strategy view's camera (the table fills the width, centred at row cy).
void topCam(view::Cam &c, int16_t cy);
// The cue cam behind the cue ball, looking along `aim`.
void cueCam(view::Cam &c, const pool::Game &g, uint16_t aim);
// The follow cam while the balls run: high, wide, drifting after the action.
void followCam(view::Cam &c, const pool::Game &g, uint16_t aim);

sphere::Look look(uint8_t ball);

struct Aim {
    bool show;
    uint16_t angle;
    uint8_t power;          // 0..255 (the cue's pull-back)
    bool ghost;             // draw the predicted contact
};

// Draws the table and everything on it (a ball dropping into a pocket is
// drawn by the show instead).
void draw(const view::Cam &c, const pool::Game &g, const Aim &aim, uint32_t frame);
// Screen position (px) of a world point on the cloth, for effects.
bool screenOf(const view::Cam &c, int32_t xmm, int32_t ymm, int32_t zmm, int &x, int &y);

}  // namespace table
