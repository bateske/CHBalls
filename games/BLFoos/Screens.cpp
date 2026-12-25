// BLFoos's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Foos.h"
#include "Field.h"
#include "Sounds.h"
#include "Save.h"
#include "Logo.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"

namespace screens {

using foos::Game;
using foos::W;
using foos::H;
using foos::RODS;
using foos::SIDE_RODS;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };

static const uint8_t ASSIST = 45;           // % speed of the rods the player is not holding
static const uint8_t SURFACES[3] = {neon::GRASS, neon::TEAL_FELT, neon::ARENA};

static Scr scr = TITLE;
static Game g;
static foos::Ai aiSt, aiSt0;
static bool view3d = true;
static bool autoP0;                         // debug: the AI plays side 0 too
static uint8_t autoSkill = 230;
static view::Cam cam;
static int32_t focusX = W / 2 * 16;         // Q4 mm
static int32_t focusY = (H / 2 - 30) * 16;
static int32_t zoom = 256;
static uint8_t active[2] = {2, 2};          // each side's held rod, 0..3
static uint8_t lock[2];                     // ticks a hand-picked rod stays held
static uint16_t phaseT;
static uint8_t cursor;
static uint8_t hitstop;
static uint8_t slow;                        // 0, or 1 + the side whose goal is under threat
static uint8_t slowLeft, slowTick, slowCool;
static uint16_t slowEv;
static uint8_t verdictT, verdictSide;       // the slow motion's banner, held back a moment
static uint16_t verdictEv;
static bool aStale;                         // the A that closed the pause menu or the card: no kick until it is let go
static uint8_t kickLatch;                   // a kick tapped during hitstop or slow motion still reaches a tick
static uint8_t strobeT;
static uint8_t reactT;                      // the rival's face after a goal
static uint8_t reactMoment;
static uint8_t overWait;
static uint8_t winner;
static uint32_t seed = 12345;
static bool wantSave;                      // saved after gfx_wait (the save borrows the flush's scratch)
static uint8_t streak;                      // goals in a row by side 0 (vs a rival): the cheer grows
// First-time prompts (this power-on): each shows until the player has done it.
enum : uint8_t { L_SLIDE = 1, L_KICK = 2, L_POWER = 4 };
static uint8_t learned;
static uint8_t kicks;                       // side 0's swing contacts: the "A!" cue near the ball shows for the first few

static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static const char *sideName(uint8_t s) {
    if (s == 0) return vsRival() ? "YOU" : "P1";
    return vsRival() ? rivals::ROSTER[savegame::s.rival].name : "P2";
}
static uint8_t teamColour(uint8_t s) {
    if (s == 0) return AQUA;
    if (!vsRival()) return HOT;
    const rivals::Rival &r = rivals::ROSTER[savegame::s.rival];
    return r.colour == AQUA || r.colour == PEACH ? r.accent : r.colour;
}
static uint8_t target() { return savegame::s.target ? 10 : 5; }
static void sfx(Sfx s) { audio::sfx(s); }

// ------------------------------------------------------------------ camera

// Where the 3D camera looks: with the ball, in on a shot at goal and on a goal.
static void track() {
    int32_t want = W / 2, wantZoom = 256, lo = 330, hi = W - 330, wantY = H / 2 - 30, by = H / 2;
    if (foos::ballLive(g)) {
        const phys::Ball &b = g.balls[0];
        want = (b.x >> 8) + (b.vx * 10) / 256;
        by = b.y >> 8;
        wantY += (by - H / 2) / 4;
    }
    if (slow) {
        int32_t gx = slow == 1 ? 0 : W;
        want = (want + gx) / 2;
        wantY = (by + H / 2) / 2 - 40;
        wantZoom = 400;
        lo = 200; hi = W - 200;
    } else if (g.phase == foos::P_GOAL || g.phase == foos::P_OVER) {
        want = g.scorer == 0 ? W - 60 : 60;
        wantZoom = 380;
        lo = 210; hi = W - 210;
    }
    want = fix::clamp(want, lo, hi);
    focusX += (want * 16 - focusX) / 8;
    focusY += (wantY * 16 - focusY) / 12;
    zoom += (wantZoom - zoom) / 10;
}

