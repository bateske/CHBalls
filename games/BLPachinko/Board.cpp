// BLPachinko: the board in both views (Board.h).
#pragma GCC optimize("Os")
#include "Board.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Stage.h"

namespace board {

using fix::V3;
using namespace pachi;

static const int32_t NAIL_Z = 9;          // how far a nail stands out of the board, mm
static const int32_t DISP_Z = 14;         // the display's face above the board
static const int32_t FRAME = 16;          // the cabinet's frame round the board

void frontCam(view::Cam &c, int16_t cx) {
    c.cx = cx; c.cy = 64;
    V3 centre = {W / 2, H / 2, 0};
    c.top(centre, 17277);                 // 0.2636 px per mm: the board's 440 mm in 116 px
}

void machineCam(view::Cam &c, int32_t fx, int32_t fy, int zoom) {
    // the whole board from a player's stool, then pulled toward the focus
    // (no higher than 300 mm and no closer than zoom 210, the slow motion's: the
    // foot of the cabinet stays in front of the eye)
    if (fy > 300) fy = 300;
    int32_t tx = 200 + (((fx - 200) * zoom) >> 8), ty = 236 + (((fy - 236) * zoom) >> 8);
    int32_t dist = 470 - ((190 * zoom) >> 8);
    uint16_t pitch = (uint16_t)(7600 - ((1000 * zoom) >> 8));
    c.cx = 64; c.cy = 66;
    V3 t = {tx, ty, 0};
    c.orbit(t, 16384, pitch, dist, 112);
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

// A point on a circle round the arc's centre: angle 65536 a turn, 0 = right.
static V3 arcPt(uint16_t a, int32_t r, int32_t z) {
    return V3{ARC_CX + ((fix::cos16(a) * r) >> 14), ARC_CY + ((fix::sin16(a) * r) >> 14), z};
}

// A filled convex face. The cameras stand off the board (machineCam and the
// title's: every corner of the cabinet is 70 mm or more in front of the eye),
// so nothing here needs view::poly's clipping, and a face can have as many
// corners as the whole cabinet.
static const uint8_t ARC_N = 16;
static void face(const view::Cam &c, const V3 *w, uint8_t n, uint8_t col, int dither = -1) {
    int16_t xy[2 * (ARC_N + 3)];
    for (uint8_t i = 0; i < n; i++) {
        int32_t sx, sy, d;
        if (!c.project(w[i], sx, sy, d)) return;
        xy[i * 2] = (int16_t)sx; xy[i * 2 + 1] = (int16_t)sy;
    }
    view::fill(xy, n, col, dither);
}

static void quad(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col,
                 int dither = -1) {
    V3 q[4] = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
    face(c, q, 4, col, dither);
}

static void line(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t z, uint8_t col) {
    view::line(c, V3{x0, y0, z}, V3{x1, y1, z}, col);
}

// The tombstone (straight sides, an arc on top) grown by `grow` mm, filled.
static void tombstone(const view::Cam &c, int32_t grow, uint8_t col) {
    V3 p[ARC_N + 3] = {{-grow, -grow, 0}, {W + grow, -grow, 0}};
    for (uint8_t i = 0; i <= ARC_N; i++) p[2 + i] = arcPt((uint16_t)(i * 32768 / ARC_N), ARC_R + grow, 0);
    face(c, p, ARC_N + 3, col);
}

// ------------------------------------------------------------------ the surroundings

// The floor grid fades out toward the edges and the wall (hy: the horizon):
// the kit's stage::fadeGrid pixel for pixel, eight pixels at a time. Its
// level is one for a whole word, and its pattern repeats every four pixels.
// (CHBALLS_GRID_FADE is 0 here, so the kit's own does nothing.)
static void fadeGrid(int hy) {
    static const uint32_t DROP[3] = {0xFFF0FFF0, 0xFF00FF00, 0xF000F000};    // more of the line goes further out
    uint32_t *row = (uint32_t *)(gfx_fb + hy * GFX_FB_STRIDE);
    for (int y = hy; y < 128; y++, row += GFX_FB_STRIDE / 4) {
        uint32_t bg = y < hy + 8 ? NIGHT * 0x11111111u : y >= hy + 32 ? INK : (y & 1) ? NIGHT * 0x10101010u : NIGHT * 0x01010101u;
        uint8_t turn = (uint8_t)((3 * y & 3) * 4), far = (uint8_t)((y - hy) / 8);
        for (uint8_t w = 0; w < 16; w++) {
            if (w == 3 && far >= 3) w = 13;                      // the solid centre
            uint32_t v = row[w] ^ (PLUM * 0x11111111u);
            uint32_t plum = ~(((v & 0x77777777) + 0x77777777) | v) & 0x88888888;
            if (!plum) continue;
            uint8_t level = w < 8 ? w : (uint8_t)(15 - w);
            uint32_t drop = DROP[level < far ? level : far];
            drop = (drop >> turn | drop << (16 - turn)) & ((plum >> 3) * 15);
            row[w] = (row[w] & ~drop) | (bg & drop);
        }
    }
}

static void hall(const view::Cam &c, uint32_t frame) {
    if (c.ortho) {
        gfx_clear(INK);
        for (int y = 2; y < 128; y += 6) gfx_hline(108, y, 20, NIGHT);
        return;
    }
    // the cabinet's body beyond the board: night with a neon grid, the top glowing
    int floor = stage::backdrop(c, frame);
    for (int32_t k = 0; k <= 8; k++) {
        line(c, -260 + k * 115, -140, -260 + k * 115, 720, -60, PLUM);
    }
    for (int32_t k = 0; k <= 8; k++) {
        line(c, -260, -140 + k * 110, 660, -140 + k * 110, -60, PLUM);
    }
    (void)frame;
    fadeGrid(floor);
    stage::walls(c, frame, floor);
}

static void cabinet(const view::Cam &c, uint32_t frame) {
    tombstone(c, FRAME, NIGHT);
    tombstone(c, FRAME - 5, PLUM);
    tombstone(c, 4, CHROME);
    tombstone(c, 0, SURF);
    // a faint sunburst on the board behind the nails
    {
        for (uint8_t i = 1; i < 8; i += 2) {
            V3 a = arcPt((uint16_t)(i * 4096), ARC_R - 4, 0), b = arcPt((uint16_t)((i + 1) * 4096), ARC_R - 4, 0);
            V3 q[3] = {{200, 300, 0}, a, b};
            face(c, q, 3, SURF_DK);
        }
    }
    // the neon rim round the board
    const uint8_t N = 16;
    V3 prev = arcPt(0, ARC_R + 3, 0);
    for (uint8_t i = 1; i <= N; i++) {
        V3 p = arcPt((uint16_t)(i * 32768 / N), ARC_R + 3, 0);
        view::line(c, prev, p, FX_A);
        prev = p;
    }
    line(c, -3, -3, -3, ARC_CY, 0, FX_A);
    line(c, W + 3, -3, W + 3, ARC_CY, 0, FX_A);
    line(c, -3, -3, W + 3, -3, 0, VIOLET);
    // lamps round the frame, chasing
    for (uint8_t i = 0; i <= 12; i++) {
        int px, py;
        V3 p = arcPt((uint16_t)(i * 32768 / 12), ARC_R + 10, 0);
        if (screenOf(c, p.x, p.y, 0, px, py)) {
            bool lit = ((i + (frame >> 3)) % 3) == 0;
            gfx_fillRect(px - 1, py - 1, 3, 3, INK);
            gfx_hline(px - 1, py - 1, 3, CHROME);
            gfx_pixel(px, py, lit ? FX_B : GOLD);
            if (lit && !c.ortho) gfx_pixel(px, py - 2, PEACH);
        }
    }
}

static void walls(const view::Cam &c) {
    // the launch rail (chrome), the funnel to the out hole
    for (uint8_t w = 0; w < 4; w++) line(c, WALLS[w].x0, WALLS[w].y0, WALLS[w].x1, WALLS[w].y1, 0, CHROME);
    line(c, WALLS[4].x0, WALLS[4].y0, WALLS[4].x1, WALLS[4].y1, 0, CHROME);
    V3 f1[4] = {{LANE, 0, 0}, {LANE, 46, 0}, {178, 10, 0}, {178, 0, 0}};
    V3 f2[4] = {{222, 0, 0}, {222, 10, 0}, {W, 46, 0}, {W, 0, 0}};
    face(c, f1, 4, PLUM);
    face(c, f2, 4, PLUM);
    line(c, LANE, 46, 178, 10, 0, VIOLET);
    line(c, W, 46, 222, 10, 0, VIOLET);
    for(uint8_t w=0;w<machine.walls;w++) { const Seg &s=machine.extraWalls[w]; line(c,s.x0,s.y0,s.x1,s.y1,0,CHROME); }
    // the out hole
    quad(c, 178, 0, 222, 10, 0, INK);
}

// ------------------------------------------------------------------ the display

void symbol(int cx, int cy, uint8_t sym, bool big, uint8_t colour) {
    char s[2] = {(char)('0' + sym), 0};
    if (big) text35x2(cx - 3, cy - 5, s, colour);
    else text35(cx - 1, cy - 2, s, colour);
}

static uint8_t symColour(uint8_t sym, bool strobe) {
    if (strobe) return FX_A;
    return sym == 7 ? HOT : (sym & 1) ? AQUA : GOLD;
}

static void display(const view::Cam &c, const Game &g, const Show &s) {
    int32_t z = c.ortho ? 0 : DISP_Z;
    if (!c.ortho) {
        // the box's front wall (faces the player, who looks up the board)
        V3 q[4] = {{DISP_X0, DISP_Y0, 0}, {DISP_X1, DISP_Y0, 0}, {DISP_X1, DISP_Y0, z}, {DISP_X0, DISP_Y0, z}};
        face(c, q, 4, PLUM);
    }
    V3 front[5] = {{DISP_X0, DISP_Y0, z}, {DISP_X1, DISP_Y0, z}, {DISP_X1, DISP_Y1, z}, {200, DISP_PEAK, z},
                  {DISP_X0, DISP_Y1, z}};
    face(c, front, 5, VIOLET);
    quad(c, DISP_X0, DISP_Y0, DISP_X1, DISP_Y0 + 5, z, PLUM);
    for (uint8_t i = 0; i < 5; i++) view::line(c, front[i], front[(i + 1) % 5], FX_A);
    // Cast light down from the active display into a separate lacquered plinth.
    if (!c.ortho) {
        V3 light[4] = {{DISP_X0 - 12, DISP_Y0 - 35, 0}, {DISP_X1 + 12, DISP_Y0 - 35, 0},
                      {DISP_X1, DISP_Y0, 0}, {DISP_X0, DISP_Y0, 0}};
        face(c, light, 4, s.strobe ? FX_B : VIOLET, 0);
    }
    // the screen
    const int32_t SX0 = DISP_X0 + 9, SX1 = DISP_X1 - 9, SY0 = DISP_Y0 + 7, SY1 = DISP_Y1 - 4;
    quad(c, SX0, SY0, SX1, SY1, z, INK);
    // A glass highlight at the screen's top, clear of the moving reel digits.
    line(c, SX0 + 4, SY1 - 2, SX1 - 4, SY1 - 2, z, PLUM);
    // hold lamps under the screen
    for (uint8_t i = 0; i < MAX_HOLD; i++) {
        int px, py;
        if (screenOf(c, 176 + i * 16, DISP_Y0 + 3, z, px, py)) {
            uint8_t col = i < g.hold ? GOLD : NIGHT;
            gfx_fillRect(px - 1, py - 1, 2, 2, col);
        }
    }
    // the screen's box on screen, then the three reels in it
    int x0 = 999, y0 = 999, x1 = -999, y1 = -999;
    const int32_t cs[4][2] = {{SX0, SY0}, {SX1, SY0}, {SX1, SY1}, {SX0, SY1}};
    for (uint8_t i = 0; i < 4; i++) {
        int px, py;
        if (!screenOf(c, cs[i][0], cs[i][1], z, px, py)) return;
        if (px < x0) x0 = px;
        if (px > x1) x1 = px;
        if (py < y0) y0 = py;
        if (py > y1) y1 = py;
    }
    // inset (the 3D face is a trapezoid: keep inside its narrow end)
    if (!c.ortho) { x0 += 3; x1 -= 3; }
    int w = x1 - x0, h = y1 - y0;
    if (w < 9 || h < 5) return;
    bool big = h >= 12 && w >= 24;
    int symH = big ? 12 : 7;
    int cw = w / 3;
    bool reach = g.reelState == R_SPIN && g.reach && g.reelT > 64;
    for (uint8_t r = 0; r < 3; r++) {
        int rx = x0 + r * cw;
        if (r) gfx_vline(rx, y0 + 2, h - 3, PLUM);
        int ccx = rx + cw / 2, ccy = y0 + h / 2;
        gfx_setClip(rx + 1, y0 + 1, cw - 1, h - 1);
        uint16_t pos = g.reelPos[r];
        uint8_t idx = (uint8_t)(pos / 16), frac = (uint8_t)(pos % 16);
        int off = frac * symH / 16;
        uint8_t a = (uint8_t)(idx + 1), b = (uint8_t)((idx + 1) % 9 + 1);
        bool spinning = g.reelState == R_SPIN && ((r == 0 && g.reelT < 40) || (r == 2 && g.reelT < 64) ||
                                                  (r == 1 && g.reelT < (g.reach ? 254 : 86)));
        bool hot = s.strobe || (g.reelState == R_SHOW && g.target[0] == g.target[1] && g.target[1] == g.target[2]);
        symbol(ccx, ccy + off, a, big, spinning && !(r == 1 && reach) ? CHROME : symColour(a, hot));
        symbol(ccx, ccy + off - symH, b, big, spinning ? CHROME : symColour(b, hot));
        gfx_resetClip();
        if (r == 1 && reach && ((s.frame >> 2) & 1)) gfx_rect(rx, y0, cw + 1, h + 1, FX_A);
    }
}

// ------------------------------------------------------------------ pockets, tulip, gate

static void pockets(const view::Cam &c, const Game &g, const Show &s) {
    for (uint8_t k = 0; k < NPOCKETS; k++) {
        const Pocket &p = machine.pockets[k];
        int32_t hw = k == P_TULIP ? p.hwOpen : pocketHw(g, k);
        int32_t half = hw + BR;
        if (k == P_GATE) {
            // a little turnstile that spins as balls pass
            int px, py;
            if (screenOf(c, p.x, p.y, 0, px, py)) {
                uint8_t ph = (uint8_t)((s.frame >> 2) & 3);
                uint8_t col = g.wingsT ? FX_B : GOLD;
                if (ph & 1) { gfx_hline(px - 2, py, 5, col); gfx_vline(px, py - 2, 5, col); }
                else { gfx_pixel(px - 1, py - 1, col); gfx_pixel(px + 1, py + 1, col); gfx_pixel(px + 1, py - 1, col);
                       gfx_pixel(px - 1, py + 1, col); gfx_pixel(px, py, WHITE); }
            }
            continue;
        }
        if (k == P_TULIP) {
            // the attacker's body, the two petals open or shut
            quad(c, p.x - half, p.y - 8, p.x + half, p.y + 1, 0, s.tulip ? HOT : PLUM);
            int32_t o = s.tulip * 4;                 // 0..32 mm the petals lean out
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                V3 q[4] = {{p.x + sgn * 4, p.y + 1, 0}, {p.x + sgn * (half - 2), p.y + 1, 0},
                           {p.x + sgn * (half + o - 8), p.y + 14 + s.tulip, 0}, {p.x + sgn * (8 + o), p.y + 16, 0}};
                face(c, q, 4, s.tulip ? FX_A : HOT);
            }
            if (!s.tulip) {
                line(c, lidX0(), tulY() + 6, lidX1(), tulY() + 20, 0, PEACH);
            }
            continue;
        }
        uint8_t col = k == P_START ? GOLD : k <= 2 ? AQUA : ORANGE;
        quad(c, p.x - half, p.y - 7, p.x + half, p.y + 1, 0, col);
        quad(c, p.x - hw - 1, p.y - 5, p.x + hw + 1, p.y + 1, 0, INK);
        if (k == P_START) {
            // the wings: lines from the posts leaning out when open
            int32_t o = s.wings * 2;
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                int32_t px = p.x + sgn * (hw + BR + PR);
                line(c, px, p.y + 3, px + sgn * (4 + o), p.y + 12 + s.wings, 0, s.wings ? FX_B : GOLD);
            }
        }
    }
}

