// BLPool: the table in both views (Table.h).
#pragma GCC optimize("Os")
#include "Table.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace table {

using fix::V3;
using pool::W;
using pool::H;
using pool::R;

static const int32_t RAIL = 115;          // rail width beyond the cushion nose, mm
static const int32_t RAIL_Z = 46;         // height of the rail top
static const int32_t SKIRT_Z = -260;      // bottom of the table's body

void topCam(view::Cam &c, int16_t cy) {
    c.cx = 64; c.cy = cy;
    V3 centre = {W / 2, H / 2, 0};
    c.top(centre, 3752);                  // 0.0573 px per mm: the outer rails span 126 px
}

void cueCam(view::Cam &c, const pool::Game &g, uint16_t aim) {
    V3 t = {(g.balls[0].x >> 8) + ((fix::cos16(aim) * 260) >> 14), (g.balls[0].y >> 8) + ((fix::sin16(aim) * 260) >> 14),
            R};
    c.cx = 64; c.cy = 62;
    c.orbit(t, aim, 5000, 740, 118);
}

void followCam(view::Cam &c, const pool::Game &g, uint16_t aim) {
    // the middle of what is moving (the cue ball if nothing is)
    int32_t sx = 0, sy = 0, n = 0;
    for (uint8_t b = 0; b < pool::NBALLS; b++) {
        const phys::Ball &ball = g.balls[b];
        if ((ball.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE) continue;
        int32_t w = b == 0 ? 2 : 1;
        sx += (ball.x >> 8) * w; sy += (ball.y >> 8) * w; n += w;
    }
    if (!n) { sx = g.balls[0].x >> 8; sy = g.balls[0].y >> 8; n = 1; }
    V3 t = {sx / n, sy / n, 0};
    c.cx = 64; c.cy = 64;
    c.orbit(t, aim, 7600, 1100, 112);
}

sphere::Look look(uint8_t b) {
    static const uint8_t COL[8] = {GOLD, VIOLET, HOT, PLUM, ORANGE, AQUA, CHROME, INK};
    sphere::Look l;
    if (b == 0) { l.kind = sphere::CUE; l.colour = HOT; l.accent = 0; l.number = 0; return l; }
    l.kind = b > 8 ? sphere::STRIPE : sphere::SOLID;
    l.colour = COL[(b - 1) & 7];
    l.accent = 0;
    l.number = b;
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

// The hall's floor in the cue cam: a dark plane with a neon grid to the horizon.
static void hall(const view::Cam &c, uint32_t frame) {
    int floor = stage::backdrop(c, frame);
    // the grid on the floor, 700 mm squares, scrolling nothing: the camera moves
    const int32_t Z = -720, S = 700;
    for (int32_t k = -6; k <= 9; k++) {
        V3 a = {k * S - 1200, -4200, Z}, b = {k * S - 1200, 5200, Z};
        view::line(c, a, b, PLUM);
    }
    for (int32_t k = -6; k <= 7; k++) {
        V3 a = {-5400, k * S - 500, Z}, b = {7400, k * S - 500, Z};
        view::line(c, a, b, PLUM);
    }
    stage::walls(c, frame, floor);
}

// One cabinet-face renderer serves the outward shell and inward cushions.
// Keep it shared: specializing both callers wastes the cartridge's art budget.
__attribute__((noinline, noclone))
static void faces(const view::Cam &c, const int16_t p[4][2], bool inside) {
    for (uint8_t i = 0; i < 4; i++) {
        uint8_t n = (i + 1) & 3;
        int32_t dx = p[n][0] - p[i][0], dy = p[n][1] - p[i][1];
        int32_t facing = dx * (c.eye.y - p[i][1]) - dy * (c.eye.x - p[i][0]);
        if (inside ? facing <= 0 : facing >= 0) continue;
        int32_t z0 = inside ? 0 : RAIL_Z, z1 = inside ? RAIL_Z : SKIRT_Z;
        V3 q[4] = {{p[i][0], p[i][1], z0}, {p[n][0], p[n][1], z0},
                   {p[n][0], p[n][1], z1}, {p[i][0], p[i][1], z1}};
        view::poly(c, q, 4, inside ? SURF_DK : PLUM);
        if (!inside) {
            q[0].z = q[1].z = -50;
            q[2].z = q[3].z = SKIRT_Z + 45;
            view::poly(c, q, 4, NIGHT);
            view::line(c, q[2], q[3], VIOLET);
        }
    }
}

static void body(const view::Cam &c) {
    static const int16_t P[4][2] = {{-RAIL, -RAIL}, {W + RAIL, -RAIL},
                                  {W + RAIL, H + RAIL}, {-RAIL, H + RAIL}};
    faces(c, P, false);
}

static void rails(const view::Cam &c, uint32_t frame) {
    const int32_t x0 = -RAIL, x1 = W + RAIL, y0 = -RAIL, y1 = H + RAIL;
    int32_t z = c.ortho ? 0 : RAIL_Z;
    // Four coplanar strips share the same outline as mitred trapezoids.
    quad(c, x0, y0, x1, 0, z, NIGHT);
    quad(c, x0, H, x1, y1, z, NIGHT);
    quad(c, x0, 0, 0, H, z, NIGHT);
    quad(c, W, 0, x1, H, z, NIGHT);
    // Lacquer catches the light on the far rail; the rubber stays matte.
    quad(c, x0 + 18, H + 45, x1 - 18, H + 82, z, PLUM);
    // the cushion's rubber: a strip along the nose
    const int32_t CU = 34;
    quad(c, 0, -CU, W, 0, z, SURF_DK);
    quad(c, 0, H, W, H + CU, z, SURF_DK);
    quad(c, -CU, 0, 0, H, z, SURF_DK);
    quad(c, W, 0, W + CU, H, z, SURF_DK);
    // the neon rim round the outside
    V3 a = {x0, y0, z}, b = {x1, y0, z}, cc = {x1, y1, z}, d = {x0, y1, z};
    view::line(c, a, b, FX_A); view::line(c, b, cc, FX_A); view::line(c, cc, d, FX_A); view::line(c, d, a, FX_A);
    // diamonds: three on each half of the long rails, three on the short
    for (uint8_t i = 1; i < 8; i++) {
        if (i == 4) continue;
        int px, py;
        int32_t x = W * i / 8;
        if (screenOf(c, x, y0 / 2 - 28, z, px, py)) gfx_pixel(px, py, (i & 1) ? GOLD : WHITE);
        if (screenOf(c, x, H - y0 / 2 + 28, z, px, py)) gfx_pixel(px, py, (i & 1) ? GOLD : WHITE);
    }
    for (uint8_t i = 1; i < 4; i++) {
        int px, py;
        int32_t y = H * i / 4;
        if (screenOf(c, x0 / 2 - 28, y, z, px, py)) gfx_pixel(px, py, GOLD);
        if (screenOf(c, W - x0 / 2 + 28, y, z, px, py)) gfx_pixel(px, py, GOLD);
    }
    (void)frame;
}

static void cushionFaces(const view::Cam &c) {
    if (c.ortho) return;
    static const int16_t P[4][2] = {{0, 0}, {W, 0}, {W, H}, {0, H}};
    faces(c, P, true);
}

static void pockets(const view::Cam &c) {
    int32_t z = c.ortho ? 0 : RAIL_Z / 2;
    for (uint8_t k = 0; k < pool::NPOCKETS; k++) {
        const pool::Pocket &p = pool::POCKETS[k];
        // one wholly off the side of the screen is skipped: beside the
        // camera its discs are hundreds of rows tall
        int32_t sx, sy, d;
        if (!c.project(V3{p.x, p.y, z}, sx, sy, d)) continue;
        if (fix::iabs(sx - 64 * 16) - c.size16(p.r + 16, d) > 64 * 16) continue;
        view::disc(c, p.x, p.y, z, p.r + 9, PLUM);
        view::disc(c, p.x - 5, p.y + 5, z, p.r + 1, CHROME);
        view::disc(c, p.x, p.y, z, p.r - 6, INK);
    }
}

// A dotted world line on the cloth.
static void dots(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t col, uint32_t frame) {
    int32_t len = fix::hypot(x1 - x0, y1 - y0);
    if (len < 1) return;
    int32_t step = c.ortho ? 52 : 36;
    for (int32_t t = (int32_t)((frame * 2) % (uint32_t)step); t < len; t += step) {
        int px, py;
        if (screenOf(c, x0 + (x1 - x0) * t / len, y0 + (y1 - y0) * t / len, R / 4, px, py)) gfx_pixel(px, py, col);
    }
}

static void ring(const view::Cam &c, int32_t x, int32_t y, uint8_t col) {
    int32_t sx, sy, d;
    V3 p = {x, y, R};
    if (!c.project(p, sx, sy, d)) return;
    int r = (int)((c.size16(R, d) + 8) >> 4);
    gfx_circle((int)(sx >> 4), (int)(sy >> 4), r < 2 ? 2 : r, col);
}

static void aimLines(const view::Cam &c, const pool::Game &g, const Aim &aim, uint32_t frame) {
    int32_t cx = g.balls[0].x >> 8, cy = g.balls[0].y >> 8;
    int32_t t;
    uint8_t hit = phys::cast(g.world, cx, cy, R, aim.angle, 4000, 0, &t);
    int32_t ex = cx + ((fix::cos16(aim.angle) * t) >> 14), ey = cy + ((fix::sin16(aim.angle) * t) >> 14);
    dots(c, cx, cy, ex, ey, WHITE, frame);
    if (!aim.ghost) return;
    ring(c, ex, ey, WHITE);
    if (hit < pool::NBALLS) {
        // the object ball leaves along the line of centres
        int32_t ox = g.balls[hit].x >> 8, oy = g.balls[hit].y >> 8;
        int32_t dx = ox - ex, dy = oy - ey, l = fix::hypot(dx, dy);
        if (l > 0) {
            int32_t len = c.ortho ? 420 : 300;
            dots(c, ox, oy, ox + dx * len / l, oy + dy * len / l, pool::legalTarget(g, hit) ? AQUA : HOT, frame);
        }
    }
}

// The cue: a tapered stick behind the cue ball, pulled back by the power.
static void cue(const view::Cam &c, const pool::Game &g, const Aim &aim) {
    int32_t dx = fix::cos16(aim.angle), dy = fix::sin16(aim.angle);
    int32_t pull = R + 12 + aim.power * 3 / 2;
    int32_t cx = g.balls[0].x >> 8, cy = g.balls[0].y >> 8;
    V3 tip = {cx - ((dx * pull) >> 14), cy - ((dy * pull) >> 14), R + 6};
    int32_t len = 1250;
    V3 butt = {tip.x - ((dx * len) >> 14), tip.y - ((dy * len) >> 14), R + 150};
    // to camera space, clip at the near plane
    V3 a = c.rot.apply(V3{tip.x - c.eye.x, tip.y - c.eye.y, tip.z - c.eye.z});
    V3 b = c.rot.apply(V3{butt.x - c.eye.x, butt.y - c.eye.y, butt.z - c.eye.z});
    int32_t wa = 7, wb = 15;                        // half widths, mm
    if (!c.ortho) {
        if (a.z < view::NEAR && b.z < view::NEAR) return;
        if (b.z < view::NEAR) {
            int32_t t = ((view::NEAR - a.z) * 4096) / (b.z - a.z);
            b.x = a.x + (((b.x - a.x) * t) >> 12); b.y = a.y + (((b.y - a.y) * t) >> 12); b.z = view::NEAR;
            wb = wa + (((wb - wa) * t) >> 12);
        }
    }
    auto scr = [&](const V3 &v, int32_t &sx, int32_t &sy, int32_t w, int32_t &ws) {
        if (c.ortho) {
            sx = c.cx * 16 + ((v.x * c.focal) >> 12); sy = c.cy * 16 + ((v.y * c.focal) >> 12);
            ws = (w * c.focal) >> 12;
        } else {
            sx = c.cx * 16 + (v.x * c.focal * 16) / v.z; sy = c.cy * 16 + (v.y * c.focal * 16) / v.z;
            ws = (w * c.focal * 16) / v.z;
        }
        if (ws < 8) ws = 8;
    };
    int32_t ax, ay, bx, by, wsa, wsb;
    scr(a, ax, ay, wa, wsa);
    scr(b, bx, by, wb, wsb);
    ax = fix::clamp(ax, -16000, 16000); ay = fix::clamp(ay, -16000, 16000);
    bx = fix::clamp(bx, -16000, 16000); by = fix::clamp(by, -16000, 16000);
    int32_t ex = bx - ax, ey = by - ay, el = fix::hypot(ex, ey);
    if (el < 16) return;
    int32_t nx = -ey * 256 / el, ny = ex * 256 / el;        // unit normal, Q8
    // the stick in three parts: the white ferrule, the shaft, the dark butt
    auto band = [&](int32_t t0, int32_t t1, uint8_t col) {
        int32_t px0 = ax + ex * t0 / 256, py0 = ay + ey * t0 / 256, px1 = ax + ex * t1 / 256, py1 = ay + ey * t1 / 256;
        int32_t w0 = wsa + (wsb - wsa) * t0 / 256, w1 = wsa + (wsb - wsa) * t1 / 256;
        int16_t q[8] = {(int16_t)(px0 + nx * w0 / 256), (int16_t)(py0 + ny * w0 / 256),
                        (int16_t)(px1 + nx * w1 / 256), (int16_t)(py1 + ny * w1 / 256),
                        (int16_t)(px1 - nx * w1 / 256), (int16_t)(py1 - ny * w1 / 256),
                        (int16_t)(px0 - nx * w0 / 256), (int16_t)(py0 - ny * w0 / 256)};
        view::fill(q, 4, col);
        // Longitudinal maple highlight stays on the cylinder's light-facing edge.
        gfx_line(q[0] >> 4, q[1] >> 4, q[2] >> 4, q[3] >> 4, col == PEACH ? GOLD : CHROME);
    };
    band(0, 6, WHITE);
    band(6, 150, PEACH);
    band(150, 160, GOLD);
    band(160, 256, PLUM);
}

void draw(const view::Cam &c, const pool::Game &g, const Aim &aim, uint32_t frame) {
    dbg::profStart();
    if (c.ortho) {
        gfx_fillRect(0, 0, 128, 128, NIGHT);
    } else {
        hall(c, frame);
        dbg::prof(0);
        body(c);
    }
    quad(c, 0, 0, W, H, 0, SURF);
    // Cushion cast shadows, with a narrow fixed-grid seam into the quiet cloth.
    quad(c, 0, 0, W, 68, 0, SURF_DK);
    quad(c, 0, 68, W, 105, 0, SURF_DK, 0);
    quad(c, W - 65, 0, W, H, 0, SURF_DK);
    quad(c, W - 102, 105, W - 65, H, 0, SURF_DK, 0);
    dbg::prof(1);
    if (c.ortho) {
        // the head string and the spots, faint
        int px, py;
        if (screenOf(c, W * 3 / 4, H / 2, 0, px, py)) gfx_pixel(px, py, SURF_LT);
        if (screenOf(c, W / 4, H / 2, 0, px, py)) gfx_pixel(px, py, SURF_LT);
        if (g.breakShot && screenOf(c, W / 4, 0, 0, px, py)) {
            int qx, qy;
            screenOf(c, W / 4, H, 0, qx, qy);
            for (int y = qy; y < py; y += 2) gfx_pixel(px, y, SURF_LT);
        }
    }
    cushionFaces(c);
    rails(c, frame);
    pockets(c);
    dbg::prof(2);
    if (aim.show) aimLines(c, g, aim, frame);
    dbg::prof(3);
    // the balls, far to near
    uint8_t order[pool::NBALLS], n = 0;
    int32_t depth[pool::NBALLS];
    for (uint8_t b = 0; b < pool::NBALLS; b++) {
        const phys::Ball &ball = g.balls[b];
        if (!(ball.flags & phys::ACTIVE)) continue;
        int32_t sx, sy, d;
        V3 p = {ball.x >> 8, ball.y >> 8, R};
        if (!c.project(p, sx, sy, d)) continue;
        uint8_t i = n++;
        while (i > 0 && depth[i - 1] < d) { order[i] = order[i - 1]; depth[i] = depth[i - 1]; i--; }
        order[i] = b; depth[i] = d;
    }
    for (uint8_t i = 0; i < n; i++) {
        uint8_t b = order[i];
        const phys::Ball &ball = g.balls[b];
        view::ball(c, ball.x >> 8, ball.y >> 8, ball.z >> 8, R, ball.rot, look(b), SURF_DK);
    }
    dbg::prof(4);
    if (aim.show) cue(c, g, aim);
    dbg::prof(5);
}

}  // namespace table
