// BLDodge: the gym through the side-on follow camera, and the cinematic orbit.
#pragma once
#include <stdint.h>
#include "Dodge.h"
#include "src/kit/View.h"

namespace court {

// The NES-style camera: side on, punched in, sliding along the court after
// the play (fx, fy). The bullet time: age 1..ORBIT_SLOW one slow full turn
// round (ox, oy), its first quarter swinging round behind a player facing
// dir (+1 right, -1 left), then to ORBIT_T a quick whip back; 0 is play.
static const uint8_t ORBIT_SLOW = 168, ORBIT_T = 180;
void actionCam(view::Cam &c, int32_t fx, int32_t fy, uint8_t age = 0, int8_t dir = 1, int32_t ox = 0,
               int32_t oy = 0);

extern const uint8_t WHITE_ALL[16];     // a remap: the white flash of a hit

struct Show {
    uint8_t remap[dodge::N][16];    // each player's colours (team, hair)
    uint8_t flash[dodge::N];        // frames of white hit flash left
    int8_t sel;                     // the human's player (-1: none, e.g. autopilot)
    int8_t aimAt;                   // the reticle (the human's target), -1 none
    uint8_t leaderMark;             // crown colour over the rival (0: none)
    fix::M3 spin;                   // the ball's roll
};

// The empty court, its centre line in colour `mid` (the title's stage).
void gym(const view::Cam &c, uint8_t mid);
void draw(const view::Cam &c, const dodge::Game &g, const Show &s, uint32_t frame);
// Screen position (px) of a world point, through the camera.
bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py);
// The same for an actor's spot on the court, z mm up.
bool feet(const view::Cam &c, const dodge::Actor &m, int32_t z, int &px, int &py);

}  // namespace court
