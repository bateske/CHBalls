// BLPong: the court in both views (Court.h).
#pragma GCC optimize("Os")
#include "Court.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace court {

using fix::V3;
using pong::W;
using pong::L;
using pong::R;

static const int32_t WALL_Z = 90;           // the side rails' height, mm
static const int32_t RIM = 60;              // the rail's thickness

void topCam(view::Cam &c) {
    c.cx = 64; c.cy = 66;
    V3 centre = {W / 2, L / 2, 0};
    c.top(centre, 3539);                    // 0.054 px per mm: the court is 76 x 108 px
}

int32_t camT = 44, camCy = 64, camPitch = 5600, camDist = 1750, camFocal = 114;

void arenaCam(view::Cam &c, const pong::Game &g) {
    int32_t px = g.p[0].x >> 8;
    V3 t = {W / 2 + (px - W / 2) / 4, L * camT / 100, 0};
    c.cx = 64; c.cy = (int16_t)camCy;
    c.orbit(t, 16384, (uint16_t)camPitch, camDist, camFocal);
}

sphere::Look look(uint8_t b) {
    static const uint8_t COL[3] = {WHITE, GOLD, AQUA};
    static const uint8_t ACC[3] = {HOT, HOT, VIOLET};
    sphere::Look l;
    l.kind = sphere::SEAM;
    l.colour = COL[b % 3];
    l.accent = ACC[b % 3];
    l.number = 0;
    return l;
}

