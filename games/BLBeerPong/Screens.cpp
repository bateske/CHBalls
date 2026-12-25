// BLBeerPong's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Cups.h"
#include "Scene.h"
#include "Sounds.h"
#include "Save.h"
#include "Logo.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"

namespace screens {

using cups::Game;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };
enum Phase : uint8_t { AIM, POWER, ARC, FLY, SETTLE, AI_THINK, AI_AIM, AI_POWER, AI_ARC, SWAP };

static Scr scr = TITLE;
static Phase phase = AIM;
static Game g;
static int16_t aim;                 // 65536 per turn, + = left
static uint8_t power, arc;          // the meters
static int8_t meterDir = 1;
static int16_t errD, errX;          // this throw's release error
static bool view3d = true;
static view::Cam cam, camFrom, camTo;
static uint8_t camT = 255;
static uint16_t phaseT;
static uint8_t held;
static uint8_t cursor;
static uint8_t hitstop;
static uint8_t slowmo;              // rim-rattle slow motion, ticks left
static uint8_t slowTick;
static int8_t slowCup = -1;
static bool rattleHold;            // the rattle cam stays on the cup through the settle
static uint8_t strobeT;             // FX strobe after ON FIRE
static uint32_t seed = 12345;
static cups::Plan aiPlan;
static int16_t aiFrom;
static cups::Outcome last;
static uint8_t winner;
static uint8_t lastThrower;
static uint8_t snapCup;             // UP/DOWN: the cup the aim snapped to
static int32_t previewD;            // where the marker sits while aiming (mm along the line)
static uint8_t shown;               // whose throw the views show: the turn passes at once, the view after the settle
static uint8_t taught;              // the human's cups sunk since power-on (0: coach them, big hints)
static uint8_t lessons;             // the human's balls thrown since power-on
static cups::Throw lastT;           // the last throw as released (for SHORT! / LONG!)

static scene::Gone gone[scene::MAX_GONE];
static uint8_t ngone;
// a re-rack: the cups slide from their old places
static int16_t slideX[cups::NCUPS], slideY[cups::NCUPS];
static uint8_t slideT = 255;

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
// The soda in player p's cups.
static uint8_t soda(uint8_t p) { return p ? GOLD : AQUA; }

static void sfx(Sfx s) { audio::sfx(s); }

// ------------------------------------------------------------------ cameras

static void targetCam(view::Cam &c) {
    if (!view3d) { scene::topCam(c); return; }
    if (slowCup >= 0 && ((phase == FLY && slowmo) || (phase == SETTLE && rattleHold))) {
        const cups::Rack &r = g.rack[shown ^ 1];
        scene::rattleCam(c, r.x[slowCup], r.y[slowCup]);
    } else if (phase == FLY || phase == SETTLE) {
        scene::followCam(c, g.f, aim);
    } else {
        scene::aimCam(c, aim);
    }
}

static void swoop() {
    camFrom = cam;
    targetCam(camTo);
    camT = 0;
    if (camFrom.ortho || camTo.ortho) camT = 255;
}

static void updateCam() {
    view::Cam want;
    targetCam(want);
    if (camT < 255) {
        camTo = want;
        camT = camT > 255 - 10 ? 255 : (uint8_t)(camT + 10);
        cam = view::blend(camFrom, camTo, fx::ease(fx::IN_OUT, camT, 255));
        if (camT == 255) cam = camTo;
    } else if (!want.ortho && !cam.ortho && (phase == FLY || phase == SETTLE)) {
        cam = view::blend(cam, want, phase == SETTLE ? 0 : 40);
    } else {
        cam = want;
    }
}

// ------------------------------------------------------------------ flow

static void enterPhase(Phase p) {
    phase = p;
    phaseT = 0;
    held = 0;
}

static void holdBall() {
    g.f.x = 0;
    g.f.y = cups::YR * 256;
    g.f.z = cups::ZR * 256;
    g.f.state = cups::F_IDLE;
}

// Is cup i of r on the aim line? Returns its distance along it (mm), or 0.
static int32_t onCup(const cups::Rack &r, uint8_t i) {
    if (!(r.alive >> i & 1)) return 0;
    uint16_t a = (uint16_t)(16384 + aim);
    int32_t ux = fix::cos16(a), uy = fix::sin16(a), dx = r.x[i], dy = r.y[i] - cups::YR;
    int32_t across = (dx * uy - dy * ux) >> 14;
    if (across < -cups::RC || across > cups::RC) return 0;
    return (dx * ux + dy * uy) >> 14;
}
static bool onLine(const cups::Rack &r) {
    for (uint8_t i = 0; i < cups::NCUPS; i++) if (onCup(r, i)) return true;
    return false;
}
// A distance (mm) as a power meter value.
static int32_t powerOf(int32_t d) { return (d - cups::DMIN) * 255 / (cups::DMAX - cups::DMIN); }