static void updateCam() {
    if (!view3d) { field::topCam(cam); return; }
    track();
    field::tvCam(cam, focusX / 16, focusY / 16, zoom);
}

// ------------------------------------------------------------------ flow

static void newMatch() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    foos::newMatch(g, target(), seed);
    foos::aiReset(aiSt);
    foos::aiReset(aiSt0);
    aiSt.gentle = savegame::s.level == 0;   // EASY: the gentle rival
    fx::clear();
    pop::clear();
    streak = 0;
    neon::begin(SURFACES[savegame::s.table]);
    neon::setCycle(neon::SWEEP);
    view3d = savegame::s.view3d;
    active[0] = active[1] = 2;
    lock[0] = lock[1] = 0;
    slow = slowLeft = slowCool = verdictT = 0;
    hitstop = strobeT = reactT = overWait = 0;
    focusX = W / 2 * 16;
    focusY = (H / 2 - 30) * 16;
    zoom = 256;
    updateCam();
    scr = PLAY;
    phaseT = 0;
    if (vsRival()) scr = VERSUS;
}

static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 12 && chgame.justPressed(A_BUTTON))) { scr = PLAY; phaseT = 0; aStale = true; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::SMASH);
}

static void versusRender(uint32_t frame) {
    const rivals::Rival &r = rivals::ROSTER[savegame::s.rival];
    gfx_clear(INK);
    int slide = phaseT < 16 ? (16 - phaseT) * 8 : 0;
    for (int y = 0; y < 128; y++) {
        int split = 70 - y / 4;
        gfx_hline(-slide, y, split, NIGHT);
        gfx_hline(split + 2 + slide, y, 128 - split, (y >> 2) & 1 ? PLUM : NIGHT);
        gfx_pixel(split, y, FX_A);
    }
    rivals::portrait(savegame::s.rival, 70 + slide, 24, phaseT > 90 ? rivals::HAPPY : rivals::CALM, 512);
    text35x2(76 + slide, 78, r.name, teamColour(1));
    text35x2(10 - slide, 30, "YOU", AQUA);
    char buf[16], *p = buf;
    p = fmtStr(p, "FIRST TO "); p = fmtInt(p, target()); *p = 0;
    text35(10 - slide, 46, buf, CHROME);
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

static void endMatch() {
    winner = g.score[0] > g.score[1] ? 0 : 1;
    for (uint8_t i = 0; i < foos::NRODS; i++) { g.cmd[i].track = false; g.cmd[i].dir = 0; g.cmd[i].kick = false; }
    scr = OVER;
    phaseT = 0;
    slow = 0;
    bool humanWon = !vsRival() || winner == 0;
    if (vsRival()) {
        if (winner == 0) savegame::s.wins[savegame::s.rival]++;
        else savegame::s.losses[savegame::s.rival]++;
    }
    wantSave = true;
    if (humanWon) {
        fx::banner(vsRival() ? "YOU WIN!" : (winner ? "P2 WINS!" : "P1 WINS!"), fx::B_RAINBOW, 24, 255);
        pop::fountain(64, 56, 30);         // from the top of the result panel
        pop::rainbow(64, 40);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        // lost by one: say how near it was
        fx::banner(g.score[1] == g.score[0] + 1 ? "SO CLOSE!" : "YOU LOSE", fx::B_RED, 24, 255);
        sfx(Sfx::LOSE);
    }
}

// ------------------------------------------------------------------ the show

static void sparks(int32_t x, int32_t y, uint8_t n, int speed, uint8_t col) {
    int px, py;
    if (field::screenOf(cam, x, y, foos::R, px, py)) pop::burst(px, py, n, speed, col);
}

// The net bursts: a rainbow for your goal, the rival's colour for theirs.
static void netBurst(bool cheer) {
    int px, py;
    int32_t gx = g.scorer == 0 ? W + foos::GOAL_D / 2 : -foos::GOAL_D / 2;
    if (field::screenOf(cam, gx, H / 2, 40, px, py)) {
        // kept off the edge, so the whole burst is seen
        px = fix::clamp(px, 24, 104);
        py = fix::clamp(py, 66, 96);
        if (cheer) pop::rainbow(px, py, (uint8_t)(18 + streak * 4));
        pop::burst(px, py, cheer ? 4 : 16, 34, teamColour(g.scorer));
    }
}

static void goalShow() {
    uint8_t s = g.scorer;
    bool cheer = !vsRival() || s == 0;
    // goals in a row grow the cheer
    streak = vsRival() && s == 0 ? (uint8_t)(streak < 3 ? streak + 1 : 3) : 0;
    static const char *const CHEER[4] = {"GOAL!", "GOAL!", "DOUBLE!", "ON FIRE!"};
    fx::banner(CHEER[streak], cheer ? fx::B_RAINBOW : fx::B_RED, 48, 100);
    netBurst(cheer);
    if (cheer) hitstop = 6;                 // the net bulges: a beat
    fx::shake(18, 3);
    pal::flash(NIGHT, neon::BASE[teamColour(s)], 8);
    neon::setCycle(neon::STROBE);
    strobeT = 70;
    sfx(cheer ? Sfx::GOAL : Sfx::CONCEDE);
    audio::led(audio::LED_TRIPLE);
    if (vsRival()) { reactT = 110; reactMoment = s == 1 ? rivals::GOOD : rivals::MISS; }
    slow = 0;
    slowCool = 60;
}

static void showEvents() {
    uint16_t e = g.ev;
    if (slow) slowEv |= e;
    if (e & foos::EV_SERVE) {
        sfx(Sfx::SERVE);
        // the stakes: one goal from the end
        if (g.score[0] + 1 >= g.target || g.score[1] + 1 >= g.target) fx::banner("MATCH POINT", fx::B_GOLD, 58, 70);
    }
    if (e & foos::EV_KICK) {
        const foos::Rod &r = g.rods[g.kickRod];
        uint8_t side = RODS[g.kickRod].side;
        bool swing = r.state == foos::K_SWING || r.state == foos::K_RETURN;
        if (swing && g.kickSpeed > 8500) {
            sfx(Sfx::SMASH);
            hitstop = 4;
            fx::shake(8, 2);
            sparks(g.evX, g.evY, 8, 32, GOLD);
            sparks(g.evX, g.evY, 4, 20, WHITE);
        } else if (swing) {
            audio::sfx(Sfx::KICK, (uint8_t)(g.kickSpeed > 5000 ? 0 : g.kickSpeed > 3000 ? 3 : 7));
            // weight: a harder kick throws more and further
            sparks(g.evX, g.evY, (uint8_t)(g.kickSpeed > 5000 ? 6 : 4), g.kickSpeed > 5000 ? 26 : 18, teamColour(side));
            if (g.kickSpeed > 5000) fx::shake(3, 1);
        } else if (g.kickSpeed > 800) {
            sfx(Sfx::BLOCK);
            if (g.kickSpeed > 3000) sparks(g.evX, g.evY, 2, 12, CHROME);
        }
        if (swing && side == 0 && !autoP0) { learned |= L_KICK; if (kicks < 255) kicks++; }
    }
    if (e & foos::EV_POST) {
        sfx(Sfx::POST);
        fx::shake(6, 2);
        sparks(g.evX, g.evY, 6, 26, WHITE);
    } else if ((e & foos::EV_WALL) && g.wallSpeed > 1500) {
        sfx(Sfx::WALL);
    }
    if (e & foos::EV_DEAD) { fx::banner("DEAD BALL", fx::B_WHITE, 64, 50); sfx(Sfx::DENY); }
    if (e & foos::EV_GOAL) goalShow();
}

// Slow motion: a hard shot that has beaten every man in front of the goal
// (foos::threat) runs at a third, the camera leans in, the hall strobes; a
// miss or a late save gets its banner.
static void slowCheck() {
    if (slowCool) slowCool--;
    int32_t yAt;
    if (!slow) {
        if (g.phase != foos::P_PLAY || slowCool) return;
        for (uint8_t s = 0; s < 2; s++) {
            // only a shot that has beaten the men in front of the goal: most of these go in
            if (!foos::threat(g, s, 400)) continue;
            slow = (uint8_t)(s + 1);
            slowLeft = 50;
            slowEv = 0;
            slowTick = 0;
            neon::setCycle(neon::STROBE);
            return;
        }
        return;
    }
    if (slowLeft) slowLeft--;
    if (g.phase != foos::P_PLAY) { slow = 0; return; }
    if (foos::heading(g, (uint8_t)(slow - 1), yAt) && slowLeft) return;
    // the verdict waits a moment: a ball off the post can still go in
    verdictT = 24;
    verdictEv = slowEv;
    verdictSide = slow;
    slow = 0;
    slowCool = 90;
    neon::setCycle(neon::SWEEP);
}

// The slow motion's verdict, unless the ball went in after all.
static void verdict() {
    if (!verdictT) return;
    if ((g.ev & foos::EV_GOAL) || g.phase != foos::P_PLAY) { verdictT = 0; return; }
    if (--verdictT) return;
    // your keeper's save is a key moment (a small rainbow); a miss is a near one (a few gold pops)
    int px, py;
    bool at = foos::ballLive(g) && field::screenOf(cam, g.balls[0].x >> 8, g.balls[0].y >> 8, foos::R, px, py);
    if (verdictEv & foos::EV_SAVE) {
        fx::banner("SAVE!", fx::B_CYAN, 58, 60); sfx(Sfx::SAVE);
        if (at) { if (verdictSide == 1 && vsRival()) pop::rainbow(px, py, 10); else pop::burst(px, py, 8, 26, AQUA); }
    } else {
        fx::banner(verdictEv & foos::EV_POST ? "POST!" : "SO CLOSE!", fx::B_GOLD, 58, 60);
        if (at) pop::burst(px, py, 5, 20, GOLD);
    }
    if (vsRival()) { reactT = 80; reactMoment = verdictSide == 2 ? rivals::GOOD : rivals::MISS; }
}

// ------------------------------------------------------------------ play

static void pickRod(uint8_t side) {
    if (lock[side]) { lock[side]--; return; }
    const foos::Rod &r = g.rods[SIDE_RODS[side][active[side]]];
    if (r.state == foos::K_WIND || r.state == foos::K_SWING || r.state == foos::K_ROLL) return;
    active[side] = foos::autoRod(g, side, active[side]);
}

static void playUpdate() {
    phaseT++;
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return; }
    if (!chgame.pressed(A_BUTTON)) aStale = false;
    bool two = !vsRival();
    if (!two && chgame.justPressed(SELECT_BUTTON)) {
        view3d = !view3d;
        savegame::s.view3d = view3d;
        sfx(Sfx::CURSOR);
    }
    // side 0: the d-pad (and A, or in two-player LEFT / RIGHT, to kick)
    if (autoP0) {
        foos::ai(g, 0, autoSkill, 200, aiSt0);
        active[0] = foos::autoRod(g, 0, active[0]);
    } else {
        int8_t dir = chgame.pressed(UP_BUTTON) ? 1 : chgame.pressed(DOWN_BUTTON) ? -1 : 0;
        if (dir) learned |= L_SLIDE;
        bool kick = two ? chgame.anyPressed(LEFT_BUTTON | RIGHT_BUTTON) : chgame.pressed(A_BUTTON) && !aStale;
        if (two ? chgame.justPressed(LEFT_BUTTON) || chgame.justPressed(RIGHT_BUTTON) : chgame.justPressed(A_BUTTON))
            kickLatch |= 1;
        kick |= (kickLatch & 1) != 0;
        if (!two) {
            uint8_t a = active[0];
            if (chgame.justPressed(B_BUTTON)) a = (uint8_t)((a + 1) & 3);
            if (chgame.justPressed(LEFT_BUTTON) && a > 0) a--;
            if (chgame.justPressed(RIGHT_BUTTON) && a < 3) a++;
            if (a != active[0]) { active[0] = a; lock[0] = 150; sfx(Sfx::CURSOR); }
        }
        pickRod(0);
        const foos::Rod &r = g.rods[SIDE_RODS[0][active[0]]];
        if (kick && r.state == foos::K_IDLE && r.a == 0) sfx(Sfx::WIND);
        if (r.state == foos::K_WIND && r.wind >= 12) learned |= L_POWER;
        foos::human(g, 0, active[0], dir, kick, ASSIST);
    }
    // side 1: the rival, or player two on A / B (slide) and SELECT (kick)
    if (two) {
        int8_t dir = chgame.pressed(A_BUTTON) ? 1 : chgame.pressed(B_BUTTON) ? -1 : 0;
        pickRod(1);
        if (chgame.justPressed(SELECT_BUTTON)) kickLatch |= 2;
        foos::human(g, 1, active[1], dir, chgame.pressed(SELECT_BUTTON) || (kickLatch & 2), ASSIST);
    } else {
        uint8_t sk = rivals::skill(savegame::s.rival, rivals::GYM, savegame::s.level);
        foos::ai(g, 1, sk, rivals::ROSTER[savegame::s.rival].power, aiSt);
    }
    if (strobeT && !--strobeT && !slow) neon::setCycle(neon::SWEEP);
    if (reactT) reactT--;
    // a hard ball leaves a trail; the slow-motion shot a rainbow one
    if (foos::ballLive(g) && (phaseT & 1)) {
        int px, py;
        const phys::Ball &b = g.balls[0];
        bool hard = phys::speed(b) > 7000;
        if ((slow || hard) && field::screenOf(cam, b.x >> 8, b.y >> 8, foos::R, px, py))
            pop::trail(px, py, slow ? pop::RAINBOW : WHITE);
    }
    // the celebration: A cuts it short after a second
    if (g.phase == foos::P_GOAL && g.phaseT > 60 && g.phaseT < 110 && chgame.justPressed(A_BUTTON)) g.phaseT = 110;
    if (hitstop) { hitstop--; return; }
    if (slow && (++slowTick % 3) != 0) return;
    foos::tick(g);
    kickLatch = 0;
    showEvents();
    slowCheck();
    verdict();
    if (g.phase == foos::P_OVER && ++overWait > 60) endMatch();
}

