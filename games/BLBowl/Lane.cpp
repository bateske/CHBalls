// BLBowl: the lane in both views (Lane.h).
#pragma GCC optimize("Os")
#include "Lane.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace lane {

using fix::V3;
using bowl::L;
using bowl::HALF;
using bowl::KICK;

// ------------------------------------------------------------------ strategy view mapping

static const int TOP_LX = 36, TOP_Y0 = 13, TOP_YB = 88, TOP_Y1 = 126;
static const int32_t YTOP = L + 1100, YB = L - 1000, YBOT = -700;
static const int32_t GOUT = HALF + bowl::GUTTER;

static constexpr int32_t tx16(int32_t x) { return TOP_LX * 16 + x * 4 / 7; }
static constexpr int32_t ty16(int32_t y) {
    return y >= YB ? TOP_Y0 * 16 + (YTOP - y) * 4 / 7
                   : TOP_YB * 16 + (YB - y) * ((TOP_Y1 - TOP_YB) * 16) / (YB - YBOT);
}

void topXY(int32_t x, int32_t y, int32_t &sx16, int32_t &sy16) { sx16 = tx16(x); sy16 = ty16(y); }

static constexpr int tx(int32_t x) { return (int)(tx16(x) >> 4); }
static constexpr int ty(int32_t y) { return (int)(ty16(y) >> 4); }

static void topPx(int32_t x, int32_t y, int &px, int &py) {
    int32_t sx, sy;
    topXY(x, y, sx, sy);
    px = (int)(sx >> 4); py = (int)(sy >> 4);
}

bool screenOf(const view::Cam &c, bool top, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    if (top) {
        topXY(x, y, sx, sy);
    } else {
        V3 p = {x, y, z};
        if (!c.project(p, sx, sy, d)) return false;
    }
    px = (int)(fix::clamp(sx, -16000, 16000) >> 4);
    py = (int)(fix::clamp(sy, -16000, 16000) >> 4);
    return true;
}

// ------------------------------------------------------------------ cameras

void lookAt(view::Cam &c, const V3 &eye, const V3 &t, int32_t focal) {
    int32_t dx = t.x - eye.x, dy = t.y - eye.y, dz = eye.z - t.z;
    int32_t h = fix::hypot(dx, dy);
    c.cx = 64; c.cy = 64;
    c.orbit(t, fix::atan2(dy, dx), fix::atan2(dz, h), fix::hypot(h, dz), focal);
}

void stanceCam(view::Cam &c, int32_t x, uint16_t angle) {
    int32_t s = fix::sin16(angle);
    int32_t lean = s > 1000 ? fix::mulDiv(fix::cos16(angle), 9000, s) : 0;
    V3 eye = {x / 3, -6500, 1500}, t = {x / 3 + lean, 9000, 0};
    lookAt(c, eye, t, 380);
}

void followCam(view::Cam &c, const bowl::Game &g) {
    int32_t bx = g.balls[0].x >> 8, by = g.balls[0].y >> 8;
    if (!(g.balls[0].flags & phys::ACTIVE)) { bx = 0; by = L - 1500; }
    if (by > L - 1500) by = L - 1500;
    int32_t ey = by - 6500;
    if (ey < -6500) ey = -6500;
    int32_t tyy = by + 9000;
    if (tyy > L + 500) tyy = L + 500;
    V3 eye = {bx / 3, ey, 1400}, t = {bx / 4, tyy, 0};
    lookAt(c, eye, t, 380);
}

void pinCam(view::Cam &c, int8_t side, int8_t pin, const bowl::Game &g) {
    if (pin < 0) {
        V3 eye = {side * 560, L - 2300, 760}, t = {-side * 90, L + 380, 140};
        lookAt(c, eye, t, 150);
        return;
    }
    const phys::Ball &b = g.balls[1 + pin];
    int32_t px = b.x >> 8, py = b.y >> 8;
    V3 eye = {fix::clamp(px + side * 600, -700, 700), py - 2100, 560}, t = {px, py, 150};
    lookAt(c, eye, t, 160);
}

