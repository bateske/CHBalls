// BLAirHockey's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Hockey.h"
#include "Rink.h"
#include "Sounds.h"
#include "Save.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"
#include "Logo.h"

namespace screens {

using hockey::Game;
using hockey::W;
using hockey::L;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };
enum Phase : uint8_t { SERVE, LIVE, GOAL };

static const uint8_t WATCH_A = rivals::VEX, WATCH_B = rivals::PIXEL;    // the watch mode's pair

static Scr scr = TITLE;
static Phase phase = SERVE;
static Game g;
static hockey::Brain brain[2];
static bool view3d = false;
static bool autopilot = false;          // debug: the AI plays your mallet
static view::Cam cam, camFrom;
static int32_t camX = W / 2, camY = 170;    // where the rink cam follows (mm)
static uint8_t camT = 255;              // goal cam blend 0..255
static fix::M3 knob[2];
static int16_t trailX[rink::TRAIL], trailY[rink::TRAIL];
static uint8_t trailN;
static uint16_t phaseT;
static uint8_t cursor;
static uint8_t hitstop;
static bool slowmo;
static uint8_t slowTick;
static uint8_t scorer, winner;
static bool exploded;
static uint32_t seed = 12345;
static bool saveSoon;                   // store the settings at the next render (flash writes use the flush's scratch)
static uint8_t run;                     // your goals in a row (the streak's banners and pops grow)
// What a first-timer has done since power-on: each prompt shows until its thing is done.
enum : uint8_t { T_MOVED = 1, T_LUNGED = 2, T_SCORED = 4 };
static uint8_t taught;

static bool watching() { return savegame::s.rival == WATCH; }
static uint8_t rivalOf(uint8_t p) {
    if (watching()) return p ? WATCH_B : WATCH_A;
    return p ? savegame::s.rival : 0xFF;
}
static const char *playerName(uint8_t p) {
    uint8_t r = rivalOf(p);
    return r < rivals::COUNT ? rivals::ROSTER[r].name : "YOU";
}
static uint8_t playerColour(uint8_t p) {
    uint8_t r = rivalOf(p);
    if (r >= rivals::COUNT) return AQUA;
    const rivals::Rival &v = rivals::ROSTER[r];
    // never two mallets the same colour: an aqua rival plays in their accent
    return (v.colour == AQUA && p == 1) ? v.accent : v.colour;
}
static bool humanSide(uint8_t p) { return p == 0 && !watching(); }

static void sfx(Sfx s) { audio::sfx(s); }

// ------------------------------------------------------------------ cameras

static void goalCam(view::Cam &c, uint8_t end) {
    // swing round to the slot that was scored in
    fix::V3 t = {W / 2, end ? L - 120 : 120, 0};
    c.cx = 64; c.cy = 60;
    c.orbit(t, end ? 16384 : 49152, 6200, 820, 98);
}

static void updateCam() {
    const hockey::Body &m = g.mallet[0];
    camX += ((m.x >> 8) - camX) / 6;
    camY += ((m.y >> 8) - camY) / 4;
    if (!view3d) { rink::topCam(cam); return; }
    view::Cam want;
    rink::rinkCam(want, camX, camY);
    if (phase == GOAL && scr == PLAY) {
        // the goal cam: blend from the rink cam to the scored-in slot and hold
        if (camT == 255 && phaseT < 4) { camFrom = want; camT = 0; }
        view::Cam gc;
        goalCam(gc, scorer == 0 ? 1 : 0);
        if (camT < 255) camT = camT > 255 - 10 ? 255 : (uint8_t)(camT + 10);
        int e = fx::ease(fx::IN_OUT, camT, 255);
        // swoop back for the serve over the last 30 ticks
        if (phaseT > 80) e = e * (110 - (int)phaseT) / 30;
        if (e < 0) e = 0;
        cam = view::blend(want, gc, e);
        return;
    }
    camT = 255;
    cam = want;
}

// ------------------------------------------------------------------ flow

static void resetTrail() {
    trailN = 0;
    for (uint8_t i = 0; i < rink::TRAIL; i++) { trailX[i] = (int16_t)(g.puck.x >> 8); trailY[i] = (int16_t)(g.puck.y >> 8); }
}