// ------------------------------------------------------------------ drawing

static const char *const ROLE[4] = {"GOALIE", "DEFENCE", "MIDFIELD", "ATTACK"};

static void scoreboard() {
    char buf[4];
    for (uint8_t s = 0; s < 2; s++) {
        int x = s ? 74 : 0;
        uint8_t col = teamColour(s);
        gfx_fillRect(x, 0, 54, 11, NIGHT);
        gfx_hline(x, 11, 54, col);
        const char *n = sideName(s);
        fmtInt(buf, g.score[s]);
        if (s == 0) {
            text35(x + 3, 3, n, col);
            text35x2(x + 52 - text35x2Width(buf), 1, buf, WHITE);
        } else {
            text35(x + 51 - text35Width(n), 3, n, col);
            text35x2(x + 2, 1, buf, WHITE);
        }
    }
    gfx_fillRect(54, 0, 20, 11, INK);
    char t[4];
    fmtInt(t, target());
    text35(64 - text35Width(t) / 2, 3, t, FX_A);
    gfx_hline(54, 11, 20, FX_A);
}

static void powerBar(int x, int y, int w, uint8_t wind) {
    int fill = (wind > 15 ? 15 : wind) * (w - 2) / 15;
    gfx_fillRect(x, y, w, 5, INK);
    gfx_rect(x - 1, y - 1, w + 2, 7, VIOLET);
    for (int i = 0; i < fill; i += 2) gfx_vline(x + 1 + i, y + 1, 3, i < w / 2 ? AQUA : i < w * 3 / 4 ? GOLD : HOT);
}