sphere::Look ballLook(uint8_t colour, uint8_t accent) {
    sphere::Look l = {sphere::BOWLING, colour, accent, 0};
    return l;
}

// ------------------------------------------------------------------ pieces

// Floor pieces start a little in front of the eye: the kit clips at its
// near plane, but corners projected from just past it land thousands of
// pixels out and get clamped out of shape.
static int32_t nearY(const view::Cam &c) { return c.eye.y + 300; }

static void quad(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col,
                 int dither = -1) {
    int32_t ny = nearY(c);
    if (y0 < ny) y0 = ny;
    if (y1 <= y0) return;
    V3 q[4] = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
    view::poly(c, q, 4, col, dither);
}

// A strip running down the lane, y0 to y1 (the far end), between the lines
// (xa, za) and (xb, zb): a quad's pixels for half its cost, because most of
// the screen is these and both of their edges run straight off its bottom.
// A board is a strip too: a checker of the colour over the lane's, and its
// seam down the edge at xa.
static void strip(const view::Cam &c, int32_t xa, int32_t za, int32_t xb, int32_t zb, int32_t y0, int32_t y1, uint8_t col,
                  bool board = false) {
    int32_t ny = nearY(c), x[2], dx[2], d;
    if (y0 < ny) y0 = ny;
    if (y1 <= y0) return;
    int r0 = 128, r1 = 0;
    for (uint8_t i = 0; i < 2; i++) {
        int32_t fx, fy, nx, nyy;
        if (!c.project(V3{i ? xb : xa, y1, i ? zb : za}, fx, fy, d) ||
            !c.project(V3{i ? xb : xa, y0, i ? zb : za}, nx, nyy, d) || nyy <= fy) return;
        int a = (int)((fy + 7) >> 4), b = (int)((nyy - 9) >> 4);
        if (a < 0) a = 0;
        if (a < r0) r0 = a;
        if (b > r1) r1 = b;
        dx[i] = (nx - fx) * 65536 / (nyy - fy);
        x[i] = fx * 65536 + dx[i] * 8 - dx[i] * fy;     // at row 0
    }
    if (r1 > 127) r1 = 127;
    uint8_t l = xa < xb ? 0 : 1;
    for (int y = r0; y <= r1; y++) {
        int a = (int)(((x[l] + dx[l] * 16 * y) >> 16) + 7) >> 4, b = (int)(((x[l ^ 1] + dx[l ^ 1] * 16 * y) >> 16) - 8) >> 4;
        if (!board) { gfx_hline(a, y, b - a + 1, col); continue; }
        int s = (int)((dx[l] + 32768) >> 16);
        gfx_hline(a, y, (s < 0 ? -s : s) + 1, SURF_DK);
        if (++a < 0) a = 0;
        if (b > 127) b = 127;
        uint8_t m = y & 1 ? 0xF0 : 0x0F, v = (uint8_t)(col * 0x11 & m);
        a = y & 1 ? a >> 1 : (a + 1) >> 1;
        b = y & 1 ? (b + 1) >> 1 : (b >> 1) + 1;
        for (uint8_t *p = gfx_fb + y * GFX_FB_STRIDE + a, *e = p + (b - a); p < e; p++) *p = (uint8_t)((*p & ~m) | v);
    }
}

// A vertical wall from (x0, y0) to (x1, y1), z0..z1.
static void wall(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z0, int32_t z1, uint8_t col,
                 uint8_t edge) {
    V3 q[4] = {{x0, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y0, z1}};
    view::poly(c, q, 4, col);
    view::line(c, q[2], q[3], edge);
}