static void startServe(uint8_t to) {
    hockey::serve(g, to, 50);
    phase = SERVE;
    phaseT = 0;
    slowmo = false;
    resetTrail();
    if (g.score[0] == hockey::TO_WIN - 1 || g.score[1] == hockey::TO_WIN - 1)
        fx::banner("MATCH POINT!", fx::B_GOLD, 40, 50);
}

static void setupBrains() {
    uint8_t lv = savegame::s.level;
    for (uint8_t p = 0; p < 2; p++) {
        uint8_t r = rivalOf(p);
        if (r >= rivals::COUNT) r = rivals::PIXEL;          // the autopilot plays like PIXEL
        const rivals::Rival &v = rivals::ROSTER[r];
        uint8_t sk = hockey::brainSkill(rivals::skill(r, rivals::ARCADE, lv));
        if (rivalOf(p) >= rivals::COUNT) sk = 220;
        hockey::brainInit(brain[p], sk, v.power, v.nerve, seed * (p + 3) + 17);
    }
}

static void newMatch() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    hockey::newMatch(g, 0);
    setupBrains();
    g.assist = savegame::s.level == 0 && !watching();      // EASY's assists for you (Hockey.h)
    for (uint8_t p = 0; p < 2; p++) knob[p].identity();
    fx::clear();
    pop::clear();
    run = 0;
    neon::begin(neon::ICE);
    neon::setCycle(neon::SWEEP);
    view3d = savegame::s.view3d;
    camX = W / 2; camY = 170;
    camT = 255;
    hitstop = 0;
    phase = SERVE;
    phaseT = 0;
    slowmo = false;
    resetTrail();
    updateCam();
    scr = watching() ? PLAY : VERSUS;
}

// The versus card: you against the rival, before every match.
static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 20 && chgame.justPressed(A_BUTTON))) { scr = PLAY; phaseT = 0; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::VERSUS);
}