// The next ball: re-rack if due, then the thrower aims.
static void startBall() {
    shown = g.turn;
    const cups::Rack &r = cups::target(g);
    for (uint8_t i = 0; i < cups::NCUPS; i++) { slideX[i] = r.x[i]; slideY[i] = r.y[i]; }
    uint8_t rr = cups::rerackDue(g);
    if (rr) {
        slideT = 0;
        fx::banner(rr == 1 ? "LAST CUP!" : "RE-RACK!", fx::B_CYAN, 92, 60);
        if (rr == 1) aim = 0;               // the last cup slid to the middle: so does the aim
        sfx(Sfx::RERACK);
    }
    power = arc = 0;
    holdBall();
    // the marker starts on the middle of the rack
    int32_t sy = 0, n = 0;
    for (uint8_t i = 0; i < cups::NCUPS; i++)
        if (r.alive >> i & 1) { sy += r.y[i]; n++; }
    previewD = (n ? sy / n : cups::BACK - cups::RS) - cups::YR;
    if (!aiTurn() && !onLine(r)) {
        // the aim line misses every cup (they went): snap to the best one
        cups::Plan p = cups::plan(g, 255, 128, 1);
        aim = p.t.aim;
        previewD = cups::distanceOf(p.t.power);
    }
    if (aiTurn()) enterPhase(AI_THINK);
    else enterPhase(AIM);
    swoop();
}

static void newMatch() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    cups::newGame(g, savegame::s.cups ? 6 : 10);
    ngone = 0;
    slideT = 255;
    slowmo = 0;
    hitstop = 0;
    aim = 0;
    fx::clear();
    pop::clear();
    neon::begin(savegame::surface());
    neon::setCycle(neon::SWEEP);
    view3d = savegame::s.view3d;
    scene::topCam(cam);
    scr = PLAY;
    startBall();
    cam = camTo;
    camT = 255;
    if (vsRival()) { scr = VERSUS; phaseT = 0; }
}

static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 20 && chgame.justPressed(A_BUTTON))) { scr = PLAY; phaseT = 0; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::BACK);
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
    text35x2(76 + slide, 78, r.name, r.colour);
    text35x2(10 - slide, 30, "YOU", AQUA);
    text35(10 - slide, 46, savegame::s.cups ? "6 CUPS" : "10 CUPS", CHROME);
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

static int32_t tri(int32_t spread) {
    if (spread <= 0) return 0;
    uint32_t m = (uint32_t)spread + 1;
    return (int32_t)(cups::rnd(seed) % m) + (int32_t)(cups::rnd(seed) % m) - spread;
}

static void throwBall(const cups::Throw &t, int32_t eD, int32_t eX) {
    errD = (int16_t)eD; errX = (int16_t)eX;
    lastT = t;
    cups::launch(g, t, eD, eX);
    sfx(Sfx::THROW);
    slowmo = 0;
    slowCup = -1;
    rattleHold = false;
    enterPhase(FLY);
    swoop();
}

static void humanThrow() {
    cups::Throw t = {aim, power, arc};
    int32_t w = cups::wobbleOf(arc);
    int32_t eD = tri(w), eX = tri(w);
    if (lessons < 255) lessons++;
    throwBall(t, eD, eX);
}

static void endMatch(uint8_t who) {
    winner = who;
    scr = OVER;
    phaseT = 0;
    bool humanWon = !vsRival() || who == 0;
    if (vsRival()) {
        if (who == 0) savegame::s.wins[savegame::s.rival]++;
        else savegame::s.losses[savegame::s.rival]++;
    }
    savegame::store();                      // the record, and the view last played in
    if (view3d) scene::aimCam(cam, 0);      // the table square on behind the result, wherever the ball ended
    if (humanWon) {
        fx::banner(vsRival() ? "YOU WIN!" : (who ? "P2 WINS!" : "P1 WINS!"), fx::B_RAINBOW, 20, 255);
        pop::fountain(64, 70, 30);
        pop::rainbow(64, 40);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner("YOU LOSE", fx::B_RED, 20, 255);
        sfx(Sfx::LOSE);
    }
}

// ------------------------------------------------------------------ the show

// A cup sunk: a rainbow pop (n dots, bigger on a streak) and soda thrown up.
static void splashAt(int32_t x, int32_t y, uint8_t col, uint8_t n) {
    if (ngone < scene::MAX_GONE) gone[ngone++] = {(int16_t)x, (int16_t)y, 0, col};
    int px, py;
    if (scene::screenOf(cam, x, y, cups::HC, px, py)) {
        pop::rainbow(px, py, n);
        for (uint8_t k = 0; k < 6; k++)
            pop::spawn(px, py, fx::rndRange(-14, 15), -fx::rndRange(18, 34), 34, k & 1 ? col : WHITE, 3, 3);
    }
}