static void hall(const view::Cam &c, uint32_t frame) {
    int floor = stage::backdrop(c, frame);
    // the floor's neon grid: lines along the lanes and across them
    static const int16_t XS[5] = {1150, 1700, 2500, 3600, 5200};
    int32_t ny = nearY(c);
    for (uint8_t k = 0; k < 5; k++) {
        V3 a = {XS[k], ny > -8000 ? ny : -8000, 0}, b = {XS[k], L + 6000, 0};
        view::line(c, a, b, PLUM);
        a.x = b.x = -XS[k];
        view::line(c, a, b, PLUM);
    }
    for (int32_t y = -7500; y < L + 6000; y += 2500) {
        if (y < ny) continue;
        V3 a = {-6000, y, 0}, b = {6000, y, 0};
        view::line(c, a, b, PLUM);
    }
    stage::walls(c, frame, floor);
}

static void lane3d(const view::Cam &c, const bowl::Game &g, uint32_t frame) {
    // Recessed gutter troughs and raised housings: the lane is a machine,
    // with a visible top, side and dark contact line, not a flat trapezoid.
    static const int32_t END = L + 950;
    for (int side = -1; side <= 1; side += 2) {
        int32_t in = side * (HALF + 50), out = side * (GOUT - 30), x = side * GOUT;
        strip(c, side * HALF, 0, x, 95, -7000, END, NIGHT);
        strip(c, in, -40, out, -40, -7000, END, PLUM);
        strip(c, x, 95, x + side * 110, 95, -7000, END, PLUM);
        view::line(c, V3{x, nearY(c), 95}, V3{x, END, 95}, g.gutter ? HOT : VIOLET);
    }
    strip(c, -HALF, 0, HALF, 0, -7000, 0, SURF_LT);
    strip(c, -HALF, 0, HALF, 0, 0, L - 300, SURF);
    // Varnished boards: quiet alternating timber, staggered joints and
    // one broad reflected light. All grain stays on the lane plane.
    int32_t ny = nearY(c);
    for (int32_t x = -400; x <= 400; x += 200) {
        strip(c, x, 0, x + 80, 0, 0, L - 300, SURF_LT, true);
        for (int32_t y = 2200 + (x + 400) * 4; y < L - 300; y += 4400) {
            if (y < ny) continue;
            view::line(c, V3{x, y, 0}, V3{x + 80, y, 0}, SURF_DK);
        }
    }
    // the deck and the pit, over the boards' ends
    quad(c, -HALF, L - 300, HALF, END, 0, SURF_LT);
    quad(c, -KICK, END, KICK, L + 1700, 0, INK);
    V3 f0 = {-HALF, 0, 0}, f1 = {HALF, 0, 0};
    if (ny < 0) view::line(c, f0, f1, HOT);
    for (int32_t b = 5; b <= 35 && ny < 4400; b += 5) {
        int32_t x = -HALF + b * 1066 / 39;
        V3 t[3] = {{x - 40, 4400, 0}, {x + 40, 4400, 0}, {x, 4800, 0}};
        view::poly(c, t, 3, GOLD);
    }
    // the far end: back curtain, kickbacks, masking unit
    wall(c, -KICK, L + 1700, KICK, L + 1700, 0, 1000, NIGHT, FX_A);
    // Pinsetter columns anchor the marquee to the deck.
    for (int side = -1; side <= 1; side += 2) {
        int32_t x = side * 920;
        wall(c, side * KICK, L - 300, side * KICK, L + 1700, 0, 600, PLUM, VIOLET);
        wall(c, x - 65, L - 250, x + 65, L - 250, 0, 1300, PLUM, CHROME);
    }
    V3 m[4] = {{-1000, L - 250, 720}, {1000, L - 250, 720}, {1000, L - 250, 1300}, {-1000, L - 250, 1300}};
    view::poly(c, m, 4, NIGHT);
    for (uint8_t i = 0; i < 4; i++) view::line(c, m[i], m[(i + 1) & 3], FX_A);
    static const uint8_t STRIPE[3] = {HOT, GOLD, AQUA};
    for (uint8_t k = 0; k < 3; k++) {
        int32_t z = 860 + k * 140;
        V3 a = {-800, L - 251, z}, b = {800, L - 251, z};
        view::line(c, a, b, g.touched ? ((frame >> 2) & 1 ? WHITE : FX_B) : STRIPE[k]);
    }
}