static void versusRender(uint32_t frame) {
    uint8_t id = savegame::s.rival;
    const rivals::Rival &r = rivals::ROSTER[id];
    gfx_clear(INK);
    int slide = phaseT < 16 ? (16 - phaseT) * 8 : 0;
    for (int y = 0; y < 128; y++) {
        int split = 70 - y / 4;
        gfx_hline(-slide, y, split, NIGHT);
        gfx_hline(split + 2 + slide, y, 128 - split, (y >> 2) & 1 ? PLUM : NIGHT);
        gfx_pixel(split, y, FX_A);
    }
    rivals::portrait(id, 70 + slide, 24, phaseT > 90 ? rivals::HAPPY : rivals::CALM, 512);
    text35x2(76 + slide, 78, r.name, playerColour(1));
    text35x2(10 - slide, 30, "YOU", AQUA);
    text35(10 - slide, 46, "FIRST TO 7", CHROME);
    static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};
    text35(10 - slide, 54, LEVELS[savegame::s.level], VIOLET);
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(id, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

static void endMatch(uint8_t who) {
    winner = who;
    scr = OVER;
    phaseT = 0;
    slowmo = false;
    neon::setCycle(neon::SWEEP);
    if (!watching()) {
        if (who == 0) savegame::s.wins[savegame::s.rival]++;
        else savegame::s.losses[savegame::s.rival]++;
        if (who == 0) savegame::s.streak++;
        else savegame::s.streak = 0;
        saveSoon = true;
    }
    if (watching()) {
        fx::banner(who ? "LIAM WINS!" : "VEX WINS!", fx::B_CYAN, 16, 255);
        sfx(Sfx::WIN);
    } else if (who == 0) {
        fx::banner("YOU WIN!", fx::B_RAINBOW, 16, 255);
        pop::fountain(64, 60, 30);
        pop::rainbow(64, 70, 20);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner("YOU LOSE", fx::B_RED, 16, 255);
        sfx(Sfx::LOSE);
    }
}

// ------------------------------------------------------------------ the show

static void explode() {
    exploded = true;
    uint8_t end = scorer == 0 ? 1 : 0;
    int x, y;
    if (rink::screenOf(cam, W / 2, end ? L : 0, 0, x, y)) {
        x = fix::clamp(x, 8, 120); y = fix::clamp(y, 8, 120);
        if (humanSide(1 - scorer)) {
            // they scored on you: a burst in their colour, no rainbow
            pop::burst(x, y, 14, 30, playerColour(scorer));
        } else {
            // a goal for you (or in a watched match): the rainbow, bigger with the streak
            pop::rainbow(x, y, (uint8_t)(18 + 6 * (run < 3 ? run : 3)));
            pop::burst(x, y, 8, 40, WHITE);
        }
    }
    fx::shake((uint8_t)(18 + 4 * (run < 3 ? run : 3)), 3);
}

static void goal(uint8_t who) {
    scorer = who;
    phase = GOAL;
    phaseT = 0;
    exploded = false;
    slowmo = false;
    hitstop = 5;
    const char *b = g.last == who && g.banks ? "BANK SHOT!" : "GOAL!";
    if (humanSide(who)) {
        // your goals in a row get louder; the first one ever gets its own
        run++;
        if (!(taught & T_SCORED)) { taught |= T_SCORED; b = "FIRST GOAL!"; }
        else if (run >= 4) b = "ON FIRE!";
        else if (run == 3) b = "HAT TRICK!";
        else if (run == 2) b = "DOUBLE!";
        audio::led(audio::LED_PARTY);
    } else if (humanSide(1 - who)) run = 0;
    fx::banner(b, humanSide(1 - who) ? fx::B_RED : fx::B_RAINBOW, view3d ? 100 : 46, 90);
    neon::setCycle(neon::STROBE);
    pal::flash(NIGHT, who == 0 ? 0x3FC : 0xF37, 8);
    if (humanSide(1 - who)) sfx(Sfx::CONCEDE);
    else sfx(Sfx::GOAL);
    if (!view3d) explode();
}

static void showEvents(uint8_t prevLast) {
    for (uint8_t i = 0; i < g.nev; i++) {
        const hockey::Event &e = g.ev[i];
        int x, y;
        bool on = rink::screenOf(cam, e.x, e.y, 10, x, y);
        switch (e.type) {
        case hockey::E_SMASH:
            // the smash: freeze a beat, shake, sparks
            hitstop = e.speed > 56 * 256 ? 5 : 3;
            fx::shake(e.speed > 56 * 256 ? 10 : 6, 2);
            pal::flash(NIGHT, 0x95F, 4);
            sfx(Sfx::SMASH);
            if (on) pop::burst(x, y, e.speed > 56 * 256 ? 10 : 6, e.speed > 56 * 256 ? 30 : 22, WHITE);
            if (on && e.speed > 56 * 256) fx::floatText("SMASH!", x, y - 6, GOLD);
            break;
        case hockey::E_MALLET:
            if (e.speed > 2 * 256) {
                audio::sfx(Sfx::HIT, (uint8_t)(e.speed > 20 * 256 ? 0 : e.speed > 8 * 256 ? 3 : 7));
                if (on && e.speed > 20 * 256) pop::burst(x, y, e.speed > 40 * 256 ? 5 : 3, 14, playerColour(e.who));
            }
            if (e.who == 0 || watching()) {
                // a save: a hard shot stopped near your own goal
                int32_t my = g.mallet[e.who].y >> 8;
                bool home = e.who ? my > L - 420 : my < 420;
                if (prevLast == 1 - e.who && e.speed > 36 * 256 && home && on) {
                    fx::floatText("SAVE!", x, y - 8, AQUA);
                    pop::burst(x, y, 6, 20, AQUA);
                }
            }
            break;
        case hockey::E_WALL:
            if (e.speed > 5 * 256) sfx(Sfx::WALL);
            if (on && e.speed > 30 * 256) pop::burst(x, y, 2, 12, FX_A);
            break;
        case hockey::E_POST:
            sfx(Sfx::POST);
            if (on) pop::burst(x, y, 5, 18, GOLD);
            // your shot off their post and back out: a near miss
            if (on && e.speed > 15 * 256)
                fx::floatText(humanSide(g.last) && e.y > L / 2 && g.puck.vy < 0 ? "SO CLOSE!" : "POST!", x, y - 8, GOLD);
            break;
        case hockey::E_LUNGE:
            sfx(Sfx::LUNGE);
            if (humanSide(e.who)) taught |= T_LUNGED;
            break;
        }
    }
}

// Is the puck about to decide the match? (slow motion)
static bool deciding() {
    if (g.score[0] < hockey::TO_WIN - 1 && g.score[1] < hockey::TO_WIN - 1) return false;
    const hockey::Body &b = g.puck;
    int32_t x = b.x >> 8, y = b.y >> 8;
    if (hockey::speed(b) < 18 * 256) return false;
    for (uint8_t end = 0; end < 2; end++) {
        if (g.score[1 - end] < hockey::TO_WIN - 1) continue;     // the shooter at y=0's end scores at L
        int32_t line = end ? L : 0, dist = end ? L - y : y;
        bool toward = end ? b.vy > 0 : b.vy < 0;
        if (!toward || dist > 380) continue;
        int32_t cx = hockey::predictX(x, y, b.vx, b.vy, line);
        if (cx > hockey::G0 + hockey::PR / 2 && cx < hockey::G1 - hockey::PR / 2) return true;
    }
    return false;
}

// After a tick: the mallets' knobs roll, and the puck leaves its trail.
static void follow() {
    for (uint8_t p = 0; p < 2; p++) {
        const hockey::Body &m = g.mallet[p];
        int32_t s = hockey::speed(m);
        if (s < 64) continue;
        int32_t ax = (-m.vy * 16384) / s, ay = (m.vx * 16384) / s;
        int32_t ang = (s * 64) / 32;            // distance / knob radius, Q14 radians
        while (ang > 6000) { fix::roll(knob[p], ax, ay, 6000); ang -= 6000; }
        fix::roll(knob[p], ax, ay, ang);
        if ((g.ticks & 31) == p) fix::orthonormalise(knob[p]);
    }
    // the trail: the puck's last positions, drawn while it is fast
    for (uint8_t i = rink::TRAIL - 1; i > 0; i--) { trailX[i] = trailX[i - 1]; trailY[i] = trailY[i - 1]; }
    trailX[0] = (int16_t)(g.puck.x >> 8); trailY[0] = (int16_t)(g.puck.y >> 8);
    int32_t sp = hockey::speed(g.puck) >> 8;
    uint8_t want = (uint8_t)fix::clamp((sp - 18) / 5, 0, rink::TRAIL);
    trailN = want > trailN ? want : trailN > 0 ? trailN - 1 : 0;
}

// ------------------------------------------------------------------ play

static bool lungeQ;                     // a lunge pressed during hitstop or a slow-motion skip: kept for the next tick

static hockey::Pad humanPad() {
    hockey::Pad p = {0, 0, false};
    int8_t ax = chgame.pressed(RIGHT_BUTTON) ? 127 : chgame.pressed(LEFT_BUTTON) ? -127 : 0;
    int8_t ay = chgame.pressed(UP_BUTTON) ? 127 : chgame.pressed(DOWN_BUTTON) ? -127 : 0;
    if (ax && ay) { ax = (int8_t)(ax * 181 / 256); ay = (int8_t)(ay * 181 / 256); }
    p.ax = ax; p.ay = ay;
    p.lunge = lungeQ;
    lungeQ = false;
    return p;
}

static void playUpdate() {
    phaseT++;
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return; }
    if (chgame.justPressed(SELECT_BUTTON)) {
        view3d = !view3d;
        savegame::s.view3d = view3d;
        sfx(Sfx::CURSOR);
    }
    if (chgame.justPressed(A_BUTTON) || chgame.justPressed(B_BUTTON)) lungeQ = true;
    if (hitstop) { hitstop--; return; }
    bool dec = phase == LIVE && deciding();
    if (dec != slowmo) {
        slowmo = dec;
        neon::setCycle(dec ? neon::STROBE : neon::SWEEP);
    }
    if (slowmo && (++slowTick % 3) != 0) return;
    if (phase == GOAL) {
        if (view3d && !exploded && phaseT >= 24) explode();
        // A or B cuts the celebration short (the rink cam still swoops back)
        if (lungeQ && phaseT >= 30 && phaseT < 80) {
            phaseT = view3d ? 80 : 110;
            fx::banner("", fx::B_RAINBOW, 0, 1);         // and the banner with it
        }
        lungeQ = false;
        if (phaseT > 110) {
            neon::setCycle(neon::SWEEP);
            if (g.score[scorer] >= hockey::TO_WIN) { endMatch(scorer); return; }
            startServe((uint8_t)(1 - scorer));
        }
        return;
    }
    hockey::Pad pads[2];
    pads[0] = (watching() || autopilot) ? hockey::think(brain[0], g, 0) : humanPad();
    lungeQ = false;
    pads[1] = hockey::think(brain[1], g, 1);
    uint8_t prevLast = g.last;
    int8_t r = hockey::tick(g, pads);
    showEvents(prevLast);
    follow();
    if (!watching() && (pads[0].ax || pads[0].ay)) taught |= T_MOVED;
    // a lunging mallet sheds dots in its colour
    for (uint8_t p = 0; p < 2; p++) {
        int x, y;
        if (g.lunge[p] && rink::screenOf(cam, g.mallet[p].x >> 8, g.mallet[p].y >> 8, 0, x, y)) pop::trail(x, y, playerColour(p));
    }
    if (phase == SERVE && !g.frozen) { phase = LIVE; phaseT = 0; sfx(Sfx::SERVE); }
    // the possession clock's last three seconds tick
    uint16_t left = hockey::HOLD - g.hold;
    if (g.live && left <= hockey::HOLD_SHOW && left % 60 == 0) sfx(Sfx::CURSOR);
    if (r >= hockey::TIME0) {
        // held too long: the puck passes to the other side
        uint8_t held = (uint8_t)(r - hockey::TIME0);
        fx::banner("TOO SLOW!", humanSide(held) ? fx::B_RED : fx::B_CYAN, view3d ? 100 : 46, 50);
        sfx(Sfx::DENY);
        startServe(hockey::serveAfter(r));
    } else if (r >= 0) goal((uint8_t)r);
}