// ------------------------------------------------------------------ nails and balls

static void nails(const view::Cam &c, const Game &g) {
    if (c.ortho) {
        for (uint8_t i = 0; i < npins; i++) {
            int px, py;
            if (screenOf(c, pinX[i], pinY[i], 0, px, py)) gfx_pixel(px, py, CHROME);
        }
    } else {
        // view::Cam::project for a camera that looks straight up the board
        // (yaw 16384, as machineCam's): a nail's height and depth on screen
        // follow from its y alone, and the nails come sorted by y.
        int32_t lastY = -1, bz = 0, tz = 0;
        int by = 0, ty = 0;
        for (uint8_t i = 0; i < npins; i++) {
            if (pinY[i] != lastY) {
                lastY = pinY[i];
                const int16_t *v = c.rot.m[1], *f = c.rot.m[2];
                int32_t dy = lastY - c.eye.y;
                bz = (f[1] * dy - f[2] * c.eye.z) >> 14;
                tz = (f[1] * dy + f[2] * (NAIL_Z - c.eye.z)) >> 14;
                by = (int)((c.cy * 16 + ((v[1] * dy - v[2] * c.eye.z) >> 14) * c.focal * 16 / bz) >> 4);
                ty = (int)((c.cy * 16 + ((v[1] * dy + v[2] * (NAIL_Z - c.eye.z)) >> 14) * c.focal * 16 / tz) >> 4);
            }
            int32_t dx = (pinX[i] - c.eye.x) * c.focal * 16;
            int bx = (int)((c.cx * 16 + dx / bz) >> 4), tx = (int)((c.cx * 16 + dx / tz) >> 4);
            if (tx < -2 || tx > 130 || ty < -2 || ty > 130) continue;
            // The tiny nail has a contact shadow and a cool shaft below its glint.
            gfx_pixel(bx + 1, by + 1, SURF_DK);
            if (by != ty || bx != tx) gfx_line(bx, by, tx, ty, CHROME);
            gfx_pixel(tx, ty, WHITE);
        }
    }
    // the pocket posts
    for (uint8_t k = 0; k < NPOCKETS; k++) {
        const Pocket &p = machine.pockets[k];
        int32_t hw = k == P_TULIP ? p.hwOpen : pocketHw(g, k);
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            int px, py;
            if (screenOf(c, p.x + sgn * (hw + BR + PR), p.y + 3, c.ortho ? 0 : NAIL_Z, px, py)) gfx_pixel(px, py, WHITE);
        }
    }
}

