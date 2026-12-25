// BLMiniGolf: the hole in both views (Green.h).
#pragma GCC optimize("Os")
#include "Green.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"
#include "src/kit/Stroke.h"

namespace green {

using fix::V3;
using namespace golf;

static uint16_t yaw = 8192;
static int32_t fwdX, fwdY;                  // the iso view's heading, Q14
static uint8_t wallTop[MAXSEG][2];          // each wall's top at its ends, mm
static uint8_t wallFlags[MAXSEG];           // colour, and DOWN: the course's near edge (drawn down past the floor)
enum : uint8_t { DOWN = 0x80 };
static const int32_t SLAB = 330;            // substantial floating-course foundation

uint16_t isoYaw() { return yaw; }

void prepare() {
    // face the cup: the diagonal nearest the line from the tee
    uint16_t a = fix::atan2(hole.cupY - hole.teeY, hole.cupX - hole.teeX);
    yaw = (uint16_t)((((uint32_t)a) & 0xC000u) | 0x2000u);
    fwdX = fix::cos16(yaw); fwdY = fix::sin16(yaw);
    for (uint8_t s = 0; s < hole.nstatic; s++) {
        const phys::Seg &g = hole.segs[s];
        int32_t ex = g.x1 - g.x0, ey = g.y1 - g.y0, len = fix::hypot(ex, ey);
        if (!len) len = 1;
        int32_t nx = -ey * 12 / len, ny = ex * 12 / len;
        for (uint8_t k = 0; k < 2; k++) {
            int32_t px = k ? g.x1 - ex * 16 / len : g.x0 + ex * 16 / len;
            int32_t py = k ? g.y1 - ey * 16 / len : g.y0 + ey * 16 / len;
            int32_t h0 = floorZ(px + nx, py + ny), h1 = floorZ(px - nx, py - ny);
            wallTop[s][k] = (uint8_t)((h0 > h1 ? h0 : h1) + WALL_Z);
        }
        int32_t mx = (g.x0 + g.x1) / 2, my = (g.y0 + g.y1) / 2;
        bool v0 = tileAt(mx + nx, my + ny) == VOID, v1 = tileAt(mx - nx, my - ny) == VOID;
        uint8_t f = fix::iabs(ex) > fix::iabs(ey) * 2 ? VIOLET : fix::iabs(ey) > fix::iabs(ex) * 2 ? PLUM : HOT;
        // the outside faces the camera: the edge of the slab shows below it
        if (v0 != v1) {
            int32_t ox = v0 ? nx : -nx, oy = v0 ? ny : -ny;
            if (ox * fwdX + oy * fwdY < 0) f |= DOWN;
        } else if (f == HOT) {
            // a cut corner: both sides are the one tile, its missing half outside
            uint8_t t = tileAt(g.x0 + (ex > 0 ? T / 2 : -T / 2), g.y0 + (ey > 0 ? T / 2 : -T / 2));
            int32_t ox = t == CUT_NE || t == CUT_SE ? 1 : -1, oy = t == CUT_NE || t == CUT_NW ? 1 : -1;
            if (t >= CUT_NE && ox * fwdX + oy * fwdY < -8192) f |= DOWN;
        }
        wallFlags[s] = f;
    }
}

void topCam(view::Cam &c) {
    int32_t w = hole.w * T, h = hole.h * T;
    int32_t sx = 122 * 65536 / w, sy = 100 * 65536 / h;
    c.cx = 64; c.cy = 64;
    V3 ctr = {w / 2, h / 2, 0};
    c.top(ctr, sx < sy ? sx : sy);
}

void isoCam(view::Cam &c, int32_t x, int32_t y, int32_t scale) {
    c.cx = 64; c.cy = 66;
    V3 ctr = {x, y, RISE / 2};
    c.pixelIso(ctr, scale, yaw);
}

int32_t isoFit(int32_t &cx, int32_t &cy) {
    // seen along a diagonal the hole spans (w + h) tiles times 0.7
    cx = hole.w * T / 2; cy = hole.h * T / 2;
    return 116 * 65536 / ((hole.w + hole.h) * 182);
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

static bool isIso(const view::Cam &c) { return c.pitch != 16384; }

// Both cameras look along parallel lines, so the course needs no clipping in
// camera space: a corner is a sum, and what falls off the screen is skipped
// before it is filled. A corner in 1/16 px; the iso view's lie on the 2:1
// lattice of whole pixels (as view::line's do), so neighbours always meet.
static void at(const view::Cam &c, const V3 &w, int32_t &x, int32_t &y) {
    int32_t d;
    if (!isIso(c)) { c.project(w, x, y, d); return; }
    c.project(V3{0, 0, w.z}, x, y, d);
    int32_t k = c.focal * 11584 / 16384, u = (w.x * k + 65536) >> 17, v = (w.y * k + 65536) >> 17;
    x = (((x + 8) >> 4) + 2 * ((c.rot.m[0][0] < 0 ? -u : u) + (c.rot.m[0][1] < 0 ? -v : v))) * 16;
    y = (((y + 8) >> 4) + (c.rot.m[1][0] < 0 ? -u : u) + (c.rot.m[1][1] < 0 ? -v : v)) * 16;
}

// The corners of a flat piece (at most 4); false: it is off the screen.
static bool corners(const view::Cam &c, const V3 *w, uint8_t n, int16_t *xy) {
    uint8_t out = 15;
    for (uint8_t i = 0; i < n; i++) {
        int32_t x, y;
        at(c, w[i], x, y);
        out &= (uint8_t)((x < 0 ? 1 : x >= 2048 ? 2 : 0) | (y < 0 ? 4 : y >= 2048 ? 8 : 0));
        xy[2 * i] = (int16_t)x; xy[2 * i + 1] = (int16_t)y;
    }
    return !out;
}

// A convex piece in a checker of two colours (one colour twice: solid), in a
// single pass over its rows; the same pixels as the library's fillConvex,
// which needs a pass for the ground and another for the dither.
static void fill(const int16_t *xy, uint8_t n, uint8_t base, uint8_t over, uint8_t phase = 0) {
    int16_t l[GFX_H], r[GFX_H];
    int r0 = GFX_H, r1 = -1;
    for (uint8_t i = 0; i < n; i++) {
        int a = (xy[2 * i + 1] + 7) >> 4, b = (xy[2 * i + 1] - 8) >> 4;     // rows whose centre is inside
        if (a < r0) r0 = a < 0 ? 0 : a;
        if (b > r1) r1 = b > GFX_H - 1 ? GFX_H - 1 : b;
    }
    for (int y = r0; y <= r1; y++) { l[y] = 0x7FFF; r[y] = -0x7FFF; }
    for (uint8_t i = 0; i < n; i++) {
        const int16_t *p = xy + 2 * i, *q = i + 1 < n ? p + 2 : xy;
        if (p[1] == q[1]) continue;
        if (p[1] > q[1]) { const int16_t *t = p; p = q; q = t; }
        int a = (p[1] + 7) >> 4, b = (q[1] - 9) >> 4;
        if (a < r0) a = r0;
        if (b > r1) b = r1;
        int32_t dx = ((int32_t)(q[0] - p[0]) * 65536) / (q[1] - p[1]);
        int32_t x = (int32_t)p[0] * 65536 + dx * (a * 16 + 8 - p[1]);
        for (int y = a; y <= b; y++, x += dx * 16) {
            int16_t v = (int16_t)(x >> 16);
            if (v < l[y]) l[y] = v;
            if (v > r[y]) r[y] = v;
        }
    }
    for (int y = r0; y <= r1; y++) {
        int a = (l[y] + 7) >> 4, b = (r[y] + 8) >> 4;                       // columns [a, b)
        if (a < 0) a = 0;
        if (b > GFX_W) b = GFX_W;
        if (a >= b) continue;
        uint8_t v = (uint8_t)((y + phase) & 1 ? base | over << 4 : over | base << 4);
        uint8_t *row = gfx_fb + y * GFX_FB_STRIDE, *p = row + (a >> 1), *e = row + (b >> 1);
        if (a & 1) { *p = (uint8_t)((*p & 0x0F) | (v & 0xF0)); p++; }
        while (p < e) {
            if (!((uintptr_t)p & 3))
                for (; p + 4 <= e; p += 4) *(uint32_t *)p = v * 0x01010101u;
            if (p < e) *p++ = v;
        }
        if (b & 1) *e = (uint8_t)((*e & 0xF0) | (v & 0x0F));
    }
}

static void edge(const view::Cam &c, const V3 &a, const V3 &b, uint8_t colour) {
    int32_t x0, y0, x1, y1;
    at(c, a, x0, y0); at(c, b, x1, y1);
    stroke::line(x0 >> 4, y0 >> 4, x1 >> 4, y1 >> 4, colour, stroke::SOLID);
}

// ------------------------------------------------------------------ the floor

static bool low(uint8_t t) { return t == FLAT || t == SAND || t == WATER; }

static void tile(const view::Cam &c, int x, int y, int run, uint32_t frame) {
    uint8_t t = hole.tiles[y][x];
    if (t == VOID) return;
    int32_t x0 = x * T, y0 = y * T, x1 = x0 + run * T, y1 = y0 + T;
    // corner heights SW, SE, NE, NW
    static const uint8_t Z[9][4] = {
        {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {1, 1, 1, 1},
        {0, 1, 1, 0}, {0, 0, 1, 1}, {1, 0, 0, 1}, {1, 1, 0, 0},
    };
    bool iso = isIso(c);
    V3 q[4];
    uint8_t n = 4;
    if (t >= CUT_NE) {
        // the floor's triangle: drop the cut corner
        static const uint8_t SKIP[4] = {2, 3, 0, 1};    // NE, NW, SW, SE corner index
        V3 all[4] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}};
        uint8_t k = 0;
        for (uint8_t i = 0; i < 4; i++)
            if (i != SKIP[t - CUT_NE]) q[k++] = all[i];
        n = 3;
    } else {
        const uint8_t *z = Z[t];
        int32_t r = iso ? RISE : 0;
        q[0] = {x0, y0, z[0] * r}; q[1] = {x1, y0, z[1] * r}; q[2] = {x1, y1, z[2] * r}; q[3] = {x0, y1, z[3] * r};
    }
    uint8_t base = SURF, over = SURF;
    switch (t) {
    case SAND: base = PEACH; over = GOLD; break;
    case WATER: base = VIOLET; over = AQUA; break;
    case MESA: base = SURF_LT; over = (y & 1) ? SURF_LT : SURF; break;
    case RAMP_E: case RAMP_N: case RAMP_W: case RAMP_S: over = SURF_DK; break;
    default: if (y & 1) over = SURF_LT; break;     // mown stripes
    }
    int16_t xy[8];
    if (!corners(c, q, n, xy)) return;
    fill(xy, n, base, over, t == WATER ? (frame >> 3) & 1 : 0);
    if (!iso && t >= RAMP_E && t <= RAMP_S) {
        // a chevron pointing downhill
        static const int8_t D[4][2] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}};
        int32_t dx = D[t - RAMP_E][0] * 70, dy = D[t - RAMP_E][1] * 70, mx = x0 + T / 2, my = y0 + T / 2;
        V3 tip = {mx + dx, my + dy, 0};
        edge(c, V3{mx - dy, my + dx, 0}, tip, SURF_LT);
        edge(c, tip, V3{mx + dy, my - dx, 0}, SURF_LT);
    }
}

