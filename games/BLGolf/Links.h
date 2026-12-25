// BLGolf: the course drawn in both views, through one view::Cam.
//
//   strategy view   straight down, turned so the aim points up the screen,
//                   zoomed to the club's reach: target point and a loose
//                   dispersion ring (the path preview stays in 3D)
//   3D view         behind the ball looking down the fairway: a night sky
//                   with hills and stars, the ground as a few clipped
//                   polygons (rough, fairway, water, sand, green), trees as
//                   cones sorted with the balls and the flag by depth
#pragma once
#include <stdint.h>
#include "Golf.h"
#include "src/kit/View.h"

namespace links {

static const uint8_t PATH_N = 28;

// What to draw on top of the course.
struct Scene {
    const course::Hole *h;
    uint8_t nballs;
    struct B {
        int32_t x, y, z;        // Q16 dm
        fix::M3 rot;
        sphere::Look look;
        bool show;
    } balls[2];
    uint8_t active;             // the ball being played (gets the glow)
    bool aim;                   // target ring overhead; estimated path in 3D
    uint16_t aimAngle;
    int32_t targetX, targetY, spread;  // the overhead reticle (eased by Screens)
    uint8_t ring;               // its colour (HOT: the distance hit a stop)
    int32_t landX, landY;       // first touchdown (dm)
    bool land;                  // show the landing ring (not for putts)
    uint8_t npath;              // the predicted path, sampled
    int16_t px[PATH_N], py[PATH_N], pz[PATH_N];
};

// The strategy view: the ball at (64, 104), the aim up the screen, `range`
// dm from the ball to the top of the view.
void topCam(view::Cam &c, const course::Hole &h, int32_t xdm, int32_t ydm, uint16_t aim, int32_t range);
// The whole hole, tee at the bottom.
void overviewCam(view::Cam &c, const course::Hole &h);
// Behind the ball looking along `aim` (lower and closer when putting).
void behindCam(view::Cam &c, const course::Hole &h, int32_t xdm, int32_t ydm, uint16_t aim, bool putting);
// Chasing a ball in the air or rolling (Q16 dm), heading `dir`.
void chaseCam(view::Cam &c, const course::Hole &h, int32_t x, int32_t y, int32_t z, uint16_t dir, bool putting);
// At the green looking back down the ball's flight (`dir`), framing the landing.
void greenCam(view::Cam &c, const course::Hole &h, int32_t landX, int32_t landY, uint16_t dir);
// The flyover at the start of a hole: t 0..256 from the tee to the green.
void flyCam(view::Cam &c, const course::Hole &h, int t);

void draw(const view::Cam &c, const Scene &s, uint32_t frame);
#if CHGAME_DEBUG
// Simulator A/B: 3D effect candidates (1 shot tracer, 2 horizon haze, 4 wind streaks).
// The tracer reads the flight Screens records into the path arrays.
extern uint8_t fx;
#endif
bool screenOf(const view::Cam &c, int32_t xdm, int32_t ydm, int32_t zdm, int &px, int &py);

}  // namespace links