// The pin's profile: stations along its axis (mm) and the radius there.
static const int16_t STA[6] = {0, 110, 228, 262, 322, 381};
static const int8_t RAD[6] = {30, 60, 28, 22, 32, 12};

void drawPin(const view::Cam &c, const bowl::Pin &p, int32_t x, int32_t y, int32_t z) {
    int32_t st = fix::sin16(p.tilt), ct = fix::cos16(p.tilt);
    int32_t ax = (fix::cos16(p.yaw) * st) >> 14, ay = (fix::sin16(p.yaw) * st) >> 14;
    V3 base = {x, y, z};
    if (p.state == bowl::TOPPLE || p.state == bowl::DOWN) {
        base.x -= (ax * 150) >> 14;
        base.y -= (ay * 150) >> 14;
        base.z += 50 - ((50 * ct) >> 14);
    }
    int32_t sx[6], sy[6], w[6];
    for (uint8_t i = 0; i < 6; i++) {
        V3 q = {base.x + ((ax * STA[i]) >> 14), base.y + ((ay * STA[i]) >> 14), base.z + ((ct * STA[i]) >> 14)};
        int32_t d;
        if (!c.project(q, sx[i], sy[i], d)) return;
        sx[i] = fix::clamp(sx[i], -8000, 8000);
        sy[i] = fix::clamp(sy[i], -8000, 8000);
        w[i] = c.size16(RAD[i], d);
        if (w[i] < 8) w[i] = 8;
    }
    int32_t ex = sx[5] - sx[0], ey = sy[5] - sy[0], el = fix::hypot(ex, ey);
    if (el < 24) {
        // end on: just its widest round
        gfx_fillCircle((int)(sx[1] >> 4), (int)(sy[1] >> 4), (int)((w[1] + 8) >> 4), WHITE);
        return;
    }
    int32_t nx = -ey * 256 / el, ny = ex * 256 / el;
    bool shade = el > 200;
    int32_t sg = nx >= 0 ? 1 : -1;      // the shaded half: the screen's right
    for (uint8_t i = 0; i < 5; i++) {
        for (uint8_t pass = 0; pass < (shade ? 2 : 1); pass++) {
            int32_t a0 = pass ? sg * w[i] / 4 : -w[i], a1 = pass ? sg * w[i + 1] / 4 : -w[i + 1];
            int32_t b0 = pass ? sg * w[i] : w[i], b1 = pass ? sg * w[i + 1] : w[i + 1];
            int16_t q[8] = {(int16_t)(sx[i] + nx * a0 / 256), (int16_t)(sy[i] + ny * a0 / 256),
                            (int16_t)(sx[i + 1] + nx * a1 / 256), (int16_t)(sy[i + 1] + ny * a1 / 256),
                            (int16_t)(sx[i + 1] + nx * b1 / 256), (int16_t)(sy[i + 1] + ny * b1 / 256),
                            (int16_t)(sx[i] + nx * b0 / 256), (int16_t)(sy[i] + ny * b0 / 256)};
            view::fill(q, 4, pass ? (i == 2 ? PLUM : CHROME) : (i == 2 ? HOT : WHITE));
            // One crisp shadow-side contour separates overlapping pins;
            // derive it from the body edge so the silhouette never grows.
            if (pass) gfx_line(q[4] >> 4, q[5] >> 4, q[6] >> 4, q[7] >> 4, NIGHT);
        }
    }
}

// ------------------------------------------------------------------ the strategy view

