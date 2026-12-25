// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: the camera every game draws through.
//
// One world (millimetres, x right, y north, z up), two kinds of view:
//   TOP    orthographic, straight down: the strategy view (no distortion,
//          every angle true, the aim line is exact)
//   PERSP  a pinhole camera anywhere: the exciting view (behind the cue,
//          down the lane, over the shoulder)
// A game draws its scene once, through project()/poly()/ball(), and gets
// both views; cameras blend (lerp) for swoops between shots.
#pragma once
#include <stdint.h>
#include "Fix.h"
#include "Sphere.h"

namespace view {

struct Cam {
    bool ortho;
    fix::V3 eye;            // mm (PERSP); TOP: the point at the screen centre
    fix::M3 rot;            // world -> camera (rows: right, down, forward)
    int32_t focal;          // PERSP: focal length in px; TOP: px per mm, Q16
    int16_t cx, cy;         // screen centre, px
    uint16_t yaw, pitch;    // what rot was made from (for blends)
    int32_t dist;           // PERSP: eye distance from the target, mm
    fix::V3 target;

    // A camera orbiting `target` at `dist` mm, looking along `yaw` (0 = +x)
    // and down by `pitch` (16384 = straight down). focal in px.
    void orbit(const fix::V3 &target, uint16_t yaw, uint16_t pitch, int32_t dist, int32_t focal);
    // An overhead map: `centre` at the screen centre, `pxPerMm` Q16, the
    // world's +y up the screen when yaw = 16384.
    void top(const fix::V3 &centre, int32_t pxPerMmQ16, uint16_t yaw = 16384);
    // Fixed 2:1 pixel-art camera. yaw must be a diagonal (8192 + n*16384).
    void pixelIso(const fix::V3 &centre, int32_t pxPerMmQ16, uint16_t yaw = 8192);

    // World mm -> screen (1/16 px) and depth (mm; TOP: 1000). False when
    // behind the near plane.
    bool project(const fix::V3 &w, int32_t &sx16, int32_t &sy16, int32_t &depth) const;
    // Size on screen of `mm` at `depth`, in 1/16 px.
    int32_t size16(int32_t mm, int32_t depth) const;
    // The matrix Sphere::draw wants for a ball with orientation `ballRot`.
    fix::M3 ballMatrix(const fix::M3 &ballRot) const { return fix::mul(rot, ballRot); }
};

// Blend two orbit cameras (t 0..256): angles take the short way round.
Cam blend(const Cam &a, const Cam &b, int t);

static const int32_t NEAR = 40;     // mm

// A convex polygon in screen space: fillConvex() (CHGame's Draw.h) pixel for
// pixel, in about half the time. Corners in 1/16 px; dither < 0 is solid.
void fill(const int16_t *xy, uint8_t n, uint8_t colour, int dither = -1);

// Fill a world polygon (n <= 6 corners, convex, any winding), clipped to
// the near plane. dither as fillConvex (-1 solid). Returns false if nothing
// was drawn.
bool poly(const Cam &c, const fix::V3 *w, uint8_t n, uint8_t colour, int dither = -1);
// A world line, clipped to the near plane.
void line(const Cam &c, const fix::V3 &a, const fix::V3 &b, uint8_t colour);
// A ball resting at height z (mm, its bottom), shadow included: returns
// its depth for sorting (or -1 if not visible). shadowColour 0xFF: none.
int32_t ball(const Cam &c, int32_t xmm, int32_t ymm, int32_t zmm, int16_t r, const fix::M3 &rot,
             const sphere::Look &look, uint8_t shadowColour, uint8_t glow = 0);
// A flat disc on the surface (a pocket, a hole, a cup rim): drawn as the
// projected ellipse.
void disc(const Cam &c, int32_t xmm, int32_t ymm, int32_t zmm, int32_t rmm, uint8_t colour);

}  // namespace view
