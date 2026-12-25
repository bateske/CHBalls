// BLPachinko's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Pachi.h"
#include "Board.h"
#include "Sounds.h"
#include "Save.h"
#include "Card.h"
#include "Logo.h"
#include "src/kit/Neon.h"
#include "src/kit/Hud.h"
#include "src/kit/Pop.h"
#if defined(CHSIM)
extern void sim_cardEject(bool out);
#endif

namespace screens {

using pachi::Game;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER };
enum Mode : uint8_t { HIGH_SCORE, RACE };
enum End : uint8_t { CASHED, BUST, TIMEUP };

static const uint16_t RACE_TICKS = 120 * 60;
static const int16_t BOARD_CX = 52;          // the strategy view's board centre (the HUD is to its right)

static Scr scr = TITLE;
static Game g;
static bool view3d = true;
static view::Cam cam;
static int32_t camZoom = 0, camFx = 200, camFy = 236;   // the machine view's pull (Q8 zoom)
static uint8_t power = 60;
static uint16_t phaseT;
static uint8_t cursor;
static int32_t target;                       // personal best at the start of this session
static uint16_t timeLeft;                    // RACE: ticks
static bool ending;                          // RACE: time is up, the last balls finish
static uint8_t cashHold;                     // B held: cash out at 45
static uint8_t hitstop;
static uint8_t slowT;                        // slow motion ticks left
static int8_t slowBall = -1;
static uint16_t slowCool;
static uint8_t slowPhase;
static uint16_t slowCount;                   // slow motions this game (debug H)
static uint8_t wingsAnim, tulipAnim, springAnim;
static uint8_t pinSfx, payTick;
static bool autoPlay;
static uint8_t autoPower = 40;
static int32_t score;
static bool record;
static uint8_t endReason;
static uint32_t seed = 4242;
static uint16_t firedT;                      // ticks of fire since power-on: the first-time prompts
static bool knobTouched;
static bool saveDue;                        // saving uses the flush's scratch: done in render(), after gfx_wait()

static void saveSoon() { saveDue = true; }

static uint8_t mode() { return savegame::s.mode; }
static void sfx(Sfx s) { if (scr != TITLE) audio::sfx(s); }      // the title's machine is silent

// ------------------------------------------------------------------ cameras

static void updateCam() {
    if (!view3d) { board::frontCam(cam, BOARD_CX); return; }
    int32_t wz = 0, wx = 200, wy = 236;
    if (slowT && slowBall >= 0) { wz = 210; wx = pachi::machine.pockets[pachi::P_START].x; wy = pachi::machine.pockets[pachi::P_START].y + 6; }
    else if (g.roundsLeft) { wz = 150; wx = pachi::tulX() + 40; wy = pachi::tulY() + 30; }
    else if (g.reelState == pachi::R_SPIN && g.reach && g.reelT > 64) { wz = 110; wx = 200; wy = 280; }
    int32_t k = slowT ? 5 : 10;
    camZoom += (wz * 256 - camZoom) / k;
    camFx += (wx - camFx) / 6;
    camFy += (wy - camFy) / 6;
    board::machineCam(cam, camFx, camFy, (int)(camZoom >> 8));
}

// ------------------------------------------------------------------ flow

static bool openCard() {
    if (!card::begin(savegame::s.machineId)) return false;
    savegame::select(pachi::machine.id);
    card::palette();
    return true;
}

static void newGame() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    if(!card::ready()) return;
    pachi::newGame(g, seed);
    target = savegame::s.best[mode()];
    record = false;
    timeLeft = RACE_TICKS;
    ending = false;
    cashHold = 0;
    hitstop = slowT = 0;
    slowBall = -1;
    slowCool = 0;
    slowCount = 0;
    wingsAnim = tulipAnim = springAnim = 0;
    power = savegame::s.power;
    fx::clear();
    pop::clear();
    // Beginner's luck: the first spin introduces REACH and FEVER.
    g.rig = 3;
    neon::begin(neon::VIOLET_FELT); card::palette();
    neon::setCycle(neon::SWEEP);
    view3d = savegame::s.view3d;
    camZoom = 0; camFx = 200; camFy = 236;
    updateCam();
    scr = PLAY;
    phaseT = 0;
}