static void floor(const view::Cam &c, uint32_t frame) {
    int w = hole.w, h = hole.h;
    // the low green first, a run of like tiles at a time
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w;) {
            uint8_t t = hole.tiles[y][x];
            int x1 = x + 1;
            if (low(t)) {
                while (x1 < w && hole.tiles[y][x1] == t) x1++;
                tile(c, x, y, x1 - x, frame);
            }
            x = x1;
        }
    // then the rest far to near: the plateaus' faces overlap what is behind them
    bool fx = fwdX > 0 || !isIso(c), fy = fwdY > 0 || !isIso(c);
    for (int k = w + h - 2; k >= 0; k--)
        for (int u = 0; u < w; u++) {
            int v = k - u;
            if (v < 0 || v >= h) continue;
            int x = fx ? u : w - 1 - u, y = fy ? v : h - 1 - v;
            if (!low(hole.tiles[y][x])) tile(c, x, y, 1, frame);
        }
}

// ------------------------------------------------------------------ things on it

static void ellipseAt(const view::Cam &c, int32_t x, int32_t y, int32_t z, int32_t r, uint8_t fill, uint8_t rim) {
    int32_t sx, sy, d;
    if (!c.project(V3{x, y, z}, sx, sy, d)) return;
    int32_t r16 = c.size16(r, d);
    int32_t sq = isIso(c) ? fix::sin16(c.pitch) : 16384;
    int rx = (int)((r16 + 8) >> 4), ry = (int)((((r16 * sq) >> 14) + 8) >> 4);
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    if (rim != 0xFF) gfx_fillEllipse((int)(sx >> 4), (int)(sy >> 4), rx + 1, ry + 1, rim);
    gfx_fillEllipse((int)(sx >> 4), (int)(sy >> 4), rx, ry, fill);
}