static void showEvents() {
    const cups::Flight &f = g.f;
    for (uint8_t i = 0; i < f.nev; i++) {
        const cups::Event &e = f.ev[i];
        if (e.type == cups::EV_BOUNCE) {
            audio::sfx(Sfx::BOUNCE, (uint8_t)(e.speed > 3000 ? 0 : e.speed > 1500 ? 3 : 7));
            int px, py;
            if (scene::screenOf(cam, e.x, e.y, 0, px, py))
                for (uint8_t k = 0; k < 3; k++) pop::spawn(px, py, fx::rndRange(-10, 11), -fx::rndRange(2, 8), 14, SURF_LT, 2);
        } else if (e.type == cups::EV_RIM || e.type == cups::EV_WALL) {
            sfx(Sfx::RIM);
            int px, py;
            if (scene::screenOf(cam, e.x, e.y, e.z, px, py)) pop::burst(px, py, 4, 14, WHITE);
            if (e.type == cups::EV_RIM && e.z > cups::HC - 10) {
                // the rattle: slow motion, the camera drops in, the hall strobes
                if (!slowmo && !rattleHold) { slowCup = e.cup; slowmo = 54; rattleHold = true; swoop(); fx::shake(4, 1); }
                else if (slowmo < 30) slowmo = 30;
                neon::setCycle(neon::STROBE);
            }
        }
    }
}

static void fireTrail() {
    if (!g.fire || g.f.state != cups::F_FLYING) return;
    int px, py;
    if (!scene::screenOf(cam, g.f.x >> 8, g.f.y >> 8, g.f.z >> 8, px, py)) return;
    static const uint8_t FLAME[3] = {ORANGE, GOLD, HOT};
    pop::spawn(px + fx::rndRange(-2, 3), py + fx::rndRange(-2, 3), fx::rndRange(-6, 7), -fx::rndRange(4, 14),
               (uint8_t)fx::rndRange(8, 16), FLAME[fx::rndRange(0, 3)], 3);
}

// The flight ended: splash, the rules, the banners.
static void flightOver() {
    uint8_t thrower = g.turn;
    lastThrower = thrower;
    cups::Rack &r = cups::target(g);
    int8_t c = g.f.cup;
    int32_t cx = c >= 0 ? r.x[c] : 0, cy = c >= 0 ? r.y[c] : 0;
    bool sunk = g.f.state == cups::F_SUNK;
    uint8_t rims = g.f.rims;
    bool human = !vsRival() || thrower == 0;
    // a miss: where it went against the nearest cup on the rack (before resolve)
    const char *why = nullptr;
    if (!sunk && human) {
        int32_t d = cups::distanceOf(lastT.power) + errD;
        uint16_t a = (uint16_t)(16384 + lastT.aim);
        int32_t ux = fix::cos16(a), uy = fix::sin16(a);
        int32_t lx = (ux * d - uy * errX) >> 14, ly = cups::YR + ((uy * d + ux * errX) >> 14);
        int32_t best = 0x7FFFFFFF, along = 0;
        for (uint8_t i = 0; i < cups::NCUPS; i++) {
            if (!(r.alive >> i & 1)) continue;
            int32_t dx = r.x[i] - lx, dy = r.y[i] - ly, e = dx * dx + dy * dy;
            if (e < best) { best = e; along = (dx * ux + dy * uy) >> 14; }
        }
        why = best < (cups::RC + 34) * (cups::RC + 34) ? "SO CLOSE!" : along > cups::RC ? "SHORT!" :
              along < -cups::RC ? "LONG!" : "WIDE!";
    }
    last = cups::resolve(g);
    if (sunk) {
        uint8_t st = g.streak[thrower];                     // 1 on a first hit, climbs on a run
        uint8_t big = (uint8_t)(st > 4 ? 4 : st);
        splashAt(cx, cy, soda(thrower ^ 1), (uint8_t)(8 + big * 4));
        if (last.bonus >= 0) splashAt(r.x[last.bonus], r.y[last.bonus], soda(thrower ^ 1), 8);
        audio::sfx(Sfx::SPLASH, (uint8_t)((big - 1) * 3));  // a run climbs
        hitstop = (uint8_t)(4 + big);
        fx::shake((uint8_t)(6 + big * 2), 2);
        pal::flash(NIGHT, 0x3FC, 4);
    } else {
        sfx(Sfx::MISS);
    }
    rattleHold = slowmo != 0;
    slowmo = 0;
    if (!strobeT) neon::setCycle(neon::SWEEP);
    // the banner for the moment (the biggest wins)
    if (last.win) {
        // endMatch shows its own
    } else if (last.rebuttal || last.overtime) {
        // a rack emptied: the biggest splash before the end
        fx::banner("CLEARED!", fx::B_RAINBOW, 92, 70);
        pop::fountain(64, 60, 20);
        fx::shake(12, 3);
        hitstop = 8;
    } else if (last.fireOn) {
        fx::banner("ON FIRE!", fx::B_RED, 92, 80);
        pop::fountain(64, 60, 16);
        sfx(Sfx::FIRE);
        neon::setCycle(neon::STROBE);
        strobeT = 90;
        fx::shake(12, 3);
        audio::led(audio::LED_PARTY);
    } else if (last.bounce) {
        fx::banner("BOUNCE SHOT!", fx::B_RAINBOW, 92, 70);
        pop::fountain(64, 60, 14);
    } else if (last.ballsBack) {
        fx::banner("BALLS BACK!", fx::B_GOLD, 92, 70);
        sfx(Sfx::BACK);
    } else if (sunk && human && !taught) {
        // the first cup a newcomer sinks gets the party
        fx::banner("FIRST CUP!", fx::B_RAINBOW, 92, 70);
        pop::fountain(64, 60, 16);
        sfx(Sfx::BACK);
    } else if (sunk && rims) {
        fx::banner("RATTLER!", fx::B_CYAN, 92, 55);
    } else if (sunk && g.fire) {
        fx::banner("HEATING UP!", fx::B_GOLD, 92, 45);
    } else if (sunk) {
        static const char *const NICE[3] = {"SPLASH!", "SWISH!", "CUP!"};
        fx::banner(NICE[cups::rnd(seed) % 3], fx::B_GOLD, 92, 45);
    } else if (rims) {
        fx::banner("RIM OUT!", fx::B_WHITE, 92, 45);
    } else if (last.fireOut) {
        fx::banner("COOLED OFF", fx::B_WHITE, 92, 45);
    } else if (why) {
        fx::banner(why, fx::B_WHITE, 92, 40);
    }
    if (sunk && human && taught < 255) taught++;
    enterPhase(SETTLE);
}