static const fix::M3 IDENT = {{{16384, 0, 0}, {0, 16384, 0}, {0, 0, 16384}}};

static void balls(const view::Cam &c, const Game &g) {
    uint8_t ord[MAX_BALLS], n = 0;
    for (uint8_t i = 0; i < MAX_BALLS; i++) {
        if (!(g.balls[i].flags & LIVE)) continue;
        uint8_t j = n++;
        // far (high y) first
        while (j > 0 && g.balls[ord[j - 1]].y < g.balls[i].y) { ord[j] = ord[j - 1]; j--; }
        ord[j] = i;
    }
    static const sphere::Look LOOK = {sphere::PLAIN, CHROME, 0, 0};
    for (uint8_t k = 0; k < n; k++) {
        const Ball &b = g.balls[ord[k]];
        view::ball(c, b.x / 256, b.y / 256, 0, BR, IDENT, LOOK, c.ortho ? 0xFF : SURF_DK);
    }
}

// The launcher at the foot of the lane and where the power will drop the ball.
static void launcher(const view::Cam &c, const Show &s) {
    quad(c, 2, 0, LANE - 2, 6 - s.spring / 2, 0, HOT);
    // the drop mark on the rim, over where the knob brings the balls down
    // (gold: the start pocket's side, hot: the tulip's)
    int32_t x = dropX(s.power), dx = x - ARC_CX, r = ARC_R + 9;
    int32_t y = ARC_CY + (int32_t)fix::isqrt((uint32_t)(r * r - dx * dx));
    int px, py;
    if (screenOf(c, x, y, 0, px, py)) {
        uint8_t col = s.power <= machine.leftMax ? GOLD : s.power >= machine.rightMin ? HOT : WHITE;
        gfx_fillRect(px - 1, py - 1, 3, 3, (s.frame >> 3) & 1 ? col : WHITE);
    }
}

void draw(const view::Cam &c, const Game &g, const Show &s) {
    dbg::profStart();
    hall(c, s.frame);
    cabinet(c, s.frame);
    dbg::prof(0);
    walls(c);
    pockets(c, g, s);
    display(c, g, s);
    launcher(c, s);
    dbg::prof(1);
    nails(c, g);
    dbg::prof(2);
    balls(c, g);
    dbg::prof(3);
}

}  // namespace board
