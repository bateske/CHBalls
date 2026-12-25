// BLMiniGolf: the hole drawn in both views.
//
//   strategy view   straight down, the whole hole fitted to the screen: the
//                   tiles, the walls as neon tubes, the aim line with its
//                   first bank, ramps marked with chevrons pointing downhill
//   isometric view  the same hole tilted toward the cup and followed close:
//                   the walls stand up as extruded polygons (the course a
//                   slab over the neon hall's grid), plateaus and ramps rise,
//                   the flag flies; walls, balls, bumpers and blades are drawn
//                   far to near
#pragma once
#include <stdint.h>
#include "Golf.h"
#include "src/kit/View.h"

namespace green {

static const uint16_t ISO_PITCH = 5461;     // fixed 2:1 pixel-art ground axes

void prepare();                             // after golf::loadHole(): wall heights, the view's heading
uint16_t isoYaw();
void topCam(view::Cam &c);
void isoCam(view::Cam &c, int32_t x, int32_t y, int32_t pxPerMmQ16);
int32_t isoFit(int32_t &cx, int32_t &cy);   // the scale (and centre) that shows the whole hole

struct Aim {
    bool show;
    uint16_t angle;
    uint8_t power;          // 0: a short guide; else the line runs as far as the putt would on the flat
};

struct Show {
    uint8_t glow[2];        // each player's ball outline
    uint8_t dropP, dropT;   // a ball sinking into the cup (dropT 1..24; 0 none)
    uint8_t hide;           // bit p: don't draw ball p
};

void draw(const view::Cam &c, const golf::Game &g, const Aim &aim, const Show &show, uint32_t frame);
bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py);

}  // namespace green
