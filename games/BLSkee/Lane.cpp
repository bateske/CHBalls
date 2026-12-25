// BLSkee: the alley in both views (Lane.h).
#pragma GCC optimize("Os")
#include "Lane.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace lane {

using fix::V3;
using namespace skee;

static const int32_t LANE_Y0 = -400;        // the lane's near end (behind the release)
static const int32_t WALL = 110;            // the lane's side walls, above the floor
static const int32_t CAGE = 300;            // the walls round the board
static const int32_t BACK_H = 620;          // the back wall above the board
static const int32_t CUP = 24;              // the hole in the 40 cup

// cos of k * 22.5 degrees, Q14 (sin = COS16[(k + 12) & 15])
static const int16_t COS16[16] = {16384, 15137, 11585, 6270, 0, -6270, -11585, -15137,
                                  -16384, -15137, -11585, -6270, 0, 6270, 11585, 15137};

// ------------------------------------------------------------------ cameras

void fullCam(view::Cam &c) {
    c.cx = 20; c.cy = 65;
    c.top(V3{0, (LANE_Y0 + 300 + BACK_Y) / 2, 0}, 2005);     // 0.0306 px/mm: the alley in 102 rows
}

void zoomCam(view::Cam &c) {
    c.cx = 84; c.cy = 64;
    c.top(V3{0, 2850, 0}, 8192);                            // 0.125 px/mm: the board in 100 rows
}

int32_t hv(int32_t y) {
    if (y <= HUMP_Y0) return 0;
    if (y <= BOARD_Y) return (y - HUMP_Y0) * 60 / (BOARD_Y - HUMP_Y0);
    return 60 + (y - BOARD_Y) * 30 / 100;
}

void aimCam(view::Cam &c, int32_t x) {
    c.cx = 64; c.cy = 67;
    c.orbit(V3{x * 3 / 4, START_Y + 1600, 60}, STRAIGHT, 1245, 2518, 160);
}

void chaseCam(view::Cam &c, int32_t bx, int32_t by) {
    c.cx = 64; c.cy = 67;
    c.orbit(V3{bx * 3 / 4, by + 1600, 60 + hv(by + 1600) / 2}, STRAIGHT, 1245, 2518, 160);
}

void boardCam(view::Cam &c, int32_t fx, int32_t fy, bool close) {
    c.cx = 64; c.cy = 66;
    if (close) c.orbit(V3{fx, fy, hv(fy)}, STRAIGHT, 3800, 760, 118);
    else c.orbit(V3{0, 2870, hv(2870)}, STRAIGHT, 3200, 1500, 122);
}

sphere::Look ballLook(uint8_t colour) {
    sphere::Look l;
    l.kind = sphere::MARBLE; l.colour = colour; l.accent = WHITE; l.number = 0;
    return l;
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z + (c.ortho ? 0 : hv(y))};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

bool topScreenOf(int32_t x, int32_t y, int &px, int &py) {
    view::Cam c;
    if (y >= BOARD_Y - 40) zoomCam(c); else fullCam(c);
    return screenOf(c, x, y, 0, px, py);
}

// ------------------------------------------------------------------ pieces

static uint8_t lipColour(uint8_t i, uint32_t frame) {
    static const uint8_t C[4] = {AQUA, VIOLET, GOLD, HOT};
    return C[(i + (frame >> 3)) & 3];
}

static int16_t ringValue(uint8_t i) { return (int16_t)(40 - 10 * i); }

// A floor quad (the floor follows hv() in 3D).
static void floorQuad(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t col, int dith = -1) {
    bool f = !c.ortho;
    V3 q[4] = {{x0, y0, f ? hv(y0) : 0}, {x1, y0, f ? hv(y0) : 0}, {x1, y1, f ? hv(y1) : 0}, {x0, y1, f ? hv(y1) : 0}};
    view::poly(c, q, 4, col, dith);
}

static void floorLine(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col) {
    bool f = !c.ortho;
    V3 a = {x0, y0, z + (f ? hv(y0) : 0)}, b = {x1, y1, z + (f ? hv(y1) : 0)};
    view::line(c, a, b, col);
}