static void endGame(uint8_t why) {
    endReason = why;
    score = why == BUST ? 0 : g.stash + g.pending;
    record = false;
    uint16_t sc = (uint16_t)(score > 65535 ? 65535 : score);
    if (sc > savegame::s.best[mode()]) { savegame::s.best[mode()] = sc; record = sc > 0; }
    savegame::s.power = power;
    saveSoon();
    scr = OVER;
    phaseT = 0;
    slowT = 0;
    fx::clear();
    pop::clear();
    if (record) {
        fx::banner("NEW RECORD!", fx::B_RAINBOW, 34, 255);
        pop::rainbow(64, 34, 14);
        pop::fountain(64, 60, 14);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner(why == BUST ? "OUT OF BALLS" : why == CASHED ? "CASHED OUT" : "TIME UP", fx::B_GOLD, 34, 255);
        neon::setCycle(neon::SWEEP);
        sfx(Sfx::LOSE);
    }
}

// ------------------------------------------------------------------ the show

static void numFloat(char sign, int32_t n, int x, int y, uint8_t col) {
    char buf[8], *p = buf;
    *p++ = sign;
    p = fmtInt(p, n);
    *p = 0;
    fx::floatText(buf, x, y, col);
}

// Where the reels are on screen (the FEVER's rainbow comes out of them).
static void reelsAt(int &x, int &y) {
    x = 64; y = 50;
    board::screenOf(cam, 200, 295, 0, x, y);
}

static void showEvents() {
    for (uint8_t i = 0; i < g.nevents; i++) {
        const pachi::Event &e = g.events[i];
        int x = 64, y = 64;
        board::screenOf(cam, e.x, e.y, 0, x, y);
        switch (e.type) {
        case pachi::E_LAUNCH:
            springAnim = 8;
            if (!g.roundsLeft) sfx(Sfx::LAUNCH);
            break;
        case pachi::E_PIN:
            // a hard nail: a tick of sound and a white speck (at most one every 3 ticks)
            if (!pinSfx) {
                if (scr != TITLE) audio::sfx((uint8_t)Sfx::PIN, (uint8_t)(e.a % 5));
                pinSfx = 3;
                pop::spawn(x, y, 0, -6, 8, WHITE, 2);
            }
            break;
        case pachi::E_POCKET:
            if (e.a == pachi::P_START) {
                // a spin: gold, bigger with every spin already held
                sfx(Sfx::START);
                pop::burst(x, y, (uint8_t)(6 + 3 * g.hold), 22 + 4 * g.hold, GOLD);
                fx::shake(4, 1);
                if (slowT && slowBall >= 0) {
                    fx::banner("IN!", fx::B_GOLD, 60, 40);
                    fx::shake(6, 2);
                }
            } else if (e.a == pachi::P_TULIP) {
                // FEVER pays out: every ball a rainbow, the round's last a big one
                sfx(Sfx::POCKET);
                pop::burst(x, y, 8, 30, pop::RAINBOW);
                if (g.roundBalls >= pachi::machine.roundBalls) { pop::rainbow(x, y, 16); fx::shake(8, 2); }
                else fx::shake(3, 1);
            } else {
                sfx(Sfx::POCKET);
                pop::burst(x, y, (uint8_t)(3 + e.b), 18, AQUA);
            }
            numFloat('+', e.b, x - 4, y - 8, e.a == pachi::P_START ? GOLD : WHITE);
            break;
        case pachi::E_GATE:
            sfx(Sfx::GATE);
            pop::burst(x, y, 8, 22, FX_B);
            fx::floatText("WINGS!", x - 22, y - 6, FX_B);
            break;
        case pachi::E_STOP:
            sfx(Sfx::STOP);
            break;
        case pachi::E_REACH:
            sfx(Sfx::REACH);
            fx::banner("REACH!", fx::B_CYAN, 92, 70);     // under the reels: the crawl is the show
            reelsAt(x, y);
            pop::burst(x, y, 8, 20, AQUA);
            neon::setCycle(neon::STROBE);
            break;
        case pachi::E_MISS:
            if (g.reach) {
                // a REACH that came to nothing: so close (much less than a win)
                sfx(Sfx::MISS);
                reelsAt(x, y);
                fx::floatText("SO CLOSE!", x - 17, y + 8, CHROME);
            }
            neon::setCycle(neon::SWEEP);
            break;
        case pachi::E_FEVER: {
            // the jackpot: the biggest moment in the game
            hitstop = 6;
            fx::shake(16, 3);
            if (scr != TITLE) pal::flash(NIGHT, 0xF37, 8);
            char buf[14], *p = buf;
            if (e.a == 7) p = fmtStr(p, "SUPER FEVER!");
            else if (g.fevers > 1) { p = fmtStr(p, "FEVER x"); p = fmtInt(p, g.fevers); *p++ = '!'; }
            else p = fmtStr(p, "FEVER!!");
            *p = 0;
            fx::banner(buf, fx::B_RAINBOW, 56, 110);
            reelsAt(x, y);
            // (the pool holds 40 dots: a rainbow of n is n + 12)
            pop::rainbow(x, y, (uint8_t)(e.a == 7 ? 28 : 20));
            pop::fountain(x, 70, e.a == 7 ? 0 : 8);
            sfx(Sfx::FEVER);
            if (scr != TITLE) audio::led(audio::LED_PARTY);
            neon::setCycle(neon::STROBE);
            break;
        }
        case pachi::E_ROUND: {
            char buf[10], *p = buf;
            p = fmtStr(p, "ROUND ");
            p = fmtInt(p, e.a);
            *p = 0;
            fx::banner(buf, fx::B_GOLD, 60, 50);
            board::screenOf(cam, pachi::tulX(), pachi::tulY(), 0, x, y);
            pop::burst(x, y, 12, 26, pop::RAINBOW);    // the tulip opens
            sfx(Sfx::ROUND);
            break;
        }
        case pachi::E_FEVER_END: {
            char buf[14], *p = buf;
            *p++ = '+';
            p = fmtInt(p, g.feverWon);
            p = fmtStr(p, " BALLS");
            *p = 0;
            fx::banner(buf, fx::B_GOLD, 56, 120);
            pop::fountain(view3d ? 64 : BOARD_CX, 66, 24);
            neon::setCycle(neon::SWEEP);
            sfx(Sfx::WIN);
            break;
        }
        default:
            break;
        }
    }
}