// ------------------------------------------------------------------ drawing

static void scene(rink::Scene &s) {
    s.g = &g;
    s.colour[0] = playerColour(0);
    s.colour[1] = playerColour(1);
    s.knob = knob;
    for (uint8_t i = 0; i < rink::TRAIL; i++) { s.trailX[i] = trailX[i]; s.trailY[i] = trailY[i]; }
    s.trail = phase == GOAL ? 0 : trailN;
    s.grid = scr != TITLE;
    s.puck = g.live;
    s.flashGoal = phase == GOAL ? (uint8_t)(scorer == 0 ? 2 : 1) : 0;
    // the lunge would home on the puck now: show its reach
    int32_t dx = (g.puck.x - g.mallet[0].x) >> 8, dy = (g.puck.y - g.mallet[0].y) >> 8;
    s.reach = humanSide(0) && phase == LIVE && !g.cool[0] && !g.lunge[0] && fix::hypot(dx, dy) <= hockey::reach(g, 0);
}

static void bigScore(int x, int y, uint8_t v, uint8_t c) {
    char buf[4];
    char *p = fmtInt(buf, v);
    *p = 0;
    text35x2(x, y, buf, c);
}

static void lungePip(int x, int y) {
    if (watching()) return;
    bool ready = !g.cool[0];
    gfx_fillCircle(x, y, 3, ready ? AQUA : NIGHT);
    gfx_circle(x, y, 3, ready ? WHITE : PLUM);
    if (!ready) {
        // refilling: a sweep round the pip
        int k = (hockey::LUNGE_COOL - g.cool[0]) * 7 / hockey::LUNGE_COOL;
        gfx_vline(x, y + 3 - k, k, VIOLET);
    }
}