// Text on the bottom bar, on a solid ground: the rods' handles run under it.
static void barText(int x, int y, const char *t, uint8_t colour) {
    gfx_fillRect(x - 2, y - 2, text35Width(t) + 3, 9, view3d ? INK : NIGHT);
    text35(x, y, t, colour);
}

static void hudBottom(uint32_t frame) {
    if (autoP0) return;
    bool two = !vsRival();
    int y = 116;
    if (view3d) dither(0, y - 2, 128, 14, INK, 0);
    else gfx_fillRect(0, y - 2, 128, 14, NIGHT);
    const foos::Rod &r0 = g.rods[SIDE_RODS[0][active[0]]];
    // first-time prompts, each until it has been done (not over a wind-up's power bar)
    const char *h = nullptr;
    if (two) { if (g.score[0] + g.score[1] == 0 && phaseT < 560) h = (phaseT / 140) & 1 ? "P2: A/B SLIDE  SELECT KICK" : "P1: UP/DOWN  LEFT/RIGHT KICK"; }
    else if (r0.state != foos::K_WIND) {
        if (!(learned & L_SLIDE)) h = learned & L_KICK ? "UP/DOWN: SLIDE" : "UP/DOWN SLIDE  A KICK";
        else if (!(learned & L_KICK)) h = "A: KICK";
        else if (!(learned & L_POWER) && kicks >= 3) h = "HOLD A: BIG SHOT";
    }
    if (h) {
        barText(64 - text35Width(h) / 2, y + 2, h, two ? teamColour((uint8_t)((phaseT / 140) & 1)) : (frame >> 3) & 1 ? GOLD : WHITE);
        return;
    }
    for (uint8_t s = 0; s < (two ? 2 : 1); s++) {
        const foos::Rod &r = g.rods[SIDE_RODS[s][active[s]]];
        int x = s ? 66 : 2;
        barText(x, y + 2, ROLE[active[s]], lock[s] ? GOLD : teamColour(s));
        if (r.state == foos::K_WIND) powerBar(x + (two ? 34 : 40), y + 1, two ? 24 : 80, r.wind);
    }
}

