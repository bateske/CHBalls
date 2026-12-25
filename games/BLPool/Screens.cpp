// BLPool's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Pool.h"
#include "Table.h"
#include "Sounds.h"
#include "Save.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"
#include "Logo.h"

namespace screens {

using pool::Game;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };
enum Phase : uint8_t { PLACE, AIM, CHARGE, ROLL, SETTLE, AI_THINK, AI_AIM, AI_CHARGE };

static Scr scr = TITLE;
static Phase phase = AIM;
static Game g;
static uint16_t aim;                // 65536 per turn
static uint8_t power;               // 0..255 while charging
static int8_t powerDir = 1;
static int8_t spin;                 // -3 (draw) .. +3 (follow)
static bool view3d = true;
static view::Cam cam, camFrom, camTo;
static uint8_t camT = 255;          // 0..255: blend from camFrom to camTo
static uint16_t phaseT;             // ticks in this phase
static uint8_t held;                // ticks the aim keys have been held
static int32_t placeX, placeY;      // ball in hand, mm
static uint8_t cursor;              // menus
static uint8_t hitstop;             // frozen frames after a big hit
static pool::Result lastResult;
static uint8_t winner;              // OVER: 0 / 1
static uint8_t whoLost;
static const char *why;             // OVER: how a frame lost on the 8 was lost (null: won on the 8 / 9)
static uint16_t shots[2], pots[2];
static pool::Plan aiPlan;
static uint16_t aiFrom;
static uint8_t aiPower;
static uint32_t seed = 12345;
static uint8_t punch;               // the shot's first fast contact: 1 a hard break, 4 a soft one, 3 a hard shot, 2 after the break
static uint8_t run;                 // shots in a row the shooter has potted on (the streak)
static uint8_t learnt;              // this power-on: L_AIMED, L_SHOT, L_POTTED (the prompts stop)
enum : uint8_t { L_AIMED = 1, L_SHOT = 2, L_POTTED = 4 };
static int8_t slowPocket = -1;      // the pocket the deciding ball is creeping toward (slow motion)
static uint8_t slowTick;

// The ball dropping into a pocket: drawn shrinking into the hole.
struct Drop { uint8_t ball, pocket, t; };
static Drop drops[6];
static uint8_t ndrops;

static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static bool aiTurn() { return vsRival() && g.turn == 1; }
static const char *playerName(uint8_t p) {
    if (p == 0) return vsRival() ? "YOU" : "P1";
    return vsRival() ? rivals::ROSTER[savegame::s.rival].name : "P2";
}
static uint8_t playerColour(uint8_t p) {
    if (p == 0) return AQUA;
    return vsRival() ? rivals::ROSTER[savegame::s.rival].colour : HOT;
}

static void sfx(Sfx s) { audio::sfx(s); }
static void felt() { neon::begin(savegame::s.table ? neon::VIOLET_FELT : neon::TEAL_FELT); }

// ------------------------------------------------------------------ cameras

static uint8_t keyBall();

static void targetCam(view::Cam &c) {
    if (phase == ROLL && slowPocket >= 0 && view3d) {
        // the pocket cam: low, close, looking into the pocket along the ball's path
        const phys::Ball &b = g.balls[keyBall()];
        const pool::Pocket &p = pool::POCKETS[slowPocket];
        uint16_t yaw = fix::atan2(p.y - (b.y >> 8), p.x - (b.x >> 8));
        fix::V3 t = {((b.x >> 8) + p.x) / 2, ((b.y >> 8) + p.y) / 2, pool::R};
        c.cx = 64; c.cy = 64;
        c.orbit(t, yaw, 5600, 560, 120);
        return;
    }
    if (phase == ROLL || (phase == SETTLE && view3d)) {
        if (view3d) table::followCam(c, g, aim);
        else table::topCam(c, 66);
    } else if (view3d && phase != PLACE) {
        table::cueCam(c, g, aim);
    } else {
        table::topCam(c, 66);
    }
}

// Start a camera move to wherever this phase wants the camera.
static void swoop() {
    camFrom = cam;
    targetCam(camTo);
    camT = 0;
    // an ortho camera cannot blend: cut to the overhead and blend from a high perspective
    if (camFrom.ortho || camTo.ortho) camT = 255;
}

// SELECT (or the pause menu): the other view, kept for next time.
static void toggleView() {
    view3d = !view3d;
    savegame::s.view3d = view3d;
    swoop();
}

static void updateCam() {
    view::Cam want;
    targetCam(want);
    if (camT < 255) {
        camTo = want;
        uint8_t nt = camT > 255 - 12 ? 255 : (uint8_t)(camT + 12);
        camT = nt;
        int e = fx::ease(fx::IN_OUT, camT, 255);
        cam = view::blend(camFrom, camTo, e);
        if (camT == 255) cam = camTo;
    } else if (!want.ortho && !cam.ortho && phase == ROLL) {
        // drift after the action
        cam = view::blend(cam, want, 24);
    } else {
        cam = want;
    }
}

// ------------------------------------------------------------------ flow