static void animate() {
    if (wingsAnim < (g.wingsT ? 8 : 0)) wingsAnim++;
    else if (wingsAnim > (g.wingsT ? 8 : 0)) wingsAnim--;
    if (tulipAnim < (g.tulipOpen ? 8 : 0)) tulipAnim++;
    else if (tulipAnim > (g.tulipOpen ? 8 : 0)) tulipAnim--;
    if (springAnim) springAnim--;
    if (pinSfx) pinSfx--;
}

// Is a ball wobbling just over the start pocket? Then slow motion.
static void watchPocket() {
    if (slowCool) slowCool--;
    if (slowT) {
        slowT--;
        if (slowBall < 0 || !(g.balls[slowBall].flags & pachi::LIVE) || g.balls[slowBall].y < (pachi::machine.pockets[pachi::P_START].y-8) * 256) {
            if (slowT > 8) slowT = 8;
        }
        if (!slowT) { slowBall = -1; if (!g.roundsLeft && g.reelState != pachi::R_SPIN) neon::setCycle(neon::SWEEP); }
        return;
    }
    // only when it matters: no spin turning or held, so this ball is the hope
    if (slowCool || g.roundsLeft || g.hold || g.reelState != pachi::R_IDLE) return;
    const pachi::Pocket &p = pachi::machine.pockets[pachi::P_START];
    for (uint8_t i = 0; i < pachi::MAX_BALLS; i++) {
        const pachi::Ball &b = g.balls[i];
        if (!(b.flags & pachi::LIVE)) continue;
        int32_t dx = fix::iabs(b.x / 256 - p.x), dy = b.y / 256 - p.y;
        if (dx < 10 && dy > 5 && dy < 22 && fix::iabs(b.vx) + fix::iabs(b.vy) < 1750) {     // creeping (speeds: Pachi.cpp's time scale)
            slowT = 70;
            slowCount++;
            slowBall = (int8_t)i;
            slowCool = 420;
            neon::setCycle(neon::STROBE);
            return;
        }
    }
}

