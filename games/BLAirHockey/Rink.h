// BLAirHockey: the rink drawn in both views.
//
//   strategy view   straight down, the whole rink between the score columns:
//                   rails with the neon rim, the ice with its air holes, the
//                   centre line and creases, the goal slots
//   rink cam        3D, low behind your mallet looking down the ice: the
//                   hall's floor grid, the table's body, the rails standing
//                   up, the far slot, the puck as a flat disc with a neon
//                   rim, the mallets with their rolling knobs, sorted by depth
#pragma once
#include <stdint.h>
#include "Hockey.h"
#include "src/kit/View.h"

namespace rink {

void topCam(view::Cam &c);
// Low behind player 0's mallet, looking up the rink; `followX` is the x the
// camera leans toward (mm).
void rinkCam(view::Cam &c, int32_t followX, int32_t followY);

static const uint8_t TRAIL = 8;

struct Scene {
    const hockey::Game *g;
    uint8_t colour[2];          // the players' neons
    const fix::M3 *knob;        // [2] the mallet knobs' orientations (they roll)
    int16_t trailX[TRAIL], trailY[TRAIL];   // the puck's last positions, mm, newest first
    uint8_t trail;              // how many of them to draw
    bool puck;                  // draw the puck (not while it is in a slot after a goal)
    uint8_t flashGoal;          // 1 / 2: that end's goal line strobes (player 0's goal = 1)
    bool grid;                   // the hall floor's neon grid (rink cam)
    bool reach;                 // ring your mallet's reach: the lunge is ready and the puck is in it
};

void draw(const view::Cam &c, const Scene &s, uint32_t frame);
// Screen position (px) of a world point, for effects.
bool screenOf(const view::Cam &c, int32_t xmm, int32_t ymm, int32_t zmm, int &x, int &y);

}  // namespace rink
