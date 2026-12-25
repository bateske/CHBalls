// BLLawn: the fields in both views (Field.h).
#pragma GCC optimize("Os")
#include "Field.h"
#include <CHGame.h>
#include "src/kit/Neon.h"

namespace field {

using fix::V3;
using lawn::L;
using lawn::SPECS;

uint16_t spin[lawn::MAXB];

uint8_t surfaceOf(uint8_t mode) {
    static const uint8_t S[lawn::MODES] = {neon::GRASS, neon::LANE, neon::ICE, neon::GRASS};
    return S[mode];
}

void topCam(view::Cam &c, const lawn::Game &g) {
    c.cx = 64; c.cy = 66;
    V3 centre = {L / 2, SPECS[g.mode].w / 2, 0};
    c.top(centre, 2196);                    // 0.0335 px per mm: the field's length spans 121 px
}

void isoCam(view::Cam &c, int32_t x, int32_t y, int32_t zoom) {
    c.cx = 64; c.cy = 68;
    V3 t = {x, y, 0};
    c.orbit(t, 7400, 6400, 7000, zoom * 7);
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

sphere::Look look(const lawn::Game &g, uint8_t b, const uint8_t col[2]) {
    sphere::Look l = {sphere::SEAM, col[g.owner[b] & 1], WHITE, 0};
    if (lawn::isJack(g, b)) { l.kind = sphere::PLAIN; l.colour = GOLD; }
    else if (g.mode == lawn::CROQUET) { l.kind = sphere::BEACH; l.accent = neon::ramp(l.colour).dk; }
    return l;
}

static void quad(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col,
                 int dither = -1) {
    V3 q[4] = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
    view::poly(c, q, 4, col, dither);
}

static void wline(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col) {
    V3 a = {x0, y0, z}, b = {x1, y1, z};
    view::line(c, a, b, col);
}

// A wall standing on the ground from (x0, y0) to (x1, y1), h mm tall.
static void wall(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t zlo, int32_t zhi,
                 uint8_t col) {
    V3 q[4] = {{x0, y0, zlo}, {x1, y1, zlo}, {x1, y1, zhi}, {x0, y0, zhi}};
    view::poly(c, q, 4, col);
}

static void label(const view::Cam &c, int32_t x, int32_t y, const char *t, uint8_t col) {
    int px, py;
    if (screenOf(c, x, y, 0, px, py)) text35(px - text35Width(t) / 2, py - 2, t, col);
}

// A dotted world line on the ground.
static void dots(const view::Cam &c, int32_t x0, int32_t y0, uint16_t ang, int32_t len, uint8_t col, uint32_t frame) {
    int32_t step = c.ortho ? 70 : 60;
    int32_t dx = fix::cos16(ang), dy = fix::sin16(ang);
    for (int32_t t = (int32_t)((frame * 3) % (uint32_t)step) + 60; t < len; t += step) {
        int px, py;
        if (screenOf(c, x0 + ((dx * t) >> 14), y0 + ((dy * t) >> 14), 10, px, py)) {
            gfx_pixel(px, py, col);
            if (!c.ortho) { gfx_pixel(px + 1, py, col); gfx_pixel(px, py + 1, INK); gfx_pixel(px + 1, py + 1, INK); }
        }
    }
}

static void ring(const view::Cam &c, int32_t x, int32_t y, int32_t r, uint8_t col) {
    int32_t sx, sy, d;
    V3 p = {x, y, 0};
    if (!c.project(p, sx, sy, d)) return;
    int rx = (int)((c.size16(r, d) + 8) >> 4);
    if (rx < 2) rx = 2;
    int ry = c.ortho ? rx : (int)((rx * fix::iabs(fix::sin16(c.pitch))) >> 14);
    if (ry < 1) ry = 1;
    gfx_ellipse((int)(sx >> 4), (int)(sy >> 4), rx, ry, col);
}

// ------------------------------------------------------------------ the ground

static void ground(const view::Cam &c, const lawn::Game &g, uint32_t frame) {
    const int32_t w = SPECS[g.mode].w;
    gfx_fillRect(0, 0, 128, 128, NIGHT);
    // Stable floor texture under the projected grid: recesses stay dark.
    dither(0, 48, 128, 80, INK, 0);
    // the neon hall's floor grid
    for (int32_t k = -4; k <= 12; k++) wline(c, k * 500 - 400, -2400, k * 500 - 400, w + 2400, -260, PLUM);
    for (int32_t k = -4; k <= 9; k++) wline(c, -2400, k * 500 - 300, L + 2400, k * 500 - 300, -260, PLUM);
    if (!c.ortho) {
        // the field's edges facing the camera
        wall(c, 0, 0, L, 0, -260, 0, PLUM);
        wall(c, 0, w, 0, 0, -260, 0, VIOLET);
        wline(c, 0, 0, L, 0, -190, NIGHT);
        wline(c, 0, w, 0, 0, -190, PLUM);
        // Support ribs and inset court lights belong to the side face.
        for (int32_t x = 250; x < L; x += 600) {
            wall(c, x, 0, x + 100, 0, -260, -30, NIGHT);
            wline(c, x + 15, 0, x + 85, 0, -70, VIOLET);
        }
    }
    quad(c, 0, 0, L, w, 0, SURF);
    switch (g.mode) {
    case lawn::BOCCE:
    case lawn::CROQUET:
        // mowing stripes
        for (int32_t x = 0; x < L; x += 600) quad(c, x, 0, x + 300, w, 0, SURF_LT, (int)((x / 600) & 1));
        break;
    case lawn::SHUFFLE:
        for (int32_t y = 117; y < w; y += 117) {
            wline(c, 0, y, L, y, 0, SURF_DK);
            int32_t x = 700 + y * 2;
            wline(c, x, y - 117, x, y, 0, SURF_DK);
        }
        break;
    default:
        // Long, low-contrast light reflections in the ice.
        for (int32_t y = 100; y < w; y += 230) quad(c, 0, y, L, y + 70, 0, SURF_LT, 0);
        break;
    }
    (void)frame;
}

static void markings(const view::Cam &c, const lawn::Game &g) {
    const int32_t w = SPECS[g.mode].w, m = w / 2;
    switch (g.mode) {
    case lawn::BOCCE:
        wline(c, 450, 0, 450, w, 0, WHITE);
        for (int32_t y = 0; y + 80 < w; y += 160) wline(c, lawn::JACK_MIN_X, y, lawn::JACK_MIN_X, y + 80, 0, SURF_LT);
        break;
    case lawn::SHUFFLE: {
        using namespace lawn;
        wline(c, 450, 0, 450, w, 0, SURF_DK);
        wline(c, DEAD_X, 0, DEAD_X, w, 0, HOT);
        quad(c, TRI_X1, 0, OFF_X1, w, 0, PLUM, 0);
        wline(c, TRI_X0, 350, TRI_X1, 30, 0, WHITE);
        wline(c, TRI_X0, 350, TRI_X1, 670, 0, WHITE);
        wline(c, TRI_X1, 0, TRI_X1, w, 0, WHITE);
        wline(c, OFF_X1, 0, OFF_X1, w, 0, WHITE);
        wline(c, 2773, 244, 2773, 456, 0, WHITE);
        wline(c, 3046, 137, 3046, 563, 0, WHITE);
        label(c, 2690, 350, "10", INK);
        label(c, 2965, 350, "8", INK);
        label(c, 3200, 350, "7", INK);
        label(c, 3420, c.ortho ? -130 : 350, "-10", HOT);   // from above the strip is too narrow for it
        break;
    }
    case lawn::CURLING: {
        using namespace lawn;
        view::disc(c, TEE_X, m, 0, HOUSE_R, VIOLET);
        view::disc(c, TEE_X, m, 0, 350, SURF_LT);
        view::disc(c, TEE_X, m, 0, 180, HOT);
        view::disc(c, TEE_X, m, 0, 55, WHITE);
        wline(c, HOG_X, 0, HOG_X, w, 0, HOT);
        wline(c, TEE_X, 0, TEE_X, w, 0, SURF_DK);
        wline(c, BACK_X, 0, BACK_X, w, 0, SURF_DK);
        wline(c, 150, m, BACK_X + 60, m, 0, SURF_DK);
        quad(c, SPECS[CURLING].startX - 130, m - 50, SPECS[CURLING].startX - 100, m + 50, 0, SURF_DK);
        break;
    }
    default: {
        // the start spot
        view::disc(c, 350, 1100, 0, 40, WHITE);
        break;
    }
    }
    if (g.mode == lawn::BOCCE || g.mode == lawn::CROQUET) {
        int32_t h = g.mode == lawn::BOCCE ? 80 : 30;
        if (!c.ortho) {
            wall(c, L, 0, L, w, 0, h, PLUM);
            wall(c, L, w, 0, w, 0, h, PLUM);
            wall(c, 0, 0, L, 0, 0, h, NIGHT);
            wall(c, 0, w, 0, 0, 0, h, NIGHT);
        }
        int32_t z = c.ortho ? 0 : h;
        wline(c, 0, 0, L, 0, z, FX_A); wline(c, L, 0, L, w, z, FX_A);
        wline(c, L, w, 0, w, z, FX_A); wline(c, 0, w, 0, 0, z, FX_A);
    } else {
        wline(c, 0, 0, L, 0, 0, FX_A);
        wline(c, 0, w, L, w, 0, FX_A);
    }
}

// ------------------------------------------------------------------ objects

// A disc or a stone: a short cylinder (side, top, an inner ring) and, for a
// stone, its handle turned by spin[].
static void puck(const view::Cam &c, const lawn::Game &g, uint8_t b, const uint8_t col[2], uint8_t glow) {
    const phys::Ball &ball = g.balls[b];
    int32_t x = ball.x >> 8, y = ball.y >> 8, r = ball.r;
    uint8_t own = col[g.owner[b] & 1];
    bool stone = g.mode == lawn::CURLING;
    int32_t h = stone ? 70 : 28;
    uint8_t top = stone ? CHROME : own, side = neon::ramp(top).dk;
    if (glow) view::disc(c, x, y, 0, r + 28, glow);
    if (!c.ortho) {
        view::disc(c, x + 25, y - 25, 0, r, SURF_DK);
        view::disc(c, x, y, 0, r, side);
        view::disc(c, x, y, h / 2, r, side);
    }
    view::disc(c, x, y, h, r, top);
    view::disc(c, x, y, h, r * 3 / 5, stone ? own : neon::ramp(own).lt);
    if (stone) {
        int32_t dx = fix::cos16(spin[b]), dy = fix::sin16(spin[b]);
        V3 a = {x - ((dx * r / 2) >> 14), y - ((dy * r / 2) >> 14), h + 30}, e = {x + ((dx * r) >> 14) * 3 / 4, y + ((dy * r) >> 14) * 3 / 4, h + 30};
        view::line(c, a, e, WHITE);
    }
}

static void hoop(const view::Cam &c, const lawn::Game &g, uint8_t h, uint32_t frame) {
    const lawn::Hoop &H = lawn::HOOPS[h];
    int32_t px = (H.dir & 1) ? lawn::HOOP_HALF : 0, py = (H.dir & 1) ? 0 : lawn::HOOP_HALF;
    uint8_t next = g.hoop[g.turn];
    uint8_t col = h == next ? ((frame >> 3) & 1 ? GOLD : WHITE) : h < next ? VIOLET : WHITE;
    const int32_t Z = 220;
    V3 a0 = {H.x - px, H.y - py, 0}, a1 = {H.x - px, H.y - py, Z}, b0 = {H.x + px, H.y + py, 0}, b1 = {H.x + px, H.y + py, Z};
    if (c.ortho) {
        view::line(c, a0, b0, col);
        char t[2] = {(char)('1' + h), 0};
        int sx, sy;
        int32_t ox = (H.dir & 1) ? lawn::HOOP_HALF + 120 : -110, oy = (H.dir & 1) ? 0 : lawn::HOOP_HALF + 110;
        if (screenOf(c, H.x + ox, H.y + oy, 0, sx, sy)) text35(sx - 1, sy - 2, t, col);
        return;
    }
    view::line(c, a0, a1, col);
    view::line(c, b0, b1, col);
    view::line(c, a1, b1, col);
    a0.x += 12; a1.x += 12; b0.x += 12; b1.x += 12;
    view::line(c, a0, a1, col);
    view::line(c, b0, b1, col);
}

static void peg(const view::Cam &c) {
    static const uint8_t BANDS[4] = {HOT, GOLD, AQUA, VIOLET};
    int sx, sy;
    if (c.ortho) {
        if (screenOf(c, lawn::PEG_X, lawn::PEG_Y, 0, sx, sy)) { gfx_fillCircle(sx, sy, 2, GOLD); gfx_pixel(sx, sy, HOT); }
        return;
    }
    for (uint8_t k = 0; k < 4; k++) {
        for (int32_t o = -10; o <= 10; o += 10) {
            V3 a = {lawn::PEG_X + o, lawn::PEG_Y, k * 80}, b = {lawn::PEG_X + o, lawn::PEG_Y, k * 80 + 80};
            view::line(c, a, b, BANDS[k]);
        }
    }
}

void draw(const view::Cam &c, const lawn::Game &g, const Aim &a, const uint8_t col[2], uint16_t glow, uint32_t frame) {
    dbg::profStart();
    ground(c, g, frame);
    dbg::prof(0);
    markings(c, g);
    dbg::prof(1);
    const phys::Ball &cb = g.balls[g.cur];
    if (a.show) {
        dots(c, cb.x >> 8, cb.y >> 8, a.angle, a.len, WHITE, frame);
        if (a.reach > 0) {
            int32_t co = fix::cos16(a.angle), sn = fix::sin16(a.angle);
            int32_t rx = (cb.x >> 8) + (co * a.reach - sn * a.side) / 16384;
            int32_t ry = (cb.y >> 8) + (sn * a.reach + co * a.side) / 16384;
            // the stop, and a halo so the eye finds it
            for (uint32_t k = 0; k < 2; k++) ring(c, rx, ry, cb.r + k * 90, ((frame >> 2) ^ k) & 1 ? GOLD : HOT);
        }
    }
    dbg::prof(2);
    // everything standing on the field, far to near
    uint8_t order[lawn::MAXB + lawn::NHOOPS + 1], n = 0;
    int32_t depth[lawn::MAXB + lawn::NHOOPS + 1];
    uint8_t items = lawn::MAXB + (g.mode == lawn::CROQUET ? lawn::NHOOPS + 1 : 0);
    for (uint8_t k = 0; k < items; k++) {
        int32_t x, y;
        if (k < lawn::MAXB) {
            if (!(g.balls[k].flags & phys::ACTIVE)) continue;
            x = g.balls[k].x >> 8; y = g.balls[k].y >> 8;
        } else if (k < lawn::MAXB + lawn::NHOOPS) {
            x = lawn::HOOPS[k - lawn::MAXB].x; y = lawn::HOOPS[k - lawn::MAXB].y;
        } else {
            x = lawn::PEG_X; y = lawn::PEG_Y;
        }
        int32_t sx, sy, d;
        V3 p = {x, y, 0};
        if (!c.project(p, sx, sy, d)) continue;
        uint8_t i = n++;
        while (i > 0 && depth[i - 1] < d) { order[i] = order[i - 1]; depth[i] = depth[i - 1]; i--; }
        order[i] = k; depth[i] = d;
    }
    bool spheres = g.mode == lawn::BOCCE || g.mode == lawn::CROQUET;
    for (uint8_t i = 0; i < n; i++) {
        uint8_t k = order[i];
        if (k >= lawn::MAXB + lawn::NHOOPS) { peg(c); continue; }
        if (k >= lawn::MAXB) { hoop(c, g, (uint8_t)(k - lawn::MAXB), frame); continue; }
        uint8_t gl = (glow >> k & 1) ? FX_B : 0;
        if (spheres) {
            const phys::Ball &b = g.balls[k];
            view::ball(c, b.x >> 8, b.y >> 8, b.z >> 8, b.r, b.rot, look(g, k, col), SURF_DK, gl);
        } else {
            puck(c, g, k, col, gl);
        }
    }
    dbg::prof(3);
}

}  // namespace field
