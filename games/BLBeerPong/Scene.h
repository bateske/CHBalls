// BLBeerPong: the table, the cups and the ball in both views.
//
//   strategy view   straight down on the rack you attack: the cups as rings
//                   of neon soda, the aim line and the landing marker; a
//                   side view of the arc along the bottom (sideStrip)
//   thrower's cam   3D behind the thrower's hand, down the table: the hall's
//                   floor grid, the table, the cups as shaded cylinders, the
//                   ball a spinning sphere with its shadow
#pragma once
#include <stdint.h>
#include "Cups.h"
#include "src/kit/View.h"

namespace scene {

void topCam(view::Cam &c);
// Behind the thrower, looking down the table (aim turns it a little).
void aimCam(view::Cam &c, int16_t aim);
// Chasing the ball: closes in on the rack as the ball gets there.
void followCam(view::Cam &c, const cups::Flight &f, int16_t aim);
// Low and close on one cup (the rim-rattle slow motion).
void rattleCam(view::Cam &c, int32_t x, int32_t y);

// A cup on its way out (sinking into the table) or splashing.
struct Gone { int16_t x, y; uint8_t t; uint8_t soda; };
static const uint8_t MAX_GONE = 3;

struct Show {
    bool marker;                // the landing marker (x, y on the rim plane)
    int32_t mx, my;
    bool path;                  // the predicted arc (dots), from throw t
    cups::Throw t;
    bool ball;                  // draw the flight's ball
    bool held;                  // the ball waits in the hand
    bool fire;                  // flaming ball
    uint8_t soda;               // the attacked rack's soda colour
    const Gone *gone;
    uint8_t ngone;
};

// The attacked rack `r` (its drawn positions), the flight, the show.
void draw(const view::Cam &c, const cups::Rack &r, const cups::Flight &f, const Show &s, uint32_t frame);
// The strategy view's side strip (rows 104..127): the arc from the side.
void sideStrip(const cups::Rack &r, const cups::Flight &f, const Show &s, uint32_t frame);
bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py);

}  // namespace scene
