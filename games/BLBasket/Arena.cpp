// BLBasket's presentation: the arena, the screens, the controls and the
// announcer. The rules are in Jam.cpp; this file only reads them.
#pragma GCC optimize("Os")
#include "Arena.h"
#include "Jam.h"
#include "Logo.h"
#include <CHGame.h>
#include "src/sports/Art.h"
#include "src/sports/Fx.h"
#include "src/sports/Sounds.h"
#include "src/kit/Neon.h"
#include "src/kit/View.h"
#include "src/kit/Hud.h"
#include "src/kit/Rivals.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"
#include "src/kit/Stroke.h"

namespace arena {
using namespace jam;
enum Screen : uint8_t { TITLE, MENU, PLAY, PAUSE, RESULT, VERSUS };
static Game g;
static Screen screen;
static view::Cam cam;
static uint8_t cursor, stop, over, streak, lastDir, tauntT, tauntFace, bubbleT, quote;
static uint16_t screenT, lastTap;
static uint32_t saveMagic, seed = 12345;
static bool saveDue, autoplay, queuedA, queuedB, dash;
static const char *tauntText, *bubble;
static int32_t cameraX = 3000, cameraY = 1700, cameraScale = 3000;
static bool cameraReady;
struct Impact { int16_t x, y, z; uint8_t age, life, colour, event; };
static Impact impact;
// Prompts: each shows until you have done the thing once (saved).
enum Tip : uint8_t { TIP_SHOOT = 1, TIP_PASS = 2, TIP_DUNK = 4, TIP_DEF = 8, TIP_SCORE = 16, TIP_TURBO = 32, TIP_CALL = 64 };
struct Settings { uint8_t rival, level, sound, tips; uint16_t wins, losses; };
static const uint16_t SAVE_VERSION = 3;            // 3: the Jam engine (one view, SELECT is turbo); a fresh save starts EASY against NANA
static Settings settings = {4, 0, 1, 0, 0, 0};
static uint8_t teamCol(int team) {
    uint8_t c = rivals::ROSTER[settings.rival].colour;
    if (c == PEACH) c = ORANGE;                     // skin and jersey must be separate masses
    return team ? c : c == AQUA ? HOT : AQUA;
}
static void centre(const char *s, int y, uint8_t c) { text35(64 - text35Width(s) / 2, y, s, c); }
static void number(int x, int y, int n, uint8_t c) { char b[12]; fmtInt(b, n); text35(x, y, b, c); }
static void sound(Sfx s) { audio::sfx(s); }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static bool live() { return g.phase == LIVE; }
static void startMatch() {
    const rivals::Rival &r = rivals::ROSTER[settings.rival];
    start(g, rivals::skill(settings.rival, rivals::GYM, settings.level), r.power, r.nerve, seed += chgame.frameCount);     // the wait on the menu picks the match
    g.cpu = autoplay; g.assist = settings.level == 0;
    stop = over = streak = tauntT = bubbleT = lastDir = 0; queuedA = queuedB = dash = false;
    screen = VERSUS; screenT = 0; cameraReady = false; impact.life = 0;
    fx::clear(); pop::clear(); neon::setCycle(neon::SWEEP);
}
// Frame the ball first and you second; long passes open the lens and a
// flight lifts the frame. A dribble never bobs it. Camera motion is logic.
static void followCamera(bool snap = false) {
    const Player &me = g.p[0]; const Ball &b = g.ball;
    int bx = clampi(b.x, 0, W), by = clampi(b.y, 0, H);
    int c = carrier(g);
    int ballY = by + (c < 0 || g.p[c].z > 0 ? clampi(b.z, 0, 4500) : 0);
    int x = (bx * 2 + me.x) / 3, y = (ballY * 2 + me.y) / 3;
    int dx = fix::iabs(bx - me.x), dy = fix::iabs(ballY - me.y);
    int scale = clampi(96 * 65536 / (dx + 500), 1150, 3000);
    scale = clampi(60 * 65536 / (dy * 181 / 256 + 500), 1150, scale);
    if (c >= 0 && dx < 1700) x += attack(teamOf(c)) * 350;
    if (g.phase == SCORED && impact.life && impact.age < 40) { x = (x + impact.x * 2) / 3; y = (y + impact.y * 2) / 3; scale = 3250; }
    x = clampi(x, 650, W - 650); y = clampi(y, 500, H + 500);
    if (!cameraReady || snap) { cameraX = x; cameraY = y; cameraScale = scale; cameraReady = true; }
    else {
        cameraX += (x - cameraX) / 4; cameraY += (y - cameraY) / 4;
        cameraScale += (scale - cameraScale) / (scale < cameraScale ? 2 : 8);
    }
}
static int viewL, viewR;         // the world x at the screen's edges, with room for a person
static void setupCam() {
    if (!cameraReady) followCamera(true);
    fix::V3 target = {cameraX, cameraY, 0};
    int scale = cameraScale; cam.cx = 64; cam.cy = 78;
    if (screen == TITLE) { target.y = H; cam.cy = 48; scale = 2050; }      // the whole depth of the court, under the lettering
    cam.top(target, scale); cam.pitch = 8192; cam.rot = fix::yawPitch(16384, 8192);
    int half = 70 * 65536 / scale; viewL = target.x - half; viewR = target.x + half;
}
static void line(const fix::V3 &a, const fix::V3 &b, uint8_t c) {
    int32_t x, y, xx, yy, d;
    cam.project(a, x, y, d); cam.project(b, xx, yy, d);
    x >>= 4; y >>= 4; xx >>= 4; yy >>= 4;
    if (y == yy) gfx_hline((int)(x < xx ? x : xx), (int)y, (int)fix::iabs(xx - x) + 1, c);
    else stroke::line((int)x, (int)y, (int)xx, (int)yy, c, stroke::SOLID);
}
static void line(int x, int y, int xx, int yy, uint8_t c, int z = 0) { line(fix::V3{x, y, z}, fix::V3{xx, yy, z}, c); }
static void marking(int x, int y, int xx, int yy, uint8_t c) { stroke::mark(cam, fix::V3{x, y, 0}, fix::V3{xx, yy, 0}, c); }
// The camera keeps the world's axes square to the screen, so a floor panel or a
// wall's face is an upright rectangle: the pixels view::poly would fill, at a
// fraction of its cost.
static void box(const fix::V3 &a, const fix::V3 &b, uint8_t c) {
    int32_t x0, y0, x1, y1, d;
    cam.project(a, x0, y1, d); cam.project(b, x1, y0, d);
    x0 = (x0 + 7) >> 4; y0 = (y0 + 7) >> 4;
    gfx_fillRect((int)x0, (int)y0, (int)(((x1 + 8) >> 4) - x0), (int)(((y1 + 7) >> 4) - y0), c);
}
// view::poly without the perspective camera's clipping, which this view never needs.
static void poly(const fix::V3 *w, int n, uint8_t c) {
    int16_t q[8]; int32_t x, y, d;
    for (int i = 0; i < n; i++) { cam.project(w[i], x, y, d); q[i * 2] = (int16_t)x; q[i * 2 + 1] = (int16_t)y; }
    view::fill(q, (uint8_t)n, c);
}
static void rect(int x, int y, int xx, int yy, uint8_t c) { box(fix::V3{x, y, 0}, fix::V3{xx, yy, 0}, c); }
static void wall(int x, int y, int xx, int z, int zz, uint8_t c) { box(fix::V3{x, y, z}, fix::V3{xx, y, zz}, c); }
static void ring(int x, int y, int radius, uint8_t c, int z = 0, bool painted = false) {
    int px = x + radius, py = y;
    for (int k = 1; k <= 16; k++) {
        int xx = x + fix::cos16(k * 4096) * radius / 16384;
        int yy = y + fix::sin16(k * 4096) * radius / 16384;
        if (px >= 0 && px <= W && xx >= 0 && xx <= W && py >= 0 && py <= H && yy >= 0 && yy <= H) {
            if (painted) marking(px, py, xx, yy, c); else line(px, py, xx, yy, c, z);
        }
        px = xx; py = yy;
    }
}
static bool xy(int x, int y, int z, int &sx, int &sy) {
    int32_t a, b, d; fix::V3 p = {x, y, z};
    if (!cam.project(p, a, b, d)) return false;
    sx = a / 16; sy = b / 16; return true;
}
static const sphere::Look LOOK = {sphere::SEAM, ORANGE, INK, 0};
// Terraces, a lit rail and the courtside boards; the crowd stands up for a big play.
static void stands(uint32_t frame) {
    gfx_clear(NIGHT);
    int foot, edge; xy(0, H + 100, 0, edge, foot);
    if (foot < (screen == TITLE ? 0 : 25)) return;      // the play is down the court: the stands are out of the picture
    wall(-1300, H + 620, 7300, 100, 500, INK);
    line(-1300, H + 620, 7300, H + 620, PLUM, 500);
    for (int x = -1200; x < 7400; x += 1800) {
        fix::V3 a = {x, H + 600, 0}, b = {x, H + 600, 530}; line(a, b, PLUM);
        line(x, H + 600, x + 950, H + 600, CHROME, 500);
        line(x + 70, H + 600, x + 880, H + 600, WHITE, 540);
    }
    for (int row = 3; row >= 0; --row) {
        int wy = H + 250 + row * 180, z = 100 + row * 80;
        wall(-1200, wy, 7200, z - 70, z, PLUM);
        line(-1200, wy, 7200, wy, NIGHT, z);
        uint32_t s = 731u + row * 971u;
        for (int wx = -1000; wx < 7300;) {
            s = s * 1664525u + 1013904223u;
            wx += 190 + (s >> 24);
            if (wx < viewL) continue;
            if (wx > viewR) break;
            int x, y; xy(wx, wy + (int)((s >> 8) & 127) - 64, z, x, y);
            if ((s & 7) < 2) { gfx_hline(x - 1, y, 3, PLUM); continue; }
            int wave = impact.life && ((s + frame / 7) & 15) == 0;
            uint8_t c = (s & 3) == 0 ? teamCol(row & 1) : (s & 1) ? VIOLET : PLUM;
            int h = 2 + ((s >> 16) & 1);
            gfx_hline(x - 2, y + 1, 5, INK);
            gfx_fillRect(x - 1, y - h, 3, h + 1, c);
            gfx_hline(x - 1, y - h - 1 - wave, 2, (s & 16) ? PEACH : CHROME);
            if (wave) { gfx_vline(x - 3, y - h - 1, 3, c); gfx_pixel(x + 3, y - h - 2, c); }
        }
    }
    wall(-600, H + 100, W + 600, 0, 300, INK);
    line(-600, H + 100, W + 600, H + 100, CHROME, 300);
    for (int wx = -400; wx < W + 500; wx += 1600) {
        wall(wx, H + 90, wx + 1450, 20, 260, PLUM);
        line(wx, H + 90, wx + 1450, H + 90, impact.life ? impact.colour : FX_A, 20);
        if (cam.focal < 1900) continue;                 // too far off to read
        int x, y; xy(wx + 725, H + 90, 140, x, y);
        const char *ad = (wx + 400) % 3200 ? "BALLS" : "JAM!";
        text35(x - text35Width(ad) / 2, y - 2, ad, CHROME);
    }
}
static void field(uint32_t frame) {
    stands(frame);
    dbg::prof(0);
    wall(-200, -220, W + 200, -180, 0, INK);
    rect(-200, -220, W + 200, H + 130, PLUM);        // as far as the boards, not over their lettering
    rect(-160, -160, W + 160, H + 130, NIGHT);
    rect(0, 0, W, H, SURF);
    // Long lacquered boards with staggered joints anchored to the floor.
    for (int y = 0; y < H; y += 240) {
        int row = y / 240;
        line(0, y, W, y, SURF_DK);
        if (row % 4 == 0) line(0, y + 200, W, y + 200, SURF_LT);
        for (int x = 900 + (row & 1) * 900; x < W; x += 1800) if (x > viewL && x < viewR) line(x, y, x, y + 240, SURF_DK);
    }
    rect(0, H - 150, W, H, SURF_DK);
    line(0, 0, W, 0, CHROME); line(W, 0, W, H, CHROME); line(W, H, 0, H, WHITE); line(0, H, 0, 0, WHITE);
    line(-200, -220, W + 200, -220, FX_A);
    rect(0, 900, 1100, 2700, PLUM); rect(W - 1100, 900, W, 2700, PLUM);
    ring(1100, 1800, 500, CHROME, 0, true); ring(W - 1100, 1800, 500, CHROME, 0, true);
    fix::V3 badge[4] = {{2600, 1800, 0}, {3000, 2300, 0}, {3400, 1800, 0}, {3000, 1300, 0}};
    poly(badge, 4, PLUM);
    fix::V3 bolt[3] = {{2960, 2150, 0}, {3230, 2150, 0}, {2760, 1560, 0}};
    poly(bolt, 3, GOLD);
    bolt[0] = {3040, 1450, 0}; bolt[1] = {2770, 1450, 0}; bolt[2] = {3240, 2040, 0}; poly(bolt, 3, GOLD);
    marking(3000, 0, 3000, H, WHITE); ring(3000, 1800, 480, SURF_LT, 0, true);
    for (int t = 0; t < 2; t++) {
        int x = t ? W : 0, sign = t ? -1 : 1, rx = x + sign * RIM_X;
        if (t ? viewR < W - RIM_X - ARC3 : viewL > RIM_X + ARC3) continue;       // that end is out of the picture
        marking(x, 900, x + sign * 1100, 900, WHITE); marking(x + sign * 1100, 900, x + sign * 1100, 2700, WHITE); marking(x + sign * 1100, 2700, x, 2700, WHITE);
        ring(rx, RIM_Y, ARC3, SURF_LT, 0, true);
        int back = x + sign * 100;
        // The rim flexes under a dunk; a made basket on fire lights the net.
        bool here = impact.life && (impact.x > W / 2) == (t != 0);
        int drop = here && impact.event == E_DUNK && impact.age < 24 ? (24 - impact.age) * 5 : 0;
        fix::V3 board[4] = {{back, 1400, 1450}, {back, 2200, 1450}, {back, 2200, 2150}, {back, 1400, 2150}};
        fix::V3 post[2] = {{x - sign * 150, 1800, 0}, {back, 1800, 2000}};
        line(post[0], post[1], CHROME);
        poly(board, 4, CHROME);
        line(back, 1400, back, 2200, WHITE, 2150);
        line(back, 1610, back, 1990, HOT, 1850);
        uint8_t net = here && impact.age < 40 && (frame & 2) ? (impact.colour == ORANGE ? ORANGE : WHITE) : WHITE;
        line(rx - sign * 40, 1640, rx - sign * 40, 1960, CHROME, 1080 - drop * 2);
        for (int y = 1640; y <= 1960; y += 160) {
            fix::V3 a = {rx, y, RIM_Z - drop}, b = {rx - sign * 40, y, 1080 - drop * 2}; line(a, b, net);
        }
        ring(rx, RIM_Y, 210, HOT, RIM_Z - drop);
    }
}
static void player(int i, uint32_t frame) {
    const Player &p = g.p[i]; int x, y, fx_, fy;
    int t = teamOf(i);
    xy(p.x, p.y, 0, fx_, fy); xy(p.x, p.y, p.z, x, y);
    uint8_t remap[16]; for (int j = 0; j < 16; j++) remap[j] = j;
    uint8_t col = teamCol(t); remap[HOT] = col; remap[PLUM] = neon::ramp(col).dk;
    remap[VIOLET] = t ? NIGHT : PLUM;
    static const uint8_t hair[] = {VIOLET, HOT, GOLD, VIOLET, CHROME, NIGHT};
    remap[NIGHT] = t ? hair[settings.rival] : (i & 1) ? ORANGE : NIGHT;
    int lift = p.pose == CHEER && g.phase != LIVE && !p.z ? (frame / 7 + i) % 2 * 3 : 0;
    const int tall = 21, half = 8;
    // The shadow stays on the floor; height shrinks it.
    int sw = clampi(7 - p.z / 300, 3, 7);
    sphere::shadow(fx_ + 2, fy + 1, sw, 2 + (sw > 4), SURF_DK, 0);
    gfx_fillEllipse(fx_, fy, sw - 3 > 1 ? sw - 3 : 1, 1, INK);
    if (p.boost && (frame & 1)) { gfx_pixel(fx_ - p.face * 6, fy - 1, CHROME); gfx_pixel(fx_ - p.face * 9, fy - 2, SURF_LT); }
    if (p.fire) {
        int f = (frame + i) % 4;
        gfx_vline(x - 5, y - 9 - f, 9, ORANGE); gfx_vline(x + 5, y - 8 - (f ^ 1), 7, HOT); gfx_pixel(x, y - tall - 3 - f, GOLD);
    }
    bool hit = p.pose == HURT || p.pose == SIT;
    sprite4(art::POSE[p.pose], x - half, y - tall - lift, remap, 320, p.face < 0 ? SPR_FLIP_H : 0);
    if (!hit) {
        gfx_hline(x - 2, y - tall + 8 - lift, 4, neon::ramp(col).lt);
        gfx_vline(x, y - tall + 11 - lift, 3, WHITE);
    }
    if (i == 0 && screen == PLAY) {                 // you: a bobbing arrow
        int ay = y - tall - 10 - lift + (int)(frame / 8 % 2);
        gfx_hline(x - 3, ay, 7, AQUA); gfx_hline(x - 2, ay + 1, 5, AQUA); gfx_hline(x - 1, ay + 2, 3, WHITE); gfx_pixel(x, ay + 3, WHITE);
    }
    if (i == 2) gfx_pixel(x, y - tall + 2 - lift, rivals::ROSTER[settings.rival].accent);
}
static void nearSide() {
    wall(-200, -260, W + 200, -260, -30, INK);
    line(-200, -260, W + 200, -260, PLUM, -30);
    for (int wx = 500; wx < W; wx += 1300) {
        int x, y; xy(wx, -400, 0, x, y);
        gfx_fillRect(x - 10, y - 3, 20, 5, INK); gfx_hline(x - 9, y - 4, 18, PLUM);
        for (int n = -1; n <= 1; n += 2) { gfx_fillEllipse(x + n * 6, y - 6, 2, 2, INK); gfx_hline(x + n * 6 - 1, y - 4, 3, CHROME); }
        gfx_hline(x - 3, y - 5, 6, teamCol((wx / 1300) & 1));
    }
}
static void impactFloor() {
    if (!impact.life) return;
    int age = impact.age;
    ring(impact.x, impact.y, 120 + age * 35, age < 12 ? WHITE : impact.colour);
    if (age > 6 && age < 28) ring(impact.x, impact.y, 80 + (age - 6) * 25, CHROME);
    if (age < 12) for (int k = 0; k < 8; k++) {
        int dx = fix::cos16(k * 8192), dy = fix::sin16(k * 8192), r = 160 + age * 50;
        line(impact.x + dx * r / 16384, impact.y + dy * r / 16384, impact.x + dx * (r + 210) / 16384, impact.y + dy * (r + 210) / 16384, impact.colour);
    }
}
// A tapered ribbon behind a pass or a shot: its direction and height read at a glance.
static void flightTrail() {
    const Ball &b = g.ball;
    if (b.state != PASS && b.state != SHOT) return;
    bool hot = b.state == SHOT && g.shooter >= 0 && g.p[g.shooter].fire;
    int px, py; xy(b.x, b.y, b.z, px, py);
    for (int k = 1; k <= 5; k++) {
        int t = k * 2, x, y, z = clampi(b.z - b.vz * t - t * (t + 1) * 3 / 2, 0, 6000);
        xy(b.x - b.vx * t, b.y - b.vy * t, z, x, y);
        if (k < 3) gfx_line(px, py + 1, x, y + 1, INK);
        gfx_line(px, py, x, y, k == 1 ? WHITE : hot ? (k < 4 ? ORANGE : HOT) : k < 4 ? GOLD : PLUM);
        px = x; py = y;
    }
}
static void impactFlare() {
    if (!impact.life || impact.age > 12) return;
    int x, y; xy(impact.x, impact.y, impact.z, x, y);
    int r = 4 + impact.age, inner = r / 2;
    for (int k = 0; k < 8; k++) {
        int dx = fix::cos16(k * 8192), dy = fix::sin16(k * 8192);
        gfx_line(x + dx * inner / 16384, y + dy * inner / 16384, x + dx * r / 16384, y + dy * r / 16384, impact.age < 5 ? WHITE : impact.colour);
    }
    if (impact.age < 4) { gfx_hline(x - 3, y, 7, WHITE); gfx_vline(x, y - 3, 7, WHITE); }
}
static bool mateOpen() {
    const Player &m = g.p[1];
    for (int k = 2; k < 4; k++) if (g.p[k].act != FALL && fix::iabs(g.p[k].x - m.x) + fix::iabs(g.p[k].y - m.y) < 800) return false;
    return m.act == RUN;
}
static const char *hint() {
    int c = carrier(g);
    if (g.phase == BREAK || g.phase == FINAL) return "";
    if (g.phase == TIPOFF) return "A JUMP FOR THE TIP";
    if (g.phase == INBOUND || g.phase == SCORED) return g.team ? "GET BACK ON D" : "B CALL FOR IT";
    if (c == 0) return g.p[0].act == DUNK || g.p[0].act == SHOOT ? "B DISH IT!" : g.p[0].act == jam::SET ? "NO DRIBBLE: SHOOT OR PASS" : "A SHOOT/DUNK  B PASS";
    if (c == 1) return "A SHOOT IT  B PASS ME";
    if (c >= 2) return "A BLOCK  B STEAL";
    return "A JUMP  RUN TO THE BALL";
}
static void drawTip(uint32_t frame);
static void hudBar(int x, int y, int value, uint8_t c, bool hot, uint32_t frame) {
    gfx_fillRect(x, y, 26, 4, NIGHT);
    gfx_fillRect(x + 1, y + 1, value * 24 / TURBO_MAX, 2, hot ? (frame & 2 ? ORANGE : GOLD) : c);
}
static void clockText(char *b, int units) {      // m:ss from the 1/20 s clock
    int s = (units + 19) / 20; char *q = fmtInt(b, s / 60); *q++ = ':'; *q++ = (char)('0' + s % 60 / 10); *q++ = (char)('0' + s % 10); *q = 0;
}
// The court and everyone on it, through the camera set up: play and the title.
static void scene(uint32_t frame, int &bx, int &by) {
    dbg::profStart();
    setupCam(); field(frame);
    dbg::prof(1);
    impactFloor();
    // Sort by the feet on the floor, never by the lifted sprite.
    uint8_t order[4]; int rows[4];
    for (int i = 0; i < 4; i++) { int x; order[i] = (uint8_t)i; xy(g.p[i].x, g.p[i].y, 0, x, rows[i]); }
    for (int i = 1; i < 4; i++) for (int j = i; j > 0 && rows[order[j]] < rows[order[j - 1]]; j--) { uint8_t k = order[j]; order[j] = order[j - 1]; order[j - 1] = k; }
    for (int i = 0; i < 4; i++) player(order[i], frame);
    dbg::prof(2);
    const Ball &b = g.ball;
    xy(b.x, b.y, b.z, bx, by);
    int gx, gy; xy(b.x, b.y, 0, gx, gy);
    if (g.phase != BREAK) {
        sphere::shadow(gx + 2, gy + 1, 4, 2, INK, 0);
        flightTrail();
        sphere::draw(bx * 16 + 8, by * 16 + 8, 63, cam.ballMatrix(b.rot), LOOK, b.state == SHOT ? FX_A : 0);
    }
    impactFlare();
    nearSide();
    dbg::prof(3);
}
static void playRender(uint32_t frame) {
    int bx, by; scene(frame, bx, by);
    if (bx < 5 || bx > 122 || by < 34 || by > 111) {
        int x = clampi(bx, 6, 121), y = clampi(by, 37, 109);
        gfx_fillEllipse(x, y, 3, 3, INK); gfx_fillEllipse(x, y, 2, 2, GOLD); gfx_pixel(x - 1, y - 1, WHITE);
    }
    // You, off the edge: a marker at your depth.
    int mx, my; xy(g.p[0].x, g.p[0].y, 0, mx, my);
    if (mx < 2 || mx > 125) {
        int x = mx < 2 ? 2 : 122, y = clampi(my - 8, 30, 108), d = mx < 2 ? -1 : 1;
        for (int k = 0; k < 4; k++) gfx_vline(x + (d > 0 ? k : 3 - k), y - 3 + k, 7 - 2 * k, k < 2 ? AQUA : WHITE);
    }
    // Your teammate tells you they are open while you hold it.
    if (carrier(g) == 0 && live() && mateOpen() && (frame / 6) % 2) {
        int x, y; xy(g.p[1].x, g.p[1].y, g.p[1].z, x, y);
        y = clampi(y - 34, 27, 108); x = clampi(x, 4, 123);
        gfx_fillRect(x - 3, y, 7, 8, WHITE); gfx_pixel(x, y + 8, WHITE); text35(x - 1, y + 2, "!", teamCol(0));
    }
    if (bubbleT && bubble) {                         // what you just said to your teammate
        int x, y; xy(g.p[0].x, g.p[0].y, g.p[0].z, x, y);
        int w = text35Width(bubble) + 4;
        x = clampi(x - w / 2, 1, 127 - w); y = clampi(y - 42, 27, 104);
        gfx_fillRect(x, y, w, 9, WHITE); gfx_pixel(x + w / 2, y + 9, WHITE); text35(x + 2, y + 2, bubble, INK);
    }
    // Score, clock and quarter; your turbo and the rival's; the shot clock.
    gfx_fillRect(0, 0, 128, 25, INK);
    gfx_hline(0, 23, 128, PLUM); gfx_hline(0, 24, impact.life ? 128 : 41, impact.life ? impact.colour : teamCol(0));
    gfx_hline(87, 24, 41, teamCol(1));
    text35(3, 3, "YOU", teamCol(0)); number(19, 3, g.score[0], WHITE);
    const char *name = rivals::ROSTER[settings.rival].name;
    text35(125 - text35Width(name), 3, name, teamCol(1));
    char b4[8]; fmtInt(b4, g.score[1]); text35(121 - text35Width(name) - text35Width(b4), 3, b4, WHITE);
    char ck[8]; clockText(ck, g.clock); text35(64 - text35Width(ck) / 2, 3, ck, g.clock < 200 ? HOT : GOLD);
    char q[4] = {'Q', (char)('0' + (g.quarter > 4 ? g.quarter - 4 : g.quarter)), 0, 0};
    if (g.quarter > 4) { q[0] = 'O'; q[1] = 'T'; q[2] = (char)('0' + g.quarter - 4); }
    text35(45, 14, q, CHROME);
    int sc = (g.shotClock + 19) / 20; uint8_t scc = sc <= 5 ? (frame & 4 ? HOT : WHITE) : CHROME;
    gfx_fillRect(62, 12, 15, 9, NIGHT); number(sc < 10 ? 67 : 64, 14, sc, scc);
    hudBar(3, 15, g.p[0].turbo, teamCol(0), g.p[0].fire, frame);
    hudBar(99, 15, g.p[2].turbo, teamCol(1), g.p[2].fire, frame);
    gfx_fillRect(0, 116, 128, 12, INK); gfx_hline(0, 116, 128, PLUM); centre(hint(), 120, CHROME);
    if (tauntT && tauntT <= 70 && g.phase != BREAK) {                    // the rival talks back, once the announcer is done
        rivals::portrait(settings.rival, 102, 27, tauntFace);
        int w = text35Width(tauntText) + 4, x = 100 - w;
        gfx_fillRect(x, 33, w, 9, NIGHT); gfx_hline(x, 42, w, teamCol(1)); text35(x + 2, 35, tauntText, teamCol(1));
    }
    if (g.phase == BREAK) {
        panel(14, 40, 100, 40, 2, NIGHT, AQUA);
        static const char *const ends[] = {"END OF Q1", "HALFTIME", "END OF Q3"};
        centre(g.quarter > 3 ? "OVERTIME!" : ends[g.quarter - 1], 47, GOLD);
        number(35, 60, g.score[0], teamCol(0)); centre("-", 60, CHROME); number(82, 60, g.score[1], teamCol(1));
        if (g.phaseT > 45) centre("A GO", 71, WHITE);
    }
    if (g.phase == TIPOFF && g.phaseT < 40) centre("TIP-OFF!", 106, GOLD);
    drawTip(frame);
    pop::draw(); fx::drawFloats(); fx::drawBanner(); fx::applyShake(26, 115);
}
static void ballOnScreen(int &x, int &y) {
    setupCam(); xy(g.ball.x, g.ball.y, g.ball.z, x, y);
    x = clampi(x, 6, 122); y = clampi(y, 32, 110);
}
static void learn(uint8_t tip) { if (!(settings.tips & tip)) { settings.tips |= tip; saveDue = true; } }
// The cue over your head: what A or B does now, until you have done it once.
static const char *tipText() {
    uint8_t t = settings.tips; const Player &p = g.p[0];
    if (g.phase == TIPOFF) return g.phaseT > 40 && g.ball.vz <= 40 && g.ball.vz > 0 ? "JUMP!" : nullptr;
    if (!live()) return nullptr;
    int c = carrier(g);
    if (c == 0) {
        int d = fix::iabs(W - RIM_X - p.x) + fix::iabs(RIM_Y - p.y);
        if (p.act == SHOOT) return p.t >= 13 && p.t <= 21 ? "LET GO!" : nullptr;
        if (p.act == jam::SET) return "A OR B";
        if (p.act != RUN) return nullptr;
        if (!(t & TIP_DUNK) && dunkable(g, 0, p.boost)) return "A DUNK!";
        if (!(t & TIP_SHOOT)) return "HOLD A";
        if (!(t & TIP_TURBO) && d > 2800) return "TAP TAP >";
        if (!(t & TIP_PASS) && mateOpen()) return "B PASS";
        return nullptr;
    }
    if (c == 1) return t & TIP_CALL ? nullptr : "B PASS ME";
    if (c >= 2 && !(t & TIP_DEF)) {
        const Player &q = g.p[c];
        if (q.act == GATHER || q.act == SHOOT || q.act == DUNK) return "A BLOCK!";
        return fix::iabs(q.x - p.x) + fix::iabs(q.y - p.y) < 700 ? "B STEAL" : nullptr;
    }
    return nullptr;
}
static void drawTip(uint32_t frame) {
    const char *s = tipText();
    if (!s) return;
    bool now = s[strlen(s) - 1] == '!';
    if (!now && frame / 8 % 4 == 0) return;          // a calm blink; a cue stays and flickers
    int x, y; xy(g.p[0].x, g.p[0].y, g.p[0].z, x, y);
    int w = text35Width(s) + 4;
    x = clampi(x - w / 2, 1, 127 - w); y = clampi(y - 40, 27, 104);
    uint8_t c = now ? (frame / 3 % 2 ? HOT : WHITE) : GOLD;
    gfx_fillRect(x, y, w, 9, NIGHT); gfx_hline(x, y + 9, w, c);
    text35(x + 2, y + 2, s, c);
}
static uint16_t tauntAt;
static void taunt(uint8_t moment, uint8_t face) {
    if (tauntT || (uint16_t)(g.ticks - tauntAt) < 420) return;     // the rival talks now and then, not every play
    tauntAt = g.ticks;
    tauntText = rivals::bark(settings.rival, moment, (uint8_t)(g.ticks >> 3)); tauntFace = face; tauntT = 165;
}
// The announcer: a line for each kind of moment, never the same twice running.
static const char *call(uint8_t e) {
    static const char *const dunks[] = {"BOOMSHAKA!", "JAM IT IN!", "SLAM!", "MONSTER JAM!", "AIRBORNE!"};
    static const char *const twos[] = {"BUCKET!", "SWISH!", "COUNT IT!"};
    static const char *const blocks[] = {"REJECTED!", "DENIED!", "NOT IN HERE!"};
    quote = (uint8_t)(quote + 1);
    switch (e) {
    case E_DUNK: return dunks[quote % 5];
    case E_TWO: return twos[quote % 3];
    case E_THREE: return "DOWNTOWN!";
    case E_BLOCK: return blocks[quote % 3];
    case E_GOALTEND: return "GOALTENDING!";
    case E_STEAL: return quote & 1 ? "STOLEN!" : "PICKED!";
    case E_HEAT: return "HEATING UP!";
    case E_FIRE: return "ON FIRE!";
    case E_FIREOUT: return "FIRE'S OUT";
    case E_VIOLATION: return "SHOT CLOCK!";
    case E_AIRBALL: return "AIRBALL!";
    case E_POSTER: return "POSTERIZED!";
    }
    return "";
}
static void mark(uint8_t e, int who, bool big) {         // a ring on the floor and rays at the ball
    impact.x = (int16_t)(!big ? clampi(g.ball.x, 0, W) : g.ball.x > W / 2 ? W - RIM_X : RIM_X);
    impact.y = (int16_t)clampi(g.ball.y, 0, H); impact.z = (int16_t)clampi(g.ball.z, 0, 3000);
    impact.age = 0; impact.life = big ? 56 : 20; impact.event = e;
    impact.colour = big ? (who < 4 && g.p[who].fire ? ORANGE : teamCol(teamOf(who))) : GOLD;
}
static void showEvent(uint8_t e, int who) {
    bool mine = who < 2, you = who == 0;
    int bx, by; ballOnScreen(bx, by);
    int px = bx, py = by;
    if (who < 4) { xy(g.p[who].x, g.p[who].y, g.p[who].z, px, py); px = clampi(px, 16, 112); py = clampi(py - 24, 38, 108); }
    bool big = e == E_DUNK || e == E_THREE || e == E_TWO || e == E_GOALTEND;
    if (big || e == E_STEAL || e == E_BLOCK || e == E_SHOVE || e == E_POSTER) mark(e, who, big);
    if (you) {
        if (e == E_PASS) learn(TIP_PASS);
        if (e == E_STEAL || e == E_BLOCK || e == E_SHOVE) learn(TIP_DEF);
        if (e == E_SHOT && g.p[0].t >= 12 && g.p[0].t <= 22) learn(TIP_SHOOT);
        if (e == E_FLY) learn(TIP_DUNK);
        if (e == E_CALL || e == E_ORDER) learn(TIP_CALL);
    }
    switch (e) {
    case E_PASS: sound(Sfx::THROW); pop::burst(bx, by, 3, 14, WHITE); return;
    case E_CATCH: sound(Sfx::PICK); return;
    case E_FAKE: sound(Sfx::DODGE); fx::floatText("FAKE", px, py, CHROME); return;
    case E_SHOT: audio::sfx(Sfx::POWER, 6); pop::burst(bx, by, 5, 22, ORANGE); return;
    case E_FLY: audio::sfx(Sfx::POWER, 12); pop::burst(px, py + 20, 8, 30, mine ? AQUA : HOT); return;
    case E_MISS: sound(Sfx::WALL); pop::burst(bx, by, 5, 18, WHITE); if (!mine) taunt(rivals::MISS, rivals::CROSS); return;
    case E_REBOUND: sound(Sfx::CATCH); fx::floatText("BOARD!", px, py, mine ? AQUA : teamCol(1)); return;
    case E_TIP: sound(Sfx::HIT); fx::floatText("TIPPED!", px, py, GOLD); pop::burst(bx, by, 6, 24, GOLD); return;
    case E_WHIFF: sound(Sfx::DENY); return;
    case E_SHOVE: sound(Sfx::HIT); fx::floatText("SHOVE!", px, py, HOT); stop = 3; fx::shake(8, 2); return;
    case E_CALL: bubble = "HERE!"; bubbleT = 30; sound(Sfx::CURSOR); return;
    case E_ORDER: bubble = "SHOOT!"; bubbleT = 30; sound(Sfx::CURSOR); return;
    case E_JUMPBALL: sound(Sfx::WHISTLE); return;
    case E_HORN: sound(Sfx::WHISTLE); fx::shake(6, 1); return;
    }
    const char *m = call(e);
    uint8_t life = big ? 90 : 42;
    fx::BannerStyle style = mine ? fx::B_GOLD : fx::B_RED;
    if (big && mine) {
        // The best moment: a rainbow at the rim, a beat of hitstop, more for a run.
        if (!(settings.tips & TIP_SCORE)) { m = "FIRST BUCKET!"; pop::fountain(64, 100, 16); audio::led(audio::LED_PARTY); }
        else audio::led(audio::LED_TRIPLE);
        learn(TIP_SCORE);
        if (++streak >= 2) {
            char b[10]; char *q = fmtStr(b, "x"); q = fmtInt(q, streak); fmtStr(q, " RUN");
            fx::floatText(b, 64, 58, GOLD);
        }
        pop::rainbow(bx, by, (uint8_t)(14 + (streak > 4 ? 4 : streak) * 3 + (e == E_DUNK ? 6 : 0)));
        style = fx::B_RAINBOW; stop = e == E_DUNK ? 10 : 7; fx::shake(e == E_DUNK ? 22 : 16, 4); pal::flash(NIGHT, 0x625, 4);
        audio::sfx(Sfx::ROUND, (uint8_t)(streak > 5 ? 10 : (streak - 1) * 2));
        if (e == E_DUNK) taunt(rivals::MISS, rivals::CROSS);
    } else if (big) {
        streak = 0; pop::rainbow(bx, by, 8);
        stop = 4; fx::shake(10, 2); sound(Sfx::HIT);
        if (e == E_DUNK || e == E_THREE) taunt(rivals::GOOD, rivals::HAPPY);
    } else if (e == E_FIRE || e == E_HEAT) {
        style = mine ? fx::B_RAINBOW : fx::B_RED; sound(Sfx::BACK); pop::burst(px, py, 12, 34, ORANGE); life = 70;
        if (!mine && e == E_FIRE) taunt(rivals::WIN, rivals::HAPPY);
    } else if (e == E_STEAL) {
        stop = 3; fx::shake(8, 2); sound(Sfx::HIT); pop::burst(bx, by, 10, 34, mine ? AQUA : HOT);
        fx::floatText(m, px, py, mine ? AQUA : HOT); return;
    } else if (e == E_BLOCK || e == E_POSTER) {
        stop = 6; fx::shake(10, 3); sound(Sfx::HIT);
        pop::burst(bx, by, 10, 34, mine ? AQUA : HOT);
        if (!you && g.shooter != 0) { fx::floatText(e == E_BLOCK ? "BLOCKED!" : "POSTER!", px, py, mine ? AQUA : HOT); return; }
        if (you && (e == E_BLOCK || e == E_POSTER)) taunt(rivals::MISS, rivals::CROSS);
        if (!mine && e == E_BLOCK) taunt(rivals::GOOD, rivals::HAPPY);
    } else {
        style = fx::B_CYAN; sound(Sfx::DENY); pop::burst(bx, by, 6, 20, CHROME);
        if (e == E_AIRBALL && mine) taunt(rivals::GOOD, rivals::HAPPY);
    }
    if (*m) fx::banner(m, style, 40, life);
}
// The title is the game itself: the computer plays both sides, in silence, on
// its own seed. A match starts from start() again, so nothing of this carries over.
static void titleStart() {
    start(g, 180, 230, 120, 184); g.cpu = true; g.phaseT = 39;      // opens on the tip-off, then a dunk
    cameraX = W / 2; impact.life = 0; fx::clear(); pop::clear(); neon::setCycle(neon::SWEEP);
    screen = TITLE;
}
static void titleUpdate() {
    g.clock = QUARTER;                              // no breaks: they play on
    tick(g, Pad{0, 0, false, false, false, false});
    cameraX += (clampi(g.ball.x, 1650, W - 1650) - cameraX) / 12;
    for (int k = 0; k < g.nev; k++) {
        uint8_t e = g.ev[k];
        if (e != E_TWO && e != E_THREE && e != E_DUNK) continue;
        int bx, by; ballOnScreen(bx, by); mark(e, g.evWho[k], true); pop::rainbow(bx, by, 16);
    }
}
static void toMenu() { screen = MENU; cursor = 3; neon::setCycle(neon::SWEEP); }
void begin(uint32_t magic) {
    saveMagic = magic; Settings s;
    if (save::load(saveMagic, SAVE_VERSION, s)) settings = s;
    if (settings.rival > 5) settings.rival = 5;
    if (settings.level > 2) settings.level = 1;
    settings.sound = !!settings.sound;
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, settings.sound);
    neon::begin(neon::ARENA);
    static const uint16_t surface[3] = {0x975, 0xB86, 0xDB9};       // lacquered maple
    for (int i = 0; i < 3; i++) pal::setFx(SURF_DK + i, surface[i]);
    titleStart();
}
// Turbo: tap a direction twice and keep it held, or hold SELECT.
static bool turboInput() {
    static const uint8_t dirs[4] = {UP_BUTTON, DOWN_BUTTON, LEFT_BUTTON, RIGHT_BUTTON};
    bool any = false;
    for (uint8_t k = 0; k < 4; k++) {
        if (chgame.justPressed(dirs[k])) {
            if (lastDir == k + 1 && (uint16_t)(screenT - lastTap) < 14) dash = true;
            lastDir = (uint8_t)(k + 1); lastTap = screenT;
        }
        any |= chgame.pressed(dirs[k]);
    }
    if (!any) dash = false;
    return dash || chgame.pressed(SELECT_BUTTON);
}
void update() {
    neon::tick(); fx::update(); pop::update(); ++screenT;
    if (impact.life) { --impact.life; ++impact.age; }
    if (tauntT) --tauntT;
    if (bubbleT) --bubbleT;
    bool a = chgame.justPressed(A_BUTTON), b = chgame.justPressed(B_BUTTON);
    if (screen == TITLE) { titleUpdate(); if (a || chgame.justPressed(START_BUTTON)) { toMenu(); sound(Sfx::SELECT); } return; }
    if (screen == MENU) {
        if (chgame.repeat(UP_BUTTON)) cursor = (uint8_t)((cursor + 3) % 4);
        if (chgame.repeat(DOWN_BUTTON)) cursor = (uint8_t)((cursor + 1) % 4);
        int d = chgame.justPressed(RIGHT_BUTTON) ? 1 : chgame.justPressed(LEFT_BUTTON) ? -1 : 0;
        if (d && cursor < 3) {
            if (!cursor) settings.rival = (uint8_t)((settings.rival + 6 + d) % 6);
            if (cursor == 1) settings.level = (uint8_t)((settings.level + 3 + d) % 3);
            if (cursor == 2) { settings.sound = !settings.sound; audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, settings.sound); }
            saveDue = true; sound(Sfx::CURSOR);
        }
        if (a) { if (cursor == 3) startMatch(); else cursor = 3; }
        if (b) titleStart();
        return;
    }
    if (screen == VERSUS) { if (screenT > 150 || (screenT > 8 && a)) { screen = PLAY; screenT = 0; sound(Sfx::WHISTLE); } return; }
    if (screen == PAUSE) {
        if (chgame.repeat(UP_BUTTON)) cursor = (uint8_t)((cursor + 2) % 3);
        if (chgame.repeat(DOWN_BUTTON)) cursor = (uint8_t)((cursor + 1) % 3);
        if (b || chgame.justPressed(START_BUTTON)) screen = PLAY;
        if (a) {
            if (!cursor) screen = PLAY;
            else if (cursor == 1) startMatch();
            else toMenu();
        }
        return;
    }
    if (screen == RESULT) { if (screenT > 30) { if (a) startMatch(); else if (b) toMenu(); } return; }
    if (chgame.justPressed(START_BUTTON)) { screen = PAUSE; cursor = 0; return; }
    bool turbo = turboInput();
    queuedA |= a; queuedB |= b;
    if (stop) { --stop; return; }
    Pad pad = {(int8_t)((int)chgame.pressed(RIGHT_BUTTON) - (int)chgame.pressed(LEFT_BUTTON)),
               (int8_t)((int)chgame.pressed(UP_BUTTON) - (int)chgame.pressed(DOWN_BUTTON)),
               chgame.pressed(A_BUTTON), queuedA, queuedB, turbo};
    queuedA = queuedB = false;
    tick(g, pad);
    if (g.p[0].boost) learn(TIP_TURBO);
    followCamera();
    for (int k = 0; k < g.nev; k++) showEvent(g.ev[k], g.evWho[k]);
    if (g.phase == LIVE && g.ball.state == SHOT && (g.ticks & 1)) {
        int bx, by; ballOnScreen(bx, by); pop::trail(bx, by, g.shooter >= 0 && g.p[g.shooter].fire ? HOT : ORANGE);
    }
    if (g.phase == FINAL) {                         // a beat on the floor before the result
        if (!over) { over = 75; fx::banner("FINAL!", fx::B_GOLD, 40, 75); }
        if (--over) return;
        screen = RESULT; screenT = 0;
        if (g.score[0] > g.score[1]) {
            ++settings.wins; sound(Sfx::WIN);
            pop::fountain(64, 92, 30); neon::setCycle(neon::STROBE); audio::led(audio::LED_PARTY);
        } else if (g.score[0] < g.score[1]) { ++settings.losses; sound(Sfx::LOSE); }
        saveDue = true;
    }
}
void render(uint32_t frame) {
    if (saveDue) { save::store(saveMagic, SAVE_VERSION, settings); saveDue = false; }
    if (screen == TITLE) {
        int bx, by; scene(frame, bx, by); pop::draw();
        hud::logo(LOGO, 7); hud::pressA(118, frame); return;
    }
    if (screen == PLAY) { playRender(frame); return; }
    if (screen == PAUSE) {
        playRender(frame); panel(16, 44, 96, 52, 3, NIGHT, AQUA);
        static const char *const items[] = {"RESUME", "RESTART", "QUIT"};
        for (int i = 0; i < 3; i++) centre(items[i], 52 + i * 13, i == cursor ? GOLD : WHITE);
        return;
    }
    gfx_clear(NIGHT);
    for (int y = 48; y < 128; y += 12) gfx_hline(0, y, 128, PLUM);
    for (int x = -128; x < 256; x += 24) gfx_line(64, 43, x, 128, PLUM);
    if (screen == MENU) {
        hud::logo(LOGO, 4);
        rivals::portrait(settings.rival, 52, 37, rivals::CALM);
        // the record, either side of the rival
        text35(18, 44, "WON", CHROME); number(20, 52, settings.wins, GOLD);
        text35(94, 44, "LOST", CHROME); number(96, 52, settings.losses, GOLD);
        static const char *const levels[] = {"EASY", "CLUB", "PRO"};
        static const char *const labels[] = {"RIVAL", "LEVEL", "SOUND"};
        const char *values[] = {rivals::ROSTER[settings.rival].name, levels[settings.level], settings.sound ? "ON" : "OFF"};
        for (int i = 0; i < 4; i++) {
            int y = 68 + i * 14; bool on = i == cursor;
            if (on) panel(12, y - 4, 104, 13, 1, PLUM, FX_A);
            if (i == 3) { centre("PLAY!", y, on ? GOLD : AQUA); break; }
            int x = 106 - text35Width(values[i]);
            text35(18, y, labels[i], on ? WHITE : CHROME); text35(x, y, values[i], on ? GOLD : WHITE);
            if (on) { text35(x - 6, y, "<", AQUA); text35(109, y, ">", AQUA); }
        }
        return;
    }
    if (screen == VERSUS) {
        hud::neonTitle("YOU VS", 64, 8, 3);
        rivals::portrait(settings.rival, 40, 34, rivals::CALM, 512);
        centre(rivals::ROSTER[settings.rival].name, 87, teamCol(1));
        centre(rivals::bark(settings.rival, rivals::HELLO, 0), 98, WHITE);
        centre("2 ON 2 - FOUR QUARTERS", 114, GOLD); return;
    }
    bool won = g.score[0] > g.score[1], tie = g.score[0] == g.score[1];
    hud::neonTitle(tie ? "DRAW" : won ? "YOU WIN!" : g.score[1] - g.score[0] <= 3 ? "SO CLOSE!" : "REMATCH?", 64, 10, 3);
    rivals::portrait(settings.rival, 40, 35, tie ? rivals::CALM : won ? rivals::CROSS : rivals::HAPPY, 512);
    number(35, 89, g.score[0], teamCol(0)); centre("-", 89, CHROME); number(82, 89, g.score[1], teamCol(1));
    centre(tie ? "NOTHING IN IT." : rivals::bark(settings.rival, won ? rivals::LOSE : rivals::WIN, 0), 102, GOLD);
    centre("A AGAIN  B MENU", 117, WHITE);
    pop::draw();
}
bool debugCommand(char cmd, const char *args) {
#if CHGAME_DEBUG
    if (cmd == 'I') {          // camera telemetry for simulator framing checks
        char buf[80], *p = fmtStr(buf, "CAM ");
        int v[] = {cameraX, cameraY, cameraScale};
        for (int i = 0; i < 3; i++) { p = fmtInt(p, v[i]); *p++ = ' '; }
        fmtStr(p, "\n"); dbg::print(buf); return true;
    }
    if (cmd == 'H') {          // screen phase score score clock quarter shot-clock owner ball p0.x p0.act p1.x p2.x
        char buf[100], *p = fmtStr(buf, "STATE ");
        int v[] = {screen, g.phase, g.score[0], g.score[1], g.clock, g.quarter, g.shotClock, g.owner, g.ball.state, g.p[0].x, g.p[0].act, g.p[1].x, g.p[2].x};
        for (int i = 0; i < 13; i++) { p = fmtInt(p, v[i]); *p++ = ' '; }
        fmtStr(p, "\n"); dbg::print(buf); return true;
    }
    if (cmd == 'C') { autoplay = args[0] != '0'; g.cpu = autoplay; return true; }
    if (cmd == 'E') {           // E <event> [who]: show an event's feedback (scripts)
        int e = 0; const char *q = args; while (*q >= '0' && *q <= '9') e = e * 10 + *q++ - '0';
        showEvent((uint8_t)e, q[0] == ' ' ? q[1] - '0' : 0); return true;
    }
    if (cmd == 'J') {
        if (args[0] == 'P') {   // JP[seed]: a match, a chosen one if a seed is given
            uint32_t n = 0; for (const char *q = args + 1; *q >= '0' && *q <= '9'; q++) n = n * 10 + *q - '0';
            if (n) seed = n - chgame.frameCount;
            startMatch();
        }
        if (args[0] == 'G') screen = PLAY;
        if (args[0] == 'M') toMenu();
        if (args[0] == 'T') titleStart();
        if (args[0] == 'L') { g.phase = LIVE; g.horn = false; g.quarter = (uint8_t)(args[1] - '0'); g.clock = 60; g.score[0] = 21; g.score[1] = 19; }  // the last seconds of quarter n, two up
        if (args[0] == 'R') { g.score[0] = args[1] - '0'; g.score[1] = args[2] - '0'; g.phase = FINAL; over = 1; }  // the result of a 2-3, say
        if (args[0] == 'D') {   // a drive: you have the ball at the top of the key, live
            g.phase = LIVE; g.phaseT = 100; g.p[0].x = W - RIM_X - 2600; g.p[0].y = RIM_Y + 200; g.p[0].act = RUN; g.p[0].z = 0;
            g.p[2].x = W - RIM_X - 1400; g.p[2].y = RIM_Y; g.p[3].x = W - 2000; g.p[3].y = 900; g.p[1].x = W - 2600; g.p[1].y = 3000;
            for (int i = 1; i < 4; i++) { g.p[i].act = RUN; g.p[i].z = 0; }
            give(g, 0);
        }
        return true;
    }
#else
    (void)cmd; (void)args;
#endif
    return false;
}
}
