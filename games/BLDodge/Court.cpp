// BLDodge: the side-on court and the cinematic orbit (Court.h).
#pragma GCC optimize("Os")
#include "Court.h"
#include <CHGame.h>
#include "Bodies.h"
#include "src/kit/Neon.h"
#include "config.h"

namespace court {

using fix::V3;
using namespace dodge;

// The framing (config.h BLDG_CLOSE_CAM): focal length, screen centre row,
// how near the ends the camera slides, and the ball's drawn size against
// the world's (the bodies are drawn 1:1 whatever the zoom; so is the ball).
// Close: 1.26x the first framing, a little more side on (24 degrees down,
// was 28.6): the top outfielders' heads just under the HUD, the bottom
// ones' feet on the screen's last row (tools: solved, not eyeballed).
#if BLDG_CLOSE_CAM
static const int32_t FOCAL = 270, CY = 60, PITCH = 4400, ENDS = 950, BALL_Q8 = 203;
#else
static const int32_t FOCAL = 215, CY = 74, PITCH = 5200, ENDS = 1150, BALL_Q8 = 256;
#endif

// 0..256 -> 0..256, easing in and out
static int32_t smooth(int32_t t) { return t * t * (768 - 2 * t) >> 16; }

void actionCam(view::Cam &c, int32_t fx, int32_t fy, uint8_t age, int8_t dir, int32_t ox, int32_t oy) {
    c.cx = 64; c.cy = CY;
    fx = fix::clamp(fx, ENDS, W - ENDS);
    // how far in on the moment: in over 24 frames, held for the turn, whipped out
    int32_t push = !age ? 0 : age < 24 ? age * 256 / 24 : age < ORBIT_SLOW ? 256
                 : (ORBIT_T - age) * 256 / (ORBIT_T - ORBIT_SLOW);
    push = smooth(push);
    // the turn: once round, slowly, starting and ending side on
    int32_t turn = !age || age >= ORBIT_SLOW ? 0 : smooth(age * 256 / ORBIT_SLOW) << 8;
    c.orbit(V3{fx + (ox - fx) * push / 256, fy + (oy - fy) * push / 256, 350}, (uint16_t)(16384 - dir * turn),
            PITCH - push * 1300 / 256, 7000 - push * 3300 / 256, FOCAL);
}

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    if (!c.project(V3{x, y, z}, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

static void quad(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t col, int dither = -1) {
    V3 q[4] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}};
    view::poly(c, q, 4, col, dither);
}

static void wline(const view::Cam &c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t col) {
    view::line(c, V3{x0, y0, 0}, V3{x1, y1, 0}, col);
}

// The court's four sides, each `out` mm outside it.
static void box(const view::Cam &c, int32_t out, uint8_t col) {
    wline(c, 0, H + out, W, H + out, col);
    wline(c, 0, -out, W, -out, col);
    wline(c, -out, 0, -out, H, col);
    wline(c, W + out, 0, W + out, H, col);
}

// ------------------------------------------------------------------ the gym

void gym(const view::Cam &c, uint8_t mid) {
    // where the wall was: a dithered glow rising off the floor's far edge into
    // the dark (taken along the camera's heading, so it follows the orbit)
    const int32_t X0 = -GYM, X1 = W + GYM, Y1 = H + GYM;
    gfx_clear(INK);
    // where the camera's heading leaves the floor
    int32_t dx = c.rot.m[2][0], dy = c.rot.m[2][1], t = 30000;
    if (dx > 0) t = fix::clamp((X1 - c.target.x) * 16384 / dx, 0, t);
    if (dx < 0) t = fix::clamp((X0 - c.target.x) * 16384 / dx, 0, t);
    if (dy > 0) t = fix::clamp((Y1 - c.target.y) * 16384 / dy, 0, t);
    if (dy < 0) t = fix::clamp((-GYM - c.target.y) * 16384 / dy, 0, t);
    int hx, hy;
    if (screenOf(c, c.target.x + dx * t / 16384, c.target.y + dy * t / 16384, 0, hx, hy)) {
        static const int8_t TOP[3] = {21, 12, 5};
        static const uint8_t BAND[4] = {INK, SURF_DK, NIGHT, SURF};
        for (uint8_t k = 0; k < 3; k++) gfx_fillRect(0, hy - TOP[k], 128, TOP[k], BAND[k + 1]);
        for (uint8_t k = 0; k < 3; k++) dither(0, hy - TOP[k], 128, 3, BAND[k], 0);
    }
    // the floor round the court: the outfield, a quiet grid on ink
    quad(c, X0, -GYM, X1, Y1, INK);
    for (int32_t k = X0; k <= X1; k += 800) wline(c, k, -GYM, k, Y1, SURF_DK);
    for (int32_t k = -GYM + 450; k <= Y1; k += 800) wline(c, X0, k, X1, k, SURF_DK);
    wline(c, X0, Y1, X1, Y1, FX_A);
    box(c, LINE, SURF);         // the outfielders' lines, in a quiet purple
    // the court: boards in two tones, the lines, the neon centre line
    quad(c, 0, 0, W, H, SURF);
    for (int32_t k = 0; k < W; k += 800) quad(c, k, 0, k + 400, H, SURF_DK, 0);
    int32_t px0 = MID + 700, py0 = H / 2;
    for (uint16_t a = 4096; a != 0; a += 4096) {
        int32_t x1 = MID + ((fix::cos16(a) * 700) >> 14), y1 = H / 2 + ((fix::sin16(a) * 700) >> 14);
        wline(c, px0, py0, x1, y1, SURF_LT);
        px0 = x1; py0 = y1;
    }
    wline(c, px0, py0, MID + 700, H / 2, SURF_LT);
    box(c, 0, CHROME);
    // the centre line: a solid strip (never under a pixel wide), in the colour of
    // the team with the ball
    quad(c, MID - 45, 0, MID + 45, H, mid);
    wline(c, MID, 0, MID, H, mid);
}

// ------------------------------------------------------------------ the people

const uint8_t WHITE_ALL[16] = {WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE,
                                      WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE};
static const uint8_t GHOST[16] = {CHROME, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE,
                                  WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE};

// The pose for what actor i is doing, and the sprite flips (a tumble).
static uint8_t poseOf(const Game &g, uint8_t i, uint32_t frame, uint8_t &flip) {
    const Actor &m = g.a[i];
    flip = m.face < 0 ? SPR_FLIP_H : 0;
    uint8_t run = ((frame >> 2) + i) & 1 ? bodies::RUN1 : bodies::RUN2;
    switch (m.act) {
    case RUN: return run;
    case JUMP: return bodies::JUMP;
    case THROW: return m.t < RELEASE - 1 ? bodies::WIND : bodies::THROW;
    case PASS: return m.t < 4 ? bodies::WIND : bodies::THROW;
    case CATCH: case CAUGHT: return bodies::CATCH;
    case DUCK: case LAND: return bodies::DUCK;
    case HURT: return bodies::HURT;
    case FLY: case DOWN: return bodies::HURT;     // turned (drawActor)
    case CHEER: return ((frame >> 3) + i) & 1 ? bodies::CHEER : bodies::STAND;
    default: break;
    }
    return m.vx || m.vy ? (((frame >> 3) + i) & 1 ? bodies::RUN1 : bodies::RUN2) : bodies::STAND;
}

bool feet(const view::Cam &c, const Actor &m, int32_t z, int &px, int &py) {
    return screenOf(c, ax(m), ay(m), z, px, py);
}

// The ball at a screen point (1/16 px) and depth.
static void drawBall(const view::Cam &c, const Show &s, int32_t sx, int32_t sy, int32_t d, uint8_t glow) {
    sphere::Look l = {sphere::SOCCER, HOT, 0, 0};
    // drawn no bigger than beside the 1:1 bodies, however near the lens
    sphere::draw(sx, sy, fix::clamp(c.size16(BR, d) * BALL_Q8 / 256, 32, 80), c.ballMatrix(s.spin), l, glow);
}

static void drawActor(const view::Cam &c, const Game &g, const Show &s, uint8_t i, uint32_t frame) {
    const Actor &m = g.a[i];
    int fx, fy;
    if (m.act == KO && m.t > 100) return;
    if (!feet(c, m, m.act == KO ? m.t * 12 : az(m), fx, fy)) return;
    // a teammate or opponent just off the screen: a team-coloured tick at the edge
    if (inner(i) && m.hp && (fx < 2 || fx > 125)) {
        gfx_fillRect(fx < 2 ? 1 : 125, (int)fix::clamp(fy - 12, 16, 120), 2, 4, i < 6 ? AQUA : GOLD);
        return;
    }
    uint8_t flip, pose = poseOf(g, i, frame, flip);
    const uint8_t *rm = s.flash[i] && ((frame >> 1) & 1) ? WHITE_ALL : s.remap[i];
    int lift = m.act == CHEER && pose == bodies::CHEER ? 3 : 0;
    if (m.act == KO) {
        // the knocked-out player's ghost floats away, blinking out
        if (m.t > 70 && (frame & 2)) return;
        rm = GHOST;
        pose = bodies::CHEER;
        flip = 0;
    } else if (powerShot(g, i) && (frame & 2)) {
        // in the power window: the jersey burns gold (press now for the special)
        static uint8_t hot[16];
        for (uint8_t k = 0; k < 16; k++) hot[k] = rm[k];
        hot[HOT] = GOLD; hot[PLUM] = ORANGE;
        rm = hot;
    }
    if (m.act == FLY || m.act == DOWN) {
        // blasted: the body spins head over heels about its middle as it flies,
        // then lies flat out, head away from the thrower
        // (the art faces right and spriteRot cannot mirror it: flat out is a quarter
        // turn back, head left and face up, whichever way it flew)
        uint8_t spin = (uint8_t)(m.t * 13), turn = m.act == DOWN ? 192 : m.face > 0 ? (uint8_t)-spin : spin;
        spriteRot(bodies::POSE[bodies::HURT], bodies::W / 2, bodies::H / 2, fx,
                  fy - (m.act == DOWN ? bodies::W / 2 : bodies::H / 2), turn, 256, rm);
    } else sprite4(bodies::POSE[pose], fx - bodies::W / 2, fy - bodies::H + 1 - lift, rm, 256, flip);
    int top = fy - bodies::H - lift;
    if (m.act == KO) {
        gfx_ellipse(fx, top - 1, 4, 1, GOLD);            // the halo
        return;
    }
    if (g.b.state == HELD && g.b.holder == (int8_t)i && m.act < FLY) {
        int32_t sx, sy, d;
        c.project(V3{ax(m), ay(m), az(m)}, sx, sy, d);
        int hx = fx + bodies::HAND[pose][0] * (m.face < 0 ? -1 : 1), hy = fy + bodies::HAND[pose][1] - lift;
        drawBall(c, s, hx * 16 + 8, hy * 16 + 8, d, 0);
    }
    if ((int8_t)i == s.sel && m.act < FLY) {
        uint8_t col = (frame >> 3) & 1 ? WHITE : AQUA;
        gfx_hline(fx - 2, top - 4, 5, col);
        gfx_hline(fx - 1, top - 3, 3, col);
        gfx_pixel(fx, top - 2, col);
    } else if (i == LEADER && s.leaderMark && m.act < FLY) {
        gfx_pixel(fx - 2, top - 2, s.leaderMark);
        gfx_pixel(fx, top - 3, s.leaderMark);
        gfx_pixel(fx + 2, top - 2, s.leaderMark);
        gfx_hline(fx - 2, top - 1, 5, s.leaderMark);
    }
}

// The catch cue: a ring closing on your player as their throw comes in,
// gold while a press of B now catches it, hot when you are looking away.
static void catchCue(const view::Cam &c, const Game &g, uint8_t i, uint32_t frame) {
    const Actor &m = g.a[i];
    int32_t tta = threat(g, i);
    if (tta < 0 || tta > 36 || m.act >= FLY) return;
    int fx, fy;
    if (!feet(c, m, 0, fx, fy)) return;
    bool look = facing(g, i), now = look && tta < catchWindow(g, 0);
    int r = 6 + (int)tta / 3;
    gfx_ellipse(fx, fy, r, r / 3 + 1, !look ? HOT : now ? ((frame >> 1) & 1 ? GOLD : WHITE) : CHROME);
}

static void reticle(const view::Cam &c, const Game &g, const Show &s, uint32_t frame) {
    if (s.aimAt < 0) return;
    const Actor &t = g.a[s.aimAt];
    int fx, fy;
    if (!feet(c, t, 0, fx, fy)) return;
    int r = 7 + ((frame >> 3) & 1);
    gfx_ellipse(fx, fy, r, 3, FX_A);
    gfx_vline(fx, fy - bodies::H - 6, 3, FX_A);
}

void draw(const view::Cam &c, const Game &g, const Show &s, uint32_t frame) {
    // the centre line's colour: the holder's team, or the thrower's while it flies;
    // the quiet neon while it is loose
    const Ball &held = g.b;
    gym(c, held.state == LOOSE ? FX_A : s.remap[(held.state == HELD ? held.holder : held.from) < 6 ? 0 : 6][HOT]);
    // shadows first: bodies and the ball on the floor
    for (uint8_t i = 0; i < N; i++) {
        const Actor &m = g.a[i];
        int x, y;
        if (m.act == KO || !feet(c, m, 0, x, y)) continue;
        sphere::shadow(x, y, m.act >= FLY ? 9 : 6, 2, SURF_DK, (uint8_t)(x ^ y));
    }
    const Ball &B = g.b;
    if (B.state != HELD) {
        int x, y;
        if (screenOf(c, B.x >> 4, B.y >> 4, 0, x, y)) {
            int r = 4 - (int)((B.z >> 4) / 600);
            sphere::shadow(x, y, r < 1 ? 1 : r, 1, SURF_DK, (uint8_t)(x ^ y));
        }
    }
    if (s.sel >= 0 && s.sel < 3) catchCue(c, g, (uint8_t)s.sel, frame);
    reticle(c, g, s, frame);
    // everyone by their distance from the camera (far first; right the whole
    // way round the bullet time), the ball among them
    uint8_t order[N + 1];
    int16_t key[N + 1];
    uint8_t n = 0;
    for (uint8_t i = 0; i <= N; i++) {
        if (i == N && B.state == HELD) continue;
        int32_t sx, sy, d = 0;
        c.project(i < N ? V3{ax(g.a[i]), ay(g.a[i]), 0} : V3{B.x >> 4, (B.y >> 4) - 40, 0}, sx, sy, d);
        uint8_t j = n++;
        while (j > 0 && key[j - 1] < (int16_t)(d >> 1)) { key[j] = key[j - 1]; order[j] = order[j - 1]; j--; }
        key[j] = (int16_t)(d >> 1);
        order[j] = i;
    }
    for (uint8_t k = 0; k < n; k++) {
        uint8_t i = order[k];
        if (i < N) { drawActor(c, g, s, i, frame); continue; }
        uint8_t glow = B.state == FLIGHT && B.shot >= S_BLAST ? FX_A : 0;
        if (B.shot == S_BURST && B.state == FLIGHT && B.t >= 14 && B.t < 26 && (frame & 2)) glow = WHITE;
        int32_t sx, sy, d;
        if (c.project(V3{B.x >> 4, B.y >> 4, (B.z >> 4) + BR}, sx, sy, d)) drawBall(c, s, sx, sy, d, glow);
    }
}

}  // namespace court
