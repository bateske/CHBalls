// BLAirHockey: the rink in both views (Rink.h).
#pragma GCC optimize("Os")
#include "Rink.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace rink {

using fix::V3;
using hockey::W;
using hockey::L;
using hockey::G0;
using hockey::G1;
using hockey::PR;
using hockey::MR;

static const int32_t RAIL = 60;           // rail width beyond the ice, mm
static const int32_t RAIL_Z = 40;         // height of the rail top
static const int32_t SKIRT_Z = -320;      // bottom of the table's body
static const int32_t PUCK_H = 14;         // the puck's thickness
static const int32_t MALLET_H = 22;       // the mallet's skirt
static const int16_t KNOB = 32;           // the knob's radius

void topCam(view::Cam &c) {
    c.cx = 64; c.cy = 64;
    V3 centre = {W / 2, L / 2, 0};
    c.top(centre, 4567);                  // 0.0697 px per mm: the rails span 124 px
}

void rinkCam(view::Cam &c, int32_t fx, int32_t fy) {
    V3 t = {W / 2 + (fx - W / 2) / 2, fy + 560, 0};
    c.cx = 64; c.cy = 56;
    c.orbit(t, 16384, 4300, 960, 108);
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

static void quad(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col) {
    V3 q[4] = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
    view::poly(c, q, 4, col);
}

// A narrow reflection seam, sampled on the final pixel grid so it never swims.
static void sheen(const view::Cam &c, int32_t x0, int32_t x1) {
    V3 q[4] = {{x0, 0, 0}, {x1, 0, 0}, {x1, L, 0}, {x0, L, 0}};
    view::poly(c, q, 4, SURF_LT, 0);
}

// A vertical face from (ax, ay) to (bx, by), z0..z1.
static void wall(const view::Cam &c, int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t z0, int32_t z1,
                 uint8_t col) {
    V3 q[4] = {{ax, ay, z1}, {bx, by, z1}, {bx, by, z0}, {ax, ay, z0}};
    view::poly(c, q, 4, col);
}

static void seg(const view::Cam &c, int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t z, uint8_t col) {
    view::line(c, V3{ax, ay, z}, V3{bx, by, z}, col);
}

// An arc of a circle on the ice, from angle a0 through `span` (65536 per turn).
static void arc(const view::Cam &c, int32_t cx, int32_t cy, int32_t r, uint16_t a0, uint16_t span, uint8_t n,
                uint8_t col) {
    int32_t px = cx + ((fix::cos16(a0) * r) >> 14), py = cy + ((fix::sin16(a0) * r) >> 14);
    for (uint8_t i = 1; i <= n; i++) {
        uint16_t a = (uint16_t)(a0 + (uint32_t)span * i / n);
        int32_t qx = cx + ((fix::cos16(a) * r) >> 14), qy = cy + ((fix::sin16(a) * r) >> 14);
        seg(c, px, py, qx, qy, 0, col);
        px = qx; py = qy;
    }
}

// The hall's floor in the rink cam: a dark plane with a neon grid to the horizon.
static void hall(const view::Cam &c, uint32_t frame, bool grid) {
    int floor = stage::backdrop(c, frame);
    const int32_t Z = -760, S = 700;
    for (int32_t k = -5; grid && k <= 7; k++) seg(c, k * S - 1600, -3600, k * S - 1600, 6000, Z, PLUM);
    for (int32_t k = -5; grid && k <= 8; k++) seg(c, -4600, k * S - 800, 5600, k * S - 800, Z, PLUM);
    stage::walls(c, frame, floor);
}

static void table3d(const view::Cam &c) {
    const int32_t x0 = -RAIL, x1 = W + RAIL, y0 = -RAIL, y1 = L + RAIL;
    // the body's outer sides facing the camera
    if (c.eye.y < y0) wall(c, x0, y0, x1, y0, SKIRT_Z, RAIL_Z, PLUM);
    if (c.eye.y > y1) wall(c, x1, y1, x0, y1, SKIRT_Z, RAIL_Z, PLUM);
    if (c.eye.x < x0) wall(c, x0, y1, x0, y0, SKIRT_Z, RAIL_Z, PLUM);
    if (c.eye.x > x1) wall(c, x1, y0, x1, y1, SKIRT_Z, RAIL_Z, PLUM);
    seg(c, x0, y0, x1, y0, SKIRT_Z + 40, VIOLET);
    seg(c, x0, y0, x0, y1, SKIRT_Z + 40, VIOLET);
    seg(c, x1, y0, x1, y1, SKIRT_Z + 40, VIOLET);
}

// The real machine's goal bridge sits beyond the far rail. Its canopy and
// inset light modules frame the opponent without occupying the ice.
static void goalBridge(const view::Cam &c, uint8_t goal, uint32_t frame) {
    if (c.ortho) return;
    const int32_t y = L + 100;
    for (uint8_t side = 0; side < 2; side++) {
        int32_t x = side ? W + 50 : -180;
        wall(c, x, y, x + 130, y, -40, 310, NIGHT);
        wall(c, x + 16, y - 1, x + 40, y - 1, 20, 280, VIOLET);
        for (int32_t z = 70; z < 240; z += 60)
            wall(c, x + 60, y - 2, x + 108, y - 2, z, z + 28,
                 goal && ((frame >> 2) & 1) ? WHITE : FX_A);
    }
    wall(c, -180, y, W + 180, y, 265, 330, PLUM);
    quad(c, -180, y, W + 180, y + 100, 330, VIOLET);
    seg(c, -180, y, W + 180, y, 330, CHROME);
    wall(c, W / 2 - 165, y - 2, W / 2 + 165, y - 2, 270, 319, INK);
    for (int32_t x = W / 2 - 130; x < W / 2 + 130; x += 65)
        wall(c, x, y - 3, x + 38, y - 3, 284, 306, goal ? FX_B : AQUA);
}

// The rails' inner faces that face the camera, the slots cut through the ends.
static void innerFaces(const view::Cam &c) {
    if (c.eye.x > 0) wall(c, 0, 0, 0, L, 0, RAIL_Z, VIOLET);
    if (c.eye.x < W) wall(c, W, L, W, 0, 0, RAIL_Z, VIOLET);
    if (c.eye.y < L) {
        wall(c, 0, L, G0, L, 0, RAIL_Z, SURF_DK);
        wall(c, G1, L, W, L, 0, RAIL_Z, SURF_DK);
        wall(c, G0, L, G1, L, 0, RAIL_Z, INK);
    }
    if (c.eye.y > 0) {
        wall(c, W, 0, G1, 0, 0, RAIL_Z, SURF_DK);
        wall(c, G0, 0, 0, 0, 0, RAIL_Z, SURF_DK);
        wall(c, G1, 0, G0, 0, 0, RAIL_Z, INK);
    }
}

static void rails(const view::Cam &c, uint8_t flash, uint32_t frame) {
    const int32_t x0 = -RAIL, x1 = W + RAIL, y0 = -RAIL, y1 = L + RAIL;
    int32_t z = c.ortho ? 0 : RAIL_Z;
    quad(c, x0, y0, 0, y1, z, NIGHT);
    quad(c, W, y0, x1, y1, z, NIGHT);
    quad(c, 0, y0, G0, 0, z, NIGHT);
    quad(c, G1, y0, W, 0, z, NIGHT);
    quad(c, 0, L, G0, y1, z, NIGHT);
    quad(c, G1, L, W, y1, z, NIGHT);
    // the slots: black mouths through the end rails
    quad(c, G0, y0, G1, 0, z, INK);
    quad(c, G0, L, G1, y1, z, INK);
    // the neon rim round the outside, the chrome lip on the inside
    seg(c, x0, y0, x1, y0, z, FX_A); seg(c, x1, y0, x1, y1, z, FX_A);
    seg(c, x1, y1, x0, y1, z, FX_A); seg(c, x0, y1, x0, y0, z, FX_A);
    seg(c, 0, 0, 0, L, z, CHROME); seg(c, W, 0, W, L, z, CHROME);
    seg(c, 0, 0, G0, 0, z, CHROME); seg(c, G1, 0, W, 0, z, CHROME);
    seg(c, 0, L, G0, L, z, CHROME); seg(c, G1, L, W, L, z, CHROME);
    // the goal lines glow; the scored-on one strobes
    uint8_t c0 = flash == 1 ? ((frame >> 1) & 1 ? WHITE : HOT) : FX_B;
    uint8_t c1 = flash == 2 ? ((frame >> 1) & 1 ? WHITE : HOT) : FX_B;
    seg(c, G0, 0, G1, 0, 0, c0);
    seg(c, G0, L, G1, L, 0, c1);
    // Recessed fasteners and segmented return-channel lights on the metal rail.
    for (int32_t y = L / 6; y < L; y += L / 6) {
        for (uint8_t side = 0; side < 2; side++) {
            int px, py;
            if (!screenOf(c, side ? W + RAIL / 2 : -RAIL / 2, y, z, px, py)) continue;
            gfx_pixel(px, py, CHROME);
            gfx_pixel(px + 1, py + 1, INK);
        }
    }
    // Brushed metal panels sit between the fasteners, above a dark rail channel.
    for (int32_t y = 40; y < L - 100; y += 280) {
        quad(c, -RAIL + 12, y, -12, y + 150, z, PLUM);
        quad(c, W + 12, y, W + RAIL - 12, y + 150, z, PLUM);
        seg(c, -RAIL + 12, y + 150, -12, y + 150, z, CHROME);
        seg(c, W + 12, y + 150, W + RAIL - 12, y + 150, z, CHROME);
    }
}

static void markings(const view::Cam &c) {
    seg(c, 0, L / 2, W, L / 2, 0, HOT);
    arc(c, W / 2, L / 2, 160, 0, 65535, 16, HOT);
    arc(c, W / 2, 0, 250, 0, 32768, 8, VIOLET);
    arc(c, W / 2, L, 250, 32768, 32768, 8, VIOLET);
    // the face-off dots
    int px, py;
    for (uint8_t k = 0; k < 2; k++) {
        if (screenOf(c, W / 2, k ? L - L / 4 : L / 4, 0, px, py)) {
            gfx_pixel(px, py, VIOLET); gfx_pixel(px + 1, py, VIOLET);
            gfx_pixel(px, py + 1, VIOLET); gfx_pixel(px + 1, py + 1, VIOLET);
        }
    }
}

// Air holes are features of the laminate, and follow it in both cameras.
static void airHoles(const view::Cam &c) {
    for (int32_t y = 100; y < L; y += 120) {
        for (int32_t x = 80 + ((y / 120) & 1) * 60; x < W - 50; x += 120) {
            int px, py;
            if (screenOf(c, x, y, 0, px, py) && px >= 0 && px < 128 && py >= 0 && py < 128)
                gfx_pixel(px, py, SURF_DK);
        }
    }
}

static void puck3(const view::Cam &c, const hockey::Game &g) {
    int32_t x = g.puck.x >> 8, y = g.puck.y >> 8;
    if (!c.ortho) {
        int px, py;
        if (screenOf(c, x, y, 0, px, py)) {
            int32_t sx, sy, d;
            c.project(V3{x, y, 0}, sx, sy, d);
            int r = (int)((c.size16(PR, d) + 8) >> 4);
            sphere::shadow(px + 1, py + 1, r, r * 2 / 5 + 1, SURF_DK, 0);
        }
        view::disc(c, x, y, 0, PR, INK);                // the edge
    }
    view::disc(c, x, y, PUCK_H, PR, FX_A);              // the neon rim
    view::disc(c, x, y, PUCK_H, PR * 3 / 4, INK);
    view::disc(c, x, y, PUCK_H, PR / 4, GOLD);
}

static void mallet3(const view::Cam &c, const hockey::Game &g, uint8_t p, uint8_t col, const fix::M3 &knob) {
    int32_t x = g.mallet[p].x >> 8, y = g.mallet[p].y >> 8;
    neon::Ramp r = neon::ramp(col);
    if (c.ortho) {
        int px, py;
        if (screenOf(c, x, y, 0, px, py)) gfx_fillCircle(px, py, (int)((MR * c.focal + 2048) >> 16) + 1, INK);
    } else {
        view::disc(c, x + 24, y - 30, 0, MR + 10, SURF_DK);
        view::disc(c, x, y, 0, MR, INK);
        view::disc(c, x, y, MALLET_H / 2, MR, r.dk);
    }
    view::disc(c, x, y, MALLET_H, MR, col);
    view::disc(c, x, y, MALLET_H, MR * 7 / 10, r.dk);
    sphere::Look l = {sphere::PLAIN, col, 0, 0};
    view::ball(c, x, y, MALLET_H, KNOB, knob, l, 0xFF);
}

static void trail(const view::Cam &c, const Scene &s) {
    static const uint8_t COL[4] = {WHITE, FX_A, VIOLET, PLUM};
    int32_t z = c.ortho ? 0 : PUCK_H / 2;
    for (uint8_t i = 0; i + 1 < s.trail; i++) {
        uint8_t col = COL[i * 4 / s.trail];
        V3 a = {s.trailX[i], s.trailY[i], z}, b = {s.trailX[i + 1], s.trailY[i + 1], z};
        view::line(c, a, b, col);
        if (i < 3) {
            // thicker near the puck
            V3 a2 = {a.x + 14, a.y + 14, z}, b2 = {b.x + 14, b.y + 14, z};
            view::line(c, a2, b2, col);
            V3 a3 = {a.x - 14, a.y - 14, z}, b3 = {b.x - 14, b.y - 14, z};
            view::line(c, a3, b3, col);
        }
    }
}

void draw(const view::Cam &c, const Scene &s, uint32_t frame) {
    const hockey::Game &g = *s.g;
    dbg::profStart();
    if (c.ortho) {
        gfx_fillRect(0, 0, 128, 128, NIGHT);
    } else {
        hall(c, frame, s.grid);
        dbg::prof(0);
        goalBridge(c, s.flashGoal, frame);
        table3d(c);
    }
    quad(c, 0, 0, W, L, 0, SURF);
    // A broad, quiet specular strip and a shadow under the opposite rail.
    quad(c, W / 5, 0, W * 2 / 5, L, 0, SURF_LT);
    sheen(c, W / 5 - 28, W / 5);
    sheen(c, W * 2 / 5, W * 2 / 5 + 28);
    quad(c, W - 24, 0, W, L, 0, SURF_DK);
    airHoles(c);
    markings(c);
    dbg::prof(1);
    if (!c.ortho) innerFaces(c);
    rails(c, s.flashGoal, frame);
    dbg::prof(2);
    if (s.trail > 1) trail(c, s);
    if (s.reach) arc(c, g.mallet[0].x >> 8, g.mallet[0].y >> 8, hockey::reach(g, 0), 0, 65535, 16, AQUA);
    // the puck and the mallets, far to near
    uint8_t order[3];
    int32_t depth[3];
    uint8_t n = 0;
    for (uint8_t k = 0; k < 3; k++) {
        if (k == 2 && !s.puck) continue;
        const hockey::Body &b = k == 2 ? g.puck : g.mallet[k];
        int32_t sx, sy, d;
        if (!c.project(V3{b.x >> 8, b.y >> 8, 0}, sx, sy, d)) continue;
        uint8_t i = n++;
        while (i > 0 && depth[i - 1] < d) { order[i] = order[i - 1]; depth[i] = depth[i - 1]; i--; }
        order[i] = k; depth[i] = d;
    }
    for (uint8_t i = 0; i < n; i++) {
        uint8_t k = order[i];
        if (k == 2) puck3(c, g);
        else mallet3(c, g, k, s.colour[k], s.knob[k]);
    }
    dbg::prof(3);
}

}  // namespace rink