static void playUpdate() {
    phaseT++;
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return; }
    if (chgame.justPressed(SELECT_BUTTON)) {
        view3d = !view3d;
        savegame::s.view3d = view3d;
        sfx(Sfx::CURSOR);
    }
    // the knob: left / right turn it finely (held, it speeds up), up / down
    // swing it fast (from the start pocket's side to the tulip's in ~1/3 s)
    {
        static uint8_t knobHeld;
        bool coarse = chgame.anyPressed(UP_BUTTON | DOWN_BUTTON);
        int d = chgame.anyPressed(RIGHT_BUTTON | UP_BUTTON) ? 1 : chgame.anyPressed(LEFT_BUTTON | DOWN_BUTTON) ? -1 : 0;
        if (d) {
            if (knobHeld < 255) knobHeld++;
            int step = coarse ? (knobHeld == 1 ? 4 : 9) : knobHeld == 1 ? 1 : knobHeld < 12 ? (knobHeld & 1) : 3;
            uint8_t was = power;
            power = (uint8_t)fix::clamp(power + d * step, 0, 255);
            knobTouched = true;
            // a click on the press, a chime crossing into a zone (gold: spins, red: the tulip)
            auto zone = [](uint8_t p) { return p <= pachi::machine.leftMax ? 0 : p >= pachi::machine.rightMin ? 2 : 1; };
            if (zone(was) != zone(power)) audio::sfx((uint8_t)Sfx::CURSOR, (uint8_t)(zone(power) * 5));
            else if (knobHeld == 1) sfx(Sfx::CURSOR);
        } else {
            knobHeld = 0;
        }
    }
    if (autoPlay) power = pachi::inFever(g) ? pachi::machine.right : autoPower;
    // B held: cash out (the high-score game)
    if (mode() == HIGH_SCORE && chgame.pressed(B_BUTTON)) {
        if (++cashHold >= 45) { endGame(CASHED); return; }
    } else {
        cashHold = 0;
    }
    animate();
    if (hitstop) { hitstop--; return; }
    // Timed solo session.
    if (mode() == RACE && timeLeft) {
        timeLeft--;
        if (!timeLeft) {
            ending = true;
            fx::banner("TIME UP!", fx::B_RED, 56, 80);
            sfx(Sfx::DENY);
        }
    }
    watchPocket();
    // slow motion: the board runs one tick in three
    bool run = !slowT || (++slowPhase % 3) == 0;
    if (run) {
        bool fire = (chgame.pressed(A_BUTTON) || autoPlay) && !ending;
        if (fire && firedT < 65535) firedT++;
        pachi::tick(g, fire, power);
        showEvents();
    }
    // the payout pours into the tray
    if (g.pending) {
        uint8_t n = pachi::pour(g, g.roundsLeft ? 2 : 1);
        if (n && ++payTick % 4 == 0) {
            sfx(Sfx::PAYOUT);
            int x = view3d ? 14 : 117, y = view3d ? 4 : 12;
            pop::spawn(x + (int)(fx::rnd() % 9), y, (int)(fx::rnd() % 17) - 8, 6, 30, (payTick & 4) ? WHITE : CHROME, 3, 2);
        }
    }
    // the end
    if (mode() == RACE && ending) {
        if (!g.nlive && !g.pending) endGame(TIMEUP);
    } else if (g.stash <= 0 && !pachi::busy(g)) {
        endGame(BUST);
    }
}

// ------------------------------------------------------------------ drawing

static void ballIcon(int x, int y) {
    static const fix::M3 I = {{{16384, 0, 0}, {0, 16384, 0}, {0, 0, 16384}}};
    static const sphere::Look L = {sphere::PLAIN, CHROME, 0, 0};
    sphere::draw(x * 16 + 8, y * 16 + 8, 40, I, L);
}

static void hudColumn(uint32_t frame) {
    // the strategy view's right column: tray, best or time, the knob
    const int X = 107;
    char buf[12], *p;
    gfx_vline(X - 1, 0, 128, VIOLET);
    ballIcon(X + 1, 2);
    text35(X + 6, 1, "BALL", CHROME);
    p = buf; p = fmtInt(p, g.stash); *p = 0;
    if (text35x2Width(buf) <= 21) text35x2s(X + 21 - text35x2Width(buf), 8, buf, WHITE, PLUM);
    else text35s(X + 20 - text35Width(buf), 11, buf, WHITE, PLUM);
    if (g.pending) { p = buf; *p++ = '+'; p = fmtInt(p, g.pending); *p = 0; text35(X + 20 - text35Width(buf), 20, buf, GOLD); }
    if (mode() == HIGH_SCORE) {
        text35(X + 1, 30, "BEST", VIOLET);
        p = buf; p = fmtInt(p, target); *p = 0;
        text35(X + 20 - text35Width(buf), 37, buf, g.stash + g.pending > target ? AQUA : GOLD);
        if (cashHold) {
            gfx_rect(X, 46, 21, 5, GOLD);
            gfx_fillRect(X + 1, 47, cashHold * 19 / 45, 3, HOT);
        } else {
            text35(X + 1, 46, "CASH", GOLD);
        }
    } else {
        text35(X + 1, 30, "TIME", VIOLET);
        p = buf; p = fmtInt(p, (timeLeft + 59) / 60); *p = 0;
        text35(X + 20 - text35Width(buf), 37, buf, timeLeft < 600 && (frame & 8) ? HOT : WHITE);

    }
    // the reels' hold lamps
    for (uint8_t i = 0; i < pachi::MAX_HOLD; i++) gfx_fillRect(X + 2 + i * 5, 55, 3, 3, i < g.hold ? GOLD : NIGHT);
    // the knob: a gauge from weak (bottom) to strong (top)
    text35(X + 1, 62, "PWR", CHROME);
    const int GY0 = 70, GH = 44;
    gfx_rect(X + 3, GY0, 7, GH, VIOLET);
    int lvl = power * (GH - 2) / 255;
    // the zones beside the gauge: gold feeds the start pocket, hot the tulip
    for (int y = 0; y < GH - 2; y++) {
        int p = y * 255 / (GH - 2);
        uint8_t zc = p <= pachi::machine.leftMax ? GOLD : p >= pachi::machine.rightMin ? HOT : NIGHT;
        gfx_pixel(X + 1, GY0 + GH - 2 - y, zc);
    }
    for (int y = 0; y < lvl; y += 2) {
        int p = y * 255 / (GH - 2);
        gfx_hline(X + 4, GY0 + GH - 2 - y, 5, p <= pachi::machine.leftMax ? GOLD : p >= pachi::machine.rightMin ? HOT : VIOLET);
    }
    int ky = GY0 + GH - 2 - lvl;
    gfx_fillRect(X + 11, ky - 1, 6, 3, WHITE);
    gfx_pixel(X + 10, ky, WHITE);
    if (chgame.pressed(A_BUTTON) || autoPlay) text35(X + 1, 118, "FIRE", (frame >> 2) & 1 ? HOT : GOLD);
    else text35(X + 1, 118, "A", CHROME);
}

