// BLBeerPong: the table in both views (Scene.h).
#pragma GCC optimize("Os")
#include "Scene.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace scene {

using fix::V3;
using namespace cups;

// ------------------------------------------------------------------ cameras

void topCam(view::Cam &c) {
    c.cx = 64; c.cy = 64;
    V3 centre = {0, L - 384, 0};
    c.top(centre, 8192);                    // 0.125 px per mm: the far half of the table
}

void aimCam(view::Cam &c, int16_t aim) {
    c.cx = 64; c.cy = 60;
    V3 t = {0, 1700, 40};
    c.orbit(t, (uint16_t)(16384 + aim / 3), 4500, 2500, 420);
}

void followCam(view::Cam &c, const Flight &f, int16_t aim) {
    // the ball's progress down the table, 0..256: the camera chases it and
    // closes in on the rack as it gets there
    int32_t by = f.y >> 8, bz = f.z >> 8;
    int32_t p = fix::clamp((by - YR) * 256 / (BACK - RS - YR), 0, 256);
    int32_t lift = bz - 250;
    if (lift < 0) lift = 0;
    V3 t = {fix::clamp((f.x >> 8) * p / 512, -200, 200), fix::clamp(by + 450, 900, 1700), 40 + fix::clamp(lift, 0, 1200) * (300 - p) / 300};
    c.cx = 64; c.cy = 60;
    c.orbit(t, (uint16_t)(16384 + aim / 3), (uint16_t)(4500 + p * 4), 2500 - p * 3, 420);
}