uint8_t powerColour(uint8_t kind) {
    return kind == pong::P_MULTI ? GOLD : kind == pong::P_WIDE ? AQUA : HOT;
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

static void wline(const view::Cam &c, int32_t x0, int32_t y0, int32_t z0, int32_t x1, int32_t y1, int32_t z1,
                  uint8_t col) {
    V3 a = {x0, y0, z0}, b = {x1, y1, z1};
    view::line(c, a, b, col);
}

// The hall round the court in the arena cam: night sky, a glowing horizon,
// a neon grid on the floor below the court.
static void hall(const view::Cam &c, uint32_t frame, bool grid) {
    int floor = stage::backdrop(c, frame);
    // the floor grid, scrolling toward you
    const int32_t Z = -500, S = 500;
    int32_t scroll = (int32_t)((frame * 6) % S);
    for (int32_t k = -5; grid && k <= 8; k++) wline(c, k * S - 800, -1000, Z, k * S - 800, 7000, Z, PLUM);
    for (int32_t k = 0; grid && k <= 14; k++) {
        int32_t y = k * S - 1000 - scroll;
        wline(c, -3300, y, Z, 4700, y, Z, PLUM);
    }
    stage::walls(c, frame, floor);
}

static void floorAndLines(const view::Cam &c, const pong::Game &g, const Style &st, uint32_t frame) {
    if (!c.ortho) {
        // A suspended cabinet with a thick front extrusion, cooling slots and
        // underlight. Its flanks and the rest of its base hide under the deck:
        // every 3D camera is above it, before its front and between its rails.
        quad(c, -RIM, -80, W + RIM, -40, -180, NIGHT);
        quad(c, -RIM, -42, W + RIM, 0, 0, NIGHT);
        V3 face[4] = {{-RIM, -40, 0}, {W + RIM, -40, 0},
                      {W + RIM, -40, -180}, {-RIM, -40, -180}};
        view::poly(c, face, 4, PLUM);
        wline(c, -RIM, -40, -160, W + RIM, -40, -160, VIOLET);
        for (int32_t x = 100; x < W; x += 160)
            wline(c, x, -41, -50, x + 70, -41, -50, INK);
    }
    // the deck, only where the panels and the step boxes below do not cover it
    const int32_t depth = pong::BASE + pong::STEP_MAX + pong::PT / 2;
    int32_t in = g.mode == pong::REMIX ? depth - 60 : 0;
    quad(c, W / 8 - 20, in, W * 7 / 8 + 20, L - in, 0, SURF);
    // Inlaid deck panels run into the distance. Keep the ball corridor untextured.
    quad(c, 0, 0, W / 8, L, 0, SURF_DK);
    quad(c, W * 7 / 8, 0, W, L, 0, SURF_DK);
    for (int32_t y = 120; y < L; y += 260) {
        quad(c, 36, y, W / 8 - 24, y + 100, 0, SURF_LT, 0);
        quad(c, W * 7 / 8 + 24, y, W - 36, y + 100, 0, SURF_LT, 0);
    }
    // the step boxes (REMIX): where each paddle may move to
    if (g.mode == pong::REMIX) {
        quad(c, W / 8, 0, W * 7 / 8, depth, 0, SURF_DK);
        quad(c, W / 8, L - depth, W * 7 / 8, L, 0, SURF_DK);
        quad(c, W / 8, depth - 48, W * 7 / 8, depth, 0, SURF, 0);
        quad(c, W / 8, L - depth, W * 7 / 8, L - depth + 48, 0, SURF, 0);
        wline(c, 0, depth, 0, W, depth, 0, SURF_LT);
        wline(c, 0, L - depth, 0, W, L - depth, 0, SURF_LT);
    }
    // the long lines, faint
    wline(c, W / 4, 0, 0, W / 4, L, 0, SURF_DK);
    wline(c, W * 3 / 4, 0, 0, W * 3 / 4, L, 0, SURF_DK);
    // the net: a dashed neon line across the middle
    for (int32_t x = 0; x < W; x += 140) wline(c, x + 20, L / 2, 0, x + 100, L / 2, 0, VIOLET);
    // the end lines in each side's neon
    wline(c, 0, 0, 0, W, 0, 0, st.colour[0]);
    wline(c, 0, L, 0, W, L, 0, st.colour[1]);
}

static void rails(const view::Cam &c, const pong::Game &g, uint32_t frame) {
    if (c.ortho) {
        quad(c, -RIM / 2, -40, 0, L + 40, 0, PLUM);
        quad(c, W, -40, W + RIM / 2, L + 40, 0, PLUM);
        wline(c, -RIM / 2, -40, 0, -RIM / 2, L + 40, 0, FX_A);
        wline(c, W + RIM / 2, -40, 0, W + RIM / 2, L + 40, 0, FX_A);
        return;
    }
    // the inner faces (both face the camera, which is between them), then the tops
    V3 lf[4] = {{0, -40, 0}, {0, L + 40, 0}, {0, L + 40, WALL_Z}, {0, -40, WALL_Z}};
    V3 rf[4] = {{W, -40, 0}, {W, L + 40, 0}, {W, L + 40, WALL_Z}, {W, -40, WALL_Z}};
    view::poly(c, lf, 4, PLUM);
    view::poly(c, rf, 4, PLUM);
    quad(c, -RIM, -40, 0, L + 40, WALL_Z, NIGHT);
    quad(c, W, -40, W + RIM, L + 40, WALL_Z, NIGHT);
    wline(c, 0, -40, WALL_Z, 0, L + 40, WALL_Z, FX_A);
    wline(c, W, -40, WALL_Z, W, L + 40, WALL_Z, FX_A);
    wline(c, 0, -40, 0, 0, L + 40, 0, VIOLET);
    wline(c, W, -40, 0, W, L + 40, 0, VIOLET);
    // Alternating metal/light housings rise outside the collision boundaries.
    // The nearest lamps flare where a live ball approaches a wall.
    for (uint8_t side = 0; side < 2; side++) {
        int32_t x = side ? W + RIM : -RIM;
        int32_t inner = side ? W : 0;
        for (int32_t y = 60; y < L; y += 350) {
            uint8_t lamp = VIOLET;
            for (uint8_t i = 0; i < pong::NBALLS; i++) {
                const pong::Ball &b = g.b[i];
                if (b.on && fix::iabs((b.y >> 8) - y) < 220 &&
                    fix::iabs((b.x >> 8) - inner) < 180) lamp = WHITE;
            }
            V3 q[4] = {{x, y, 0}, {x, y + 130, 0}, {x, y + 130, 155}, {x, y, 155}};
            view::poly(c, q, 4, NIGHT);
            wline(c, x, y, 155, x, y + 130, 155, CHROME);
            wline(c, x, y + 24, 100, x, y + 104, 100, lamp);
            quad(c, inner - (side ? 90 : 0), y + 24,
                 inner + (side ? 0 : 90), y + 104, 0, lamp == WHITE ? VIOLET : SURF_LT, 0);
        }
    }
    (void)frame;
}

// A paddle: a neon block. Faces toward the camera only, the top last.
static void paddle(const view::Cam &c, const pong::Game &g, uint8_t s, const Style &st, uint32_t frame) {
    const pong::Paddle &p = g.p[s];
    int32_t px = p.x >> 8, py = pong::paddleY(g, s);
    int32_t x0 = px - p.half, x1 = px + p.half, y0 = py - pong::PT / 2, y1 = py + pong::PT / 2, z = pong::PH;
    uint8_t col = st.colour[s];
    if (p.fire) col = (frame >> 2) & 1 ? HOT : GOLD;
    neon::Ramp r = neon::ramp(col);
    uint8_t top = st.glowSide == s ? WHITE : r.md;
    if (c.ortho) {
        quad(c, x0, y0, x1, y1, 0, top);
        wline(c, x0, s ? y0 : y1, 0, x1, s ? y0 : y1, 0, r.lt);
        if (p.wideT) wline(c, x0, s ? y1 : y0, 0, x1, s ? y1 : y0, 0, FX_B);
        return;
    }
    if (c.eye.y < y0) { V3 q[4] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y0, z}, {x0, y0, z}}; view::poly(c, q, 4, r.dk); }
    if (c.eye.y > y1) { V3 q[4] = {{x0, y1, 0}, {x1, y1, 0}, {x1, y1, z}, {x0, y1, z}}; view::poly(c, q, 4, r.dk); }
    if (c.eye.x < x0) { V3 q[4] = {{x0, y0, 0}, {x0, y1, 0}, {x0, y1, z}, {x0, y0, z}}; view::poly(c, q, 4, NIGHT); }
    if (c.eye.x > x1) { V3 q[4] = {{x1, y0, 0}, {x1, y1, 0}, {x1, y1, z}, {x1, y0, z}}; view::poly(c, q, 4, NIGHT); }
    quad(c, x0, y0, x1, y1, z, top);
    quad(c, x0 + 24, y0 + 10, x1 - 24, y1 - 10, z, r.dk);
    wline(c, x0 + 24, y1 - 10, z, x1 - 24, y1 - 10, z, r.lt);
    // Three vents on the striking face establish its scale and thickness.
    for (int32_t dx = -1; dx <= 1; dx++) {
        int32_t x = px + dx * p.half / 2;
        wline(c, x, y0, 12, x, y0, z - 12, INK);
    }
    // the neon edge along the court side of the top
    int32_t fy = s ? y0 : y1;
    wline(c, x0, fy, z, x1, fy, z, p.wideT ? FX_B : r.lt);
    wline(c, x0, fy, 0, x1, fy, 0, r.lt);
    if (st.glowSide == s) {
        // A struck paddle throws two clear pressure arcs into its own end zone.
        int32_t sign = s ? -1 : 1;
        for (int32_t k = 1; k <= 2; k++) {
            int32_t dy = sign * (70 + k * 85);
            wline(c, x0 - k * 35, py + dy, 3, x1 + k * 35, py + dy, 3, k == 1 ? AQUA : VIOLET);
        }
    }
}

