// BLLawn: the four fields and everything on them, drawn in both views.
//
//   strategy view   straight down, the whole field across the screen: aim
//                   line, where the throw will stop, the scoring marks
//   isometric view  a fixed 3/4 camera from the thrower's left, close in,
//                   following the play: grass stripes, boards, the house,
//                   the triangle, hoops and peg in 3D; balls as rolling
//                   spheres, discs and stones as extruded pucks
#pragma once
#include <stdint.h>
#include "Lawn.h"
#include "src/kit/View.h"

namespace field {

uint8_t surfaceOf(uint8_t mode);                // neon::Surface for a game
void topCam(view::Cam &c, const lawn::Game &g);
// The isometric camera centred on (x, y) mm, `zoom` px per metre.
void isoCam(view::Cam &c, int32_t x, int32_t y, int32_t zoom);

struct Aim {
    bool show;
    uint16_t angle;
    int32_t reach;          // mm along the aim where a straight throw stops (0: no marker)
    int32_t side;           // ... and across it (curling's curl), mm, + = left
    int16_t len;            // the dotted line's length, mm
};

// The stones' handles turn (presentation only): angle per ball, 65536/turn.
extern uint16_t spin[lawn::MAXB];

// Draws the field and everything on it. col: each side's colour. glow: bit
// per ball outlined (the balls that scored).
void draw(const view::Cam &c, const lawn::Game &g, const Aim &a, const uint8_t col[2], uint16_t glow, uint32_t frame);
bool screenOf(const view::Cam &c, int32_t xmm, int32_t ymm, int32_t zmm, int &x, int &y);
sphere::Look look(const lawn::Game &g, uint8_t b, const uint8_t col[2]);

}  // namespace field