// ------------------------------------------------------------------ play

static void aimKeys() {
    bool l = chgame.pressed(LEFT_BUTTON), r = chgame.pressed(RIGHT_BUTTON);
    if (l || r) {
        held = held < 250 ? held + 1 : held;
        int16_t step = held < 8 ? 4 : held < 24 ? 10 : 22;
        aim = (int16_t)fix::clamp(aim + (l ? step : -step), -2400, 2400);
    } else {
        held = 0;
    }
    if (chgame.justPressed(UP_BUTTON) || chgame.justPressed(DOWN_BUTTON)) {
        // snap to the next cup, left to right
        const cups::Rack &rk = cups::target(g);
        bool up = chgame.justPressed(UP_BUTTON);
        int32_t best = 0x7FFFFFFF;
        int8_t pick = -1;
        for (uint8_t i = 0; i < cups::NCUPS; i++) {
            if (!(rk.alive >> i & 1)) continue;
            cups::Throw t = cups::aimAt(rk.x[i], rk.y[i], 128);
            int32_t d = up ? t.aim - aim : aim - t.aim;
            if (d > 6 && d < best) { best = d; pick = (int8_t)i; }
        }
        if (pick < 0) {
            // wrap round to the far side
            for (uint8_t i = 0; i < cups::NCUPS; i++) {
                if (!(rk.alive >> i & 1)) continue;
                cups::Throw t = cups::aimAt(rk.x[i], rk.y[i], 128);
                int32_t d = up ? aim - t.aim : t.aim - aim;
                if (d >= 0 && (pick < 0 || d > best)) { best = d; pick = (int8_t)i; }
                if (pick < 0) best = 0;
            }
        }
        if (pick >= 0) {
            cups::Throw t = cups::aimAt(rk.x[pick], rk.y[pick], 128);
            aim = t.aim;
            snapCup = (uint8_t)pick;
            previewD = fix::hypot(rk.x[pick], rk.y[pick] - cups::YR);
        }
        sfx(Sfx::CURSOR);
    }
}

static void meter(uint8_t &m, uint8_t speed) {
    int v = m + meterDir * speed;
    if (v >= 255) { v = 255; meterDir = -1; }
    if (v <= 0) { v = 0; meterDir = 1; }
    m = (uint8_t)v;
}

// A meter stops: a little pop where its needle stands.
static void lockPop(uint8_t k, uint8_t v) {
    pop::burst(8 + k * 9, (view3d ? 96 : 92) - v * 70 / 255, 5, 16, k ? AQUA : GOLD);
}

static void aiPrepare() {
    uint8_t sk = rivals::skill(savegame::s.rival, rivals::GYM, savegame::s.level);
    aiPlan = cups::plan(g, sk, rivals::ROSTER[savegame::s.rival].power, seed ^ chgame.frameCount);
    aiFrom = aim;
}

// The cups on the move: sliding into a tighter rack, sinking away.
static void showTick() {
    if (slideT < 255) slideT = slideT > 255 - 8 ? 255 : (uint8_t)(slideT + 8);
    for (uint8_t i = 0; i < ngone; i++) gone[i].t++;
    while (ngone && gone[0].t > 32) {
        for (uint8_t i = 1; i < ngone; i++) gone[i - 1] = gone[i];
        ngone--;
    }
}