static void hudTop(uint32_t frame) {
    // the machine view: a band over the board
    char buf[12], *p;
    dither(0, 0, 128, 11, INK, 0);
    ballIcon(2, 3);
    p = buf; p = fmtInt(p, g.stash); *p = 0;
    text35s(9, 3, buf, WHITE, PLUM);
    if (g.pending) { p = buf; *p++ = '+'; p = fmtInt(p, g.pending); *p = 0; text35(11 + text35Width("0000"), 3, buf, GOLD); }
    if (mode() == HIGH_SCORE) {
        p = buf; p = fmtStr(p, "BEST "); p = fmtInt(p, target); *p = 0;
        text35(126 - text35Width(buf), 3, buf, g.stash + g.pending > target ? AQUA : GOLD);
    } else {
        p = buf; p = fmtInt(p, (timeLeft + 59) / 60); *p = 0;
        text35(126 - text35Width(buf), 3, buf, timeLeft < 600 && (frame & 8) ? HOT : WHITE);

    }
    // the knob, bottom right
    gfx_fillRect(88, 120, 38, 6, INK);
    gfx_rect(88, 120, 38, 6, VIOLET);
    int w = power * 34 / 255;
    gfx_hline(90, 124, pachi::machine.leftMax * 34 / 255, GOLD);
    gfx_hline(90 + pachi::machine.rightMin * 34 / 255, 124, 34 - pachi::machine.rightMin * 34 / 255, HOT);
    gfx_fillRect(90, 121, w, 2, power <= pachi::machine.leftMax ? GOLD : power >= pachi::machine.rightMin ? HOT : VIOLET);
    gfx_vline(90 + w, 119, 8, WHITE);
    if (cashHold) {
        gfx_rect(2, 120, 40, 6, GOLD);
        gfx_fillRect(3, 121, cashHold * 38 / 45, 4, HOT);
    }
}