static void hudTop() {
    // the strategy view's two columns: the rival up top, you below, the speed meter right
    uint8_t r1 = rivalOf(1), r0 = rivalOf(0);
    rivals::portrait(r1, 1, 2, g.score[1] > g.score[0] ? rivals::HAPPY : g.score[1] < g.score[0] ? rivals::CROSS : rivals::CALM);
    text35(2, 28, playerName(1), playerColour(1));
    bigScore(6, 37, g.score[1], playerColour(1));
    if (r0 < rivals::COUNT) {
        rivals::portrait(r0, 1, 78, g.score[0] > g.score[1] ? rivals::HAPPY : rivals::CALM);
    } else {
        text35(2, 96, "A/B", CHROME);
        text35(2, 103, "LUNGE", CHROME);
        lungePip(20, 89);
    }
    bigScore(6, 110, g.score[0], playerColour(0));
    text35(2, 122, playerName(0), playerColour(0));
    // the puck's speed: a neon column
    int32_t sp = hockey::speed(g.puck);
    int h = (int)(sp * 84 / hockey::MAXP);
    text35(106, 4, "SPD", CHROME);
    gfx_rect(109, 11, 9, 88, VIOLET);
    gfx_fillRect(110, 12, 7, 86, INK);
    for (int i = 0; i < h; i += 2) {
        uint8_t c = i < 40 ? AQUA : i < 64 ? GOLD : HOT;
        gfx_hline(111, 96 - i, 5, c);
    }
    // your fastest shot this match
    if (g.top[0]) gfx_hline(108, 96 - (int)(g.top[0] * 84 / hockey::MAXP), 11, FX_B);
    text35(105, 104, "TO", CHROME);
    text35(115, 104, "7", GOLD);
}