void rattleCam(view::Cam &c, int32_t x, int32_t y) {
    c.cx = 64; c.cy = 72;
    V3 t = {x, y, HC};
    c.orbit(t, 16384, 4200, 700, 260);
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

// ------------------------------------------------------------------ the hall and the table

static void hall(const view::Cam &c, uint32_t frame) {
    int floor = stage::backdrop(c, frame);
    const int32_t Z = -760, S = 600;
    for (int32_t k = -6; k <= 6; k++) {
        V3 a = {k * S, -1500, Z}, b = {k * S, 6000, Z};
        view::line(c, a, b, PLUM);
    }
    for (int32_t k = -2; k <= 10; k++) {
        V3 a = {-4000, k * S, Z}, b = {4000, k * S, Z};
        view::line(c, a, b, PLUM);
    }
    stage::walls(c, frame, floor);
}

static void table(const view::Cam &c, bool fire) {
    const int32_t x0 = -TW / 2, x1 = TW / 2;
    if (!c.ortho) {
        // An extruded tournament table, with rails and legs grounded on the
        // hall floor. Draw the supporting structure before the playing top.
        V3 f[4] = {{x0, L, 0}, {x1, L, 0}, {x1, L, -120}, {x0, L, -120}};
        view::poly(c, f, 4, PLUM);
        for (int side = -1; side <= 1; side += 2) {
            int32_t x = side * TW / 2;
            V3 rail[4] = {{x, 0, 0}, {x, L, 0}, {x, L, -120}, {x, 0, -120}};
            view::poly(c, rail, 4, PLUM);
            view::line(c, rail[2], rail[3], VIOLET);
            for (int32_t y = L / 4; y < L; y += L / 2) {
                V3 leg[4] = {{x, y - 25, -100}, {x, y + 25, -100}, {x, y + 50, -740}, {x, y - 50, -740}};
                view::poly(c, leg, 4, NIGHT);
                view::line(c, leg[0], leg[3], VIOLET);
            }
        }
    }
    V3 q[4] = {{x0, 0, 0}, {x1, 0, 0}, {x1, L, 0}, {x0, L, 0}};
    view::poly(c, q, 4, SURF);
    // Satin side panels leave a calm, dark centre behind the flight arc.
    for (int side = -1; side <= 1; side += 2) {
        V3 panel[4] = {{side * (TW / 2 - 70), 0, 0}, {side * (TW / 2 - 18), 0, 0},
                       {side * (TW / 2 - 18), L, 0}, {side * (TW / 2 - 70), L, 0}};
        view::poly(c, panel, 4, SURF_LT, 0);
    }
    // the centre stripe and the half line
    V3 m[4] = {{-6, 0, 0}, {6, 0, 0}, {6, L, 0}, {-6, L, 0}};
    view::poly(c, m, 4, SURF_DK);
    V3 h0 = {x0, L / 2, 0}, h1 = {x1, L / 2, 0};
    view::line(c, h0, h1, SURF_LT);
    // the neon rim
    V3 a = {x0, 0, 0}, b = {x0, L, 0}, cc = {x1, L, 0}, d = {x1, 0, 0};
    uint8_t rim = fire ? FX_B : FX_A;
    view::line(c, a, b, rim);
    view::line(c, b, cc, rim);
    view::line(c, cc, d, rim);
    if (c.ortho) view::line(c, a, d, rim);
}

// ------------------------------------------------------------------ cups

static void quad(int ax, int ay, int bx, int by, int cx, int cy, int dx, int dy, uint8_t col) {
    // fillConvex takes 1/16 px
    int16_t q[8] = {(int16_t)(ax * 16), (int16_t)(ay * 16), (int16_t)(bx * 16), (int16_t)(by * 16),
                    (int16_t)(cx * 16), (int16_t)(cy * 16), (int16_t)(dx * 16), (int16_t)(dy * 16)};
    view::fill(q, 4, col);
}

// One cup at (x, y), `h` tall (it shrinks as it sinks away). Ortho: rings from above.
static void cup(const view::Cam &c, int32_t x, int32_t y, int32_t h, uint8_t soda) {
    int32_t sx, sy, d;
    V3 top = {x, y, h};
    if (!c.project(top, sx, sy, d)) return;
    int32_t rt = c.size16(RC, d);
    int tx = (int)(sx >> 4), ty = (int)(sy >> 4);
    int rx = (int)((rt + 8) >> 4);
    if (rx < 1) rx = 1;
    if (tx + rx < 0 || tx - rx > 127) return;
    if (c.ortho) {
        gfx_fillCircle(tx, ty, rx, WHITE);
        gfx_fillCircle(tx, ty, rx - 1, HOT);
        gfx_fillCircle(tx, ty, rx - 2, PLUM);
        gfx_fillCircle(tx + 0, ty + 0, rx - 3, soda);
        gfx_pixel(tx - rx / 2, ty - rx / 2, WHITE);
        return;
    }
    // the view's slant onto this cup: the rim's squash
    int32_t dx = x - c.eye.x, dy = y - c.eye.y, dz = c.eye.z - h;
    int32_t hd = fix::hypot(dx, dy);
    int32_t len = fix::hypot(hd, dz);
    int32_t sq = len > 0 ? fix::mulDiv(fix::iabs(dz), 16384, len) : 16384;
    int ry = (int)(((rt * sq) >> 14) + 8) >> 4;
    if (ry < 1) ry = 1;
    // the body: base ellipse, a trapezoid to the rim, shading
    int32_t bsx, bsy, bd;
    V3 base = {x, y, 0};
    if (h > 8 && c.project(base, bsx, bsy, bd)) {
        int32_t rb16 = c.size16(RB, bd);
        int bx = (int)(bsx >> 4), by = (int)(bsy >> 4), rb = (int)((rb16 + 8) >> 4);
        int rby = (int)(((rb16 * sq) >> 14) + 8) >> 4;
        if (rb < 1) rb = 1;
        sphere::shadow(bx + 2, by + 2, rb + 2, rby + 1, SURF_DK);
        gfx_fillEllipse(bx, by, rb, rby < 1 ? 1 : rby, PLUM);
        quad(tx - rx, ty, tx + rx, ty, bx + rb, by, bx - rb, by, HOT);
        // the shade side and a glint
        quad(tx + rx * 2 / 5, ty, tx + rx, ty, bx + rb, by, bx + rb * 2 / 5, by, PLUM);
        gfx_line(tx - rx, ty, bx - rb, by, INK);
        gfx_line(tx + rx, ty, bx + rb, by, INK);
        if (rx >= 3) gfx_line(tx - rx * 3 / 5, ty + 1, bx - rb * 3 / 5, by - 1, PEACH);
        // the white band under the lip
        if (rx >= 4) {
            int wy = ty + (by - ty) / 5;
            gfx_hline(tx - rx + 1, wy, 2 * rx - 1, WHITE);
            // Molded horizontal ribs taper with the cup; keep the light on
            // the same left-facing surface as the vertical specular streak.
            for (int k = 2; k < 4; k++) {
                int yy = ty + (by - ty) * k / 4;
                int rr = rx + (rb - rx) * k / 4;
                gfx_hline(tx - rr + 1, yy, rr, PEACH);
            }
        }
    }
    // the rim: a white lip, the far inside wall, the soda
    gfx_fillEllipse(tx, ty, rx, ry, WHITE);
    if (rx >= 2) {
        gfx_fillEllipse(tx, ty, rx - 1, ry > 1 ? ry - 1 : 1, PLUM);
        int lry = ry * 2 / 3;
        if (rx >= 3 && lry >= 1) gfx_fillEllipse(tx, ty + (ry - lry), rx - 2, lry, soda);
    }
}

// The sinking cup and its splash.
static void gone(const view::Cam &c, const Gone &g) {
    int32_t h = g.t < 6 ? HC : HC - (g.t - 6) * HC / 24;
    if (h > 0) cup(c, g.x, g.y, h, g.soda);
    if (g.t < 14) {
        int px, py;
        if (screenOf(c, g.x, g.y, HC, px, py)) {
            int32_t sx, sy, d;
            V3 p = {g.x, g.y, HC};
            c.project(p, sx, sy, d);
            int r = (int)(c.size16(RC + g.t * 10, d) >> 4);
            int ry = c.ortho ? r : r / 3 + 1;
            gfx_ellipse(px, py - g.t / 2, r, ry, g.t & 2 ? WHITE : g.soda);
        }
    }
}

// ------------------------------------------------------------------ marker, path, ball

static void ring(const view::Cam &c, int32_t x, int32_t y, int32_t z, int32_t r, uint8_t col) {
    // eight points round, joined
    V3 prev = {x + r, y, z};
    for (uint8_t i = 1; i <= 8; i++) {
        uint16_t a = (uint16_t)(i * 8192);
        V3 p = {x + ((fix::cos16(a) * r) >> 14), y + ((fix::sin16(a) * r) >> 14), z};
        view::line(c, prev, p, col);
        prev = p;
    }
}

static void marker(const view::Cam &c, int32_t x, int32_t y, uint32_t frame) {
    uint8_t col = (frame >> 3) & 1 ? GOLD : WHITE;
    ring(c, x, y, HC, BR + 6, col);
    int32_t a = 30 + (int32_t)(frame & 15);
    V3 p0 = {x - a - 20, y, HC}, p1 = {x - a, y, HC}, p2 = {x + a, y, HC}, p3 = {x + a + 20, y, HC};
    view::line(c, p0, p1, col);
    view::line(c, p2, p3, col);
    V3 q0 = {x, y - a - 20, HC}, q1 = {x, y - a, HC}, q2 = {x, y + a, HC}, q3 = {x, y + a + 20, HC};
    view::line(c, q0, q1, col);
    view::line(c, q2, q3, col);
}

// The predicted arc as dots (3D: up to the top of the arc; top: the aim line).
static void path(const view::Cam &c, const Throw &t, uint32_t frame) {
    int32_t vx, vy, vz;
    velocity(t, 0, 0, vx, vy, vz);
    int32_t apex = vz / G;                      // ticks to the top
    int32_t end = c.ortho ? 400 : apex;
    for (int32_t k = (int32_t)(frame & 3); k < end; k += 4) {
        int32_t x = (vx * k) >> 8, y = YR + ((vy * k) >> 8);
        int32_t z = ZR + ((vz * k - G * k * k / 2) >> 8);
        if (z < HC) break;
        int px, py;
        if (screenOf(c, x, y, c.ortho ? 0 : z, px, py)) gfx_pixel(px, py, c.ortho ? SURF_LT : WHITE);
    }
}

static const sphere::Look BALL = {sphere::CUE, ORANGE, 0, 0};
static const sphere::Look FIREBALL = {sphere::SOLID, ORANGE, 0, 0};

static void ball(const view::Cam &c, const Flight &f, bool fire, uint32_t frame) {
    int32_t x = f.x >> 8, y = f.y >> 8, z = (f.z >> 8) - BR;
    bool onTable = x >= -TW / 2 && x <= TW / 2 && y >= 0 && y <= L;
    uint8_t glow = fire ? FX_B : 0;
    const sphere::Look &look = fire ? FIREBALL : BALL;
    if (!c.ortho) {
        view::ball(c, x, y, z, BR, f.rot, look, onTable ? SURF_DK : 0xFF, glow);
        return;
    }
    // straight down: the ball swells as it rises, its shadow slides away
    int32_t sx, sy, d;
    V3 g = {x, y, 0};
    if (!c.project(g, sx, sy, d)) return;
    int32_t r16 = c.size16(BR, d);
    int32_t lift = z < 0 ? 0 : z;
    if (onTable) {
        int off = (int)(lift / 60);
        int rr = (int)((r16 + 8) >> 4);
        sphere::shadow((int)(sx >> 4) + off, (int)(sy >> 4) + off, rr, rr, SURF_DK, (uint8_t)frame);
    }
    int32_t rs = r16 + r16 * lift / 900;
    sphere::draw(sx, sy, rs, c.ballMatrix(f.rot), look, glow);
}

// ------------------------------------------------------------------ the scene

void draw(const view::Cam &c, const Rack &r, const Flight &f, const Show &s, uint32_t frame) {
    dbg::profStart();
    if (c.ortho) gfx_fillRect(0, 0, 128, 128, NIGHT);
    else hall(c, frame);
    dbg::prof(0);
    table(c, s.fire);
    if (s.path) path(c, s.t, frame);
    dbg::prof(1);
    // cups and the ball, far to near
    uint8_t order[NCUPS + 1 + MAX_GONE];
    int32_t depth[NCUPS + 1 + MAX_GONE];
    uint8_t n = 0;
    auto add = [&](uint8_t id, int32_t x, int32_t y, int32_t z) {
        int32_t sx, sy, d;
        V3 p = {x, y, z};
        if (!c.project(p, sx, sy, d)) return;
        uint8_t i = n++;
        while (i > 0 && depth[i - 1] < d) { order[i] = order[i - 1]; depth[i] = depth[i - 1]; i--; }
        order[i] = id; depth[i] = d;
    };
    for (uint8_t i = 0; i < NCUPS; i++)
        if (r.alive >> i & 1) add(i, r.x[i], r.y[i], HC / 2);
    for (uint8_t i = 0; i < s.ngone; i++) add((uint8_t)(NCUPS + 1 + i), s.gone[i].x, s.gone[i].y, HC / 2);
    bool showBall = s.ball && (f.state == F_FLYING || s.held);
    if (showBall) add(NCUPS, f.x >> 8, f.y >> 8, f.z >> 8);
    for (uint8_t k = 0; k < n; k++) {
        uint8_t id = order[k];
        if (id < NCUPS) cup(c, r.x[id], r.y[id], HC, s.soda);
        else if (id == NCUPS) ball(c, f, s.fire, frame);
        else gone(c, s.gone[id - NCUPS - 1]);
    }
    dbg::prof(2);
    if (s.marker) marker(c, s.mx, s.my, frame);
    dbg::prof(3);
}

// ------------------------------------------------------------------ the side strip

static int stripX(int32_t y) { return 4 + (int)((y + 200) * 120 / 2500); }
static int stripY(int32_t z) {
    int v = 123 - (int)(z * 16 / 1000);
    return v < 105 ? 105 : v;
}

void sideStrip(const Rack &r, const Flight &f, const Show &s, uint32_t frame) {
    gfx_fillRect(0, 103, 128, 25, NIGHT);
    gfx_hline(0, 103, 128, PLUM);
    // the table and the cups, side on
    gfx_hline(stripX(0), 124, stripX(L) - stripX(0), SURF_LT);
    gfx_hline(stripX(0), 125, stripX(L) - stripX(0), SURF_DK);
    for (uint8_t i = 0; i < NCUPS; i++) {
        if (!(r.alive >> i & 1)) continue;
        int x = stripX(r.y[i]);
        gfx_vline(x - 1, 122, 2, HOT);
        gfx_vline(x + 1, 122, 2, HOT);
        gfx_pixel(x, 123, HOT);
        gfx_pixel(x, 122, s.soda);
    }
    // the thrower's hand
    gfx_pixel(stripX(YR), stripY(ZR), PEACH);
    gfx_pixel(stripX(YR) - 1, stripY(ZR) + 1, PEACH);
    if (s.path) {
        int32_t vx, vy, vz;
        velocity(s.t, 0, 0, vx, vy, vz);
        (void)vx;
        for (int32_t k = (int32_t)(frame & 1); k < 400; k += 2) {
            int32_t y = YR + ((vy * k) >> 8), z = ZR + ((vz * k - G * k * k / 2) >> 8);
            if (z < HC) break;
            gfx_pixel(stripX(y), stripY(z), (k & 2) ? WHITE : CHROME);
        }
    }
    if (s.marker) {
        int x = stripX(s.my);
        gfx_vline(x, 116, 3, (frame >> 3) & 1 ? GOLD : WHITE);
    }
    if (s.ball && f.state == F_FLYING) {
        int x = stripX(f.y >> 8), y = stripY(f.z >> 8);
        gfx_fillRect(x - 1, y - 1, 2, 2, s.fire ? ORANGE : WHITE);
    }
}

}  // namespace scene