static void drawTop(const bowl::Game &g, const Aim &aim, const sphere::Look &look, uint32_t frame) {
    gfx_fillRect(0, 12, 128, 116, NIGHT);
    constexpr int gx0 = tx(-GOUT), lx0 = tx(-HALF), lx1 = tx(HALF), gx1 = tx(GOUT);
    constexpr int yPit = ty(YTOP), yEnd = ty(L + 950), yDeck = ty(L - 300), yFoul = ty(0);
    // gutters and the pit
    gfx_fillRect(gx0, yPit, gx1 - gx0 + 1, TOP_Y1 - yPit + 2, INK);
    // the lane, the deck, the approach
    gfx_fillRect(lx0, yEnd, lx1 - lx0 + 1, yFoul - yEnd, SURF);
    gfx_fillRect(lx0, yEnd, lx1 - lx0 + 1, yDeck - yEnd, SURF_LT);
    gfx_fillRect(lx0, yFoul, lx1 - lx0 + 1, TOP_Y1 - yFoul + 2, SURF_LT);
    gfx_hline(lx0, yFoul, lx1 - lx0 + 1, HOT);
    // neon edges, kickbacks, the break in scale
    gfx_vline(gx0 - 1, yPit, TOP_Y1 - yPit + 2, FX_A);
    gfx_vline(gx1 + 1, yPit, TOP_Y1 - yPit + 2, FX_A);
    gfx_vline(tx(-KICK) - 1, yPit, yDeck - yPit, VIOLET);
    gfx_vline(tx(KICK) + 1, yPit, yDeck - yPit, VIOLET);
    gfx_hline(gx0 - 1, yPit, gx1 - gx0 + 3, VIOLET);
    constexpr int yb = ty(YB);
    for (int k = 0; k < 2; k++) {
        gfx_pixel(gx0 + k * 2, yb + k, CHROME); gfx_pixel(gx0 + 1 + k * 2, yb + 1 - k, CHROME);
        gfx_pixel(gx1 - 3 + k * 2, yb + k, CHROME); gfx_pixel(gx1 - 2 + k * 2, yb + 1 - k, CHROME);
    }
    // the arrows and where the oil ends
    constexpr int ya = ty(4570);
    for (int32_t b = 5; b <= 35; b += 5) {
        int x = tx(-HALF + b * 1066 / 39);
        gfx_pixel(x, ya, GOLD); gfx_pixel(x, ya + 1, GOLD);
    }
    constexpr int yo = ty(bowl::OIL + 1500);
    for (int x = lx0 + 1; x < lx1; x += 3) gfx_pixel(x, yo, SURF_DK);
    // the path
    if (aim.show) {
        for (uint8_t i = 1; i < aim.n; i++) {
            int px, py;
            topPx(aim.px[i], aim.py[i], px, py);
            if (((i + (frame >> 2)) & 1) || i + 1 == aim.n) gfx_pixel(px, py, i + 1 == aim.n ? WHITE : aim.colour);
        }
        if (aim.n) {
            int px, py;
            topPx(aim.px[aim.n - 1], aim.py[aim.n - 1], px, py);
            gfx_circle(px, py, 2, (frame >> 3) & 1 ? WHITE : aim.colour);
        }
    }
    // the pins
    for (uint8_t i = 0; i < bowl::NPINS; i++) {
        const bowl::Pin &p = g.pins[i];
        if (p.state == bowl::GONE) continue;
        const phys::Ball &b = g.balls[1 + i];
        int32_t x = b.x >> 8, y = b.y >> 8;
        int px, py;
        topPx(x, y, px, py);
        if (p.state == bowl::STAND || p.state == bowl::WOBBLE) {
            gfx_fillCircle(px, py, 2, p.state == bowl::WOBBLE && (frame & 2) ? CHROME : WHITE);
            gfx_pixel(px, py, HOT);
            continue;
        }
        int32_t st = fix::sin16(p.tilt);
        int32_t ax = (fix::cos16(p.yaw) * st) >> 14, ay = (fix::sin16(p.yaw) * st) >> 14;
        int x0, y0, x1, y1;
        topPx(x - ((ax * 150) >> 14), y - ((ay * 150) >> 14), x0, y0);
        topPx(x + ((ax * 231) >> 14), y + ((ay * 231) >> 14), x1, y1);
        gfx_line(x0, y0, x1, y1, WHITE);
        gfx_pixel((x0 + 2 * x1) / 3, (y0 + 2 * y1) / 3, HOT);
    }
    // the ball, and a trail when it flies
    const phys::Ball &b = g.balls[0];
    if (b.flags & phys::ACTIVE) {
        int32_t sx, sy;
        topXY(b.x >> 8, b.y >> 8, sx, sy);
        if (!(b.flags & phys::STILL)) {
            for (int k = 1; k <= 3; k++) {
                int32_t qx, qy;
                topXY((b.x - b.vx * k * 3) >> 8, (b.y - b.vy * k * 3) >> 8, qx, qy);
                if (((qx >> 4) ^ (qy >> 4) ^ k) & 1) gfx_pixel((int)(qx >> 4), (int)(qy >> 4), k == 3 ? SURF_LT : look.colour);
            }
        }
        view::Cam top;
        top.cx = 64; top.cy = 64;
        top.top(V3{0, 0, 0}, 4096);
        sphere::draw(sx, sy, bowl::BALL_R * 4 / 7, top.ballMatrix(b.rot), look);
    }
}