static void playUpdate() {
    phaseT++;
    if (strobeT && !--strobeT && !slowmo) neon::setCycle(neon::SWEEP);
    showTick();
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return; }
    if (chgame.justPressed(SELECT_BUTTON)) {
        view3d = !view3d;
        savegame::s.view3d = view3d;
        sfx(Sfx::CURSOR);
        swoop();
    }
    switch (phase) {
    case AIM:
        aimKeys();
        if (chgame.justPressed(A_BUTTON)) { power = 0; meterDir = 1; enterPhase(POWER); sfx(Sfx::CURSOR); }
        break;
    case POWER:
        if (chgame.justPressed(B_BUTTON)) { enterPhase(AIM); break; }
        meter(power, cups::PSPEED);
        // a press in its first ticks is the start press bouncing (a double tap): ignored
        if (chgame.justPressed(A_BUTTON) && phaseT > 5) { lockPop(0, power); arc = 0; meterDir = 1; enterPhase(ARC); sfx(Sfx::LOCK); }
        break;
    case ARC:
        if (chgame.justPressed(B_BUTTON)) { power = 0; meterDir = 1; enterPhase(POWER); break; }
        meter(arc, cups::ASPEED);
        if (chgame.justPressed(A_BUTTON)) { lockPop(1, arc); sfx(Sfx::LOCK); humanThrow(); }
        break;
    case FLY: {
        if (hitstop) { hitstop--; break; }
        if (slowmo) {
            slowmo--;
            if (!slowmo) { swoop(); if (!strobeT) neon::setCycle(neon::SWEEP); }
            if ((++slowTick % 3) != 0) break;
        }
        bool flying = cups::tick(g);
        showEvents();
        fireTrail();
        if (!flying) flightOver();
        break;
    }
    case SETTLE:
        if (hitstop) { hitstop--; break; }
        // A cuts the wait short once the outcome has shown
        if (phaseT > (last.win ? 50 : last.hit ? 60 : 40) || (phaseT > 16 && !last.win && chgame.justPressed(A_BUTTON))) {
            if (last.win) { endMatch(last.winner); return; }
            if (last.turnOver) {
                shown = g.turn;
                enterPhase(SWAP);
                aim = 0;
                swoop();
                const char *b = last.overtime ? "OVERTIME!" : last.rebuttal ? "LAST CHANCE!" :
                                aiTurn() ? "RIVAL UP" : vsRival() ? "YOUR TURN" : (g.turn ? "P2 UP" : "P1 UP");
                fx::banner(b, aiTurn() ? fx::B_RED : fx::B_CYAN, 92, 50);
                if (last.rebuttal || last.overtime) sfx(Sfx::FIRE);
                ngone = 0;
            } else {
                startBall();
            }
        }
        break;
    case SWAP:
        holdBall();
        if (phaseT > 40 || (phaseT > 10 && chgame.justPressed(A_BUTTON))) startBall();
        break;
    case AI_THINK:
        if (phaseT == 1) aiPrepare();
        if (phaseT > 18) enterPhase(AI_AIM);
        break;
    case AI_AIM: {
        int t = phaseT * 256 / 26;
        if (t > 256) t = 256;
        int32_t d = aiPlan.t.aim - aiFrom;
        aim = (int16_t)(aiFrom + d * fx::ease(fx::OUT_CUBIC, t, 256) / 256);
        if (phaseT > 32) { power = 0; enterPhase(AI_POWER); }
        break;
    }
    case AI_POWER:
        power = (uint8_t)(power + 5 > aiPlan.t.power ? aiPlan.t.power : power + 5);
        if (power >= aiPlan.t.power && phaseT > 10) { arc = 0; enterPhase(AI_ARC); sfx(Sfx::LOCK); }
        break;
    case AI_ARC:
        arc = (uint8_t)(arc + 6 > aiPlan.t.arc ? aiPlan.t.arc : arc + 6);
        if (arc >= aiPlan.t.arc && phaseT > 10) {
            sfx(Sfx::LOCK);
            aim = aiPlan.t.aim;
            throwBall(aiPlan.t, aiPlan.errD, aiPlan.errX);
        }
        break;
    }
}

// ------------------------------------------------------------------ drawing

static void miniRack(int x, int y, const cups::Rack &r, uint8_t col) {
    // the rack from above, tiny: the far row at the top
    for (uint8_t i = 0; i < cups::NCUPS; i++) {
        if (!(r.alive >> i & 1)) continue;
        int px = x + r.x[i] / 28, py = y + (cups::BACK - r.y[i]) / 28;
        gfx_fillRect(px, py, 2, 2, col);
    }
}

static void miniBall(int x, int y, bool fire) {
    fix::M3 m;
    m.identity();
    sphere::Look l = {sphere::PLAIN, (uint8_t)(fire ? ORANGE : WHITE), 0, 0};
    sphere::draw(x * 16 + 8, y * 16 + 8, 40, m, l);
}

static void hudTop() {
    for (uint8_t p = 0; p < 2; p++) {
        int x = p ? 66 : 0;
        bool on = shown == p && scr == PLAY;
        uint8_t col = on && g.fire ? FX_A : playerColour(p);
        gfx_fillRect(x, 0, 62, 11, on ? col : NIGHT);
        if (on) gfx_hline(x, 11, 62, FX_A);
        text35(x + 3, 3, playerName(p), on ? INK : playerColour(p));
        // their own cups (what the other player attacks)
        miniRack(x + 52, 1, g.rack[p], on ? INK : soda(p));
        if (on && scr == PLAY) {
            int bx = x + 4 + text35Width(playerName(p)) + 2;
            for (uint8_t b = 0; b < g.ballsLeft && b < 4; b++) miniBall(bx + b * 5, 3, g.fire);
        }
    }
}