static void playRender(uint32_t frame) {
    board::Show s;
    s.power = power;
    s.wings = wingsAnim;
    s.tulip = tulipAnim;
    s.spring = springAnim;
    s.strobe = g.roundsLeft > 0 && ((frame >> 2) & 1);
    s.frame = frame;
    board::draw(cam, g, s);
    if (slowT && ((frame >> 3) & 1)) text35(view3d ? 4 : 4, view3d ? 112 : 120, "SLOW-MO", FX_A);
    if (g.roundsLeft) {
        char buf[12], *p = buf;
        p = fmtStr(p, "FEVER");
        if (g.round) { *p++ = ' '; *p++ = 'R'; p = fmtInt(p, g.round); }
        *p = 0;
        text35(view3d ? 4 : 2, view3d ? 14 : 2, buf, (frame >> 2) & 1 ? FX_A : GOLD);
    }
    // where to aim when it changes: a FEVER is played on the right; open
    // wings want the balls back on the left
    const char *aim = pachi::inFever(g) && power < pachi::machine.rightMin ? "AIM RIGHT >>"
                      : !pachi::inFever(g) && g.wingsT && power > pachi::machine.leftMax ? "<< AIM LEFT"
                      // first time: what the buttons do, until they have been used
                      : firedT < 90 ? "HOLD A TO FIRE"
                      : !knobTouched && firedT < 600 ? "<> AIM THE BALLS" : 0;
    if (aim) {
        int w = text35Width(aim), x = view3d ? 64 - w / 2 : 52 - w / 2, y = view3d ? 104 : 112;
        panel(x - 3, y - 2, w + 6, 9, 2, NIGHT, (frame >> 3) & 1 ? HOT : GOLD);
        text35(x, y, aim, (frame >> 3) & 1 ? WHITE : GOLD);
    }
    fx::drawFloats();
    if (view3d) hudTop(frame);
    else hudColumn(frame);
    fx::drawBanner();
    pop::draw();            // over the banner: the FEVER's rainbow comes out from under its name
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const MODES[2] = {"HIGH SCORE", "TIME ATTACK"};


// The title: the machine plays by itself, by the game's own rules (in g,
// which a new game sets up afresh). Balls pour over the whole board, the
// reels never rest, and every few spins they stop on a FEVER, cut short.
static void titleTick() {
    bool fever = pachi::inFever(g);
    g.stash = 100;
    if (g.launchCool > 18) g.launchCool = 18;
    if (!fever && g.reelState == pachi::R_IDLE) {
        if (!g.hold) g.hold = 1;
        g.rig = (g.spins & 3) == 1 ? 7 : 0;
    }
    if (g.roundsLeft > 2) g.roundsLeft = 2;
    pachi::tick(g, true, fever ? pachi::machine.right : (uint8_t)(pachi::rnd(g) % 200));
}

static void titleUpdate() {
    titleTick();
    animate();
    showEvents();
    // the lights race for the jackpot only: the name stays easy to read
    neon::setCycle(g.win && g.reelState == pachi::R_SHOW ? neon::STROBE : neon::SWEEP);
    // the whole machine under its name; in on the reels for a REACH, over to
    // the tulip while it is open
    int32_t wz = 0, wx = 200, wy = 272;
    if (g.roundsLeft) { wz = 200; wx = pachi::tulX() - 78; wy = pachi::tulY() + 74; }
    else if (g.reach && (g.reelState == pachi::R_SHOW || g.reelT > 64)) wz = 256;
    camZoom += (wz * 256 - camZoom) / 24;
    camFx += (wx * 16 - camFx) / 24;
    camFy += (wy * 16 - camFy) / 24;
    int32_t z = camZoom >> 8;
    cam.cx = 64; cam.cy = 80;
    cam.orbit(fix::V3{200 + (((camFx / 16 - 200) * z) >> 8), 238 + (((camFy / 16 - 238) * z) >> 8), 0}, 16384,
              (uint16_t)(12000 - z * 10), 380 - ((z * 110) >> 8), 112);
}

static void titleStart() {
    if (!card::ready()) { card::builtin(); neon::begin(neon::VIOLET_FELT); }
    pachi::newGame(g, 7);
    fx::clear();
    pop::clear();
    wingsAnim = tulipAnim = springAnim = 0;
    camZoom = 0; camFx = 200 * 16; camFy = 272 * 16;
    scr = TITLE;
    for (uint8_t i = 0; i < 80; i++) titleTick();      // the first balls are already among the nails
    titleUpdate();
}

static void titleRender(uint32_t frame) {
    board::Show s = {power, wingsAnim, tulipAnim, springAnim, g.roundsLeft && ((frame >> 2) & 1), frame};
    board::draw(cam, g, s);
    pop::draw();
    hud::logo(LOGO, 10);
    hud::pressA(118, frame);
}

static void menuUpdate() {
    Settings &s = savegame::s;
    const uint8_t ROWS = 4;
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + ROWS - 1) % ROWS); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % ROWS); sfx(Sfx::CURSOR); }
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Sfx::CURSOR);
        switch (cursor) {
        case 0: s.mode ^= 1; break;
        case 1:
            if(card::select((uint8_t)((card::selected()+card::count()+d)%card::count()))) {
                savegame::select(pachi::machine.id); card::palette(); saveSoon();
            }
            return;
        case 2: s.sound ^= 1; audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 3) { sfx(Sfx::SELECT); saveSoon(); newGame(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 3; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { sfx(Sfx::CURSOR); saveSoon(); titleStart(); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::logo(LOGO, 3);
    Settings &s = savegame::s;
    const char *val[4] = {MODES[s.mode], pachi::machine.name, s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[4] = {"GAME", "MACHINE", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 4; i++) {
        int y = 35 + i * 17;
        bool on = cursor == i;
        int t = y - 3 - (i == 3), h = i == 3 ? 14 : 11;      // PLAY! is twice as tall
        if (on) { fillRound(4, t, 120, h, 2, PLUM); roundRect(4, t, 120, h, 2, FX_A); }
        if (i == 3) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        uint8_t vc = AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    char buf[24], *p = buf;
    p = fmtStr(p, "BEST "); p = fmtInt(p, s.best[s.mode]); *p = 0;
    text35(4, 104, buf, GOLD);
    text35(4, 117, s.mode == HIGH_SCORE ? "HOLD B TO CASH OUT" : "120 SEC - BEST SCORE", CHROME);
}

// ------------------------------------------------------------------ pause & over

static void pauseUpdate() {
    const uint8_t N = mode() == HIGH_SCORE ? 5 : 4;
    if (cursor >= N) cursor = 0;
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + N - 1) % N); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % N); sfx(Sfx::CURSOR); }
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        uint8_t item = cursor;
        if (N == 4 && item >= 2) item++;          // no CASH OUT in a race
        switch (item) {
        case 0: scr = PLAY; break;
        case 1: view3d = !view3d; savegame::s.view3d = view3d; updateCam(); scr = PLAY; break;
        case 2: scr = PLAY; endGame(CASHED); break;
        case 3: newGame(); break;
        case 4: savegame::s.power = power; saveSoon(); scr = MENU; cursor = 0; neon::setCycle(neon::SWEEP); break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    bool ch = mode() == HIGH_SCORE;
    uint8_t n = ch ? 5 : 4;
    panel(24, 30, 80, 14 + n * 12, 3, NIGHT, VIOLET);
    static const char *const ITEMS[5] = {"RESUME", "VIEW", "CASH OUT", "RESTART", "QUIT"};
    for (uint8_t i = 0; i < n; i++) {
        uint8_t item = (!ch && i >= 2) ? i + 1 : i;
        int y = 38 + i * 12;
        if (cursor == i) fillRound(28, y - 2, 72, 9, 2, PLUM);
        text35(64 - text35Width(ITEMS[item]) / 2, y, ITEMS[item], cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    phaseT++;
    if (phaseT > 40 && chgame.justPressed(A_BUTTON)) { neon::setCycle(neon::SWEEP); sfx(Sfx::SELECT); newGame(); }
    if (phaseT > 40 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    board::Show s = {power, 0, 0, 0, false, frame};
    board::draw(cam, g, s);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    panel(6, 50, 116, 74, 3, NIGHT, record ? AQUA : VIOLET);
    char buf[24], *p;
    const char *why = endReason == CASHED ? "CASHED OUT" : endReason == BUST ? "BUST" : "TIME UP";
    text35(12, 56, why, CHROME);
    p = buf; p = fmtInt(p, score); *p = 0;
    text35x2s(12, 64, buf, WHITE, PLUM);
    text35(14 + text35x2Width(buf), 69, "BALLS", CHROME);
    p = buf;
    p = fmtStr(p, record ? "PREVIOUS BEST " : "BALLS WON "); p = fmtInt(p, record ? target : g.won); *p = 0;
    text35(12, 79, buf, CHROME);
    p = buf; p = fmtStr(p, "PEAK "); p = fmtInt(p, g.peak); p = fmtStr(p, " FEVER "); p = fmtInt(p, g.fevers);
    *p = 0;
    text35(12, 88, buf, VIOLET);
    p = buf; p = fmtStr(p, "BEST "); p = fmtInt(p, savegame::s.best[mode()]); *p = 0;
    text35(12, 97, buf, record && (frame & 8) ? FX_B : GOLD);
    if (g.starts) {
        // how well you aimed: balls per start pocket
        p = buf; p = fmtStr(p, "START 1/"); p = fmtInt(p, (g.launched + g.starts / 2) / g.starts); *p = 0;
        text35(12, 105, buf, CHROME);
    }
    if (phaseT > 40) text35(64 - text35Width("A AGAIN  B MENU") / 2, 112, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(neon::VIOLET_FELT);
    openCard();
    view3d = savegame::s.view3d;
    power = savegame::s.power;
    titleStart();
}

void update() {
    if(!card::ready() && scr!=TITLE) {
        if(chgame.justPressed(A_BUTTON)) {
            bool ok=openCard();
            sfx(ok?Sfx::SELECT:Sfx::DENY);
            if(ok) { neon::setCycle(neon::SWEEP); scr=MENU; cursor=1; }
        }
        if(chgame.justPressed(B_BUTTON)) { sfx(Sfx::CURSOR); titleStart(); }
        return;
    }
    neon::tick();
    if (scr != PAUSE) { fx::update(); pop::update(); }
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) {
            scr = MENU; cursor = 3;
            neon::setCycle(neon::SWEEP);
            if (!card::ready()) openCard();       // put in while the title ran?
            sfx(Sfx::SELECT);
        }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    }
}

void render(uint32_t frame) {
    if(!card::ready() && scr!=TITLE) {
        static const char *const WHY[3][2]={{"INSERT THE SD CARD","WITH PACHINKO.DAT"},
            {"PACHINKO.DAT IS DAMAGED","COPY IT TO THE CARD AGAIN"},{"COPY PACHINKO.DAT","TO THIS SD CARD"}};
        const char *const *why=WHY[card::error()-1];
        gfx_clear(NIGHT);
        hud::logo(LOGO, 10);
        for(uint8_t i=0;i<2;i++) text35(64-text35Width(why[i])/2,58+i*12,why[i],GOLD);
        text35(64-text35Width("A RETRY   B BACK")/2,100,"A RETRY   B BACK",(frame>>4)&1?WHITE:CHROME);
        return;
    }
    if (saveDue) { saveDue = false; savegame::store(); }
    switch (scr) {
    case TITLE: titleRender(frame); break;
    case MENU: menuRender(frame); break;
    case PLAY: playRender(frame); break;
    case PAUSE: pauseRender(frame); break;
    case OVER: overRender(frame); break;
    }
}

#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[80], *p = buf;
    switch (cmd) {
#if defined(CHSIM)
    case 'Z': sim_cardEject(*args=='1'); return true;
#endif
    case 'U':
        p=fmtStr(p,"SD "); p=fmtInt(p,card::ready()); *p++=' ';
        p=fmtInt(p,card::error()); *p++=' '; p=fmtInt(p,card::count()); *p++=' ';
        p=fmtInt(p,card::selected()); *p++=' '; p=fmtInt(p,pachi::machine.id); *p++=' ';
        p=fmtInt(p,pachi::npins); *p++=' '; p=fmtInt(p,pachi::machine.pockets[0].pay);
        fmtStr(p,"\n"); dbg::print(buf); return true;
    case 'M':
        if(card::ready() && card::select((uint8_t)dbg::parseNum(args,10))) {
            savegame::select(pachi::machine.id); card::palette(); scr=MENU; cursor=1;
        }
        return true;
    case 'H':       // state: screen stash live pending feverRounds secondsLeft score record power starts launched fevers slowmos
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, g.stash); *p++ = ' ';
        p = fmtInt(p, g.nlive); *p++ = ' ';
        p = fmtInt(p, g.pending); *p++ = ' ';
        p = fmtInt(p, g.roundsLeft); *p++ = ' ';
        p = fmtInt(p, timeLeft / 60); *p++ = ' ';
        p = fmtInt(p, score); *p++ = ' ';
        p = fmtInt(p, record); *p++ = ' ';
        p = fmtInt(p, power); *p++ = ' ';
        p = fmtInt(p, g.starts); *p++ = ' ';
        p = fmtInt(p, g.launched); *p++ = ' ';
        p = fmtInt(p, g.fevers); *p++ = ' ';
        p = fmtInt(p, slowCount); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P play (mode digit), G straight into play, V view toggle
        if(!card::ready()) return true;
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') titleStart();
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P' || args[0] == 'G') {
            savegame::s.mode = (uint8_t)(args[1] == '1' ? 1 : 0);
            seed = 4242;
            newGame();
            if (args[0] == 'G') scr = PLAY;
        } else if (args[0] == 'V') { view3d = !view3d; updateCam(); }
        return true;
    case 'C': {     // the computer plays: fire at its power (C 0..255), C with no number toggles
        const char *a = args;
        while (*a == ' ') a++;
        if (*a) { autoPower = (uint8_t)dbg::parseNum(args, 10); autoPlay = true; }
        else autoPlay = !autoPlay;
        return true;
    }
    case 'X':       // cash out
        if (scr == PLAY) endGame(CASHED);
        return true;
    case 'F': {     // rig the next spin to win (F [symbol]) and queue one
        uint32_t sy = dbg::parseNum(args, 10);
        g.rig = (uint8_t)(sy >= 1 && sy <= 9 ? sy : 3);
        if (g.hold < pachi::MAX_HOLD) g.hold++;
        return true;
    }
    case 'D':       // set the tray (D n)
        g.stash = (int32_t)dbg::parseNum(args, 10);
        return true;
    case 'T':       // set the race clock (seconds)
        timeLeft = (uint16_t)(dbg::parseNum(args, 10) * 60);
        return true;
    case 'W':       // set the knob (W 0..255)
        power = (uint8_t)dbg::parseNum(args, 10);
        return true;
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