static void pads(const view::Cam &c, uint32_t frame) {
    for (uint8_t i = 0; i < hole.nobs; i++) {
        const Ob &o = hole.obs[i];
        int32_t x = e8(o.a), y = e8(o.b);
        if (o.type == OB_TUNNEL) {
            ellipseAt(c, x, y, floorZ(x, y), 84, INK, VIOLET);
            int32_t ox = e8(o.c), oy = e8(o.d);
            ellipseAt(c, ox, oy, floorZ(ox, oy), 84, INK, AQUA);
        } else if (o.type == OB_BOOST) {
            // a speed pad: a flashing gold disc
            ellipseAt(c, x, y, floorZ(x, y), 110, (frame >> 3) & 1 ? GOLD : ORANGE, FX_B);
        }
    }
    // the cup
    int32_t z = floorZ(hole.cupX, hole.cupY);
    ellipseAt(c, hole.cupX, hole.cupY, z, CUP_R + 10, CHROME, 0xFF);
    ellipseAt(c, hole.cupX, hole.cupY, z, CUP_R, INK, 0xFF);
}

static void wallQuad(const view::Cam &c, int32_t ax, int32_t ay, int32_t az0, int32_t az1, int32_t bx, int32_t by,
                     int32_t bz0, int32_t bz1, uint8_t face, uint8_t top) {
    V3 q[4] = {{ax, ay, az0}, {bx, by, bz0}, {bx, by, bz1}, {ax, ay, az1}};
    int16_t xy[8];
    if (!corners(c, q, 4, xy)) return;
    if (isIso(c)) {
        if (az0 < 0) {
            // A shaded foundation under the bright lip makes the green a solid
            // raised slab; keep its one-pixel top contour clean.
            q[2].z = (bz0 + bz1) / 2; q[3].z = (az0 + az1) / 2;
            int16_t mid[8];
            corners(c, q, 4, mid);
            fill(mid, 4, NIGHT, NIGHT);
            // the face's own colour only above that
            xy[0] = mid[6]; xy[1] = mid[7]; xy[2] = mid[4]; xy[3] = mid[5];
            fill(xy, 4, face, face);
            edge(c, q[2], q[3], face);
            // Recessed structural joints, one per wall section. They follow
            // the vertical face and remain separate from collision rails.
            edge(c, V3{ax, ay, az0 + 35}, V3{ax, ay, az1 - 40}, PLUM);
        } else {
            fill(xy, 4, face, face);
        }
    }
    stroke::line(xy[6] >> 4, xy[7] >> 4, xy[4] >> 4, xy[5] >> 4, top, stroke::SOLID);
}