static void meters(int x0, int y0, int h, bool lit) {
    // the power bar and the arc bar, bottom to top
    bool showP = phase == POWER || phase == ARC || phase == AI_POWER || phase == AI_ARC;
    bool showA = phase == ARC || phase == AI_ARC;
    if (!showP) return;
    int g0 = h / 2, g1 = h * 4 / 5;      // the power fill's gold: where the cups on the line are
    for (uint8_t k = 0; k < 2; k++) {
        int x = x0 + k * 9;
        gfx_fillRect(x, y0, 6, h, INK);
        gfx_rect(x - 1, y0 - 1, 8, h + 2, k == 0 ? VIOLET : PLUM);
        if (k == 0) {
            // where the cups on the aim line are: a tick each (EASY), the rack's span
            const cups::Rack &rk = g.rack[shown ^ 1];
            int32_t lo = 255, hi = 0;
            for (uint8_t i = 0; i < cups::NCUPS; i++) {
                int32_t d = onCup(rk, i);
                if (!d) continue;
                int32_t pw = fix::clamp(powerOf(d), 0, 255);
                if (pw < lo) lo = pw;
                if (pw > hi) hi = pw;
                if (savegame::s.level == 0 && !aiTurn()) gfx_hline(x - 5, y0 + h - 1 - (int)pw * h / 255, 4, WHITE);
            }
            if (hi >= lo) {
                g0 = (int)(lo - 7) * h / 255; g1 = (int)(hi + 7) * h / 255;
                gfx_fillRect(x - 4, y0 + h - 1 - g1, 2, g1 - g0 + 1, GOLD);
            }
        } else {
            // the sweet spot and the wobble zone
            int s0 = y0 + h - 150 * h / 255, s1 = y0 + h - 100 * h / 255;
            gfx_vline(x - 2, s0, s1 - s0, AQUA);
            gfx_vline(x - 2, y0, s0 - y0, ORANGE);
            if (!showA) continue;
        }
        uint8_t v = k ? arc : power;
        int fill = v * h / 255;
        for (int i = 0; i < fill; i += 2) {
            uint8_t c;
            if (k == 0) c = i < g0 ? AQUA : i <= g1 ? GOLD : HOT;
            else c = i < 100 * h / 255 ? VIOLET : i < 150 * h / 255 ? AQUA : ORANGE;
            gfx_hline(x + 1, y0 + h - 1 - i, 4, c);
        }
        gfx_hline(x - 1, y0 + h - fill, 8, lit ? WHITE : CHROME);
    }
    text35(x0 + 1, y0 + h + 3, "P", VIOLET);
    if (showA) text35(x0 + 10, y0 + h + 3, "A", AQUA);
}

static scene::Show makeShow(uint32_t frame, cups::Rack &drawn) {
    scene::Show s = {};
    const cups::Rack &r = g.rack[shown ^ 1];
    drawn = r;
    if (phase == SETTLE && last.overtime) drawn.alive = 0;     // the cleared rack stays clear until the swap
    if (slideT < 255) {
        int e = fx::ease(fx::IN_OUT, slideT, 255);
        for (uint8_t i = 0; i < cups::NCUPS; i++) {
            drawn.x[i] = (int16_t)(slideX[i] + (r.x[i] - slideX[i]) * e / 255);
            drawn.y[i] = (int16_t)(slideY[i] + (r.y[i] - slideY[i]) * e / 255);
        }
    }
    bool aiming = phase == AIM || phase == POWER || phase == ARC || phase == AI_AIM || phase == AI_POWER ||
                  phase == AI_ARC || phase == AI_THINK;
    s.marker = aiming && phase != AI_THINK;
    if (s.marker) {
        cups::Throw t = {aim, power, arc};
        if (phase == AIM || phase == AI_AIM) {
            int32_t pw = ((previewD - cups::DMIN) * 255) / (cups::DMAX - cups::DMIN);
            t.power = (uint8_t)fix::clamp(pw, 0, 255);
        }
        cups::landing(t, s.mx, s.my);
        s.path = phase == ARC || phase == AI_ARC || (!view3d && phase == POWER);
        if (phase == POWER) t.arc = 128;
        s.t = t;
    }
    s.ball = true;
    s.held = aiming || phase == SWAP;
    s.fire = g.fire;
    s.soda = soda(shown ^ 1);
    s.gone = gone;
    s.ngone = ngone;
    (void)frame;
    return s;
}

// What A does now. Until the player has sunk a cup it is big and blinks.
static void hint(const char *t, const char *learn, uint32_t frame) {
    int y = view3d ? 120 : 106;
    if (taught || lessons > 9) { text35(124 - text35Width(t), y, t, CHROME); return; }
    int w = text35Width(learn);
    gfx_fillRect(124 - w - 3, y - 2, w + 5, 9, INK);
    text35(124 - w, y, learn, (frame >> 3) & 1 ? WHITE : GOLD);
}