// ------------------------------------------------------------------ the lane cam

void draw(const view::Cam &c, bool top, const bowl::Game &g, const Aim &aim, const sphere::Look &look, uint32_t frame) {
    dbg::profStart();
    if (top) { drawTop(g, aim, look, frame); return; }
    hall(c, frame);
    dbg::prof(0);
    lane3d(c, g, frame);
    dbg::prof(1);
    if (aim.show) {
        for (uint8_t i = 1; i < aim.n; i++) {
            if (((i + (frame >> 2)) & 1) && i + 1 != aim.n) continue;
            int px, py;
            if (screenOf(c, false, aim.px[i], aim.py[i], 0, px, py)) {
                gfx_pixel(px, py, i + 1 == aim.n ? WHITE : aim.colour);
                if (py > 90) gfx_pixel(px + 1, py, aim.colour);
            }
        }
    }
    // the ball and the pins, far to near, behind the marquee's lower edge
    int ex, ey;
    if (screenOf(c, false, 0, L - 250, 720, ex, ey) && ey > 0) gfx_setClip(0, ey + 1, 128, 127);
    uint8_t order[1 + bowl::NPINS], n = 0;
    int32_t depth[1 + bowl::NPINS];
    for (uint8_t k = 0; k <= bowl::NPINS; k++) {
        const phys::Ball &b = g.balls[k];
        if (!(b.flags & phys::ACTIVE)) {
            if (k == 0 || g.pins[k - 1].state == bowl::GONE) continue;
        }
        if (k > 0 && g.pins[k - 1].state == bowl::GONE) continue;
        int32_t sx, sy, d;
        V3 p = {b.x >> 8, b.y >> 8, 150};
        if (!c.project(p, sx, sy, d)) continue;
        uint8_t i = n++;
        while (i > 0 && depth[i - 1] < d) { order[i] = order[i - 1]; depth[i] = depth[i - 1]; i--; }
        order[i] = k; depth[i] = d;
    }
    for (uint8_t i = 0; i < n; i++) {
        uint8_t k = order[i];
        const phys::Ball &b = g.balls[k];
        if (k == 0) {
            view::ball(c, b.x >> 8, b.y >> 8, g.gutter ? -70 : 0, bowl::BALL_R, b.rot, look, SURF_DK);
        } else {
            const bowl::Pin &p = g.pins[k - 1];
            drawPin(c, p, b.x >> 8, b.y >> 8, p.gutter ? -60 : (b.z >> 8));
        }
    }
    gfx_resetClip();
    dbg::prof(2);
}

void diagram(int x, int y, uint16_t mask, uint8_t on, uint8_t off) {
    for (uint8_t i = 0; i < bowl::NPINS; i++) {
        int px = x + bowl::PIN_X[i] / 38, py = y + (792 - bowl::PIN_Y[i]) / 88;
        gfx_fillRect(px, py, 2, 2, (mask >> i & 1) ? on : off);
    }
}

}  // namespace lane
