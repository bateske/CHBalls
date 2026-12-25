// BLBowl: the lane drawn in both views.
//
//   strategy view   the whole lane from straight above in a strip down the
//                   left of the screen: true scale across, and along it the
//                   front 17 m squeezed so the pin deck shows at the same
//                   scale as the width (a break mark shows where); the
//                   ball's path with its hook, the pins as dots and sticks
//   lane cam        3D: the neon hall, the lane to the pins with its arrows,
//                   gutters, deck, kickbacks and masking unit; the ball a
//                   rolling sphere and the pins projected bottle shapes,
//                   sorted by depth
#pragma once
#include <stdint.h>
#include "Bowl.h"
#include "src/kit/View.h"

namespace lane {

// The strategy view's mapping, world mm to screen 1/16 px.
void topXY(int32_t x, int32_t y, int32_t &sx16, int32_t &sy16);
// A camera at eye looking at target (mm).
void lookAt(view::Cam &c, const fix::V3 &eye, const fix::V3 &target, int32_t focal);
// Behind the bowler at the foul line.
void stanceCam(view::Cam &c, int32_t x, uint16_t angle);
// Chasing the ball down the lane.
void followCam(view::Cam &c, const bowl::Game &g);
// Low by the pin deck from one side (side -1 / +1); close: on one pin.
void pinCam(view::Cam &c, int8_t side, int8_t pin, const bowl::Game &g);

sphere::Look ballLook(uint8_t colour, uint8_t accent);

struct Aim {
    bool show;              // ball parked at the foul line with its path
    int16_t x;              // the stance, mm
    const int16_t *px, *py; // the predicted path
    uint8_t n;
    uint8_t colour;
};

// Draw the lane and everything on it in the 3D camera, or the strategy view
// when top is set (its own fixed mapping; `c` is unused there).
void draw(const view::Cam &c, bool top, const bowl::Game &g, const Aim &aim, const sphere::Look &look, uint32_t frame);
// One pin through a camera (also the title's pins).
void drawPin(const view::Cam &c, const bowl::Pin &p, int32_t x, int32_t y, int32_t z);
// The screen position (px) of a world point in either view, for effects.
bool screenOf(const view::Cam &c, bool top, int32_t x, int32_t y, int32_t z, int &px, int &py);
// The ten-pin diagram (a HUD piece): standing pins lit.
void diagram(int x, int y, uint16_t mask, uint8_t on, uint8_t off);

}  // namespace lane