static void enterPhase(Phase p) {
    phase = p;
    phaseT = 0;
    held = 0;
    if (p == PLACE) {
        placeX = g.balls[0].x >> 8;
        placeY = g.balls[0].y >> 8;
    }
    swoop();
}

// Point the aim at the nearest legal ball (the start of every turn). On
// EASY a player's cue starts lined up on the easiest pot: A held and let go
// at a fair pace pots a ball, whatever the player knows.
static uint8_t powerFor(int32_t speed);
static uint16_t easyAim;            // EASY: the lined-up pot, and the power that sends it (a mark on the bar)
static uint8_t easyPower;

static void aimAtNearest() {
    int32_t cx = g.balls[0].x >> 8, cy = g.balls[0].y >> 8, best = 0x7FFFFFFF;
    for (uint8_t b = 1; b < pool::NBALLS; b++) {
        if (!pool::legalTarget(g, b)) continue;
        int32_t dx = (g.balls[b].x >> 8) - cx, dy = (g.balls[b].y >> 8) - cy, d = fix::hypot(dx, dy);
        if (d < best) { best = d; aim = pool::aimAt(dx, dy); }
    }
    easyPower = 0;
    if (savegame::s.level == 0 && !aiTurn() && !g.breakShot) {
        pool::Plan p = pool::plan(g, 255, seed, 128, false);
        if (p.score > -32000) { aim = easyAim = p.angle; easyPower = powerFor(p.speed); }
    }
}

static void startTurn() {
    spin = 0;
    power = 0;
    aimAtNearest();
    if (aiTurn()) enterPhase(AI_THINK);
    else enterPhase(g.ballInHand ? PLACE : AIM);
}

static void newFrame() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    pool::newRack(g, savegame::s.mode, seed);
    ndrops = 0;
    hitstop = punch = 0;                // a frame left while the balls ran
    slowPocket = -1;
    neon::setCycle(neon::SWEEP);
    shots[0] = shots[1] = pots[0] = pots[1] = 0;
    run = 0;
    fx::clear();
    pop::clear();
    felt();
    view3d = savegame::s.view3d;
    table::topCam(cam, 66);
    scr = PLAY;
    startTurn();
    if (vsRival()) { scr = VERSUS; phaseT = 0; }
}

static const char *const MODES[3] = {"8-BALL", "9-BALL", "PRACTICE"};

// The versus card: you against the rival, before every frame.
static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 20 && chgame.justPressed(A_BUTTON))) { scr = PLAY; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::BREAK);
}