static void wallPiece(const view::Cam &c, uint8_t s, uint8_t k, uint8_t n) {
    const phys::Seg &g = hole.segs[s];
    int32_t ex = g.x1 - g.x0, ey = g.y1 - g.y0;
    int32_t ax = g.x0 + ex * k / n, ay = g.y0 + ey * k / n, bx = g.x0 + ex * (k + 1) / n, by = g.y0 + ey * (k + 1) / n;
    int32_t t0 = wallTop[s][0], t1 = wallTop[s][1];
    int32_t az = t0 + (t1 - t0) * k / n, bz = t0 + (t1 - t0) * (k + 1) / n;
    int32_t bot = (wallFlags[s] & DOWN) ? -SLAB : 0;
    wallQuad(c, ax, ay, bot, az, bx, by, bot, bz, wallFlags[s] & 15, FX_A);
}

static void ballShadow(const view::Cam &c, int32_t x, int32_t y, int32_t z, int32_t r) {
    int32_t sx, sy, d;
    if (!c.project(V3{x, y, z}, sx, sy, d)) return;
    int32_t r16 = c.size16(r, d);
    int32_t sq = isIso(c) ? fix::sin16(c.pitch) : 16384;
    sphere::shadow((int)((sx + r16 / 4) >> 4), (int)((sy + r16 / 5) >> 4), (int)(r16 >> 4), (int)(((r16 * sq) >> 14) >> 4),
                   SURF_DK, (uint8_t)((sx ^ sy) >> 4));
}