static void reaction() {
    if (!reactT || !vsRival()) return;
    int y = 14;
    rivals::portrait(savegame::s.rival, 102, y, reactMoment == rivals::GOOD ? rivals::HAPPY : rivals::CROSS);
    const char *b = rivals::bark(savegame::s.rival, reactMoment, (uint8_t)(g.score[0] + g.score[1]));
    int w = text35Width(b);
    panel(98 - w - 6, y + 6, w + 6, 11, 2, WHITE, rivals::ROSTER[savegame::s.rival].colour);
    text35(98 - w - 3, y + 9, b, INK);
}

// The first few kicks: "A!" over the ball when your held rod can reach it.
static void kickCue(uint32_t frame) {
    if (!vsRival() || autoP0 || kicks >= 5 || g.phase != foos::P_PLAY || !foos::ballLive(g)) return;
    uint8_t ri = SIDE_RODS[0][active[0]];
    if (g.rods[ri].state != foos::K_IDLE) return;
    int32_t bx = g.balls[0].x >> 8, by = g.balls[0].y >> 8, ahead = bx - RODS[ri].x;
    if (ahead < -20 || ahead > 75) return;
    bool lined = false;
    for (uint8_t k = 0; k < RODS[ri].men; k++)
        if (fix::iabs(foos::manY(g, ri, k) - by) < foos::R + foos::FOOT_R) lined = true;
    int px, py;
    if (!lined || !field::screenOf(cam, bx, by, foos::R, px, py)) return;
    py -= 14;
    if (py < 14) py += 26;
    fillRound(px - 7, py - 4, 15, 9, 2, INK);
    text35(px - 3, py - 2, "A!", (frame >> 2) & 1 ? GOLD : WHITE);
}