static void versusRender(uint32_t frame) {
    const rivals::Rival &r = rivals::ROSTER[savegame::s.rival];
    gfx_clear(INK);
    // two diagonal halves sliding in
    int slide = phaseT < 16 ? (16 - phaseT) * 8 : 0;
    for (int y = 0; y < 128; y++) {
        int split = 70 - y / 4;
        gfx_hline(-slide, y, split, NIGHT);
        gfx_hline(split + 2 + slide, y, 128 - split, (y >> 2) & 1 ? PLUM : NIGHT);
        gfx_pixel(split, y, FX_A);
    }
    rivals::portrait(savegame::s.rival, 70 + slide, 24, phaseT > 90 ? rivals::HAPPY : rivals::CALM, 512);
    text35x2(76 + slide, 78, r.name, r.colour);
    text35x2(10 - slide, 30, "YOU", AQUA);
    text35(10 - slide, 46, MODES[savegame::s.mode], CHROME);
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

// The cue's power (0..255) to speed: on a square, so the lower half of the
// bar (the shots that pot and leave position) gets most of its length, and
// only the top quarter is for smashing.
static int32_t speedOf(uint8_t pw) { return 1800 + (int32_t)pw * pw * 23 / 65; }
static uint8_t powerFor(int32_t speed) {
    int32_t p = (int32_t)fix::isqrt((uint32_t)fix::clamp(speed - 1800, 0, 23000) * 65 / 23);
    return (uint8_t)fix::clamp(p, 20, 255);
}

static void shoot(uint8_t pw) {
    int32_t speed = speedOf(pw);
    int16_t follow = (int16_t)(spin * 70);
    pool::beginShot(g, aim, speed, follow);
    shots[g.turn]++;
    // the cue answers by its force: higher and a kick of the screen when hard
    audio::sfx(Sfx::CUE, (uint8_t)(pw >> 5));
    if (pw > 170) fx::shake(4, pw > 230 ? 2 : 1);
    punch = g.breakShot ? (pw > 200 ? 1 : 4) : pw > 160 ? 3 : 0;
    enterPhase(ROLL);
}

// ------------------------------------------------------------------ the show

// A small burst of one colour on the cloth (mm).
static void popAt(int32_t xmm, int32_t ymm, uint8_t n, uint8_t c) {
    int x, y;
    if (table::screenOf(cam, xmm, ymm, pool::R, x, y)) pop::burst(x, y, n, 14, c);
}

static void showEvents() {
    const phys::World &w = g.world;
    for (uint8_t i = 0; i < w.nevents; i++) {
        const phys::Event &e = w.events[i];
        int x, y;
        if (e.type == phys::HIT_BALL) {
            uint8_t semis = (uint8_t)(e.speed > 6000 ? 0 : e.speed > 2500 ? 3 : 7);
            if (e.speed > 400) audio::sfx(Sfx::CLICK, semis);
            if (e.speed > 9000 && table::screenOf(cam, e.x, e.y, pool::R, x, y)) {
                if (punch == 1 || punch == 4) {
                    // the break: a rainbow; struck hard, freeze a beat, shake, flash the hall
                    pop::rainbow(x, y);
                    if (punch == 1) {
                        hitstop = 4;
                        fx::shake(14, 3);
                        pal::flash(NIGHT, 0x95F, 6);
                        sfx(Sfx::BREAK);
                    }
                    punch = 2;
                } else if (punch == 3) {
                    // a hard shot's first contact: a beat of hitstop and a kick
                    pop::burst(x, y, 6, 24, WHITE);
                    hitstop = 2;
                    fx::shake(6, 2);
                } else if (punch != 2) {
                    pop::burst(x, y, 3, 16, WHITE);     // a click: a few small sparks
                }
            }
            if (punch == 3) punch = 0;
        } else if (e.type == phys::HIT_WALL) {
            if (e.speed > 1500) sfx(Sfx::CUSHION);
        }
    }
}

static void showPotted(uint16_t mask) {
    for (uint8_t b = 0; b < pool::NBALLS; b++) {
        if (!(mask >> b & 1)) continue;
        if (ndrops < 6) drops[ndrops++] = {b, g.lastPocket[b], 0};
        uint8_t k = g.lastPocket[b];
        int x, y;
        if (table::screenOf(cam, pool::POCKETS[k].x, pool::POCKETS[k].y, 0, x, y)) {
            // a player's pot is the rainbow; the rival's is their ball's colour
            uint8_t c = b == 0 || b == 8 ? WHITE : table::look(b).colour;     // the 8 is ink: it pops white
            if (b && !aiTurn()) pop::rainbow(x, y, (uint8_t)(14 + run * 4));
            pop::burst(x, y, 8, 28, c);
        }
        if (b == 0) sfx(Sfx::SCRATCH);
        else { audio::sfx(Sfx::POT, (uint8_t)(run > 5 ? 10 : run * 2)); pots[g.turn]++; }    // climbs with the streak
        fx::shake(4, 1);
    }
}

static void announce(pool::Result r, bool wasBreak) {
    const pool::ShotLog &l = g.log;
    uint8_t ownPots = (uint8_t)__builtin_popcount(l.potted & 0xFFFE);
    uint8_t streak = run;
    run = 0;
    switch (r) {
    case pool::R_AGAIN:
        if (g.mode == pool::PRACTICE && !ownPots) break;
        if (ownPots) run = (uint8_t)(streak + 1);
        {
            // one banner, the best thing the shot did; it climbs with the streak
            const char *t = nullptr;
            fx::BannerStyle st = fx::B_RAINBOW;
            if (wasBreak) { if (ownPots >= 2) t = "BIG BREAK!"; }
            else if (ownPots && !aiTurn() && !(learnt & L_POTTED)) t = "FIRST POT!";
            else if (ownPots >= 2) t = "COMBO!";
            else if (l.banked & l.potted & 0xFFFE) { t = "BANK SHOT!"; st = fx::B_CYAN; }
            else if (run >= 3) t = "ON FIRE!";
            else if (ownPots) { t = run == 2 ? "GREAT!" : "NICE!"; st = fx::B_GOLD; }
            if (t) fx::banner(t, st, 60, 60);
        }
        if (ownPots && !aiTurn() && !wasBreak) learnt |= L_POTTED;     // a pot off the break is luck: the first aimed pot is celebrated
        sfx(Sfx::AGAIN);
        break;
    case pool::R_TURN: {
        // the player's ball stopped in the jaws: close, but less than a pot
        const phys::Ball &b = g.balls[l.firstHit];
        if (l.firstHit && (aiTurn() || !vsRival()))         // the turn has passed: the shooter was the player
            for (const pool::Pocket &k : pool::POCKETS)
                if (fix::hypot((b.x >> 8) - k.x, (b.y >> 8) - k.y) < k.r + 64) {
                    fx::banner("SO CLOSE!", fx::B_CYAN, 60, 40);
                    sfx(Sfx::DENY);
                    break;
                }
        break;
    }
    case pool::R_FOUL:
        // say which foul: the player sees why the table changed hands
        fx::banner(l.scratch ? "SCRATCH!" : l.firstHit ? "WRONG BALL" : "NO HIT!", fx::B_RED, 60, 60);
        sfx(Sfx::FOUL);
        break;
    case pool::R_SPOT:
        fx::banner("9 SPOTTED", fx::B_CYAN, 60, 60);
        sfx(Sfx::DENY);
        break;
    case pool::R_WIN:
    case pool::R_LOSE:
        break;
    default:
        break;
    }
}

static void endFrame(uint8_t who) {
    winner = who;
    scr = OVER;
    phaseT = 0;
    bool humanWon = !vsRival() || who == 0;
    if (vsRival()) {
        if (who == 0) savegame::s.wins[savegame::s.rival]++;
        else savegame::s.losses[savegame::s.rival]++;
        savegame::store();
    }
    if (humanWon) {
        fx::banner(vsRival() ? "YOU WIN!" : (who ? "P2 WINS!" : "P1 WINS!"), fx::B_RAINBOW, 16, 255);
        pop::fountain(64, 124, 36);     // up from the foot of the screen, over the score card (the banner holds the top)
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner("YOU LOSE", fx::B_RED, 16, 255);
        sfx(Sfx::LOSE);
    }
}

// ------------------------------------------------------------------ play

static const uint16_t AIM_FINE = 8;         // 0.04 degrees: a pot's window is rarely under 30
static const uint8_t CHARGE_RATE = 4;       // power per tick: 64 ticks (about a second) to full

static void aimKeys() {
    bool l = chgame.pressed(LEFT_BUTTON), r = chgame.pressed(RIGHT_BUTTON);
    if (chgame.pressed(B_BUTTON)) {
        // spin: B + up/down
        if (chgame.justPressed(UP_BUTTON) && spin < 3) { spin++; sfx(Sfx::CURSOR); }
        if (chgame.justPressed(DOWN_BUTTON) && spin > -3) { spin--; sfx(Sfx::CURSOR); }
        l = r = false;
    }
    if (l || r) {
        learnt |= L_AIMED;
        // a press is one fine step however long the finger stays (a tap is
        // 4-9 ticks); held, it creeps, then sweeps
        held = held < 250 ? held + 1 : held;
        uint16_t step = held == 1 ? AIM_FINE : held < 14 ? 0 : held < 40 ? AIM_FINE : held < 70 ? 60 : 400;
        aim = (uint16_t)(aim + (l ? step : -step));
    } else {
        held = 0;
    }
    if (!chgame.pressed(B_BUTTON) && (chgame.justPressed(UP_BUTTON) || chgame.justPressed(DOWN_BUTTON))) {
        // snap to the next legal ball, round the circle
        bool up = chgame.justPressed(UP_BUTTON);
        int32_t cx = g.balls[0].x >> 8, cy = g.balls[0].y >> 8;
        uint16_t best = 0xFFFF, pick = aim;
        for (uint8_t b = 1; b < pool::NBALLS; b++) {
            if (!pool::legalTarget(g, b)) continue;
            uint16_t a = pool::aimAt((g.balls[b].x >> 8) - cx, (g.balls[b].y >> 8) - cy);
            uint16_t d = up ? (uint16_t)(a - aim) : (uint16_t)(aim - a);
            if (d > 200 && d < best) { best = d; pick = a; }
        }
        aim = pick;
        sfx(Sfx::CURSOR);
    }
}

// The ball that decides the frame, if one is in play: the 8 when the shooter
// is on it, the 9 in 9-ball. 0: none.
static uint8_t keyBall() {
    if (g.mode == pool::NINE) return pool::onTable(g, 9) ? 9 : 0;
    if (g.mode == pool::EIGHT && g.group[g.turn] != pool::OPEN && pool::remaining(g, g.turn) == 0)
        return pool::onTable(g, 8) ? 8 : 0;
    return 0;
}

// Is the deciding ball creeping toward a pocket? Returns the pocket or -1.
static int8_t creeping() {
    uint8_t k = keyBall();
    if (!k) return -1;
    const phys::Ball &b = g.balls[k];
    if ((b.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE) return -1;
    int32_t sp = phys::speed(b);
    if (sp > 9000 || sp < 200) return -1;
    for (uint8_t i = 0; i < pool::NPOCKETS; i++) {
        int32_t dx = pool::POCKETS[i].x - (b.x >> 8), dy = pool::POCKETS[i].y - (b.y >> 8);
        int32_t d = fix::hypot(dx, dy);
        if (d > 330) continue;
        // heading for it: the velocity points within ~25 degrees of the pocket
        int32_t dot = ((b.vx >> 4) * dx + (b.vy >> 4) * dy) / (d ? d : 1);
        if (dot * 1000 > (sp >> 4) * 900) return (int8_t)i;
    }
    return -1;
}

// The AI's turn: ball in hand placed where the best shot is, then the plan.
static void aiPrepare(uint8_t sk) {
    if (g.ballInHand) {
        pool::placeBest(g, seed);
        placeX = g.balls[0].x >> 8; placeY = g.balls[0].y >> 8;
    }
    aiPlan = pool::plan(g, sk, seed ^ chgame.frameCount, vsRival() ? rivals::ROSTER[savegame::s.rival].power : 128);
    aiFrom = aim;
    aiPower = powerFor(aiPlan.speed);
    spin = (int8_t)(aiPlan.follow / 70);
}

// One tick of the balls running; true when the shot is over (judged).
static bool rollStep() {
    {
        int8_t sp = creeping();
        if (sp != slowPocket) {
            if (sp >= 0 && slowPocket < 0) { swoop(); neon::setCycle(neon::STROBE); }
            if (sp < 0) neon::setCycle(neon::SWEEP);
            slowPocket = sp;
        }
        // slow motion: the physics runs one tick in three
        if (slowPocket >= 0 && (++slowTick % 3) != 0) return false;
    }
    uint16_t now = pool::tick(g);
    showEvents();
    if (now) showPotted(now);
    for (uint8_t i = 0; i < ndrops; i++) if (drops[i].t < 255) drops[i].t++;
    bool dropping = false;
    for (uint8_t i = 0; i < ndrops; i++) if (drops[i].t < 24) dropping = true;
    if (!pool::rolling(g) && !dropping && phaseT > 20) {
        ndrops = 0;
        if (slowPocket >= 0) neon::setCycle(neon::SWEEP);
        slowPocket = -1;
        uint8_t shooter = g.turn;
        bool wasBreak = g.breakShot;
        lastResult = pool::judge(g);
        announce(lastResult, wasBreak);
        why = nullptr;
        if (lastResult == pool::R_WIN) { endFrame(shooter); return true; }
        if (lastResult == pool::R_LOSE) {
            // the 8 went down on the wrong shot: say how
            why = g.lost == pool::LOST_EARLY ? "THE 8 WENT DOWN EARLY"
                : g.lost == pool::LOST_SCRATCH ? "SCRATCHED ON THE 8" : "FOUL ON THE 8";
            whoLost = shooter;
            endFrame((uint8_t)(1 - shooter));
            return true;
        }
        if (g.mode == pool::PRACTICE && pool::remaining(g, 0) == 0) {
            fx::banner("CLEARED!", fx::B_RAINBOW, 60, 90);
            pool::newRack(g, pool::PRACTICE, seed += 77);
        }
        enterPhase(SETTLE);
        return true;
    }
    return false;
}

static void playUpdate() {
    phaseT++;
    if (chgame.justPressed(START_BUTTON)) {
        // a shot being charged is put down: A is not held any more on the way back
        if (phase == CHARGE) { phase = AIM; power = 0; }
        scr = PAUSE; cursor = 0; sfx(Sfx::SELECT);
        return;
    }
    if (chgame.justPressed(SELECT_BUTTON) && phase != PLACE) {
        toggleView();
        sfx(Sfx::CURSOR);
    }
    // A held hurries the rival, once it has its plan (AI_THINK's first tick)
    if (phase >= AI_THINK && phaseT > 1 && chgame.pressed(A_BUTTON)) phaseT += 2;
    switch (phase) {
    case PLACE: {
        // a tap nudges, a hold crosses the table in about a second and a half
        if (chgame.anyPressed(LEFT_BUTTON | RIGHT_BUTTON | UP_BUTTON | DOWN_BUTTON)) held = held < 250 ? held + 1 : held;
        else held = 0;
        int32_t step = held < 8 ? 4 : held < 30 ? 10 : 24;
        int32_t nx = placeX, ny = placeY;
        if (chgame.pressed(LEFT_BUTTON)) nx -= step;
        if (chgame.pressed(RIGHT_BUTTON)) nx += step;
        if (chgame.pressed(UP_BUTTON)) ny += step;
        if (chgame.pressed(DOWN_BUTTON)) ny -= step;
        nx = fix::clamp(nx, pool::R, g.breakShot ? pool::W / 4 : pool::W - pool::R);
        ny = fix::clamp(ny, pool::R, pool::H - pool::R);
        placeX = nx; placeY = ny;
        g.balls[0].x = placeX << 8; g.balls[0].y = placeY << 8;
        g.balls[0].flags = phys::ACTIVE | phys::STILL | phys::GHOST;
        if (chgame.justPressed(A_BUTTON)) {
            if (pool::canPlace(g, placeX, placeY)) {
                pool::placeCue(g, placeX, placeY);
                sfx(Sfx::PLACE);
                popAt(placeX, placeY, 6, AQUA);
                aimAtNearest();
                enterPhase(AIM);
            } else {
                sfx(Sfx::DENY);
            }
        }
        break;
    }
    case AIM:
        aimKeys();
        if (chgame.justPressed(A_BUTTON)) { power = 0; powerDir = 1; enterPhase(CHARGE); camT = 255; }
        break;
    case CHARGE: {
        if (chgame.justPressed(B_BUTTON)) { phase = AIM; power = 0; break; }
        int p = power + powerDir * CHARGE_RATE;
        if (p >= 255) { p = 255; powerDir = -1; }
        if (p <= 0) { p = 0; powerDir = 1; }
        power = (uint8_t)p;
        if (chgame.justReleased(A_BUTTON) || !chgame.pressed(A_BUTTON)) {
            if (power < 8) { phase = AIM; sfx(Sfx::DENY); learnt &= (uint8_t)~L_SHOT; break; }  // a tap: show again that A wants holding
            learnt |= L_SHOT;
            shoot(power);
        }
        break;
    }
    case ROLL: {
        if (hitstop) { hitstop--; break; }
        // A held: the balls run three times as fast (never through the pocket cam)
        uint8_t n = chgame.pressed(A_BUTTON) && phaseT > 10 ? 3 : 1;
        for (uint8_t i = 0; i < n; i++)
            if (rollStep() || slowPocket >= 0 || hitstop) break;
        break;
    }
    case SETTLE:
        if (phaseT > (lastResult == pool::R_TURN ? 20 : 50)) startTurn();
        break;
    case AI_THINK:
        if (phaseT == 1) aiPrepare(rivals::skill(savegame::s.rival, rivals::CUE, savegame::s.level));
        if (phaseT > 20) enterPhase(AI_AIM);
        break;
    case AI_AIM: {
        int t = phaseT * 256 / 40;
        if (t > 256) t = 256;
        int32_t d = (int16_t)(uint16_t)(aiPlan.angle - aiFrom);
        aim = (uint16_t)(aiFrom + (d * fx::ease(fx::OUT_CUBIC, t, 256)) / 256);
        if (phaseT > 50) { power = 0; enterPhase(AI_CHARGE); camT = 255; }
        break;
    }
    case AI_CHARGE:
        power = (uint8_t)(power + CHARGE_RATE > aiPower ? aiPower : power + CHARGE_RATE);
        if (power >= aiPower && phaseT > 20) {
            aim = aiPlan.angle;
            shoot(aiPower);
        }
        break;
    default:
        break;
    }
}

// ------------------------------------------------------------------ drawing

static void drawDrops() {
    for (uint8_t i = 0; i < ndrops; i++) {
        const Drop &d = drops[i];
        if (d.t >= 24) continue;
        const pool::Pocket &p = pool::POCKETS[d.pocket];
        int32_t sx, sy, dep;
        fix::V3 at = {p.x, p.y, pool::R - d.t * 4};
        if (!cam.project(at, sx, sy, dep)) continue;
        int32_t r16 = cam.size16(pool::R, dep) * (24 - d.t) / 24;
        fix::M3 m = cam.ballMatrix(g.balls[d.ball].rot);
        sphere::draw(sx, sy, r16, m, table::look(d.ball));
    }
}

static void miniBall(int x, int y, uint8_t b, int r16 = 44) {
    fix::M3 m;
    m.identity();
    // face the number toward the viewer (the circles are on the ball's z axis)
    m.m[1][1] = -16384; m.m[2][2] = -16384;
    sphere::draw(x * 16 + 8, y * 16 + 8, r16, m, table::look(b));
}

static void hudTop() {
    // two name plates, the shooter lit
    for (uint8_t p = 0; p < 2; p++) {
        if (p && g.mode == pool::PRACTICE) break;       // practice is alone at the table
        int x = p ? 66 : 0;
        bool on = g.turn == p && scr == PLAY;
        gfx_fillRect(x, 0, 62, 11, on ? playerColour(p) : NIGHT);
        if (on) gfx_hline(x, 11, 62, FX_A);
        text35(x + 3, 3, playerName(p), on ? INK : playerColour(p));
        // what they are on: the group's balls still up, in the plate
        if (g.mode == pool::EIGHT) {
            uint8_t grp = g.group[p];
            int bx = x + 3 + text35Width(playerName(p)) + 5;
            if (grp == pool::OPEN) {
                text35(x + 46, 3, "OPEN", on ? INK : CHROME);        // right-aligned (15 px)
            } else {
                int step = (x + 60 - bx) / 7;
                if (step > 5) step = 5;
                for (uint8_t b = 1; b < pool::NBALLS; b++) {
                    if (b == 8) continue;
                    bool mine = grp == pool::SOLIDS ? b < 8 : b > 8;
                    if (!mine) continue;
                    if (pool::onTable(g, b)) miniBall(bx, 5, b, 40);
                    bx += step;
                }
                if (pool::remaining(g, p) == 0) miniBall(bx, 5, 8, 44);
            }
        }
    }
    if (g.mode == pool::NINE) {
        uint8_t lo = pool::lowestOnTable(g);
        int ny = view3d && phase != PLACE ? 120 : 17;
        text35(view3d ? 4 : 44, ny, "NEXT", CHROME);
        if (lo) miniBall(view3d ? 26 : 66, ny + 2, lo, 60);
    } else if (g.mode == pool::PRACTICE) {
        text35(48, 17, "PRACTICE", CHROME);
    }
}

static void powerBar(int y) {
    // the meter: neon segments from aqua through gold to hot
    gfx_fillRect(14, y, 100, 7, INK);
    gfx_rect(13, y - 1, 102, 9, VIOLET);
    int w = power * 98 / 255;
    if (easyPower && aim == easyAim && !aiTurn()) gfx_vline(15 + easyPower * 98 / 255, y - 2, 11, WHITE);   // EASY: let go here
    for (int i = 0; i < w; i += 2) {
        uint8_t c = i < 50 ? AQUA : i < 80 ? GOLD : HOT;
        gfx_vline(15 + i, y + 1, 5, c);
    }
}

static void spinBall(int x, int y) {
    miniBall(x, y, 0, 7 * 16);
    gfx_fillCircle(x, y - spin * 2, 1, HOT);
}

static void prompt(int y, const char *t) {
    gfx_fillRect(2, y - 2, text35Width(t) + 4, 9, INK);
    text35(4, y, t, WHITE);
}

static void hudBottom() {
    int y = 104;
    if (phase == CHARGE || phase == AI_CHARGE) powerBar(view3d ? 118 : y + 8);
    // until the player's first shot (and first aim) since power-on: what the buttons do
    if (phase == CHARGE && !(learnt & L_SHOT)) prompt(view3d ? 107 : y, "LET GO TO SHOOT");
    if (view3d && phase != PLACE) {
        if (phase == AIM && !aiTurn()) {
            spinBall(118, 106);
            if (!(learnt & L_AIMED)) prompt(101, "<> AIM");
            if (!(learnt & L_SHOT)) prompt(112, "HOLD A, LET GO TO SHOOT");
        }
        return;
    }
    if (phase == PLACE) {
        text35(4, y + 4, "BALL IN HAND", GOLD);
        text35(4, y + 12, "A PLACE", CHROME);
        return;
    }
    if (phase == AIM && !aiTurn()) {
        text35(4, y + 4, "<> AIM  HOLD A SHOOT", CHROME);
        text35(4, y + 12, "SEL 3D    B+UD SPIN", CHROME);
        spinBall(116, y + 10);
    }
    if (phase == AI_THINK || phase == AI_AIM) {
        rivals::portrait(savegame::s.rival, 100, 103, rivals::CALM);
        text35(4, y + 8, playerName(1), playerColour(1));
        text35(4 + text35Width(playerName(1)) + 4, y + 8, "IS LINING UP", CHROME);
    }
}

static void playRender(uint32_t frame) {
    table::Aim a;
    bool aiming = phase == AIM || phase == CHARGE || phase == AI_AIM || phase == AI_CHARGE;
    a.show = aiming;
    a.angle = aim;
    a.power = (phase == CHARGE || phase == AI_CHARGE) ? power : 0;
    a.ghost = !aiTurn() || savegame::s.level == 0;
    table::draw(cam, g, a, frame);
    if (cam.ortho && phase == ROLL) {
        // speed trails: dithered dots behind every fast ball
        for (uint8_t b = 0; b < pool::NBALLS; b++) {
            const phys::Ball &ball = g.balls[b];
            if ((ball.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE || phys::speed(ball) < 3500) continue;
            uint8_t col = b == 0 ? WHITE : table::look(b).colour;
            for (int k = 1; k <= 3; k++) {
                int x, y;
                if (table::screenOf(cam, (ball.x - ball.vx * k * 2) >> 8, (ball.y - ball.vy * k * 2) >> 8, pool::R, x, y)
                    && ((x ^ y ^ k) & 1))
                    gfx_pixel(x, y, k == 3 ? SURF_LT : col);
            }
        }
    }
    drawDrops();
    if (phase == PLACE) {
        int x, y;
        if (table::screenOf(cam, placeX, placeY, pool::R, x, y)) {
            uint8_t c = pool::canPlace(g, placeX, placeY) ? ((frame >> 3) & 1 ? AQUA : WHITE) : HOT;
            gfx_circle(x, y, 4, c);
        }
    }
    pop::draw();
    fx::drawFloats();
    if (!view3d || phase == PLACE) {
        gfx_fillRect(0, 0, 128, 28, NIGHT);
        gfx_fillRect(0, 101, 128, 27, NIGHT);
    } else {
        dither(0, 0, 128, 12, INK, 0);
    }
    hudTop();
    hudBottom();
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};
static const char *const TABLES[2] = {"TEAL", "VIOLET"};

// The title is the game itself: a slow orbit of the racked balls, the break,
// the table running out, and a fresh rack.
static void titleRack() {
    pool::newRack(g, pool::PRACTICE, seed += 77);
    phaseT = 0;
}

static void titleUpdate() {
    enum { BREAK = 150, RERACK = 520 };
    phaseT++;
    if (phaseT == BREAK) {
        pool::beginShot(g, pool::aimAt((g.balls[1].x - g.balls[0].x) >> 8, (g.balls[1].y - g.balls[0].y) >> 8), speedOf(225), 0);
    } else if (phaseT > BREAK) {
        pool::tick(g);
        if (phaseT > RERACK) titleRack();
    }
    // in on the rack, out as it scatters
    int out = fx::ease(fx::IN_OUT, fix::clamp((int)phaseT - BREAK, 0, 120), 120);
    fix::V3 t = {pool::W * 3 / 4 + 60 - out * 2, pool::H / 2, 0};
    cam.cx = 64; cam.cy = 82;
    cam.orbit(t, (uint16_t)(chgame.frameCount * 36 + 3000), (uint16_t)(3400 + out * 3), 720 + out * 4, 118);
}

static void titleRender(uint32_t frame) {
    table::draw(cam, g, table::Aim{}, frame);
    hud::logo(LOGO, 10);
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
        case 0: s.mode = (uint8_t)((s.mode + 3 + d) % 3); break;
        case 1: s.rival = (uint8_t)((s.rival + 7 + d) % 7); break;
        case 2: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 3: s.table = (uint8_t)(s.table ^ 1); felt(); break;
        case 4: s.sound = (uint8_t)(s.sound ^ 1); audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 5) { sfx(Sfx::SELECT); savegame::store(); newFrame(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 5; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { savegame::store(); titleRack(); scr = TITLE; sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::logo(LOGO, 2);
    Settings &s = savegame::s;
    const char *val[6] = {MODES[s.mode], s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : "2 PLAYERS",
                          LEVELS[s.level], TABLES[s.table], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[6] = {"GAME", "RIVAL", "LEVEL", "TABLE", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 6; i++) {
        int y = 40 + i * 13;
        bool on = cursor == i;
        int t = y - 3 - (i == 5), h = i == 5 ? 14 : 11;      // PLAY! is twice as tall
        if (on) { fillRound(4, t, 120, h, 2, PLUM); roundRect(4, t, 120, h, 2, FX_A); }
        if (i == 5) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        uint8_t vc = i == 1 && s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].colour : AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    if (s.rival < rivals::COUNT && cursor == 1) rivals::portrait(s.rival, 52, 33, rivals::CALM);
    if (s.rival < rivals::COUNT) {
        // the rival's record and hello
        char buf[24];
        char *p = buf;
        p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 121, "RECORD", VIOLET);
        text35(32, 121, buf, WHITE);
        const char *hi = rivals::bark(s.rival, rivals::HELLO, (uint8_t)(frame >> 8));
        text35(124 - text35Width(hi), 121, hi, rivals::ROSTER[s.rival].colour);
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
        case 1: toggleView(); scr = PLAY; break;
        case 2: newFrame(); break;
        case 3: scr = MENU; cursor = 0; neon::setCycle(neon::SWEEP); savegame::store(); break;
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
    if (phaseT <= 40) return;
    bool again = chgame.justPressed(A_BUTTON);
    if (!again && !chgame.justPressed(B_BUTTON)) return;
    neon::setCycle(neon::SWEEP);
    if (again) { sfx(Sfx::SELECT); newFrame(); }
    else { scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    table::Aim a = {};
    table::draw(cam, g, a, frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(10, 66, 108, 50, 3, NIGHT, playerColour(winner));
    char buf[24];
    for (uint8_t q = 0; q < 2; q++) {
        int y = 72 + q * 10;
        text35(16, y, playerName(q), playerColour(q));
        *fmtInt(fmtStr(buf, "POTS "), pots[q]) = 0;
        text35(44, y, buf, WHITE);
        *fmtInt(fmtStr(buf, "SHOTS "), shots[q]) = 0;
        text35(78, y, buf, CHROME);
    }
    if (vsRival()) {
        rivals::portrait(savegame::s.rival, 52, 42, winner == 1 ? rivals::HAPPY : rivals::CROSS);
        const char *b = rivals::bark(savegame::s.rival, winner == 1 ? rivals::WIN : rivals::LOSE, (uint8_t)(shots[0]));
        text35(64 - text35Width(b) / 2, 94, b, rivals::ROSTER[savegame::s.rival].colour);
    }
    if (why) {
        // who lost it, and how
        char line[40];
        fmtStr(fmtStr(fmtStr(line, playerName(whoLost)), ": "), why);
        int w = text35Width(line);
        gfx_fillRect(62 - w / 2, 28, w + 4, 9, INK);
        text35(64 - w / 2, 30, line, HOT);
    }
    if (phaseT > 40) text35(35, 106, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    pop::draw();                // the win's fountain over the score card
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    felt();
    titleRack();
    scr = TITLE;
}

void update() {
    neon::tick();
    fx::update();
    if (scr != PAUSE) pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 5; sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    case VERSUS: versusUpdate(); break;
    }
}

void render(uint32_t frame) {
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
    case 'H':       // state: screen phase turn rolling down frames shots
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, g.turn); *p++ = ' ';
        p = fmtInt(p, pool::rolling(g)); *p++ = ' ';
        p = fmtInt(p, g.down); *p++ = ' ';
        p = fmtInt(p, (int32_t)chgame.frameCount); *p++ = ' ';
        p = fmtInt(p, shots[0] + shots[1]); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P play (mode digit), V view toggle, L a frame lost on the 8, W won
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') { titleRack(); scr = TITLE; }
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            savegame::s.mode = (uint8_t)(args[1] >= '0' && args[1] <= '2' ? args[1] - '0' : 0);
            seed = 12345;
            newFrame();
        } else if (args[0] == 'V') toggleView();
        else if (args[0] == 'L') {          // the end of a frame lost on the 8 (the screen's look)
            why = "THE 8 WENT DOWN EARLY"; whoLost = 0; endFrame(1);
        } else if (args[0] == 'W') { why = nullptr; endFrame(0); }    // the player wins (the celebration's look)
        return true;
    case 'C':       // the computer plays the human's shot (tests): place if in hand, then shoot
        if (scr == PLAY && (phase == AIM || phase == PLACE) && !aiTurn()) {
            aiPrepare((uint8_t)(args[0] ? dbg::parseNum(args, 10) : 230));
            aim = aiPlan.angle;
            shoot(aiPower);
        }
        return true;
    case 'A': {     // aim at angle (65536 per turn) and shoot at power
        aim = (uint16_t)dbg::parseNum(args, 10);
        uint8_t pw = (uint8_t)dbg::parseNum(args, 10);
        if (pw) shoot(pw);
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