static void playRender(uint32_t frame) {
    cups::Rack drawn;
    scene::Show s = makeShow(frame, drawn);
    scene::draw(cam, drawn, g.f, s, frame);
    fx::drawFloats();
    if (!view3d) {
        scene::sideStrip(drawn, g.f, s, frame);
        meters(5, 22, 70, (frame >> 2) & 1);
    } else {
        dither(0, 0, 128, 12, INK, 0);
        meters(5, 26, 70, (frame >> 2) & 1);
    }
    hudTop();
    pop::draw();
    if (!aiTurn()) {
        if (phase == AIM) hint(g.rebut ? "SINK THEM ALL" : "A POWER", "<> AIM  A POWER", frame);
        else if (phase == POWER) hint("A LOCK", "A: STOP ON GOLD", frame);
        else if (phase == ARC) hint("A THROW", "A: STOP IN AQUA", frame);
    }
    if (aiTurn() && (phase == AI_THINK || phase == AI_AIM)) {
        int y = view3d ? 100 : 78;
        rivals::portrait(savegame::s.rival, 100, y, rivals::CALM);
    }
    if (phase == SETTLE && vsRival() && (last.hit || last.fireOn) && phaseT > 8) {
        // the rival's face: pleased with their hit, cross at yours
        int y = view3d ? 100 : 78;
        rivals::portrait(savegame::s.rival, 100, y, lastThrower == 1 ? rivals::HAPPY : rivals::CROSS);
    }
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};
static const char *const TABLES[4] = {"ARENA", "MAPLE", "TEAL", "VIOLET"};

// The title is the game itself: a slow walk round a rack of cups while balls
// come in down the table and splash. Fresh cups slide in as they run out.
// Silent, and nothing of it is kept.
static void titleRack() {
    cups::newGame(g, 10);
    holdBall();
    shown = 0;
    phase = FLY;
    phaseT = 0;
    ngone = 0;
    const cups::Rack &r = cups::target(g);
    for (uint8_t i = 0; i < cups::NCUPS; i++) { slideX[i] = r.x[i]; slideY[i] = (int16_t)(r.y[i] - 380); }
    slideT = 0;
}

static void titleStart() {
    titleRack();
    slideT = 255;
    pop::clear();
    neon::setCycle(neon::SWEEP);
    scr = TITLE;
}

static void titleUpdate() {
    cups::Rack &r = cups::target(g);
    showTick();
    phaseT++;
    if (g.f.state == cups::F_FLYING) {
        // quick up the table, then slow down into the cups
        bool near = g.f.y > 1300 * 256;
        bool flying = true;
        for (uint8_t k = near ? phaseT & 1 : 3; k && flying; k--) flying = cups::tick(g);
        int px, py;
        if (!flying) {
            if (g.f.state == cups::F_SUNK) {
                r.alive &= (uint16_t)~(1u << g.f.cup);
                splashAt(r.x[g.f.cup], r.y[g.f.cup], soda(1), 12);
            }
            holdBall();
            phaseT = 0;
        } else if (near && (phaseT & 3) == 1 && scene::screenOf(cam, g.f.x >> 8, g.f.y >> 8, g.f.z >> 8, px, py)) {
            pop::trail(px, py, pop::RAINBOW);
        }
    } else if (phaseT > 14 && slideT == 255) {
        if (cups::count(r) < 4) titleRack();
        else {
            // a hard flat throw, then a lob
            cups::Plan p = cups::plan(g, 255, cups::count(r) & 1 ? 255 : 60, chgame.frameCount);
            cups::launch(g, p.t, p.errD, p.errX);
        }
    }
    cam.cx = 64; cam.cy = 84;
    cam.orbit(fix::V3{0, cups::BACK - cups::RS, 50}, (uint16_t)(chgame.frameCount * 40 + 13000), 5000, 1000, 205);
}