static void golfBall(const view::Cam &c, const golf::Game &g, uint8_t p, const Show &show) {
    const phys::Ball &b = g.balls[p];
    int32_t x = b.x >> 8, y = b.y >> 8, z = floorZ(x, y);
    ballShadow(c, x, y, z, R);
    sphere::Look l = {sphere::GOLF, WHITE, 0, 0};
    view::ball(c, x, y, z + (b.z >> 8), R, b.rot, l, 0xFF, show.glow[p]);
}

static void flag(const view::Cam &c, uint32_t frame) {
    int32_t x = hole.cupX, y = hole.cupY, z = floorZ(x, y);
    int px, py;
    int wave = fx::isin((int)frame * 6) / 64;
    if (!isIso(c)) {
        if (!screenOf(c, x, y, z, px, py)) return;
        gfx_vline(px, py - 9, 9, WHITE);
        gfx_fillRect(px + 1, py - 9, 4 + (wave & 1), 3, HOT);
        return;
    }
    edge(c, V3{x, y, z}, V3{x, y, z + 420}, WHITE);
    // the flag streams to the screen's right
    int32_t rx = c.rot.m[0][0], ry = c.rot.m[0][1];
    V3 t[3] = {{x, y, z + 420}, {x, y, z + 320}, {x + (rx * 150 >> 14), y + (ry * 150 >> 14), z + 380 + wave * 8}};
    int16_t xy[6];
    if (corners(c, t, 3, xy)) fill(xy, 3, HOT, HOT);
    edge(c, t[0], t[2], FX_A);
}

// ------------------------------------------------------------------ aim

// The first static wall a ball rolling from (x, y) along `angle` meets: its index, *t the distance.
static int firstWall(int32_t x, int32_t y, uint16_t angle, int32_t range, int32_t *tout) {
    phys::World w;
    w.balls = nullptr; w.n = 0; w.nsegs = 1;
    int best = -1;
    int32_t bt = range;
    for (uint8_t s = 0; s < hole.nstatic; s++) {
        w.segs = &hole.segs[s];
        int32_t t;
        if (phys::cast(w, x, y, R, angle, bt, 0xFF, &t) == 0xFE && t < bt) { bt = t; best = s; }
    }
    *tout = bt;
    return best;
}