// A circle on the floor: 16 projected points (1/16 px). False if any is behind the camera.
static bool circlePts(const view::Cam &c, int32_t cx, int32_t cy, int32_t r, int16_t *xy) {
    for (uint8_t k = 0; k < 16; k++) {
        int32_t x = cx + ((r * COS16[k]) >> 14), y = cy + ((r * COS16[(k + 12) & 15]) >> 14);
        int32_t sx, sy, d;
        V3 p = {x, y, c.ortho ? 0 : hv(y)};
        if (!c.project(p, sx, sy, d)) return false;
        xy[2 * k] = (int16_t)fix::clamp(sx, -30000, 30000);
        xy[2 * k + 1] = (int16_t)fix::clamp(sy, -30000, 30000);
    }
    return true;
}

static void floorDisc(const view::Cam &c, int32_t cx, int32_t cy, int32_t r, uint8_t fill, uint8_t edge) {
    int16_t xy[32];
    if (!circlePts(c, cx, cy, r, xy)) return;
    if (fill != 0xFF) view::fill(xy, 16, fill);
    if (edge != 0xFF)
        for (uint8_t k = 0; k < 16; k++) {
            uint8_t n = (uint8_t)((k + 1) & 15);
            gfx_line((xy[2 * k] + 8) >> 4, (xy[2 * k + 1] + 8) >> 4, (xy[2 * n] + 8) >> 4, (xy[2 * n + 1] + 8) >> 4, edge);
        }
}

// The ring board: the bands, the cup, the lips, the 50 and 100 holes.
static void board(const view::Cam &c, const Show &s, uint32_t frame) {
    bool blink = (frame >> 2) & 1;
    floorQuad(c, -HW, BOARD_Y, HW, BACK_Y, s.lit == 10 && blink ? PLUM : NIGHT);
    static const uint8_t BAND[NRINGS] = {HOT, NIGHT, PLUM};
    for (int8_t i = NRINGS - 1; i >= 0; i--) {
        bool lit = s.lit == ringValue((uint8_t)i) && blink;
        floorDisc(c, 0, RING_Y, RINGS[i], lit ? FX_B : BAND[i], lit ? WHITE : lipColour((uint8_t)i, frame));
    }
    floorDisc(c, 0, RING_Y, CUP, INK, 0xFF);
    for (int8_t sd = -1; sd <= 1; sd++) {
        int32_t r = sd ? HOLE_R : FIFTY_R;
        bool lit = s.lit == (sd ? 100 : 50) && blink;
        floorDisc(c, sd * HOLE_X, HOLE_Y, r + 6, lit ? FX_B : sd ? GOLD : AQUA, 0xFF);
        floorDisc(c, sd * HOLE_X, HOLE_Y, r - 6, INK, 0xFF);
    }
}

static void labels(const view::Cam &c) {
    static const char *const T[4] = {"40", "30", "20", "10"};
    static const int16_t AT[4] = {CUP + 18, 97, 167, RING_Y - BOARD_Y - 60};
    for (uint8_t i = 0; i < 4; i++) {
        int px, py;
        if (!screenOf(c, 0, RING_Y - AT[i], 0, px, py)) continue;
        text35(px - 3, py - 2, T[i], i == 0 ? WHITE : i == 3 ? CHROME : GOLD);
    }
    for (int8_t sd = -1; sd <= 1; sd++) {
        int px, py;
        if (screenOf(c, sd * HOLE_X, HOLE_Y + 80, 0, px, py)) text35(px - (sd ? 5 : 3), py - 2, sd ? "100" : "50", sd ? GOLD : AQUA);
    }
}

