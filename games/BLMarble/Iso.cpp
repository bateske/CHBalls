// BLMarble: the isometric course (Iso.h).
#pragma GCC optimize("Os")
#include "Iso.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Pop.h"
#include "src/kit/View.h"

namespace iso {

using namespace course;

// The projection, in 1/16 px: x - y across, x + y down at half that,
// height up as much as across: the original's, at half its scale (K 8, the
// whole width on screen) or at its own (K 16, closer: the camera then
// follows across too, never past the course's edges).
//
// The course stays still on screen between moves: the camera follows
// smoothly (cam), but the view it is drawn from (view) moves a whole pixel
// at a time, with a little slack so it never twitches back and forth. Every
// corner of a slab lands on a whole pixel (cells 8 units, heights even), so
// fills and lines are computed from the same points and move together.
static int32_t K = 8;
static int Z = 1;                       // the hazards' pixel art: 1 or 2 times its size
static int32_t camY, camX;              // 1/16 px
static int32_t viewY, viewX;            // whole pixels (x16)
static int32_t popY, popX;              // the view the particles last moved with
static fix::M3 camRot;
static const int32_t RH = 7;             // a marble's centre above its floor (units); its radius on screen is RH * K / 16 px

// The disco floor: the tiles the player's marble has just rolled over light
// up, a flame behind it - red, orange, gold, then the floor's light tone,
// seven tiles at most, each out after 48 frames (the one under it stays as
// it is); only near full speed (GLOW_SPEED). ART_GLOW 0: none.
#ifndef ART_GLOW
#define ART_GLOW 1
#endif
#if ART_GLOW
static const uint16_t GLOW_SPEED = 244;
struct Glow { uint8_t cx, cy, slab; uint16_t at; };
static Glow glow[8];
static uint8_t glowAt, lit;             // the tile under the marble; how many behind it still glow
#endif

__attribute__((noinline)) static int32_t SX(int32_t x, int32_t y) { return 64 * 16 + (x - y) * K - viewX; }
__attribute__((noinline)) static int32_t SY(int32_t x, int32_t y, int32_t h) { return (x + y) * K / 2 - h * K - viewY; }

static void settle(int32_t &view, int32_t cam) {
    if (cam - view > 12 || view - cam > 12) view = (cam + 8) & ~15;
}

void begin() {
    camRot = fix::yawPitch(24576, 5461);
    memset(glow, 0, sizeof glow);           // no lit tiles from the course before
}

void setZoom(bool near) { K = near ? 16 : 8; Z = near ? 2 : 1; }

void lookAt(const Game &g, int32_t x, int32_t y, int32_t h, bool snap) {
    // the marble a little above the middle (on a course that climbs, below
    // it), and across in the middle as far as the course's edges allow
    int32_t want = (x + y) * K / 2 - h * K - ((g.L->flags & LF_UP) ? 78 : 56) * 16;
    int32_t edge = 128 * K - 64 * 16;
    int32_t wantX = fix::clamp((x - y) * K, -edge, edge);
    if (snap) { camY = want; camX = wantX; }
    else { camY += (want - camY) / 6; camX += (wantX - camX) / 6; }
    settle(viewY, camY);
    settle(viewX, camX);
}

void follow(const Game &g, uint8_t who, bool snap) {
    const Marble &m = g.m[who];
    int32_t h = m.h >> 8;
    if (h < g.lowH - 24) h = g.lowH - 24;           // don't chase a marble into the void
    lookAt(g, m.x >> 8, m.y >> 8, h, snap);
}


// A fill, half a pixel down and right of its corners (FILL_SHIFT, 1/16 px):
// a line from corner to corner runs through the centres of the corner
// pixels, half a pixel down and right of the corners themselves, so a fill
// cut at the corners left slivers of a top outside its border on some edges
// and its border hanging off it on others. Moved onto the lines, a fill
// never shows past its own border.
#ifndef FILL_SHIFT
#define FILL_SHIFT 8
#endif
static inline int16_t c16(int32_t v) { return (int16_t)fix::clamp(v + FILL_SHIFT, -16000, 16000); }

// What the slabs are drawn into (px): the screen, or the box of a marble they
// stand in front of (occlude(), which sets the same clip for the spans).
static int cl, ct, cr = 128, cb = 128;
static void clipBox() {
    gfx_getClip(&cl, &ct, &cr, &cb);
    cr += cl;
    cb += ct;
}

__attribute__((noinline)) static void quad(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t cx, int32_t cy,
                                           int32_t dx, int32_t dy, uint8_t col) {
    const int16_t p[8] = {c16(ax), c16(ay), c16(bx), c16(by), c16(cx), c16(cy), c16(dx), c16(dy)};
    view::fill(p, 4, col);
}

// A gfx_line, step for step, but set here and only inside the box: the grid
// is most of a course's pixels, and its lines run on far past the screen.
// From SRAM: a view draws some 800 of them, and flash is 3x slower.
CHGAME_RAMFUNC(isoline) static void line(int x0, int y0, int x1, int y1, uint8_t col) {
    if ((x0 < cl && x1 < cl) || (x0 >= cr && x1 >= cr) || (y0 < ct && y1 < ct) || (y0 >= cb && y1 >= cb)) return;
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy;
    bool in = false;
    for (int n = dx > dy ? dx : dy; n >= 0; n--) {
        if (x0 >= cl && x0 < cr && y0 >= ct && y0 < cb) {
            uint8_t *p = gfx_fb + y0 * GFX_FB_STRIDE + (x0 >> 1);
            *p = (uint8_t)(x0 & 1 ? (*p & 0x0F) | col << 4 : (*p & 0xF0) | col);
            in = true;
        } else if (in) return;                              // out again: it never comes back
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}
static void line16(int32_t ax, int32_t ay, int32_t bx, int32_t by, uint8_t col) {
    line((int)(ax >> 4), (int)(ay >> 4), (int)(bx >> 4), (int)(by >> 4), col);
}

// ------------------------------------------------------------------ the slabs

static const int32_t DEEP = 24;                 // a cliff into the void

// A wall below the edge a-b (tops ha, hb) down by `depth` units.
static void wallFace(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t ha, int32_t hb, int32_t depth, bool voidBelow,
                     uint8_t col) {
    int32_t sxa = SX(ax, ay), sxb = SX(bx, by);
    quad(sxa, SY(ax, ay, ha), sxb, SY(bx, by, hb), sxb, SY(bx, by, hb - depth), sxa, SY(ax, ay, ha - depth), col);
    // over the void, the slab's foot: a dark line where it ends
    if (voidBelow) line16(sxa, SY(ax, ay, ha - depth), sxb, SY(bx, by, hb - depth), NIGHT);
}

// The colours of a top: its own, and its cells' borders a step darker.
struct Paint { uint8_t base, grid; };

static Paint paintOf(uint8_t mat, uint8_t sp, int8_t sx, int8_t sy) {
    switch (mat) {
    case MT_SLICK: return {PLUM, NIGHT};                // no grip
    case MT_STICKY: return {NIGHT, INK};
    case MT_GROOVE: return {SURF_DK, NIGHT};
    case MT_DRIFT: return {SURF_LT, SURF};
    case MT_PISTON: return {GOLD, ORANGE};
    case MT_SPECIAL:
        switch (sp >> 5) {
        case SP_PIPE: return {NIGHT, INK};
        case SP_CATAPULT: return {ORANGE, PLUM};
        case SP_PANEL: return {GOLD, ORANGE};
        default: return {VIOLET, PLUM};
        }
    }
    // slopes facing the light (upper left) lighter, away from it darker
    int t = sx - sy;
    return t < -2 ? Paint{SURF_DK, NIGHT} : t > 2 ? Paint{SURF_LT, SURF} : Paint{SURF, SURF_DK};
}

// An upright box r units each way round (x, y), from h up t: its two near
// faces and its top (pistons, the hammers' heads).
static void box(int32_t x, int32_t y, int32_t h, int32_t r, int32_t t, uint8_t top, uint8_t left, uint8_t right) {
    int32_t x0 = x - r, x1 = x + r, y0 = y - r, y1 = y + r, h1 = h + t;
    wallFace(x1, y0, x1, y1, h1, h1, t, false, right);
    wallFace(x0, y1, x1, y1, h1, h1, t, false, left);
    quad(SX(x0, y0), SY(x0, y0, h1), SX(x1, y0), SY(x1, y0, h1), SX(x1, y1), SY(x1, y1, h1), SX(x0, y1), SY(x0, y1, h1), top);
}

// One cell of a slab's top: cell (i, j) from the slab's far corner (ax, ay),
// a cell's step on screen being (u, uy) along x and (-u, vy) along y.
__attribute__((noinline)) static void cell(int32_t ax, int32_t ay, int32_t i, int32_t j, int32_t u, int32_t uy, int32_t vy,
                                           uint8_t col) {
    int32_t px = ax + (i - j) * u, py = ay + i * uy + j * vy;
    quad(px, py, px + u, py + uy, px, py + uy + vy, px - u, py + vy, col);
}

static void drawPiston(const Game &g, int32_t cx, int32_t cy, int32_t h) {
    // a cell standing up by its piston's lift
    int8_t k = pistonAt(cx * 8, cy * 8);
    int32_t lift = k < 0 ? 0 : PISTON_H[g.piston[k]];
    box(cx * 8 + 4, cy * 8 + 4, h - 8, 4, lift + 8, lift ? GOLD : ORANGE, HOT, ORANGE);
}

__attribute__((noinline)) static void drawSlab(const Game &g, uint8_t i) {
    Slab s;
    slab(g, i, s);
    int32_t X0 = s.x0 * 8, Y0 = s.y0 * 8, X1 = (s.x1 + 1) * 8, Y1 = (s.y1 + 1) * 8;
    int32_t w = s.x1 - s.x0 + 1, d = s.y1 - s.y0 + 1;
    int32_t h00 = s.h0, h10 = s.h0 + s.sx * w, h01 = s.h0 + s.sy * d, h11 = h10 + s.sy * d;
    uint8_t sp = s.mat == MT_SPECIAL ? specialOf(g, i) : 0xFF;
    int32_t lift = s.mat == MT_SPECIAL ? specialLift(g, i, X0, Y0) : 0;     // a panel or the catapult raised
    h00 += lift; h10 += lift; h01 += lift; h11 += lift;
    // the top's corners on screen
    int32_t ax = SX(X0, Y0), bx = SX(X1, Y0), cx = SX(X1, Y1), ex = SX(X0, Y1);
    int32_t ay = SY(X0, Y0, h00), by = SY(X1, Y0, h10), cy = SY(X1, Y1, h11), ey = SY(X0, Y1, h01);
    // cull: across (x - y), then down the screen. Any corner can be the
    // highest (a steep rise toward the viewer) or the lowest; the walls hang
    // below, pistons stand up to 24 above.
    if (bx < 0 || ex > 128 * 16) return;
    int32_t dx = g.wall[0][i], dy = g.wall[1][i];
    int32_t ddx = (dx == 255 ? DEEP : dx * 2) + lift, ddy = (dy == 255 ? DEEP : dy * 2) + lift;   // the walls' depths
    int32_t deepest = ddx > ddy ? ddx : ddy;
    int32_t top = ay < by ? ay : by, bottom = ay < by ? by : ay;
    if (cy < top) top = cy;
    if (ey < top) top = ey;
    if (cy > bottom) bottom = cy;
    if (ey > bottom) bottom = ey;
    if (top - 24 * K > 128 * 16 || bottom + deepest * K < 0) return;
    if (s.mat == MT_PISTON) {
        for (int32_t cy = s.y0; cy <= s.y1; cy++)
            for (int32_t cx = s.x0; cx <= s.x1; cx++) drawPiston(g, cx, cy, s.h0 + s.sx * (cx - s.x0) + s.sy * (cy - s.y0));
        return;
    }
    uint8_t e = g.edge[i];
    if (sp != 0xFF && sp >> 5 == SP_RETRACT) {
        // a retracting segment: its walls reach the lowered plane (none while it is down there)
        if (dx != 255) ddx = h10 - RETRACT_LOW;
        if (dy != 255) ddy = h01 - RETRACT_LOW;
    }
    // the near walls: +x (lower right, in shadow) and +y (lower left, lit)
    if (ddx > 2) wallFace(X1, Y0, X1, Y1, h10, h11, ddx, dx == 255, PLUM);
    if (ddy > 2) wallFace(X0, Y1, X1, Y1, h01, h11, ddy, dy == 255, VIOLET);
    // the top
    Paint p = paintOf(s.mat, sp, s.sx, s.sy);
    int32_t ux = 8 * K, uy = (4 - s.sx) * K, vy = (4 - s.sy) * K;       // a cell's step on screen
    if (s.mat == MT_GOAL) {
        // a chequer, a cell a square
        for (int32_t j = 0; j < d; j++)
            for (int32_t k = 0; k < w; k++) cell(ax, ay, k, j, ux, uy, vy, (k + j + s.x0 + s.y0) & 1 ? WHITE : INK);
    } else {
        quad(ax, ay, bx, by, cx, cy, ex, ey, p.base);
        if (s.mat == MT_GROOVE)
            for (int32_t j = 1; j < d; j += 2)              // along the middle of every other row
                line16(ax - j * ux - 4 * K, ay + j * vy + 2 * K, bx - j * ux - 4 * K, by + j * vy + 2 * K, NIGHT);
    }
#if ART_GLOW
    // lit tiles: a neon colour, then the floor's light tone, then gone
    for (uint8_t rank = lit; rank; rank--) {            // 1 the tile it has just left, the brightest
        const Glow &q = glow[(glowAt - rank) & 7];
        if (q.slab != i) continue;
        static const uint8_t HUE[8] = {0, HOT, ORANGE, GOLD, SURF_LT, SURF_LT, SURF_LT, SURF_LT};
        cell(ax, ay, q.cx - s.x0, q.cy - s.y0, ux, uy, vy, HUE[rank]);
    }
#endif
    // the play grid: every cell's border, a step darker than its top, from
    // corner pixel to corner pixel (so the lines of every slab meet on one
    // lattice; the fills sit on them, FILL_SHIFT)
    for (int32_t k = 0; k <= w; k++) line16(ax + k * ux, ay + k * uy, ex + k * ux, ey + k * uy, p.grid);
    for (int32_t k = 0; k <= d; k++) line16(ax - k * ux, ay + k * vy, bx - k * ux, by + k * vy, p.grid);
    if (sp >> 5 == SP_PIPE && sp != 0xFF) {
        // the pipe's mouth: a dark well with a chrome lip
        int32_t mx = (X0 + X1) / 2, my = (Y0 + Y1) / 2;
        int px = (int)(SX(mx, my) >> 4), py = (int)(SY(mx, my, h00) >> 4);
        gfx_fillEllipse(px, py, 3 * K / 4, 3 * K / 8, CHROME);
        gfx_fillEllipse(px, py, 5 * K / 8, K / 4, INK);
    }
    // the neon rim, round the start and the goal, on the edges over the void
    if (!(e & 16)) return;
    if (e & 1) line16(bx, by, cx, cy, FX_A);
    if (e & 2) line16(ex, ey, cx, cy, FX_A);
    if (e & 4) line16(ax, ay, ex, ey, FX_A);
    if (e & 8) line16(ax, ay, bx, by, FX_A);
}

// ------------------------------------------------------------------ the hazards

static void spot(int32_t x, int32_t y, int32_t h, int &sx, int &sy) {
    sx = (int)(SX(x, y) >> 4);
    sy = (int)(SY(x, y, h) >> 4);
}

// The hazards' sprites are pixel art drawn at Z times their size: 1 in the
// original's framing, 2 in the closer view.

// A hopper: a glossy ball on a spring with a bright eye; the spring
// squashes to charge and to land.
static void drawZig(const Ent &e, uint32_t frame) {
    int32_t x = e.x, y = e.y, up = 0;
    if (e.state == 2) {
        // the hop: 4 up, an eighth of a unit less each tick, over 64 ticks
        x += (e.tx - e.x) * e.t / 64;
        y += (e.ty - e.y) * e.t / 64;
        up = (e.t * 4 - e.t * e.t / 16);
    }
    int sx, sy;
    spot(x, y, e.h, sx, sy);
    gfx_fillEllipse(sx, sy, 3 * Z, Z, INK);
    int foot = sy - (int)(up * K / 16), coil = (e.state == 1 || e.state == 3 ? 2 : 4) * Z;
    for (int k = 0; k < 3; k++)
        line(sx + (k & 1 ? 2 : -2) * Z, foot - k * coil / 3, sx + (k & 1 ? -2 : 2) * Z, foot - (k + 1) * coil / 3, CHROME);
    int32_t r16 = Z * 48 - 8, cy16 = (foot - coil) * 16 - r16;
    sphere::Look l = {sphere::PLAIN, HOT, HOT, 0};
    sphere::draw(sx * 16 + 8, cy16, r16, camRot, l, 0);
    gfx_fillRect(sx - Z / 2, (int)(cy16 >> 4) - Z / 2, Z, Z, e.state == 1 && (frame & 2) ? GOLD : WHITE);
}

static void drawGoo(const Ent &e, uint32_t frame, int sx, int sy) {
    int wob = (int)((frame >> 3) & 1);
    gfx_fillEllipse(sx, sy, (6 + wob) * Z, 3 * Z, VIOLET);
    gfx_fillEllipse(sx, sy, (5 + wob) * Z, 2 * Z, AQUA);
    uint32_t b = (frame >> 2) + e.x;
    gfx_pixel(sx + (-2 + (int)(b % 5)) * Z, sy - Z, WHITE);
    if ((b >> 3) & 1) gfx_pixel(sx + Z, sy - (2 + (int)((frame >> 2) & 1)) * Z, AQUA);
}

static void drawVacuum(const Ent &e, uint32_t frame) {
    // drawn where it swallows: the middle of its three probes, off its anchor
    // (which hangs over the void beside the way)
    int sx, sy;
    spot(e.x + (e.sel < 4 ? 16 : -8), e.y + (e.sel < 4 ? -8 : 16), e.h, sx, sy);
    // a pit with a chrome lip; its mouth opens 1-19, sucks 20-27, closes 28-47
    int open = e.t == 0 ? 0 : e.t < 20 ? e.t / 5 : e.t < 28 ? 4 : (48 - e.t) / 5;
    // (the lip flashes while it sucks)
    gfx_fillEllipse(sx, sy, 5 * Z, 2 * Z + Z / 2, e.t >= 20 && e.t <= 27 && (frame & 2) ? WHITE : CHROME);
    gfx_fillEllipse(sx, sy, 4 * Z, 2 * Z, NIGHT);
    if (open) gfx_fillEllipse(sx, sy, open * Z, (open / 2 + 1) * Z, INK);
}

// A hammer: a hot block dropping onto its spot;
// its shadow grows as it comes down.
static void drawHammer(const Ent &e, uint32_t frame, int sx, int sy) {
    // the head's height by its swing: up (14) at rest, down (0) at 24-31
    static const uint8_t UP[14] = {14, 14, 12, 9, 6, 3, 0, 0, 3, 6, 9, 12, 14, 14};
    int up = e.t ? UP[(e.t >> 2) < 14 ? e.t >> 2 : 13] : 14;
    gfx_fillEllipse(sx, sy, (5 - up / 4) * Z, Z, INK);
    box(e.x, e.y, e.h + up * 2, 4, 6, HOT, PLUM, NIGHT);
    if (!up && (frame & 2)) gfx_hline(sx - 7 * Z, sy, 14 * Z, WHITE);   // the strike
}

static void drawBird(const Ent &e, uint32_t frame, int sx, int sy) {
    if (e.state == 0) return;
    int flap = (int)((frame >> 2) & 1);
    uint8_t c = e.state == 1 || e.state == 4 ? ((frame >> 1) & 1 ? WHITE : VIOLET) : WHITE;
    gfx_fillEllipse(sx, sy, 3 * Z, Z, INK);
    int by = sy - 10 * Z, wy = by + (flap * 3 - 2) * Z;
    for (int k = 0; k < Z; k++) {
        line(sx - 4 * Z, wy + k, sx, by + k, c);
        line(sx + 4 * Z, wy + k, sx, by + k, c);
    }
    gfx_fillRect(sx - Z, by, Z, Z, GOLD);
    gfx_fillRect(sx, by + Z, Z, Z, HOT);
}

static void drawMini(const Ent &e, uint32_t frame, int sx, int sy) {
    if (e.state) return;                            // caught (its pop and +3 SEC show it)
    uint8_t kind = e.prm >> 4;
    if (kind == 0) {
        gfx_fillEllipse(sx, sy - 2 * Z, 2 * Z, 2 * Z, INK);
        gfx_pixel(sx - Z, sy - 3 * Z, VIOLET);
    } else if (kind == 1) {
        gfx_fillEllipse(sx, sy, 3 * Z, Z, AQUA);
    } else {
        gfx_fillEllipse(sx, sy, 2 * Z, Z, HOT);
        gfx_fillEllipse(sx, sy - 2 * Z, 2 * Z, Z, GOLD);
        gfx_pixel(sx, sy - 4 * Z, HOT);
    }
}

static void drawFlag(const Ent &e, uint32_t frame, int sx, int sy) {
    gfx_vline(sx, sy - 16 * Z, 16 * Z, CHROME);
    int wave = (int)((frame >> 3) & 1) * Z;
    for (int k = 0; k < 4; k++) {
        int fx = sx + 1 + k * 2 * Z, w = k == 3 ? wave : 0;
        gfx_fillRect(fx, sy - 16 * Z + w, 2 * Z, 3 * Z, k & 1 ? INK : WHITE);
        gfx_fillRect(fx, sy - 13 * Z + w, 2 * Z, 3 * Z, k & 1 ? WHITE : INK);
    }
}

// The wave (the goo garden): its crest (two, once the first is half way)
// running along +x over its strip, from the same profile that shoves.
static void drawWave(const Game &g) {
    for (uint8_t c = 0; c < (g.wave2 ? 2 : 1); c++) {
        uint8_t ph = c ? (uint8_t)((g.wave + 22) % 46) : g.wave;
        int32_t start = 548 + 4 * (ph < 3 ? 3 : ph);
        uint8_t amp = ph < 16 ? WAVE_AMP[ph] : 0;
        int32_t px = 0, ph0 = 0;
        for (int32_t k = 0; k <= 32; k += 4) {
            uint8_t v = WAVE_CREST[k < 32 ? k : 31];
            int32_t lift = (v == 255 ? 23 : v) - amp;
            if (lift < 0) lift = 0;
            int32_t x = start + k, h = -248 + lift;
            if (x > 728) x = 728;
            if (k && x > 552)
                quad(SX(px, 600), SY(px, 600, ph0), SX(x, 600), SY(x, 600, h), SX(x, 632), SY(x, 632, h), SX(px, 632),
                     SY(px, 632, ph0), lift > 14 ? WHITE : lift > 6 ? AQUA : SURF_LT);
            px = x < 552 ? 552 : x;
            ph0 = h;
        }
    }
}

static void drawCatapult(const Game &g) {
    // the arm at the high wire's catapult: back while idle, sweeping through its poses
    int sx, sy;
    spot(492, 448, -108, sx, sy);
    int ang = g.catapult;
    int ex = sx - (ang / 2 + 2) * Z, ey = sy - (4 + ang / 3) * Z;
    line(sx + 3 * Z, sy, ex, ey, CHROME);
    gfx_fillEllipse(ex, ey, 2 * Z, 2 * Z, ORANGE);
    gfx_fillRect(sx + Z, sy - Z, 4 * Z, 3 * Z, HOT);
}

// ------------------------------------------------------------------ the marbles

static const sphere::Look LOOK[NMARBLES] = {{sphere::MARBLE, AQUA, WHITE, 0}, {sphere::MARBLE, INK, VIOLET, 0}};    // yours, INKY

static void drawMarble(const Game &g, uint8_t who, uint32_t frame) {
    const Marble &m = g.m[who];
    int32_t x = m.x >> 8, y = m.y >> 8, h = m.h >> 8;
    if (who == YOU) h += g.waveOff;
    int sx = (int)(SX(x, y) >> 4), sy = (int)(SY(x, y, h) >> 4);
    if (sx < -10 || sx > 138 || sy < -10 || sy > 150) return;
    const int32_t R16 = RH * K;
    int32_t r16 = R16;
    switch (m.state) {
    case M_SHATTER: case M_SWEEP: {
        // the pieces, then the broom that sweeps them up
        uint8_t t = m.timer;
        int spread = m.state == M_SHATTER ? (t < 12 ? t / 2 : 6) : 6 - t / 10;
        if (spread < 0) spread = 0;
        static const int8_t PX[6] = {-3, 3, -1, 2, -4, 1}, PY[6] = {0, -1, 1, 1, -1, -2};
        for (uint8_t k = 0; k < 6; k++) gfx_pixel(sx + PX[k] * spread / 3, sy + PY[k] - 1, k & 1 ? AQUA : WHITE);
        if (m.state == M_SWEEP && who == YOU) {
            int bx = sx + 10 - (int)((t * 2) % 24);
            line(bx, sy - 12, bx - 3, sy - 1, ORANGE);
            gfx_fillRect(bx - 6, sy - 1, 6, 2, GOLD);
        }
        return;
    }
    case M_EATEN: r16 = R16 * (40 - m.timer) / 40; break;
    case M_SUCKED: r16 = R16 * (96 - m.timer) / 96; break;
    case M_PECKED: if (m.timer & 4) return; break;
    case M_REFORM:
        if (m.timer < 2) return;
        r16 = m.timer < 24 ? R16 * m.timer / 24 : R16;
        if ((m.timer >> 2) & 1) return;
        break;
    case M_PIPE: case M_OFF: case M_GONE: return;
    default: break;
    }
    if (r16 < 8) return;
    // the shadow on the floor under it
    Floor f;
    if (m.state == M_PLAY && floorAt(g, m.x, m.y, f, m.slab) && f.h <= m.h + 512) {
        int32_t up = (m.h - f.h) >> 8;
        int fy = (int)(SY(x, y, f.h >> 8) >> 4);
        if (up < 40) gfx_fillEllipse(sx + 1, fy, (int)(K * 3 / 8 - up / 16), (int)(K / 8), INK);
    }
    uint8_t glow = who == INKY ? ((frame >> 2) & 1 ? HOT : PLUM) : 0;
    sphere::draw(SX(x, y), SY(x, y, h) - RH * K, r16, fix::mul(camRot, m.rot), LOOK[who], glow);
    if (m.daze >= 80 && m.state == M_PLAY) {
        // dizzy: two stars round its head
        int a = (int)(frame & 15);
        static const int8_t CX[16] = {0, 2, 3, 4, 4, 4, 3, 2, 0, -2, -3, -4, -4, -4, -3, -2};
        int hy = sy - (int)(RH * K / 8) - 2;
        gfx_pixel(sx + CX[a], hy + CX[(a + 4) & 15] / 3, GOLD);
        gfx_pixel(sx - CX[a], hy - CX[(a + 4) & 15] / 3, WHITE);
    }
}

// ------------------------------------------------------------------ the view

struct Spr { int16_t key; uint8_t kind, idx; int16_t x, y, h; };
enum { S_MARBLE, S_ENT };

// The star field: a dim far layer and a brighter near one drifting faster
// (parallax, across too in the closer view), a few of its stars twinkling
// and the brightest drawn as small crosses. ART_STARS 0: the old single layer.
#ifndef ART_STARS
#define ART_STARS 1
#endif
static void drawStars(uint32_t frame) {
    gfx_clear(INK);
    uint32_t h = 2166136261u;
#if ART_STARS
    for (int i = 0; i < 40; i++) {
        h = (h ^ (uint32_t)i) * 16777619u;
        bool near = i >= 26;
        int sh = near ? 5 : 7;
        int x = (int)(((h & 255) - (uint32_t)(viewX >> sh)) & 127);
        int y = (int)((((h >> 8) & 255) - (uint32_t)(viewY >> sh)) % 140) - 6;
        uint8_t c = !near ? ((h >> 17) & 1 ? PLUM : NIGHT)
                          : ((frame + i * 23) & 63) < 3 ? WHITE : (h >> 17) & 1 ? VIOLET : CHROME;
        gfx_pixel(x, y, c);
        if (i >= 37) {
            gfx_pixel(x - 1, y, PLUM);
            gfx_pixel(x + 1, y, PLUM);
            gfx_pixel(x, y - 1, PLUM);
            gfx_pixel(x, y + 1, PLUM);
        }
    }
#else
    for (int i = 0; i < 24; i++) {
        h = (h ^ (uint32_t)i) * 16777619u;
        int y = (int)((((h >> 8) & 255) - (uint32_t)(viewY >> 6)) % 140) - 6;
        gfx_pixel((int)(h & 127), y, ((h >> 20) & 7) == 0 ? WHITE : (h >> 17) & 1 ? VIOLET : PLUM);
    }
    (void)frame;
#endif
}

// How far a slab from cell c on, climbing `slope` a cell, stands over the line
// of sight through `at`, along one axis, at its point nearest to it.
__attribute__((noinline)) static int32_t reach(int32_t slope, int32_t c, int32_t at) {
    int32_t d = at - c * 8;
    return d > 0 ? slope * d / 8 : d / 2;
}

// The slabs in front of a sprite at (x, y, h), its box on screen: drawn again inside the box.
static void occlude(const Game &g, const Spr &q, int bx0, int by0, int bx1, int by1) {
    uint8_t cx = (uint8_t)(q.x >> 3), cy = (uint8_t)(q.y >> 3);
    bool clipped = false;
    for (uint8_t i = 0; i < g.nslab; i++) {
        const uint8_t *p = g.L->slab + i * 5;
        uint8_t y0 = p[0] & 127, y1 = (uint8_t)(y0 + (p[3] & 31));
        int16_t x0 = (int16_t)(y0 + (p[1] & 63) - 32), x1 = (int16_t)(x0 + (p[2] & 31));
        // in front: not under it, and nearer on an axis it overlaps
        bool front = (x0 > cx && cy <= y1 && cy >= y0 - 32) || (y0 > cy && cx <= x1 && cx >= x0 - 32);
        if (!front || (x0 <= cx && cx <= x1 && y0 <= cy && cy <= y1)) continue;
        // ... and over its box on screen, and tall enough there to hide it
        int32_t left = SX(x0 * 8, (y1 + 1) * 8) >> 4, right = SX((x1 + 1) * 8, y0 * 8) >> 4;
        if (left > bx1 || right < bx0) continue;
        Slab s;
        slab(g, i, s);
        int32_t hi = s.h0 + (s.sx > 0 ? s.sx * (s.x1 - s.x0 + 1) : 0) + (s.sy > 0 ? s.sy * (s.y1 - s.y0 + 1) : 0);
        if (hi <= q.h + 1) continue;                    // lower than its foot: it cannot hide it
        // ... and risen into the line of sight (which climbs a unit for each
        // unit nearer on both axes): not a ramp the marble rolls onto or
        // beside, nor a lip lower than its middle, which it stands in front
        // of. Behind one that is, every nearer slab goes back over it.
        if (!clipped && s.h0 + reach(s.sx, x0, q.x) + reach(s.sy, y0, q.y) <= q.h + 5) continue;
        if (!clipped) {
            clipped = true;
            gfx_setClip(bx0, by0, bx1 - bx0 + 1, by1 - by0 + 1);
            clipBox();
        }
        drawSlab(g, i);
    }
    if (!clipped) return;
    gfx_resetClip();
    clipBox();
}

void draw(const Game &g, bool pops, uint32_t frame) {
    dbg::profStart();
    // the particles live in the world: they move with the view
    if (pops) {
        pop::scroll((popY - viewY) / 16);
        pop::scrollX((popX - viewX) / 16);
    }
    popY = viewY;
    popX = viewX;
    bool popped = !pops;
#if ART_GLOW
    {
        // the player's marble lights the tile it rolls onto
        uint16_t now = (uint16_t)(frame | 1);
        const Marble &m = g.m[YOU];
        Glow &last = glow[glowAt];
        uint8_t cx = (uint8_t)(m.x >> 11), cy = (uint8_t)(m.y >> 11);
        // ... only near full speed (an axis past GLOW_SPEED of its 256): the trail is a treat
        if (pops && m.state == M_PLAY && m.ground && (m.vx > GLOW_SPEED || m.vy > GLOW_SPEED)) {
            if (cx != last.cx || cy != last.cy) {
                glowAt = (uint8_t)((glowAt + 1) & 7);
                glow[glowAt] = {cx, cy, m.slab, now};
            } else {
                last.at = now;                          // still on it: it stays lit
            }
        }
        for (lit = 0; lit < 7; lit++) {                 // (each older than the one after it)
            uint16_t at = glow[(glowAt - lit - 1) & 7].at;
            if (!at || (uint16_t)(now - at) >= 48) break;
        }
    }
#endif
    drawStars(frame);
    dbg::prof(0);
    for (uint8_t i = 0; i < g.nslab; i++) drawSlab(g, i);
    dbg::prof(1);
    // the sprites, far to near
    Spr sp[NMARBLES + NENTS + 1];
    uint8_t n = 0;
    for (uint8_t w = 0; w < NMARBLES; w++) {
        const Marble &m = g.m[w];
        if (m.state == M_OFF || m.state == M_GONE || m.state == M_PIPE) continue;
        if (w == INKY && !g.inky) continue;
        Spr &q = sp[n++];
        q.kind = S_MARBLE; q.idx = w;
        q.x = (int16_t)(m.x >> 8); q.y = (int16_t)(m.y >> 8); q.h = (int16_t)(m.h >> 8);
    }
    for (uint8_t i = 0; i < g.nents; i++) {
        const Ent &e = g.ents[i];
        Spr &q = sp[n++];
        q.kind = S_ENT; q.idx = i;
        q.x = e.x; q.y = e.y; q.h = e.h;
    }
    for (uint8_t i = 0; i < n; i++) sp[i].key = (int16_t)(sp[i].x + sp[i].y);
    for (uint8_t i = 1; i < n; i++)
        for (uint8_t j = i; j > 0 && sp[j].key < sp[j - 1].key; j--) { Spr t = sp[j]; sp[j] = sp[j - 1]; sp[j - 1] = t; }
    if (g.level == 3) drawCatapult(g);
    if (g.level == 2) drawWave(g);
    for (uint8_t i = 0; i < n; i++) {
        const Spr &q = sp[i];
        int sx = (int)(SX(q.x, q.y) >> 4), sy = (int)(SY(q.x, q.y, q.h) >> 4);
        if (sx < -16 || sx > 144 || sy < -24 || sy > 152) continue;
        if (q.kind == S_MARBLE) drawMarble(g, q.idx, frame);
        else {
            const Ent &e = g.ents[q.idx];
            switch (e.type) {
            case T_ZIG: drawZig(e, frame); break;
            case T_GOO: drawGoo(e, frame, sx, sy); break;
            case T_VACUUM: drawVacuum(e, frame); break;
            case T_HAMMER: drawHammer(e, frame, sx, sy); break;
            case T_BIRD: drawBird(e, frame, sx, sy); break;
            case T_MINI: drawMini(e, frame, sx, sy); break;
            case T_FLAG: drawFlag(e, frame, sx, sy); break;
            }
        }
        if (q.kind == S_MARBLE) {
            int r = (int)(RH * K / 16) + 1;             // the marble's box
            int bx0 = sx - r, by0 = sy - 2 * r, bx1 = sx + r, by1 = sy + 2;
            if (!popped && q.idx == YOU) {
                // the particles at the player's depth: what stands in front hides them too
                popped = true;
                pop::draw();
                int x0, y0, x1, y1;
                if (pop::bounds(x0, y0, x1, y1)) {
                    if (x0 < bx0) bx0 = x0;
                    if (y0 < by0) by0 = y0;
                    if (x1 > bx1) bx1 = x1;
                    if (y1 > by1) by1 = y1;
                }
            }
            occlude(g, q, bx0, by0, bx1, by1);
        }
    }
    if (!popped) pop::draw();
    // a pipe's mouth, while the player rolls near it: a gold arrow bobbing
    // over it, on top of whatever stands in front
    const Marble &me = g.m[YOU];
    const uint8_t *q = g.L->special;
    for (uint8_t k = 0; k < g.L->nspecial; k++, q += 2) {
        if (q[1] >> 5 != SP_PIPE) continue;
        Slab ps;
        slab(g, q[0], ps);
        int32_t mx = (ps.x0 + ps.x1 + 1) * 4, my = (ps.y0 + ps.y1 + 1) * 4, d = (me.x >> 8) - mx, e = (me.y >> 8) - my;
        if ((d < 0 ? -d : d) + (e < 0 ? -e : e) > 64) continue;
        int px, py;
        spot(mx, my, ps.h0, px, py);
        py -= 7 * Z + ((fix::sin16((uint16_t)(frame * 1536)) * 2 * Z) >> 14);
        for (int w = Z + 1; w >= 0; w--) gfx_hline(px - w, py++, 2 * w + 1, GOLD);
    }
    dbg::prof(2);
}

bool screenOf(int32_t x, int32_t y, int32_t h, int &sx, int &sy) {
    spot(x, y, h, sx, sy);
    return sx > -20 && sx < 148 && sy > -20 && sy < 148;
}

}  // namespace iso