static void hud3d() {
    dither(0, 0, 128, 10, INK, 0);
    char buf[16], *p;
    p = fmtStr(buf, playerName(0)); *p++ = ' '; p = fmtInt(p, g.score[0]); *p = 0;
    text35(2, 2, buf, playerColour(0));
    p = fmtInt(buf, g.score[1]); *p++ = ' '; p = fmtStr(p, playerName(1)); *p = 0;
    text35(126 - text35Width(buf), 2, buf, playerColour(1));
    lungePip(8, 118);
}

// A first-timer's prompts, by your mallet, each until you have done it:
// arrows either side to drive it, then "A" when the reach ring says a lunge would land.
static void prompts(const rink::Scene &s, uint32_t frame) {
    if (watching() || (taught & (T_MOVED | T_LUNGED)) == (T_MOVED | T_LUNGED) || !((frame >> 3) & 1)) return;
    int x, y;
    if (!rink::screenOf(cam, g.mallet[0].x >> 8, g.mallet[0].y >> 8, 0, x, y)) return;
    int k = view3d ? 6 : 0;                     // the rink cam's mallet is bigger
    if (!(taught & T_MOVED)) {
        text35x2s(x - 16 - k, y - 5 - k, "<", GOLD);
        text35x2s(x + 10 + k, y - 5 - k, ">", GOLD);
    } else if (s.reach) {
        text35x2s(x + 9 + k, y - 14 - k, "A", GOLD);
    }
}

