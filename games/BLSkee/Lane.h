// BLSkee: the alley drawn in both views.
//
//   strategy view   straight down: the whole alley on the left (the aim's
//                   path up the lane), the ring board blown up on the right
//                   (the flight line, the last ball's mark, the EASY ghost)
//   alley cam       3D from behind the ball, down the lane: the neon hall,
//                   the maple lane, the hump and the ring board tilted toward
//                   the player, the rings as projected ellipses
#pragma once
#include <stdint.h>
#include "Skee.h"
#include "src/kit/View.h"

namespace lane {

// The two overhead cameras of the strategy view.
void fullCam(view::Cam &c);
void zoomCam(view::Cam &c);
// The 3D cameras: behind the release point, chasing the ball, over the board.
void aimCam(view::Cam &c, int32_t x);
void chaseCam(view::Cam &c, int32_t bx, int32_t by);
void boardCam(view::Cam &c, int32_t fx, int32_t fy, bool close);

// The drawing's height of the floor at y (the hump and the tilted board).
int32_t hv(int32_t y);

sphere::Look ballLook(uint8_t colour);

struct Show {
    bool aim;                   // draw the aim path
    const skee::Pt *path;       // the predicted way up the lane
    uint8_t npath;
    uint16_t heading;           // the flight line's direction
    bool ghost;                 // the predicted landing (gx, gy)
    int16_t gx, gy;
    int16_t markX, markY;       // the last ball's landing (markY 0: none)
    uint8_t lit;                // ring value flashing (0 none)
    uint8_t ballColour;
    bool ball;                  // draw the ball in play
    uint8_t drop;               // 1..16: the ball sinking into its hole
    uint8_t hole;               // the aim lines up on a top hole: 1 left 100, 2 the 50, 3 right 100 (0 none)
    bool noSign;                // leave the SKEE sign out (the result's banner hangs there)
};

// The strategy view: both overheads, the frame between them.
void drawTop(const skee::Game &g, const Show &s, uint32_t frame);
// The alley cam.
void drawPersp(const view::Cam &c, const skee::Game &g, const Show &s, uint32_t frame);
// Screen position (px) of a floor point, for effects; z above the floor.
bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py);
// The same for the strategy view (the zoom panel on the board, else the full alley).
bool topScreenOf(int32_t x, int32_t y, int &px, int &py);

}  // namespace lane