static void titleRender(uint32_t frame) {
    cups::Rack drawn;
    scene::Show s = makeShow(frame, drawn);
    scene::draw(cam, drawn, g.f, s, frame);
    pop::draw();
    dbg::prof(4);
    hud::logo(LOGO, 8);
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
        case 0: s.cups ^= 1; break;
        case 1: s.rival = (uint8_t)((s.rival + 7 + d) % 7); break;
        case 2: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 3: s.table = (uint8_t)((s.table + 4 + d) % 4); neon::begin(savegame::surface()); break;
        case 4: s.sound ^= 1; audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 5) { sfx(Sfx::SELECT); savegame::store(); newMatch(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 5; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { savegame::store(); titleStart(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::logo(LOGO, 2);
    Settings &s = savegame::s;
    const char *val[6] = {s.cups ? "6" : "10", s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : "2 PLAYERS",
                          LEVELS[s.level], TABLES[s.table & 3], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[6] = {"CUPS", "RIVAL", "LEVEL", "TABLE", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 6; i++) {
        int y = 35 + i * 13;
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
    if (s.rival < rivals::COUNT && cursor == 1) rivals::portrait(s.rival, 52, 31, rivals::CALM);
    if (cursor == 3) {
        // a swatch of the table
        gfx_fillRect(44, 66, 30, 8, SURF);
        gfx_hline(44, 66, 30, FX_A);
        gfx_vline(58, 66, 8, SURF_DK);
    }
    if (s.rival < rivals::COUNT) {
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
        case 1: view3d = !view3d; savegame::s.view3d = view3d; scr = PLAY; swoop(); break;
        case 2: newMatch(); break;
        case 3: neon::setCycle(neon::SWEEP); savegame::store(); scr = MENU; cursor = 0; break;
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
    cups::Rack drawn;
    scene::Show s = makeShow(frame, drawn);
    s.marker = s.path = false;
    s.ball = false;
    scene::draw(cam, drawn, g.f, s, frame);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    panel(8, 62, 112, 56, 3, NIGHT, playerColour(winner));
    char buf[24], *p;
    text35(56, 66, "CUPS", VIOLET);
    text35(80, 66, "HIT%", VIOLET);
    text35(104, 66, "RUN", VIOLET);
    for (uint8_t q = 0; q < 2; q++) {
        int y = 74 + q * 9;
        text35(14, y, playerName(q), playerColour(q));
        uint8_t sunk = (uint8_t)(g.cupsAtStart - cups::count(g.rack[q ^ 1]));
        p = buf; p = fmtInt(p, sunk); *p = 0;
        text35(60, y, buf, WHITE);
        p = buf; p = fmtInt(p, g.throws[q] ? g.hits[q] * 100 / g.throws[q] : 0); *p = 0;
        text35(84, y, buf, CHROME);
        p = buf; p = fmtInt(p, g.bestStreak[q]); *p = 0;
        text35(108, y, buf, g.bestStreak[q] >= 3 ? ORANGE : CHROME);
    }
    if (vsRival()) {
        rivals::portrait(savegame::s.rival, 98, 34, winner == 1 ? rivals::HAPPY : rivals::CROSS);
        const char *b = rivals::bark(savegame::s.rival, winner == 1 ? rivals::WIN : rivals::LOSE, (uint8_t)g.throws[0]);
        text35(64 - text35Width(b) / 2, 96, b, rivals::ROSTER[savegame::s.rival].colour);
    }
    if (phaseT > 40) text35(64 - text35Width("A AGAIN  B MENU") / 2, 108, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(savegame::surface());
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
    case PLAY: playUpdate(); if (scr == PLAY) updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    case VERSUS: versusUpdate(); break;
    }
}

void idle() { savegame::flush(); }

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
    case 'H':       // state: screen phase turn cups0 cups1 balls fire human rebuttal
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, g.turn); *p++ = ' ';
        p = fmtInt(p, cups::count(g.rack[0])); *p++ = ' ';
        p = fmtInt(p, cups::count(g.rack[1])); *p++ = ' ';
        p = fmtInt(p, g.ballsLeft); *p++ = ' ';
        p = fmtInt(p, g.fire); *p++ = ' ';
        p = fmtInt(p, !aiTurn() && phase == AIM); *p++ = ' ';
        p = fmtInt(p, g.rebut); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P play (cups digit 0 ten / 1 six), V view toggle
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') titleStart();
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            savegame::s.cups = (uint8_t)(args[1] == '1');
            seed = 12345;
            newMatch();
        } else if (args[0] == 'V') { view3d = !view3d; swoop(); }
        return true;
    case 'X': {     // throw: aim power arc (no wobble)
        if (scr != PLAY || aiTurn()) return true;
        cups::Throw t;
        t.aim = (int16_t)dbg::parseNum(args, 10);
        t.power = (uint8_t)dbg::parseNum(args, 10);
        t.arc = (uint8_t)dbg::parseNum(args, 10);
        aim = t.aim; power = t.power; arc = t.arc;
        throwBall(t, 0, 0);
        return true;
    }
    case 'C':       // the computer throws the human's ball (tests)
        if (scr == PLAY && phase == AIM && !aiTurn()) {
            uint8_t sk = (uint8_t)(args[0] ? dbg::parseNum(args, 10) : 200);
            cups::Plan pl = cups::plan(g, sk, 128, seed ^ chgame.frameCount);
            aim = pl.t.aim; power = pl.t.power; arc = pl.t.arc;
            throwBall(pl.t, pl.errD, pl.errX);
        }
        return true;
    case 'R': {     // racks: keep the first n cups of each: R n0 n1
        int32_t n0 = dbg::parseNum(args, 10), n1 = dbg::parseNum(args, 10);
        g.rack[0].alive = (uint16_t)((1u << fix::clamp(n0, 1, 10)) - 1);
        g.rack[1].alive = (uint16_t)((1u << fix::clamp(n1, 1, 10)) - 1);
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