static void power(const view::Cam &c, const pong::Game &g, uint32_t frame) {
    if (!g.pu) return;
    uint8_t col = powerColour(g.pu);
    // blinks out in its last two seconds
    if (g.puT > 60 * 6 && ((frame >> 2) & 1)) return;
    int32_t bob = (fix::sin16((uint16_t)(frame * 900)) * 30) >> 14;
    view::disc(c, g.pux, g.puy, 0, pong::PU_R, PLUM);
    fix::M3 m;
    m.identity();
    fix::spinZ(m, (int32_t)(frame * 300 % 16384));
    sphere::Look l = {sphere::MARBLE, col, WHITE, 0};
    view::ball(c, g.pux, g.puy, 50 + bob, 55, m, l, 0xFF, (frame >> 2) & 1 ? FX_A : col);
    int x, y;
    static const char *const LETTER[4] = {"", "M", "W", "F"};
    if (c.ortho) {
        if (screenOf(c, g.pux, g.puy, 0, x, y)) text35(x + 6, y - 2, LETTER[g.pu], col);
    } else if (screenOf(c, g.pux, g.puy, 50 + bob + 150, x, y)) {
        text35(x - 1, y - 6, LETTER[g.pu], col);
    }
}

static void trail(const view::Cam &c, const pong::Ball &b) {
    int32_t sp = fix::hypot(b.vx, b.vy) >> 8;
    uint8_t n = (uint8_t)fix::clamp((sp - 8) / 4, 2, pong::TRAIL);
    if (n > b.ntrail) n = b.ntrail;
    static const uint8_t COL[pong::TRAIL] = {WHITE, AQUA, AQUA, VIOLET, VIOLET, PLUM};
    for (uint8_t i = n; i-- > 1;) {
        int32_t sx, sy, d;
        V3 p = {b.tx[i], b.ty[i], b.tz[i] + R};
        if (!c.project(p, sx, sy, d)) continue;
        int r = (int)(c.size16(R, d) * (pong::TRAIL - i) / (pong::TRAIL * 16));
        int x = (int)(sx >> 4), y = (int)(sy >> 4);
        if (r < 1) gfx_pixel(x, y, COL[i]);
        else gfx_fillCircle(x, y, r, COL[i]);
    }
}