static void ballAt(const view::Cam &c, const skee::Game &g, const Show &s) {
    const phys::Ball &b = g.ball;
    int32_t x = b.x >> 8, y = b.y >> 8, z = b.z >> 8;
    sphere::Look l = ballLook(s.ballColour);
    if (s.drop) {
        // sinking into its hole
        int32_t sx, sy, d;
        V3 p = {x, y, (c.ortho ? 0 : hv(y)) + R - s.drop * 5};
        if (!c.project(p, sx, sy, d)) return;
        int32_t r16 = c.size16(R, d) * (17 - s.drop) / 17;
        sphere::draw(sx, sy, r16, c.ballMatrix(b.rot), l);
        return;
    }
    if (!s.ball || !(b.flags & phys::ACTIVE)) return;
    uint8_t shade = y >= BOARD_Y ? INK : SURF_DK;
    if (c.ortho) {
        // straight down a rising ball grows a little
        view::ball(c, x, y, z, (int16_t)(R + z / 10), b.rot, l, shade);
        return;
    }
    int32_t f = hv(y), sx, sy, d;
    V3 g0 = {x, y, f};
    if (c.project(g0, sx, sy, d)) {
        int32_t rr = c.size16(R, d);
        int32_t shrink = 256 - fix::clamp((z * 256) / (R * 8), 0, 160);
        int rx = (int)((rr * shrink) >> 12), ry = rx / 2 + 1;
        sphere::shadow((int)(sx >> 4), (int)((sy >> 4) + 1), rx, ry, shade, (uint8_t)((sx ^ sy) >> 4));
    }
    V3 p = {x, y, f + z + R};
    if (!c.project(p, sx, sy, d)) return;
    sphere::draw(sx, sy, c.size16(R, d), c.ballMatrix(b.rot), l);
}

static void marks(const view::Cam &c, const Show &s, uint32_t frame) {
    int px, py;
    if (s.markY && screenOf(c, s.markX, s.markY, 0, px, py)) {
        gfx_line(px - 2, py - 2, px + 2, py + 2, CHROME);
        gfx_line(px - 2, py + 2, px + 2, py - 2, CHROME);
    }
    if (s.ghost && s.gy && screenOf(c, s.gx, s.gy, 0, px, py)) {
        int32_t sx, sy, d;
        V3 p = {s.gx, s.gy, c.ortho ? 0 : hv(s.gy)};
        c.project(p, sx, sy, d);
        int r = (int)((c.size16(R, d) + 8) >> 4);
        gfx_circle(px, py, r < 2 ? 2 : r, (frame >> 2) & 1 ? WHITE : AQUA);
    }
}

static void pathDots(const view::Cam &c, const Show &s, uint32_t frame) {
    if (!s.aim || !s.path) return;
    for (uint8_t i = (uint8_t)((frame >> 2) & 1); i < s.npath; i += 2) {
        int px, py;
        if (!screenOf(c, s.path[i].x, s.path[i].y, 4, px, py)) continue;
        gfx_pixel(px, py, WHITE);
        if (!c.ortho && py > 70) gfx_pixel(px + 1, py, WHITE);
    }
}

// ------------------------------------------------------------------ strategy view

static void topScene(const view::Cam &c, const skee::Game &g, const Show &s, uint32_t frame, bool zoom) {
    floorQuad(c, -HW, LANE_Y0 + 300, HW, HUMP_Y0, SURF);
    floorQuad(c, -HW, HUMP_Y0, HW, BOARD_Y, SURF_LT);
    if (!zoom) {
        for (int32_t x = -240; x <= 240; x += 160) floorLine(c, x, 0, x, HUMP_Y0, 0, SURF_DK);
        floorLine(c, -HW, 0, HW, 0, 0, HOT);
    }
    floorLine(c, -HW, HUMP_Y, HW, HUMP_Y, 0, GOLD);
    board(c, s, frame);
    if (zoom) labels(c);
    // the walls
    floorLine(c, -HW, LANE_Y0 + 300, -HW, BACK_Y, 0, FX_A);
    floorLine(c, HW, LANE_Y0 + 300, HW, BACK_Y, 0, FX_A);
    floorLine(c, -HW, BACK_Y, HW, BACK_Y, 0, FX_A);
    if (!zoom) pathDots(c, s, frame);
    if (zoom && s.aim && s.npath) {
        // the flight line: from the hump on, along the aim
        const skee::Pt &e = s.path[s.npath - 1];
        int32_t dx = fix::cos16(s.heading), dy = fix::sin16(s.heading);
        int32_t len = dy > 0 ? fix::mulDiv(BACK_Y - e.y, 16384, dy) : 0;
        for (int32_t t = (int32_t)((frame * 3) % 60); t < len; t += 60) {
            int32_t x = e.x + ((dx * t) >> 14), y = e.y + ((dy * t) >> 14);
            if (x < -HW || x > HW) break;
            int px, py;
            if (screenOf(c, x, y, 0, px, py)) gfx_pixel(px, py, AQUA);
        }
    }
    marks(c, s, frame);
    ballAt(c, g, s);
}