static void aimLine(const view::Cam &c, const golf::Game &g, const Aim &aim, uint32_t frame) {
    const phys::Ball &b = g.balls[g.turn];
    int32_t x = b.x >> 8, y = b.y >> 8;
    // aiming: as far as the cup (at least 700 mm), banks and all; charging: as far as the putt rolls on the flat
    int32_t len = aim.power ? (int32_t)aim.power * DMAX / 255 : fix::clamp(fix::hypot(hole.cupX - x, hole.cupY - y), 700, DMAX);
    uint16_t a = aim.angle;
    int32_t sx,sy,depth;
    c.project(V3{x,y,floorZ(x,y)+6},sx,sy,depth);
    stroke::Dots dots(sx,sy);
    for (uint8_t leg = 0; leg < 2 && len > 0; leg++) {
        int32_t t;
        int s = firstWall(x, y, a, len, &t);
        int32_t dx = fix::cos16(a), dy = fix::sin16(a);
        // Follow the real surface, resampling screen distance continuously.
        // A stationary aim stays stationary; spacing carries through banks.
        for(int32_t d=64;;d+=64) {
            if(d>t)d=t;
            int32_t xx=x+dx*d/16384, yy=y+dy*d/16384;
            c.project(V3{xx,yy,floorZ(xx,yy)+6},sx,sy,depth);
            dots.to(sx,sy,leg ? CHROME : WHITE);
            if(d==t)break;
        }
        x += (dx * t) >> 14; y += (dy * t) >> 14;
        len -= t;
        if (s < 0) break;
        // bank: mirror the heading in the wall
        const phys::Seg &w = hole.segs[s];
        uint16_t wa = fix::atan2(w.y1 - w.y0, w.x1 - w.x0);
        a = (uint16_t)(2 * wa - a);
    }
    if (aim.power) {
        int px, py;
        if (screenOf(c, x, y, floorZ(x, y), px, py)) gfx_circle(px, py, 2, (frame >> 2) & 1 ? WHITE : AQUA);
    }
}

// ------------------------------------------------------------------ the scene