// The ball's shadow on the floor; in REMIX a ring and a dotted drop line
// from it up to the ball, so its height reads in either view.
static void shadow(const view::Cam &c, const pong::Ball &b, bool remix) {
    int32_t x = b.x >> 8, y = b.y >> 8, z = b.z >> 8;
    int32_t sx, sy, d;
    if (c.ortho) {
        // straight down: the shadow slides away from the light as the ball rises
        x += z / 3; y -= z / 3;
    }
    if (!c.project(V3{x, y, 0}, sx, sy, d)) return;
    int32_t r16 = c.size16(R, d);
    int32_t sq = c.ortho ? 256 : (fix::iabs(fix::sin16(c.pitch)) >> 6);
    int32_t shrink = 256 - fix::clamp(z * 256 / 900, 0, 120);
    int rx = (int)((r16 * shrink) >> 12), ry = (int)(((r16 * shrink >> 8) * sq) >> 12);
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    int px = (int)(sx >> 4), py = (int)(sy >> 4);
    sphere::shadow(px, py, rx, ry, INK, 0);
    if (!remix || z < 40) return;
    // the ring turns gold while the ball is over a step box and high enough
    // to smash: step in and take it
    int32_t box = pong::BASE + pong::STEP_MAX + pong::PT;
    int32_t by = b.y >> 8;
    bool high = z >= pong::SMASH_Z && (by < box || by > L - box);
    if (c.ortho) {
        if (high) gfx_ellipse(px, py, rx + 1, ry + 1, GOLD);
        return;
    }
    gfx_ellipse(px, py, rx + 1, ry + 1, high ? GOLD : VIOLET);
    int32_t tx, ty, td;
    if (!c.project(V3{x, y, z}, tx, ty, td)) return;
    int qx = (int)(tx >> 4), qy = (int)(ty >> 4);
    // dotted, from the floor up to the ball's underside
    int dy = qy - py, dx = qx - px, n = fix::iabs(dy) > fix::iabs(dx) ? fix::iabs(dy) : fix::iabs(dx);
    for (int i = 2; i < n; i += 3) gfx_pixel(px + dx * i / n, py + dy * i / n, VIOLET);
}

void draw(const view::Cam &c, const pong::Game &g, const Style &st, uint32_t frame) {
    dbg::profStart();
    if (c.ortho) {
        gfx_fillRect(0, 0, 128, 128, NIGHT);
    } else {
        hall(c, frame, st.grid);
    }
    dbg::prof(0);
    floorAndLines(c, g, st, frame);
    rails(c, g, frame);
    dbg::prof(1);
    power(c, g, frame);
    // shadows and trails first, so every ball and paddle sits above them
    for (uint8_t i = 0; i < pong::NBALLS; i++) {
        const pong::Ball &b = g.b[i];
        if (!b.on) continue;
        shadow(c, b, g.mode == pong::REMIX);
        trail(c, b);
    }
    dbg::prof(2);
    // the paddles and balls, far to near
    struct Item { int32_t d; uint8_t what; };     // what: 0..2 ball, 10 + side paddle
    Item it[pong::NBALLS + 2];
    uint8_t n = 0;
    for (uint8_t s = 0; s < 2; s++) {
        int32_t sx, sy, d;
        V3 p = {g.p[s].x >> 8, pong::paddleY(g, s), pong::PH / 2};
        if (!c.project(p, sx, sy, d)) d = 0;
        it[n].d = d; it[n].what = (uint8_t)(10 + s); n++;
    }
    for (uint8_t i = 0; i < pong::NBALLS; i++) {
        const pong::Ball &b = g.b[i];
        if (!b.on) continue;
        int32_t sx, sy, d;
        V3 p = {b.x >> 8, b.y >> 8, (b.z >> 8) + R};
        if (!c.project(p, sx, sy, d)) continue;
        it[n].d = d; it[n].what = i; n++;
    }
    for (uint8_t i = 1; i < n; i++)
        for (uint8_t j = i; j > 0 && it[j - 1].d < it[j].d; j--) { Item t = it[j]; it[j] = it[j - 1]; it[j - 1] = t; }
    for (uint8_t i = 0; i < n; i++) {
        uint8_t w = it[i].what;
        if (w >= 10) { paddle(c, g, (uint8_t)(w - 10), st, frame); continue; }
        const pong::Ball &b = g.b[w];
        // straight down, a rising ball comes toward the camera: a little bigger
        int16_t r = c.ortho ? (int16_t)(R + (b.z >> 8) / 12) : R;
        view::ball(c, b.x >> 8, b.y >> 8, b.z >> 8, r, b.rot, look(w), 0xFF);
    }
    dbg::prof(3);
}

}  // namespace court