void drawTop(const skee::Game &g, const Show &s, uint32_t frame) {
    gfx_fillRect(0, 0, 128, 128, NIGHT);
    for (int y = 14; y < 116; y += 6) gfx_hline(36, y, 4, PLUM);
    view::Cam full, zoom;
    fullCam(full);
    zoomCam(zoom);
    topScene(full, g, s, frame, false);
    // the board blown up, in a neon frame, tied to its place on the alley
    int bx, by0, by1;
    screenOf(full, HW, BACK_Y, 0, bx, by0);
    screenOf(full, HW, BOARD_Y, 0, bx, by1);
    gfx_line(bx + 1, by0, 43, 13, VIOLET);
    gfx_line(bx + 1, by1, 43, 114, VIOLET);
    gfx_setClip(44, 14, 81, 101);
    gfx_fillRect(44, 14, 81, 101, INK);
    topScene(zoom, g, s, frame, true);
    gfx_resetClip();
    roundRect(43, 13, 83, 103, 2, VIOLET);
}

// ------------------------------------------------------------------ alley cam

// The hall: night sky to a glowing horizon, a neon grid on the floor below.
static void hall(const view::Cam &c, uint32_t frame) {
    int floor = stage::backdrop(c, frame);
    const int32_t Z = -700, S = 600;
    for (int32_t k = -6; k <= 6; k++) {
        V3 a = {k * S, -3000, Z}, b = {k * S, 9000, Z};
        view::line(c, a, b, PLUM);
    }
    for (int32_t k = -4; k <= 14; k++) {
        V3 a = {-4000, k * S, Z}, b = {4000, k * S, Z};
        view::line(c, a, b, PLUM);
    }
    stage::walls(c, frame, floor);
}

// The inner face of a side wall between y0 and y1, rising h above the floor.
static void wallFace(const view::Cam &c, int32_t x, int32_t y0, int32_t y1, int32_t h0, int32_t h1, uint8_t col) {
    V3 q[4] = {{x, y0, hv(y0)}, {x, y1, hv(y1)}, {x, y1, hv(y1) + h1}, {x, y0, hv(y0) + h0}};
    view::poly(c, q, 4, col);
    // Raised rail caps catch light; the lower face is a recessed cabinet.
    V3 cap[4] = {q[2], q[3], {x + (x < 0 ? -55 : 55), y0, hv(y0) + h0},
                 {x + (x < 0 ? -55 : 55), y1, hv(y1) + h1}};
    view::poly(c, cap, 4, VIOLET);
    view::line(c, q[0], q[1], INK);
    V3 a = {x, y0, hv(y0) + h0}, b = {x, y1, hv(y1) + h1};
    view::line(c, a, b, FX_A);
}