static void playRender(uint32_t frame) {
    field::Look lk;
    lk.team[0] = teamColour(0);
    lk.team[1] = teamColour(1);
    lk.active[0] = autoP0 ? 0xFF : SIDE_RODS[0][active[0]];
    lk.active[1] = vsRival() ? 0xFF : SIDE_RODS[1][active[1]];
    lk.ballGlow = slow ? FX_A : 0;
    field::draw(cam, g, lk, frame);
    pop::draw();
    fx::drawFloats();
    kickCue(frame);
    if (view3d) dither(0, 0, 128, 12, INK, 0);
    scoreboard();
    if (slow && (frame & 2)) gfx_rect(0, 12, 128, 102, FX_A);
    reaction();
    hudBottom(frame);
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};
static const char *const TABLES[3] = {"TURF", "FELT", "ARENA"};

// The title is the game itself: the computer against itself, one side much
// the better so goals come, from a camera low on the long side that drifts
// round the play and leans in on a goal. Silent, and nothing of it is kept.
static void titleStart() {
    foos::newMatch(g, 99, chgame.frameCount + 5);
    g.phaseT = 59;                          // the ball is in at once
    foos::aiReset(aiSt);
    foos::aiReset(aiSt0);
    pop::clear();
    neon::setCycle(neon::SWEEP);
    slow = 0;
    focusX = W / 2 * 16;
    focusY = (H / 2) * 16;
    zoom = 256;
    scr = TITLE;
}

