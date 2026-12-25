// BLFoos: the table in both views (Field.h).
#pragma GCC optimize("Os")
#include "Field.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace field {

using fix::V3;
using foos::W;
using foos::H;
using foos::RODS;
using foos::NRODS;
using foos::GOAL_Y0;
using foos::GOAL_Y1;
using foos::GOAL_D;

static const int32_t FRAME = 40;        // the side walls' thickness
static const int32_t WALL_Z = 45;       // wall height
static const int32_t GOAL_H = 75;       // the goal mouth's height
static const int32_t SKIRT_Z = -320;    // bottom of the table's body
static const int32_t END = GOAL_D + 24; // the frame beyond the goal lines

void topCam(view::Cam &c) {
    c.cx = 64; c.cy = 66;
    V3 centre = {W / 2, H / 2, 0};
    c.top(centre, 6600);                // 0.1 px per mm: the frame spans 127 px
}

void tvCam(view::Cam &c, int32_t focus, int32_t focusY, int32_t zoom) {
    c.cx = 64; c.cy = 72;
    V3 t = {focus, focusY, 0};
    c.orbit(t, 16384, 7600, 780 * 256 / zoom, 112);
}

sphere::Look ballLook() {
    sphere::Look l = {sphere::SOCCER, HOT, 0, 0};
    return l;
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

static void quad(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col,
                 int dither = -1) {
    V3 q[4] = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
    view::poly(c, q, 4, col, dither);
}

// An upright quad from (x0, y0) to (x1, y1), z0 .. z1.
static void wall(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z0, int32_t z1, uint8_t col,
                 int dither = -1) {
    V3 q[4] = {{x0, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y0, z1}};
    view::poly(c, q, 4, col, dither);
}

static void seg(const view::Cam &c, int32_t x0, int32_t y0, int32_t z0, int32_t x1, int32_t y1, int32_t z1, uint8_t col) {
    V3 a = {x0, y0, z0}, b = {x1, y1, z1};
    view::line(c, a, b, col);
}

// The hall: a dark floor with a neon grid to the wall. Where the table spans
// the screen it hides everything below its far edge: only the rest is drawn.
static void hall(const view::Cam &c, uint32_t frame) {
    int lx, ly, rx, ry;
    int32_t y0 = -3000;
    if (screenOf(c, -END, H + FRAME, WALL_Z, lx, ly) && screenOf(c, W + END, H + FRAME, WALL_Z, rx, ry) &&
        lx < 0 && rx > 127) {
        gfx_setClip(0, 0, 128, (ly > ry ? ly : ry) + 1);
        y0 = H;
    }
    int floor = stage::backdrop(c, frame);
    const int32_t Z = -620, S = 600;
    for (int32_t k = -5; k <= 7; k++) seg(c, k * S - 600, y0, Z, k * S - 600, 4600, Z, PLUM);
    for (int32_t y = -2700; y <= 3900; y += S)
        if (y > y0) seg(c, -4200, y, Z, 5400, y, Z, PLUM);
    stage::walls(c, frame, floor);
    gfx_resetClip();
}

static void markings(const view::Cam &c) {
    const uint8_t M = SURF_LT;
    seg(c, W / 2, 0, 0, W / 2, H, 0, M);
    // the centre circle
    int32_t px = W / 2 + 90, py = H / 2;
    for (uint16_t k = 1; k <= 16; k++) {
        uint16_t a = (uint16_t)(k * 4096);
        int32_t nx = W / 2 + (90 * fix::cos16(a)) / 16384, ny = H / 2 + (90 * fix::sin16(a)) / 16384;
        seg(c, px, py, 0, nx, ny, 0, M);
        px = nx; py = ny;
    }
    // the goal areas
    for (uint8_t s = 0; s < 2; s++) {
        int32_t x0 = s ? W : 0, x1 = s ? W - 110 : 110;
        int32_t y0 = GOAL_Y0 - 50, y1 = GOAL_Y1 + 50;
        seg(c, x0, y0, 0, x1, y0, 0, M);
        seg(c, x1, y0, 0, x1, y1, 0, M);
        seg(c, x1, y1, 0, x0, y1, 0, M);
    }
}

// A goal at x = gx opening toward -sgn (sgn -1: the left goal, behind x = 0).
static void goal(const view::Cam &c, int32_t gx, int sgn, uint8_t frameCol, bool top) {
    int32_t bx = gx + sgn * GOAL_D;
    quad(c, gx, GOAL_Y0, bx, GOAL_Y1, 0, INK);
    if (top) return;
    // the nets: back, sides and roof, dithered
    wall(c, bx, GOAL_Y0, bx, GOAL_Y1, 0, GOAL_H, CHROME, 0);
    wall(c, gx, GOAL_Y1, bx, GOAL_Y1, 0, GOAL_H, CHROME, 1);
    quad(c, gx, GOAL_Y0, bx, GOAL_Y1, GOAL_H, CHROME, 0);
    // the frame
    seg(c, gx, GOAL_Y0, 0, gx, GOAL_Y0, GOAL_H, frameCol);
    seg(c, gx, GOAL_Y1, 0, gx, GOAL_Y1, GOAL_H, frameCol);
    seg(c, gx, GOAL_Y0, GOAL_H, gx, GOAL_Y1, GOAL_H, frameCol);
}

static void table(const view::Cam &c, const Look &look, uint32_t frame) {
    bool top = c.ortho;
    int32_t z = top ? 0 : WALL_Z;
    if (!top) {
        // the body: the side facing the camera, with a neon line near the floor
        wall(c, -END, -FRAME, W + END, -FRAME, SKIRT_Z, WALL_Z, PLUM);
        seg(c, -END, -FRAME, SKIRT_Z + 40, W + END, -FRAME, SKIRT_Z + 40, VIOLET);
        if (c.eye.x < -END) wall(c, -END, -FRAME, -END, H + FRAME, SKIRT_Z, WALL_Z, NIGHT);
        if (c.eye.x > W + END) wall(c, W + END, -FRAME, W + END, H + FRAME, SKIRT_Z, WALL_Z, NIGHT);
    }
    // the frame's top all round
    quad(c, -END, H, W + END, H + FRAME, z, NIGHT);
    quad(c, -END, -FRAME, W + END, 0, z, NIGHT);
    quad(c, -END, 0, 0, H, z, NIGHT);
    quad(c, W, 0, W + END, H, z, NIGHT);
    // the goals (the left one defended by side 0)
    goal(c, 0, -1, look.team[0], top);
    goal(c, W, 1, look.team[1], top);
    if (!top) {
        // the far wall's inner face and the end walls' (with the mouths cut out)
        wall(c, 0, H, W, H, 0, WALL_Z, VIOLET);
        if (c.eye.x > 0) {
            wall(c, 0, 0, 0, GOAL_Y0, 0, WALL_Z, PLUM);
            wall(c, 0, GOAL_Y1, 0, H, 0, WALL_Z, PLUM);
        }
        if (c.eye.x < W) {
            wall(c, W, 0, W, GOAL_Y0, 0, WALL_Z, PLUM);
            wall(c, W, GOAL_Y1, W, H, 0, WALL_Z, PLUM);
        }
    }
    // Mown cloth: quiet alternating pile, with a narrow woven seam at each cut.
    quad(c, 0, 0, W, H, 0, SURF);
    for (uint8_t i = 1; i < 8; i += 2) {
        int32_t x = W * i / 8;
        quad(c, x, 0, W * (i + 1) / 8 - 14, H, 0, SURF_DK);
        quad(c, W * (i + 1) / 8 - 14, 0, W * (i + 1) / 8, H, 0, SURF_DK, 0);
    }
    // The recessed bed and the polished lip make the players stand above it.
    quad(c, 0, H - 18, W, H, 0, SURF_DK);
    quad(c, 0, 0, 18, H, 0, SURF_DK);
    markings(c);
    // the neon rim
    seg(c, -END, -FRAME, z, W + END, -FRAME, z, FX_A);
    seg(c, -END, H + FRAME, z, W + END, H + FRAME, z, FX_A);
    seg(c, -END, -FRAME, z, -END, H + FRAME, z, FX_A);
    seg(c, W + END, -FRAME, z, W + END, H + FRAME, z, FX_A);
    // Machined inner lips and a two-tone far fascia give the table a deep bed.
    seg(c, 0, H, z, W, H, z, CHROME);
    seg(c, 0, 0, z, W, 0, z, PLUM);
    for (int32_t x = 70; x < W; x += 160) {
        quad(c, x, H + 8, x + 80, H + FRAME - 8, z, PLUM);
        if (!top) wall(c, x, H, x + 80, H, 8, WALL_Z - 8, SURF_DK);
    }
    for (uint8_t i = 0; i < NRODS; i++) {
        int32_t x = RODS[i].x;
        quad(c, x - 14, H + 5, x + 14, H + FRAME - 5, z, CHROME);
        quad(c, x - 14, -FRAME + 5, x + 14, -5, z, CHROME);
    }
    if (top) {
        // the goal frames from above
        seg(c, 0, GOAL_Y0, 0, 0, GOAL_Y1, 0, look.team[0]);
        seg(c, W, GOAL_Y0, 0, W, GOAL_Y1, 0, look.team[1]);
        for (int32_t y = GOAL_Y0 + 20; y < GOAL_Y1; y += 30) {
            seg(c, -GOAL_D, y, 0, 0, y, 0, NIGHT);
            seg(c, W, y, 0, W + GOAL_D, y, 0, NIGHT);
        }
    }
}

// ------------------------------------------------------------------ rods and men

// A rod: the bar across the table and its handle on the owner's side.
static void rod(const view::Cam &c, const foos::Game &g, uint8_t i, const Look &look) {
    const foos::RodDef &d = RODS[i];
    int32_t off = (g.rods[i].y >> 8) - H / 2;
    int32_t z = c.ortho ? 0 : foos::ROD_Z;
    bool act = look.active[d.side] == i;
    uint8_t col = act ? FX_A : CHROME;
    if (!c.ortho) {
        seg(c, d.x + 28, 0, 0, d.x + 28, H, 0, SURF_DK);
        seg(c, d.x, -FRAME, z - 5, d.x, H + FRAME, z - 5, INK);
    }
    seg(c, d.x, -FRAME - 30 + off, z, d.x, H + FRAME + 30 + off, z, col);
    // the handle: toward side 0's player on the near side, side 1's on the far side
    int32_t h0 = d.side ? H + FRAME + 30 + off : -FRAME - 30 + off;
    int32_t h1 = d.side ? h0 + 100 : h0 - 100;
    uint8_t hc = act ? WHITE : look.team[d.side];
    seg(c, d.x, h0, z, d.x, h1, z, hc);
    seg(c, d.x + 6, h0, z, d.x + 6, h1, z, hc);
    if (!c.ortho) seg(c, d.x, h0, z + 8, d.x, h1, z + 8, hc);
}

static void manTop(const view::Cam &c, const foos::Game &g, uint8_t i, uint8_t k, const Look &look) {
    const foos::RodDef &d = RODS[i];
    int px, py, fx, fy;
    int32_t my = foos::manY(g, i, k);
    if (!screenOf(c, d.x, my, 0, px, py)) return;
    uint8_t col = look.team[d.side];
    bool act = look.active[d.side] == i;
    int32_t a = g.rods[i].a;
    if ((a > 1500 || a < -1500) && screenOf(c, foos::footX(g, i), my, 0, fx, fy)) {
        // the legs swinging: a line out to the foot
        gfx_line(px, py, fx, fy, neon::ramp(col).lt);
        gfx_fillRect(fx - (fx < px ? 1 : 0), fy - 1, 2, 3, foos::feetDown(g.rods[i]) ? WHITE : neon::ramp(col).dk);
    }
    if (act) gfx_fillRect(px - 2, py - 3, 5, 7, WHITE);
    gfx_fillRect(px - 1, py - 2, 3, 5, col);
    gfx_pixel(px, py, PEACH);
}

struct Item { int32_t depth; uint8_t rod, man; };     // rod 0xFF: the ball

// A band of the body between two projected points (1/16 px), half widths wa, wb.
static void limb(const int32_t *A, const int32_t *B, int32_t wa, int32_t wb,
                 int32_t nx, int32_t ny, uint8_t col) {
    int16_t q[8] = {(int16_t)(A[0] + nx * wa / 256), (int16_t)(A[1] + ny * wa / 256),
                    (int16_t)(B[0] + nx * wb / 256), (int16_t)(B[1] + ny * wb / 256),
                    (int16_t)(B[0] - nx * wb / 256), (int16_t)(B[1] - ny * wb / 256),
                    (int16_t)(A[0] - nx * wa / 256), (int16_t)(A[1] - ny * wa / 256)};
    view::fill(q, 4, col);
}

// A little man: five points up his axis projected once, the body filled in 2D.
static void man3d(const view::Cam &c, const foos::Game &g, uint8_t i, uint8_t k, const Look &look) {
    const foos::RodDef &d = RODS[i];
    int32_t my = foos::manY(g, i, k), x = d.x;
    int32_t dir = foos::dirOf(d.side);
    uint16_t a = (uint16_t)g.rods[i].a;
    int32_t ca = fix::cos16(a), sa = fix::sin16(a);
    static const int16_t V[5] = {-foos::LEG - 8, -46, -30, 24, 38};    // boot, knee, waist, shoulder, head
    int32_t pt[5][2], dep = 0;
    for (uint8_t j = 0; j < 5; j++) {
        int32_t v = V[j], sx, sy, dd;
        V3 w = {x - dir * ((v * sa) / 16384), my - 11, foos::ROD_Z + (v * ca) / 16384};
        if (!c.project(w, sx, sy, dd)) return;
        sx = fix::clamp(sx, -4000, 6000); sy = fix::clamp(sy, -4000, 6000);
        pt[j][0] = sx; pt[j][1] = sy;
        if (j == 2) dep = dd;
    }
    int32_t mm = c.size16(1024, dep);       // 1/16 px per 1024 mm
    uint8_t col = look.team[d.side];
    neon::Ramp rp = neon::ramp(col);
    bool act = look.active[d.side] == i;
    // The cast silhouette makes each miniature visibly stand above the pitch.
    int sx, sy;
    if (screenOf(c, x + 28, my - 34, 0, sx, sy)) {
        int rx = (int)((18 * mm / 1024 + 8) >> 4);
        sphere::shadow(sx, sy, rx + 1, rx + 1, SURF_DK, 0);
    }
    // Every band shares the projected body axis: normalize once per miniature.
    int32_t ex = pt[4][0] - pt[0][0], ey = pt[4][1] - pt[0][1];
    int32_t el = fix::hypot(ex, ey);
    if (el < 1) el = 1;
    int32_t nx = -ey * 256 / el, ny = ex * 256 / el;
    limb(pt[0], pt[1], 7 * mm / 1024, 7 * mm / 1024, nx, ny, rp.dk);
    limb(pt[1], pt[2], 10 * mm / 1024, 10 * mm / 1024, nx, ny, act ? WHITE : NIGHT);
    limb(pt[2], pt[3], 12 * mm / 1024 + 12, 19 * mm / 1024 + 12, nx, ny, INK);
    limb(pt[2], pt[3], 12 * mm / 1024, 19 * mm / 1024, nx, ny, col);
    int32_t lit[2][2] = {{pt[2][0] - 5 * mm / 1024, pt[2][1]},
                         {pt[3][0] - 8 * mm / 1024, pt[3][1]}};
    limb(lit[0], lit[1], 3 * mm / 1024, 5 * mm / 1024, nx, ny, rp.lt);
    int bx = (int)(pt[0][0] >> 4), by = (int)(pt[0][1] >> 4), br = (int)((9 * mm / 1024 + 8) >> 4);
    gfx_fillRect(bx - br, by - br / 2, 2 * br + 1, br + 1, INK);
    int hx = (int)(pt[4][0] >> 4), hy = (int)(pt[4][1] >> 4), r = (int)((12 * mm / 1024 + 8) >> 4);
    if (r < 1) r = 1;
    gfx_fillCircle(hx, hy, r, PEACH);
    gfx_fillRect(hx - r, hy - r, 2 * r + 1, r > 2 ? 2 : 1, rp.dk);
    // A lit shoulder and a dark face edge give the miniature a material, not a stick.
    if (r > 1) {
        gfx_pixel(hx - 1, hy, WHITE);
        gfx_pixel(hx + r, hy, rp.dk);
    }
}

void draw(const view::Cam &c, const foos::Game &g, const Look &look, uint32_t frame) {
    dbg::profStart();
    if (c.ortho) gfx_fillRect(0, 0, 128, 128, NIGHT);
    else hall(c, frame);
    dbg::prof(0);
    table(c, look, frame);
    dbg::prof(1);
    for (uint8_t i = 0; i < NRODS; i++) rod(c, g, i, look);
    const phys::Ball &b = g.balls[0];
    bool live = foos::ballLive(g);
    if (c.ortho) {
        for (uint8_t i = 0; i < NRODS; i++)
            for (uint8_t k = 0; k < RODS[i].men; k++) manTop(c, g, i, k, look);
        if (live) {
            // a speed trail behind a fast ball
            if (phys::speed(b) > 2600) {
                for (int k = 1; k <= 4; k++) {
                    int x, y;
                    if (screenOf(c, (b.x - b.vx * k * 2) >> 8, (b.y - b.vy * k * 2) >> 8, 0, x, y) && ((x ^ y ^ k) & 1))
                        gfx_pixel(x, y, k > 2 ? SURF_LT : WHITE);
                }
            }
            view::ball(c, b.x >> 8, b.y >> 8, 0, foos::R, b.rot, ballLook(), SURF_DK, look.ballGlow);
        }
        dbg::prof(2);
        return;
    }
    // far to near: the men and the ball
    Item items[23];
    uint8_t n = 0;
    auto add = [&](int32_t x, int32_t y, int32_t z, uint8_t rodI, uint8_t man) {
        int32_t sx, sy, d;
        V3 p = {x, y, z};
        if (!c.project(p, sx, sy, d)) return;
        if (sx < -30 * 16 || sx > 158 * 16) return;
        uint8_t i = n++;
        while (i > 0 && items[i - 1].depth < d) { items[i] = items[i - 1]; i--; }
        items[i].depth = d; items[i].rod = rodI; items[i].man = man;
    };
    for (uint8_t i = 0; i < NRODS; i++)
        for (uint8_t k = 0; k < RODS[i].men; k++) add(RODS[i].x, foos::manY(g, i, k), foos::ROD_Z / 2, i, k);
    if (live) add(b.x >> 8, b.y >> 8, foos::R, 0xFF, 0);
    for (uint8_t j = 0; j < n; j++) {
        if (items[j].rod == 0xFF)
            view::ball(c, b.x >> 8, b.y >> 8, b.z >> 8, foos::R, b.rot, ballLook(), SURF_DK, look.ballGlow);
        else
            man3d(c, g, items[j].rod, items[j].man, look);
    }
    dbg::prof(2);
}

}  // namespace field