// A line of the hall's grid, fading out toward the edges of the screen (the
// look of stage::fadeGrid, without its pass over the whole screen).
static void gridLine(const view::Cam &c, const V3 &a, const V3 &b) {
    int32_t x0, y0, x1, y1;
    at(c, a, x0, y0); at(c, b, x1, y1);
    if (x0 > x1) { int32_t t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    x0 >>= 4; y0 >>= 4; x1 >>= 4;
    int sign = (y1 >> 4) < y0 ? -1 : 1;
    for (int x = x0 < 0 ? 0 : (int)x0; x <= x1 && x < 128; x++) {
        int y = (int)y0 + sign * ((x - (int)x0 + 1) >> 1);
        if ((unsigned)y > 127) continue;
        int edge = x < 64 ? x >> 1 : (127 - x) >> 1;
        if (y / 2 < edge) edge = y / 2;
        if (((x + 3 * y) & 3) > edge / 4) continue;
        uint8_t &p = gfx_fb[y * GFX_FB_STRIDE + (x >> 1)];
        p = (uint8_t)(x & 1 ? (p & 0x0F) | (PLUM << 4) : (p & 0xF0) | PLUM);
    }
}

static void hall(const view::Cam &c, uint32_t frame) {
    stage::backdrop(c, frame);
    // the neon grid on the hall's floor, far below the course
    int32_t w = hole.w * T, h = hole.h * T;
    const int32_t Z = -700, S = 768;
    for (int32_t k = -3; k <= hole.w / 3 + 3; k++) gridLine(c, V3{k * S, -2304, Z}, V3{k * S, h + 2304, Z});
    for (int32_t k = -3; k <= hole.h / 3 + 3; k++) gridLine(c, V3{-2304, k * S, Z}, V3{w + 2304, k * S, Z});
}

struct Item { int16_t d; uint8_t kind, a, b, n; };
enum : uint8_t { K_WALL, K_BALL, K_BUMP, K_BLADE, K_HUB, K_FLAG };
static Item items[72];
static uint8_t nitems;

static void add(const view::Cam &c, int32_t x, int32_t y, uint8_t kind, uint8_t a, uint8_t b = 0, uint8_t n = 0) {
    if (nitems >= 72) return;
    int16_t d = (int16_t)((x * fwdX + y * fwdY) >> 14);
    if (!isIso(c)) d = (int16_t)(kind == K_WALL ? 30000 : kind == K_FLAG ? -30000 : 0);
    uint8_t i = nitems++;
    while (i > 0 && items[i - 1].d < d) { items[i] = items[i - 1]; i--; }
    items[i] = {d, kind, a, b, n};
}

void draw(const view::Cam &c, const golf::Game &g, const Aim &aim, const Show &show, uint32_t frame) {
    dbg::profStart();
    bool iso = isIso(c);
    if (iso) hall(c, frame);
    else gfx_clear(NIGHT);
    dbg::prof(0);
    floor(c, frame);
    pads(c, frame);
    dbg::prof(1);
    if (aim.show) aimLine(c, g, aim, frame);
    // everything that stands up, far to near
    nitems = 0;
    for (uint8_t s = 0; s < hole.nstatic; s++) {
        const phys::Seg &w = hole.segs[s];
        int32_t len = fix::hypot(w.x1 - w.x0, w.y1 - w.y0);
        uint8_t n = iso ? (uint8_t)((len + 383) / 384) : 1;
        if (!n) n = 1;
        for (uint8_t k = 0; k < n; k++) {
            int32_t mx = w.x0 + (w.x1 - w.x0) * (2 * k + 1) / (2 * n), my = w.y0 + (w.y1 - w.y0) * (2 * k + 1) / (2 * n);
            add(c, mx, my, K_WALL, s, k, n);
        }
    }
    for (uint8_t p = 0; p < 2; p++) {
        const phys::Ball &b = g.balls[p];
        if ((b.flags & phys::ACTIVE) && !g.pl[p].tunnel && !(show.hide >> p & 1)) add(c, b.x >> 8, b.y >> 8, K_BALL, p);
    }
    for (uint8_t k = 2; k < 2 + hole.nbump; k++) add(c, g.balls[k].x >> 8, g.balls[k].y >> 8, K_BUMP, k);
    for (uint8_t i = 0; i < hole.nobs; i++) {
        const Ob &o = hole.obs[i];
        if (o.type != OB_MILL) continue;
        add(c, e8(o.a), e8(o.b), K_HUB, i);
        for (uint8_t k = 0; k < o.e; k++) {
            int32_t x0, y0, x1, y1;
            millBlade(i, k, g.clock, x0, y0, x1, y1);
            add(c, (x0 + x1) / 2, (y0 + y1) / 2, K_BLADE, i, k);
        }
    }
    add(c, hole.cupX, hole.cupY, K_FLAG, 0);
    dbg::prof(2);
    for (uint8_t i = 0; i < nitems; i++) {
        const Item &it = items[i];
        switch (it.kind) {
        case K_WALL: wallPiece(c, it.a, it.b, it.n); break;
        case K_BALL: golfBall(c, g, it.a, show); break;
        case K_BUMP: {
            const phys::Ball &b = g.balls[it.a];
            int32_t x = b.x >> 8, y = b.y >> 8, z = floorZ(x, y);
            ballShadow(c, x, y, z, BUMP_R);
            sphere::Look l = {sphere::PLAIN, (uint8_t)(b.vx || b.vy ? HOT : VIOLET), 0, 0};
            view::ball(c, x, y, z, BUMP_R, b.rot, l, 0xFF, FX_A);
            break;
        }
        case K_HUB: {
            const Ob &o = hole.obs[it.a];
            int32_t x = e8(o.a), y = e8(o.b);
            fix::M3 m;
            m.identity();
            sphere::Look l = {sphere::PLAIN, ORANGE, 0, 0};
            view::ball(c, x, y, floorZ(x, y) + 20, 44, m, l, 0xFF, GOLD);
            break;
        }
        case K_BLADE: {
            int32_t x0, y0, x1, y1;
            millBlade(it.a, it.b, g.clock, x0, y0, x1, y1);
            int32_t z0 = floorZ(x0, y0), z1 = floorZ(x1, y1);
            wallQuad(c, x0, y0, z0, z0 + 76, x1, y1, z1, z1 + 76, GOLD, WHITE);
            break;
        }
        case K_FLAG: flag(c, frame); break;
        }
    }
    if (show.dropT) {
        // the ball sinking into the cup
        int32_t sx, sy, d;
        int32_t z = floorZ(hole.cupX, hole.cupY) + R - show.dropT * 5;
        if (c.project(V3{hole.cupX, hole.cupY, z}, sx, sy, d)) {
            int32_t r16 = c.size16(R, d) * (26 - show.dropT) / 26;
            sphere::Look l = {sphere::GOLF, WHITE, 0, 0};
            sphere::draw(sx, sy, r16, c.ballMatrix(g.balls[show.dropP].rot), l);
        }
    }
    dbg::prof(3);
}

}  // namespace green