static void playRender(uint32_t frame) {
    rink::Scene s;
    scene(s);
    rink::draw(cam, s, frame);
    pop::draw();
    fx::drawFloats();
    prompts(s, frame);
    if (view3d) hud3d();
    else hudTop();
    if (phase == LIVE && g.live && g.hold + hockey::HOLD_SHOW >= hockey::HOLD) {
        // the possession clock: 3, 2, 1 over the puck
        int x, y;
        if (rink::screenOf(cam, g.puck.x >> 8, g.puck.y >> 8, 0, x, y)) {
            char d[2] = {(char)('0' + (hockey::HOLD - g.hold + 59) / 60), 0};
            text35x2(x - 3, y - (view3d ? 22 : 16), d, GOLD);
        }
    }
    if (phase == SERVE && scr == PLAY && ((frame >> 3) & 1)) {
        int x, y;
        if (rink::screenOf(cam, g.puck.x >> 8, g.puck.y >> 8, 0, x, y))
            text35(x - text35Width("READY") / 2, y + (view3d ? -14 : 6), "READY", WHITE);
    }
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

// The title is the game itself: two mallets at it by themselves, seen from
// a camera that sways behind one end. A goal pops, and they serve again.
static void titleServe(uint8_t to) {
    hockey::serve(g, to, 24);
    phase = SERVE;
    phaseT = 0;
    resetTrail();
}

static void titleStart() {
    hockey::newMatch(g, 0);
    for (uint8_t p = 0; p < 2; p++) {
        knob[p].identity();
        hockey::brainInit(brain[p], 150, 190, 160, seed + p * 77);
    }
    fx::clear();
    pop::clear();
    titleServe(0);
    scr = TITLE;
}

static void titleUpdate() {
    phaseT++;
    view::Cam &c = cam;
    c.cx = 64; c.cy = 88;
    c.orbit(fix::V3{W / 2 + (((g.puck.x >> 8) - W / 2) >> 3), L * 3 / 8, 0},
            (uint16_t)(16384 + fix::sin16((uint16_t)(chgame.frameCount * 85)) * 5 / 16), 4300, 1400, 116);
    if (phase == GOAL) {
        if (phaseT > 70) titleServe((uint8_t)(1 - scorer));
        return;
    }
    hockey::Pad pads[2] = {hockey::think(brain[0], g, 0), hockey::think(brain[1], g, 1)};
    int8_t r = hockey::tick(g, pads);
    follow();
    if (r >= hockey::TIME0) titleServe(hockey::serveAfter(r));
    else if (r >= 0) {
        int x, y;
        scorer = (uint8_t)r;
        phase = GOAL;
        phaseT = 0;
        if (rink::screenOf(cam, W / 2, r ? 0 : L, 0, x, y)) pop::rainbow(x, y);
    }
}

// The cover's lettering, its two words one over the other.
__attribute__((noinline)) static void lettering(int y) {
    hud::logo(LOGO, y);
    hud::logo(LOGO2, y + 18);
}

static void titleRender(uint32_t frame) {
    rink::Scene s;
    scene(s);
    s.colour[0] = AQUA; s.colour[1] = HOT;
    rink::draw(cam, s, frame);
    pop::draw();
    lettering(8);
    hud::pressA(118, frame);
}

static void menuUpdate() {
    Settings &s = savegame::s;
    const uint8_t ROWS = 5;
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + ROWS - 1) % ROWS); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % ROWS); sfx(Sfx::CURSOR); }
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Sfx::CURSOR);
        switch (cursor) {
        case 0: s.rival = (uint8_t)((s.rival + 7 + d) % 7); break;
        case 1: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 2: s.view3d = (uint8_t)(s.view3d ^ 1); break;
        case 3: s.sound = (uint8_t)(s.sound ^ 1); audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 4) { sfx(Sfx::SELECT); saveSoon = true; newMatch(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 4; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { saveSoon = true; titleStart(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    lettering(3);
    Settings &s = savegame::s;
    const char *val[5] = {s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : "WATCH", LEVELS[s.level],
                          s.view3d ? "RINK CAM" : "TOP", s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[5] = {"RIVAL", "LEVEL", "VIEW", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 5; i++) {
        int y = 47 + i * 12;
        bool on = cursor == i;
        int t = y - 3 - (i == 4), h = i == 4 ? 14 : 11;      // PLAY! is twice as tall
        if (on) { fillRound(4, t, 120, h, 2, PLUM); roundRect(4, t, 120, h, 2, FX_A); }
        if (i == 4) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        uint8_t vc = i == 0 && s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].colour : AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    if (s.rival < rivals::COUNT) rivals::portrait(s.rival, 52, 104, cursor == 4 ? rivals::HAPPY : rivals::CALM);
    if (s.rival < rivals::COUNT) {
        char buf[24];
        char *p = buf;
        p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 121, "RECORD", VIOLET);
        text35(32, 121, buf, WHITE);
        const char *hi = rivals::bark(s.rival, rivals::HELLO, (uint8_t)(frame >> 8));
        text35(124 - text35Width(hi), 121, hi, rivals::ROSTER[s.rival].colour);
    } else {
        text35(64 - text35Width("VEX V LIAM") / 2, 121, "VEX V LIAM", VIOLET);
    }
}

// ------------------------------------------------------------------ pause & over

static void pauseUpdate() {
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + 3) % 4); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % 4); sfx(Sfx::CURSOR); }
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        switch (cursor) {
        case 0: scr = PLAY; break;
        case 1: view3d = !view3d; savegame::s.view3d = view3d; scr = PLAY; break;
        case 2: newMatch(); break;
        case 3: scr = MENU; cursor = 0; neon::setCycle(neon::SWEEP); saveSoon = true; break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(24, 34, 80, 62, 3, NIGHT, VIOLET);
    static const char *const ITEMS[4] = {"RESUME", "VIEW", "RESTART", "QUIT"};
    for (uint8_t i = 0; i < 4; i++) {
        int y = 42 + i * 12;
        if (cursor == i) fillRound(28, y - 2, 72, 9, 2, PLUM);
        text35(64 - text35Width(ITEMS[i]) / 2, y, ITEMS[i], cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    phaseT++;
    if (phaseT > 40 && chgame.justPressed(A_BUTTON)) { neon::setCycle(neon::SWEEP); sfx(Sfx::SELECT); newMatch(); }
    if (phaseT > 40 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    rink::Scene s;
    scene(s);
    rink::draw(cam, s, frame);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    if (!watching()) {
        uint8_t id = savegame::s.rival;
        rivals::portrait(id, 52, 30, winner == 1 ? rivals::HAPPY : rivals::CROSS);
    }
    panel(6, 58, 116, 66, 3, NIGHT, playerColour(winner));
    char buf[24], *p;
    bigScore(42, 63, g.score[0], playerColour(0));
    text35x2(60, 63, "-", CHROME);
    bigScore(76, 63, g.score[1], playerColour(1));
    for (uint8_t q = 0; q < 2; q++) {
        int y = 78 + q * 8;
        text35(12, y, playerName(q), playerColour(q));
        p = buf; p = fmtInt(p, g.hits[q]); p = fmtStr(p, " HITS"); *p = 0;
        text35(46, y, buf, CHROME);
        p = buf; p = fmtInt(p, g.smashes[q]); p = fmtStr(p, " SMASH"); *p = 0;
        text35(116 - text35Width(buf), y, buf, WHITE);
    }
    if (!watching()) {
        uint8_t id = savegame::s.rival;
        const char *b = rivals::bark(id, winner == 1 ? rivals::WIN : rivals::LOSE, (uint8_t)g.hits[0]);
        if (winner == 0 && savegame::s.streak > 1 && ((frame >> 4) & 1)) {
            p = fmtStr(buf, "WIN STREAK "); p = fmtInt(p, savegame::s.streak); *p = 0;
            text35(64 - text35Width(buf) / 2, 97, buf, GOLD);
        } else if (winner == 1 && ((frame >> 6) & 1)) {
            // a loss: the rival's jibe, then how to win the next one
            text35(64 - text35Width("TIP: A IN THE RING") / 2, 97, "TIP: A IN THE RING", AQUA);
        } else {
            text35(64 - text35Width(b) / 2, 97, b, rivals::ROSTER[id].colour);
        }
    }
    if (phaseT > 40) text35(64 - text35Width("A AGAIN  B MENU") / 2, 110, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(neon::ICE);
    titleStart();
}

void update() {
    neon::tick();
    fx::update();
    if (scr != PAUSE) pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 4; sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    case VERSUS: versusUpdate(); break;
    }
}

void render(uint32_t frame) {
    if (saveSoon) { saveSoon = false; savegame::store(); }
    switch (scr) {
    case TITLE: titleRender(frame); break;
    case MENU: menuRender(frame); break;
    case PLAY: playRender(frame); break;
    case PAUSE: pauseRender(frame); break;
    case OVER: overRender(frame); break;
    case VERSUS: versusRender(frame); break;
    }
}

#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[64], *p = buf;
    switch (cmd) {
    case 'H':       // state: screen phase score0 score1 puck-x puck-y
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, g.score[0]); *p++ = ' ';
        p = fmtInt(p, g.score[1]); *p++ = ' ';
        p = fmtInt(p, g.puck.x >> 8); *p++ = ' ';
        p = fmtInt(p, g.puck.y >> 8); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P play (rival digit, 6 = watch), V view toggle
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') { titleStart(); taught = 0; }     // as at power-on: the prompts again
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            savegame::s.rival = (uint8_t)(args[1] >= '0' && args[1] <= '6' ? args[1] - '0' : rivals::PIXEL);
            seed = 12345;
            autopilot = false;
            newMatch();
        } else if (args[0] == 'V') { view3d = !view3d; savegame::s.view3d = view3d; }
        return true;
    case 'C':       // the computer plays your mallet: C 1 on, C 0 off
        autopilot = dbg::parseNum(args, 10) != 0;
        return true;
    case 'G':       // put the puck in a slot: G 0 you score, G 1 they score
        if (scr == PLAY && g.live) {
            uint8_t who = (uint8_t)dbg::parseNum(args, 10);
            g.frozen = 0;
            g.puck.x = (W / 2) * 256;
            g.puck.y = (who ? 60 : L - 60) * 256;
            g.puck.vx = 0;
            g.puck.vy = who ? -40 * 256 : 40 * 256;
        }
        return true;
    case 'R':       // set the score: R you them
        g.score[0] = (uint8_t)dbg::parseNum(args, 10);
        g.score[1] = (uint8_t)dbg::parseNum(args, 10);
        return true;
    case 'X': {     // the puck at x y moving vx vy (mm, mm/tick; 1000 = 0)
        g.frozen = 0;
        g.puck.x = (int32_t)dbg::parseNum(args, 10) * 256;
        g.puck.y = (int32_t)dbg::parseNum(args, 10) * 256;
        g.puck.vx = ((int32_t)dbg::parseNum(args, 10) - 1000) * 256;
        g.puck.vy = ((int32_t)dbg::parseNum(args, 10) - 1000) * 256;
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