static void titleUpdate() {
    foos::ai(g, 0, 255, 200, aiSt0);
    foos::ai(g, 1, 110, 200, aiSt);
    foos::tick(g);
    g.score[0] = g.score[1] = 0;            // it never ends
    if (g.phase == foos::P_SERVE && g.phaseT < 40) g.phaseT = 40;       // no long wait for the ball
    track();
    cam.cx = 64; cam.cy = 84;
    cam.orbit(fix::V3{focusX / 16, focusY / 16, 30}, (uint16_t)(16384 + fix::sin16((uint16_t)(chgame.frameCount * 90)) / 6),
              5200, 620 * 256 / zoom, 112);
    if (g.ev & foos::EV_KICK && g.kickSpeed > 3000) sparks(g.evX, g.evY, 5, 24, teamColour(RODS[g.kickRod].side));
    if (g.ev & foos::EV_GOAL) netBurst(true);
}

static void titleRender(uint32_t frame) {
    field::Look lk = {{teamColour(0), teamColour(1)}, {0xFF, 0xFF}, 0};
    field::draw(cam, g, lk, frame);
    pop::draw();
    dbg::prof(4);
    hud::logo(LOGO, 7);
    dbg::prof(5);
    hud::pressA(118, frame);
}

static void menuUpdate() {
    Settings &s = savegame::s;
    const uint8_t ROWS = 6;
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + ROWS - 1) % ROWS); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % ROWS); sfx(Sfx::CURSOR); }
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Sfx::CURSOR);
        switch (cursor) {
        case 0: s.rival = (uint8_t)((s.rival + 7 + d) % 7); break;
        case 1: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 2: s.target ^= 1; break;
        case 3: s.table = (uint8_t)((s.table + 3 + d) % 3); neon::begin(SURFACES[s.table]); break;
        case 4: s.sound ^= 1; audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 5) { sfx(Sfx::SELECT); wantSave = true; newMatch(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 5; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { wantSave = true; titleStart(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::logo(LOGO, 2);
    Settings &s = savegame::s;
    const char *val[6] = {s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : "2 PLAYERS", LEVELS[s.level],
                          s.target ? "10" : "5", TABLES[s.table], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[6] = {"RIVAL", "LEVEL", "FIRST TO", "TABLE", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 6; i++) {
        int y = 34 + i * 13;
        bool on = cursor == i;
        int t = y - 3 - (i == 5), h = i == 5 ? 14 : 11;      // PLAY! is twice as tall
        if (on) { fillRound(4, t, 120, h, 2, PLUM); roundRect(4, t, 120, h, 2, FX_A); }
        if (i == 5) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        uint8_t vc = i == 0 && s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].colour : AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    if (s.rival < rivals::COUNT && cursor == 0) rivals::portrait(s.rival, 52, 27, rivals::CALM);
    if (s.rival < rivals::COUNT) {
        char buf[24];
        char *p = buf;
        p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 121, "RECORD", VIOLET);
        text35(32, 121, buf, WHITE);
        const char *hi = rivals::bark(s.rival, rivals::HELLO, (uint8_t)(frame >> 8));
        text35(124 - text35Width(hi), 121, hi, rivals::ROSTER[s.rival].colour);
    } else {
        text35(64 - text35Width("P2: A B SLIDE  SEL KICK") / 2, 121, "P2: A B SLIDE  SEL KICK", CHROME);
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
        case 1: view3d = !view3d; savegame::s.view3d = view3d; [[fallthrough]];
        case 0: scr = PLAY; aStale = true; break;
        case 2: newMatch(); break;
        case 3: scr = MENU; cursor = 0; wantSave = true; neon::setCycle(neon::SWEEP); break;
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
    foos::tick(g);                          // the ball settles in the net
    if (phaseT > 40 && chgame.justPressed(A_BUTTON)) { neon::setCycle(neon::SWEEP); sfx(Sfx::SELECT); newMatch(); }
    if (phaseT > 40 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    field::Look lk = {{teamColour(0), teamColour(1)}, {0xFF, 0xFF}, 0};
    field::draw(cam, g, lk, frame);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    panel(8, 58, 112, 60, 3, NIGHT, teamColour(winner));
    char buf[20], *p;
    for (uint8_t q = 0; q < 2; q++) {
        int y = 64 + q * 12;
        text35(14, y + 2, sideName(q), teamColour(q));
        fmtInt(buf, g.score[q]);
        text35x2(52, y, buf, WHITE);
        p = buf; p = fmtInt(p, g.shots[q]); p = fmtStr(p, g.shots[q] == 1 ? " SHOT" : " SHOTS"); *p = 0;
        text35(68, y, buf, CHROME);
        p = buf; p = fmtInt(p, g.saves[q]); p = fmtStr(p, g.saves[q] == 1 ? " SAVE" : " SAVES"); *p = 0;
        text35(68, y + 6, buf, CHROME);
    }
    if (vsRival()) {
        rivals::portrait(savegame::s.rival, 100, 33, winner == 1 ? rivals::HAPPY : rivals::CROSS);
        const char *b = rivals::bark(savegame::s.rival, winner == 1 ? rivals::WIN : rivals::LOSE, g.shots[0]);
        text35(64 - text35Width(b) / 2, 92, b, rivals::ROSTER[savegame::s.rival].colour);
    }
    if (phaseT > 40) text35(64 - text35Width("A REMATCH  B MENU") / 2, 106, "A REMATCH  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(SURFACES[savegame::s.table]);
    titleStart();
}

void update() {
    neon::tick();
    fx::update();
    pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 5; sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); updateCam(); break;
    case VERSUS: versusUpdate(); break;
    }
}

void render(uint32_t frame) {
    if (wantSave) { savegame::store(); wantSave = false; }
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
    char buf[80], *p = buf;
    switch (cmd) {
    case 'H': {     // state: screen phase score0 score1 live x y active0 view slow
        const phys::Ball &b = g.balls[0];
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, g.phase); *p++ = ' ';
        p = fmtInt(p, g.score[0]); *p++ = ' ';
        p = fmtInt(p, g.score[1]); *p++ = ' ';
        p = fmtInt(p, foos::ballLive(g)); *p++ = ' ';
        p = fmtInt(p, b.x >> 8); *p++ = ' ';
        p = fmtInt(p, b.y >> 8); *p++ = ' ';
        p = fmtInt(p, active[0]); *p++ = ' ';
        p = fmtInt(p, view3d); *p++ = ' ';
        p = fmtInt(p, slow); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    }
    case 'J':       // jump: T title, M menu, P play (rival digit, 6 = two players), V view toggle
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') titleStart();
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            if (args[1] >= '0' && args[1] <= '6') savegame::s.rival = (uint8_t)(args[1] - '0');
            seed = 12345;
            newMatch();
        } else if (args[0] == 'V') { view3d = !view3d; }
        return true;
    case 'C':       // the computer plays side 0 too (on/off), optional skill
        autoP0 = !autoP0;
        if (args[0]) autoSkill = (uint8_t)dbg::parseNum(args, 10);
        foos::aiReset(aiSt0);
        return true;
    case 'W':       // first to N (short matches for scripts)
        g.target = (uint8_t)dbg::parseNum(args, 10);
        return true;
    case 'R': {     // your rod q (0 goalie .. 3 attack) with its middle at y mm
        uint8_t q = (uint8_t)dbg::parseNum(args, 10) & 3;
        g.rods[SIDE_RODS[0][q]].y = (int32_t)dbg::parseNum(args, 10) * 256;
        g.rods[SIDE_RODS[0][q]].vy = 0;
        return true;
    }
    case 'B': {     // ball at x y (mm) moving vx vy (Q8, offset by 20000)
        int32_t x = (int32_t)dbg::parseNum(args, 10), y = (int32_t)dbg::parseNum(args, 10);
        int32_t vx = (int32_t)dbg::parseNum(args, 10) - 20000, vy = (int32_t)dbg::parseNum(args, 10) - 20000;
        phys::place(g.balls[0], x, y, foos::R, 4);
        g.balls[0].vx = vx; g.balls[0].vy = vy;
        g.balls[0].flags = phys::ACTIVE;
        g.phase = foos::P_PLAY;
        g.phaseT = 1;
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