void drawPersp(const view::Cam &c, const skee::Game &g, const Show &s, uint32_t frame) {
    dbg::profStart();
    hall(c, frame);
    dbg::prof(0);
    // the back wall with its marquee
    int32_t bz = hv(BACK_Y);
    {
        V3 q[4] = {{-HW, BACK_Y, bz}, {HW, BACK_Y, bz}, {HW, BACK_Y, bz + BACK_H}, {-HW, BACK_Y, bz + BACK_H}};
        view::poly(c, q, 4, NIGHT);
        // A solid header canopy projects over the scoreboard.
        V3 cap[4] = {q[2], q[3], {-HW, BACK_Y - 100, bz + BACK_H + 30}, {HW, BACK_Y - 100, bz + BACK_H + 30}};
        view::poly(c, cap, 4, PLUM);
        V3 a = {-HW, BACK_Y, bz + BACK_H}, b = {HW, BACK_Y, bz + BACK_H};
        view::line(c, a, b, FX_A);
        for (int32_t i = 0; i < 9; i++) {
            int px, py;
            V3 p = {-HW + 40 + i * (2 * HW - 80) / 8, BACK_Y, bz + BACK_H - 50};
            int32_t sx, sy, d;
            if (!c.project(p, sx, sy, d)) continue;
            px = (int)(sx >> 4); py = (int)(sy >> 4);
            uint8_t col = lipColour((uint8_t)i, frame);
            if (s.lit && ((frame >> 1) & 1)) col = FX_B;
            gfx_fillRect(px, py, 2, 2, col);
        }
        int px, py;
        V3 p = {0, BACK_Y, bz + BACK_H / 2};
        int32_t sx, sy, d;
        if (!s.noSign && c.project(p, sx, sy, d)) {
            px = (int)(sx >> 4); py = (int)(sy >> 4);
            int32_t sz = c.size16(BACK_H, d) >> 4;
            if (sz > 30) text35x2(px - text35x2Width("SKEE") / 2, py - 6, "SKEE", FX_A);
            else if (sz > 10) text35(px - text35Width("SKEE") / 2, py - 2, "SKEE", FX_A);
        }
    }
    // the side walls: lane, hump, the cage round the board
    for (int8_t sd = -1; sd <= 1; sd += 2) {
        wallFace(c, sd * HW, BOARD_Y, BACK_Y, CAGE, CAGE + BACK_H / 3, PLUM);
        wallFace(c, sd * HW, HUMP_Y0, BOARD_Y, WALL, CAGE, PLUM);
        wallFace(c, sd * HW, LANE_Y0, HUMP_Y0, WALL, WALL, PLUM);
    }
    dbg::prof(1);
    board(c, s, frame);
    if (s.aim) {
        // from down the lane the holes are specks: say what they are worth,
        // the 100s just outside the walls beside them, the 50 over its hole;
        // the one the aim lines up on blinks
        for (int8_t sd = -1; sd <= 1; sd++) {
            int px, py;
            if (!screenOf(c, sd * (sd ? HW : 0), HOLE_Y, sd ? 0 : 90, px, py)) continue;
            const char *t = sd ? "100" : "50";
            int w = text35Width(t);
            px = sd < 0 ? px - w - 1 : sd ? px + 2 : px - w / 2;
            bool on = s.hole == sd + 2;
            uint8_t col = on && ((frame >> 2) & 1) ? WHITE : sd ? GOLD : AQUA;
            text35s(px, py - 3, t, col, INK);
        }
    }
    dbg::prof(2);
    floorQuad(c, -HW, HUMP_Y0, HW, BOARD_Y, SURF_LT);
    floorLine(c, -HW, HUMP_Y, HW, HUMP_Y, 0, GOLD);
    floorQuad(c, -HW, LANE_Y0, HW, HUMP_Y0, SURF);
    for (int32_t x = -240; x <= 240; x += 80) {
        floorQuad(c, x, LANE_Y0, x + 40, HUMP_Y0, SURF_LT, 0);
        floorLine(c, x, LANE_Y0, x, HUMP_Y0, 0, SURF_DK);
        int32_t y = 400 + (x + 240) * 2;
        floorLine(c, x, y, x + 80, y, 0, SURF_DK);
    }
    floorLine(c, -HW, 0, HW, 0, 0, HOT);
    for (int32_t x = -240; x <= 240; x += 120) {
        int px, py;
        if (screenOf(c, x, 900, 0, px, py)) { gfx_pixel(px, py, GOLD); gfx_pixel(px, py - 1, GOLD); }
    }
    dbg::prof(3);
    pathDots(c, s, frame);
    marks(c, s, frame);
    ballAt(c, g, s);
    dbg::prof(4);
}

}  // namespace lane
