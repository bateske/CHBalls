// BLSkee's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Skee.h"
#include "Lane.h"
#include "Sounds.h"
#include "Save.h"
#include "Logo.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"

namespace screens {

using skee::Game;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };
enum Phase : uint8_t { AIM, CHARGE, ROLL, SETTLE, AI_THINK, AI_AIM, AI_CHARGE };

static const uint8_t NOMINAL = 150;     // the power the aim path is drawn for
static const uint8_t NPATH = 24;

static Scr scr = TITLE;
static Phase phase = AIM;
static Game g;
static int16_t curX;                    // the shooter's release point, mm
static uint16_t curH = skee::STRAIGHT;  // heading
static int8_t curE;                     // english -3..3
static int16_t aimX[2];                 // each human's aim, kept between balls
static uint16_t aimH[2] = {skee::STRAIGHT, skee::STRAIGHT};
static int8_t aimE[2];
static uint8_t power;
static int8_t powerDir = 1;
static bool view3d = true;
static view::Cam cam;
static bool camCut = true;
static uint16_t phaseT;
static uint8_t held;
static uint8_t cursor;
static bool slow;                       // a rim rattle: the physics runs one tick in three
static uint8_t slowTick;
static uint8_t strobeT;                 // the hall strobes after a jackpot
static uint8_t litVal, litT;            // the ring that just scored, flashing
static uint8_t dropT;                   // the ball sinking into its hole
static int16_t markX[2], markY[2];      // each player's last landing
static uint8_t lastPow[2];              // each player's last release on the meter (0: none)
static skee::Pt path[NPATH];
static uint8_t npath;
static bool pathDirty = true;
static int16_t ghostX, ghostY;
static skee::Plan aiPlan;
static int16_t aiFromX;
static uint16_t aiFromH;
static uint32_t seed = 12345;
static uint8_t winner;                  // OVER: 0 / 1, 2 a tie
static uint16_t ticketsWon, ticketsShown;
static bool newBest;
static uint8_t hitstop;                 // the biggest hit of a ball freezes the show a beat
static uint8_t streak[2];               // each side's balls of 40+ in a row
static uint8_t rolls;                   // the human's balls this power-on: the first-time prompts stop after 2
static bool aimed, scored;              // the human has moved the aim / scored once (this power-on)
static uint8_t lineHole;                // Lane's Show::hole: the top hole the aim line points at
static uint8_t sweetP[2], sweetV[2];    // EASY: meter marks, the power for a value (0: none)

static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static uint8_t players() { return savegame::s.rival == savegame::SOLO ? 1 : 2; }
static bool aiTurn() { return vsRival() && g.turn == 1; }
static const char *playerName(uint8_t p) {
    if (p == 0) return players() == 2 && !vsRival() ? "P1" : "YOU";
    return vsRival() ? rivals::ROSTER[savegame::s.rival].name : "P2";
}
static uint8_t playerColour(uint8_t p) {
    if (p == 0) return AQUA;
    return vsRival() ? rivals::ROSTER[savegame::s.rival].colour : HOT;
}

static void sfx(Sfx s) { audio::sfx(s); }

// ------------------------------------------------------------------ tickets

// Paper tickets fluttering out of the machine's slot.
struct Ticket { int16_t x, y; int8_t vx, vy; uint8_t life; };
static Ticket tks[18];

static void spawnTickets(int x, int y, uint8_t n) {
    for (uint8_t i = 0; i < 18 && n; i++) {
        Ticket &t = tks[i];
        if (t.life) continue;
        t.x = (int16_t)(x * 16); t.y = (int16_t)(y * 16);
        t.vx = (int8_t)fx::rndRange(-14, 15); t.vy = (int8_t)fx::rndRange(-40, -18);
        t.life = (uint8_t)fx::rndRange(40, 70);
        n--;
    }
}

static void ticketsTick() {
    for (uint8_t i = 0; i < 18; i++) {
        Ticket &t = tks[i];
        if (!t.life) continue;
        t.life--;
        t.x = (int16_t)(t.x + t.vx); t.y = (int16_t)(t.y + t.vy);
        if (t.vy < 30) t.vy = (int8_t)(t.vy + 2);
    }
}

static void ticketsDraw(uint32_t frame) {
    for (uint8_t i = 0; i < 18; i++) {
        const Ticket &t = tks[i];
        if (!t.life) continue;
        int x = t.x >> 4, y = t.y >> 4;
        bool flat = ((frame >> 2) + i) & 1;
        gfx_fillRect(x, y, flat ? 5 : 3, flat ? 2 : 3, ORANGE);
        gfx_pixel(x + (flat ? 2 : 1), y, GOLD);
    }
}

// ------------------------------------------------------------------ cameras

static void targetCam(view::Cam &c) {
    if (!view3d) { lane::fullCam(c); return; }
    const phys::Ball &b = g.ball;
    int32_t bx = b.x >> 8, by = b.y >> 8;
    // the title's camera hangs back, so the ball rolls clear of PRESS A
    int32_t back = scr == TITLE ? 550 : 0;
    switch (phase) {
    case ROLL:
        if (g.state == skee::ROLL) {
            lane::chaseCam(c, bx, by - back);
            if (by > 1100) {
                view::Cam bc;
                lane::boardCam(bc, bx, by, false);
                c = view::blend(c, bc, fix::clamp((by - 1100) * 256 / 1300, 0, 256));
            }
        } else {
            lane::boardCam(c, bx, by, slow);
        }
        break;
    case SETTLE:
        lane::boardCam(c, bx, by, false);
        break;
    default:
        if (back) lane::chaseCam(c, curX, skee::START_Y - back);
        else lane::aimCam(c, curX);
        break;
    }
}

static void updateCam() {
    view::Cam want;
    targetCam(want);
    if (camCut || want.ortho || cam.ortho) { cam = want; camCut = false; return; }
    cam = view::blend(cam, want, phase == ROLL ? 70 : 36);
}

// ------------------------------------------------------------------ flow

static void enterPhase(Phase p) {
    phase = p;
    phaseT = 0;
    held = 0;
}

// The last ball's stakes: what it needs to win once the other side is done.
static void lastBallCue() {
    uint8_t me = g.turn, o = (uint8_t)(1 - me);
    if (skee::ballsLeft(g, me) != 1) return;
    int32_t need = (int32_t)g.score[o] - g.score[me] + 10;
    char buf[12], *p = buf;
    if (players() == 2 && skee::ballsLeft(g, o) == 0 && need > 0 && need <= 100) {
        p = fmtStr(p, need == 100 ? "NEED 100!" : "NEED ");
        if (need < 100) { p = fmtInt(p, need); *p++ = '+'; *p = 0; }
    } else {
        fmtStr(p, "LAST BALL");
    }
    fx::banner(buf, aiTurn() ? fx::B_RED : fx::B_CYAN, 30, 60);
}

static void startTurn() {
    power = 0;
    pathDirty = true;
    ghostY = 0;
    lastBallCue();
    if (aiTurn()) {
        curX = 0; curH = skee::STRAIGHT; curE = 0;
        enterPhase(AI_THINK);
    } else {
        curX = aimX[g.turn]; curH = aimH[g.turn]; curE = aimE[g.turn];
        enterPhase(AIM);
    }
}

// Nothing of the last game's show is left on the screen.
static void clearShow() {
    fx::clear();
    pop::clear();
    for (uint8_t i = 0; i < 18; i++) tks[i].life = 0;
    hitstop = 0;
    slow = false; strobeT = 0; litT = 0; dropT = 0;
    camCut = true;
}

static void newGame() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    skee::newGame(g, players(), seed);
    for (uint8_t p = 0; p < 2; p++) { aimX[p] = 0; aimH[p] = skee::STRAIGHT; aimE[p] = 0; markY[p] = 0; lastPow[p] = 0; }
    clearShow();
    streak[0] = streak[1] = 0;
    neon::begin(neon::LANE);
    view3d = savegame::s.view3d;
    scr = PLAY;
    startTurn();
    if (vsRival()) { scr = VERSUS; phaseT = 0; }
}

static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 20 && chgame.justPressed(A_BUTTON))) { scr = PLAY; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::JACKPOT);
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
    text35(10 - slide, 46, "9 BALLS", CHROME);
    text35(10 - slide, 54, "EACH", CHROME);
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

static void shoot(uint8_t pw) {
    if (!aiTurn()) { aimX[g.turn] = curX; aimH[g.turn] = curH; aimE[g.turn] = curE; }
    g.releaseX = curX;
    lastPow[g.turn] = pw;
    if (!aiTurn() && rolls < 255) rolls++;
    skee::beginShot(g, curX, curH, pw, curE);
    sfx(Sfx::ROLL);
    slow = false;
    dropT = 0;
    enterPhase(ROLL);
}

// ------------------------------------------------------------------ the show

static bool effectAt(int32_t x, int32_t y, int &px, int &py) {
    if (view3d) return lane::screenOf(cam, x, y, skee::R, px, py);
    return lane::topScreenOf(x, y, px, py);
}

// A word over a point on the board, kept clear of the score bar.
static void wordAt(const char *t, int px, int py) { fx::floatText(t, px - text35Width(t) / 2, py < 28 ? 16 : py - 12, HOT); }

static void endSlow() {
    if (slow) { slow = false; if (!strobeT) neon::setCycle(neon::SWEEP); }
}

static void showResult() {
    int16_t v = g.value;
    uint8_t p = g.turn;
    if (g.landY) { markX[p] = g.landX; markY[p] = g.landY; }
    endSlow();
    int px = 64, py = 64;
    effectAt(g.ball.x >> 8, g.ball.y >> 8, px, py);
    if (v <= 0) {
        streak[p] = 0;
        fx::banner("GUTTER!", fx::B_RED, 60, 50);
        if (!aiTurn() && rolls <= 2) fx::floatText("HOLD A LONGER", 64 - text35Width("HOLD A LONGER") / 2, 76, WHITE);
        sfx(Sfx::GUTTER);
        if (aiTurn()) fx::floatText(rivals::bark(savegame::s.rival, rivals::MISS, (uint8_t)seed), 64, 76, playerColour(1));
        return;
    }
    litVal = (uint8_t)v; litT = 90;
    dropT = 1;
    uint8_t st = v >= 40 ? ++streak[p] : (streak[p] = 0);
    if (v == 100) {
        fx::banner("JACKPOT!", fx::B_RAINBOW, 44, 110);
        neon::setCycle(neon::STROBE);
        strobeT = 100;
        pal::flash(NIGHT, 0xFD2, 8);
        fx::shake(18, 3);
        hitstop = 6;
        pop::rainbow(px, py, 28);
        pop::fountain(64, 100, 20);
        spawnTickets(px, py, 12);
        sfx(Sfx::JACKPOT);
        audio::led(audio::LED_PARTY);
    } else if (v == 50) {
        fx::banner("FIFTY!", fx::B_GOLD, 44, 70);
        pop::rainbow(px, py, 12);
        fx::shake(7, 2);
        hitstop = 3;
        spawnTickets(px, py, 5);
        audio::sfx(Sfx::SCORE, 9);
    } else {
        // landed by a top hole and missed it: a near miss reads as one, and
        // weaker than a score (no pops, a dim word)
        int32_t lx = g.landX, ly = g.landY - skee::HOLE_Y, hx = lx < 0 ? lx + skee::HOLE_X : lx - skee::HOLE_X;
        bool close = g.landY && (hx * hx + ly * ly < 80 * 80 || lx * lx + ly * ly < 100 * 100);
        char buf[6], *q = buf;
        *q++ = '+'; q = fmtInt(q, v); *q = 0;
        fx::floatText(close ? "SO CLOSE!" : buf, close ? px - 17 : px - 6, py - 10, close ? CHROME : v >= 30 ? GOLD : WHITE);
        if (!close) pop::burst(px, py, (uint8_t)(v / 4), v * 2 / 3, v >= 40 ? HOT : v >= 30 ? GOLD : AQUA);
        if (v == 40) { hitstop = 2; fx::shake(3, 1); }
        audio::sfx(Sfx::SCORE, (uint8_t)((v - 10) / 5 + (st > 1 ? st : 0)));
        if (!aiTurn() && !scored && v >= 20) {
            // the first score of the session gets a cheer
            fx::banner("NICE ROLL!", fx::B_CYAN, 92, 50);
            pop::burst(px, py, 10, 30, GOLD);
        }
    }
    if (!aiTurn()) scored = true;
    // a run of 40s and better: louder each ball
    if (st >= 2) {
        char buf[12], *q = buf;
        q = fmtInt(q, st); fmtStr(q, " IN A ROW!");
        if (st >= 3 && v < 50) { fx::banner(buf, aiTurn() ? fx::B_RED : fx::B_GOLD, 92, 60); if (!aiTurn()) pop::rainbow(64, 92, 10); }
        else fx::floatText(buf, 64 - text35Width(buf) / 2, view3d ? 30 : 108, GOLD);
    }
    if (aiTurn()) {
        const char *b = rivals::bark(savegame::s.rival, v >= 50 ? rivals::GOOD : v <= 10 ? rivals::MISS : rivals::GOOD,
                                     (uint8_t)(seed >> 3));
        if (v >= 50 || v <= 10) fx::floatText(b, 64 - text35Width(b) / 2, 92, playerColour(1));
    }
}

static void endGame() {
    scr = OVER;
    phaseT = 0;
    Settings &s = savegame::s;
    uint8_t np = players();
    if (np == 1) winner = 0;
    else winner = g.score[0] > g.score[1] ? 0 : g.score[1] > g.score[0] ? 1 : 2;
    ticketsWon = skee::tickets(g.score[0], g.hundreds[0]);
    ticketsShown = 0;
    s.jackpots = (uint16_t)(s.jackpots + g.hundreds[0]);
    if (np == 2 && !vsRival()) {            // two players share the prize
        ticketsWon = (uint16_t)(ticketsWon + skee::tickets(g.score[1], g.hundreds[1]));
        s.jackpots = (uint16_t)(s.jackpots + g.hundreds[1]);
    }
    s.tickets += ticketsWon;
    newBest = g.score[0] > s.best;
    if (newBest) s.best = g.score[0];
    if (np == 2 && !vsRival() && g.score[1] > s.best) { s.best = g.score[1]; newBest = true; }
    if (vsRival() && winner < 2) {
        if (winner == 0) s.wins[s.rival]++;
        else s.losses[s.rival]++;
    }
    savegame::store();
    bool humanWon = np == 1 || !vsRival() || winner == 0;
    if (winner == 2) {
        fx::banner("TIE GAME", fx::B_CYAN, 34, 255);
        sfx(Sfx::SELECT);
    } else if (humanWon) {
        const char *t = np == 1 ? (newBest ? "NEW BEST!" : "GAME OVER") : vsRival() ? "YOU WIN!" : winner ? "P2 WINS!" : "P1 WINS!";
        fx::banner(t, np == 1 && !newBest ? fx::B_CYAN : fx::B_RAINBOW, 34, 255);
        if (np > 1 || newBest) {
            pop::fountain(64, 70, 30);
            pop::rainbow(64, 34, 20);
            neon::setCycle(neon::STROBE);
            audio::led(audio::LED_PARTY);
        }
        sfx(Sfx::WIN);
    } else {
        fx::banner("YOU LOSE", fx::B_RED, 34, 255);
        sfx(Sfx::LOSE);
    }
}

// ------------------------------------------------------------------ play

// EASY: the power that brings the ball down at the rings (k 0) or the top row
// (k 1) on the current line (the AI's search), and what it would score there.
// One prediction a tick (about 5 ms on the device), nine ticks a mark: both
// are up long before the meter gets there.
static const uint8_t SWEET_STEPS = 9;
static void sweet(uint8_t k, uint8_t it) {
    static uint8_t lo, hi;
    int32_t lx, ly, ty = k ? skee::HOLE_Y : skee::RING_Y;
    if (!it) { lo = 0; hi = 255; if (!k) sweetV[0] = sweetV[1] = 0; }
    if (it < SWEET_STEPS - 1) {
        uint8_t mid = (uint8_t)((lo + hi) / 2);
        skee::predict(curX, curH, mid, curE, &lx, &ly);
        if (ly < ty) lo = mid; else hi = mid;
        return;
    }
    sweetP[k] = (uint8_t)((lo + hi + 1) / 2);
    skee::predict(curX, curH, sweetP[k], curE, &lx, &ly);
    int16_t v = skee::region(lx, ly);
    sweetV[k] = (uint8_t)(v > 10 && (!k || v != sweetV[0]) ? v : 0);
}

static void aimKeys() {
    if (chgame.pressed(B_BUTTON)) {
        if (chgame.justPressed(RIGHT_BUTTON) && curE < 3) { curE++; sfx(Sfx::CURSOR); pathDirty = true; }
        if (chgame.justPressed(LEFT_BUTTON) && curE > -3) { curE--; sfx(Sfx::CURSOR); pathDirty = true; }
        return;
    }
    bool l = chgame.pressed(LEFT_BUTTON), r = chgame.pressed(RIGHT_BUTTON);
    bool u = chgame.pressed(UP_BUTTON), d = chgame.pressed(DOWN_BUTTON);
    if (l || r || u || d) {
        aimed = true;
        held = held < 250 ? held + 1 : held;
        if (l || r) {
            int32_t step = held < 12 ? 3 : held < 40 ? 7 : 12;
            curX = (int16_t)fix::clamp(curX + (r ? step : -step), -skee::MAX_X, skee::MAX_X);
        }
        if (u || d) {
            int32_t step = held < 12 ? 12 : held < 40 ? 30 : 60;
            int32_t dev = (int16_t)(uint16_t)(curH - skee::STRAIGHT);
            dev = fix::clamp(dev + (u ? -step : step), -(int32_t)skee::MAX_DEV, (int32_t)skee::MAX_DEV);
            curH = (uint16_t)(skee::STRAIGHT + dev);
        }
        pathDirty = true;
    } else {
        held = 0;
    }
}

static void playUpdate() {
    phaseT++;
    ticketsTick();
    if (litT) litT--;
    if (strobeT && !--strobeT && !slow) neon::setCycle(neon::SWEEP);
    if (chgame.justPressed(START_BUTTON)) {
        if (phase == CHARGE) { phase = AIM; power = 0; }        // the menu wants A: this charge is off
        scr = PAUSE; cursor = 0; sfx(Sfx::SELECT);
        return;
    }
    if (chgame.justPressed(SELECT_BUTTON)) {
        view3d = !view3d;
        savegame::s.view3d = view3d;
        camCut = true;
        sfx(Sfx::CURSOR);
    }
    if (phase != ROLL && phase != SETTLE) {
        // the ball waits at the release point
        g.ball.x = curX * 256;
        g.ball.y = skee::START_Y * 256;
        g.ball.z = 0;
        g.ball.flags = phys::ACTIVE | phys::STILL;
    }
    switch (phase) {
    case AIM:
        aimKeys();
        if (chgame.justPressed(A_BUTTON)) { power = 0; powerDir = 1; enterPhase(CHARGE); }
        break;
    case CHARGE: {
        if (chgame.justPressed(B_BUTTON)) { phase = AIM; power = 0; break; }
        // EASY marks the meter where the line scores: the rings, then the top row
        if (savegame::s.level == 0 && phaseT <= 2 * SWEET_STEPS)
            sweet((uint8_t)((phaseT - 1) / SWEET_STEPS), (uint8_t)((phaseT - 1) % SWEET_STEPS));
        int p = power + powerDir * skee::METER_STEP;
        if (p >= 255) { p = 255; powerDir = -1; }
        if (p <= 0) { p = 0; powerDir = 1; }
        power = (uint8_t)p;
        if (savegame::s.level == 0 && (phaseT & 3) == 1) {
            int32_t lx, ly;
            skee::predict(curX, curH, power, curE, &lx, &ly);
            ghostX = (int16_t)lx; ghostY = (int16_t)ly;
        }
        if (!chgame.pressed(A_BUTTON)) {
            // a tap is not a throw (it would only roll back): say how
            if (power < 20) { phase = AIM; sfx(Sfx::DENY); fx::floatText("HOLD A", 64 - text35Width("HOLD A") / 2, 66, WHITE); break; }
            shoot(power);
        }
        break;
    }
    case ROLL: {
        if (hitstop) { hitstop--; break; }
        if (g.state == skee::DONE) {
            if (dropT && dropT < 16) dropT++;
            if (phaseT > 6 && (!dropT || dropT >= 16)) enterPhase(SETTLE);
            break;
        }
        if (slow && (++slowTick % 3) != 0) break;
        uint8_t ev = skee::tick(g);
        // a ball on its way back to the gutter: fast-forward the walk of shame
        for (uint8_t k = 0; k < 3 && g.state == skee::ROLL && g.ball.vy < 0; k++) ev |= skee::tick(g);
        int px, py;
        if (ev & skee::EV_LAUNCH) {
            // off the hump: the harder the ball, the higher the note and the kick
            int32_t sp = g.ball.vy >> 8;
            audio::sfx(Sfx::LAUNCH, (uint8_t)fix::clamp((sp - 22) / 5, 0, 9));
            fx::shake((uint8_t)fix::clamp(sp / 8, 2, 6), 1);
            if (effectAt(g.ball.x >> 8, g.ball.y >> 8, px, py)) pop::burst(px, py, 3, 14, GOLD);
        }
        if (ev & skee::EV_WALL) {
            sfx(Sfx::WALL);
            // off the net: say so, it drops into the 10s
            if (g.state == skee::FLY && g.ball.y > (skee::BACK_Y - 120) * 256 && effectAt(g.ball.x >> 8, g.ball.y >> 8, px, py)) {
                wordAt("TOO LONG", px, py);
                pop::burst(px, py, 3, 12, VIOLET);
            }
        }
        if (ev & skee::EV_BACK) {
            if (effectAt(g.ball.x >> 8, g.ball.y >> 8, px, py)) wordAt("TOO SOFT", px, py);
        }
        if (ev & skee::EV_RIM) {
            sfx(Sfx::RIM);
            if (effectAt(g.ball.x >> 8, g.ball.y >> 8, px, py)) pop::burst(px, py, 3, 14, WHITE);
            if (!slow) {
                slow = true;
                slowTick = 0;
                neon::setCycle(neon::STROBE);
                fx::floatText("RATTLE!", 64 - text35Width("RATTLE!") / 2, view3d ? 30 : 108, FX_A);
            }
        }
        if (ev & (skee::EV_SCORE | skee::EV_GUTTER)) { showResult(); phaseT = 0; }
        break;
    }
    case SETTLE:
        // A cuts the wait short (after a beat, so a late press is not lost into it)
        if (phaseT > (g.value == 100 ? 110 : 60) || (phaseT > 12 && chgame.justPressed(A_BUTTON))) {
            dropT = 0;
            if (skee::finishBall(g)) { endGame(); return; }
            startTurn();
        }
        break;
    case AI_THINK:
        if (phaseT == 1) {
            uint8_t r = savegame::s.rival;
            aiPlan = skee::plan(g, skee::levelSkill(rivals::skill(r, rivals::ARCADE, savegame::s.level), savegame::s.level),
                                rivals::ROSTER[r].nerve,
                                seed ^ (chgame.frameCount * 2654435761u));
            aiFromX = curX; aiFromH = curH;
        }
        if (phaseT > 16) enterPhase(AI_AIM);
        break;
    case AI_AIM: {
        int t = phaseT * 256 / 30;
        if (t > 256) t = 256;
        int e = fx::ease(fx::OUT_CUBIC, t, 256);
        curX = (int16_t)(aiFromX + (aiPlan.x - aiFromX) * e / 256);
        int32_t d = (int16_t)(uint16_t)(aiPlan.heading - aiFromH);
        curH = (uint16_t)(aiFromH + d * e / 256);
        if ((phaseT & 3) == 0) pathDirty = true;
        if (phaseT > 40) { power = 0; enterPhase(AI_CHARGE); }
        break;
    }
    case AI_CHARGE:
        power = (uint8_t)(power + skee::METER_STEP > aiPlan.power ? aiPlan.power : power + skee::METER_STEP);
        if (power >= aiPlan.power && phaseT > 15) {
            curX = aiPlan.x; curH = aiPlan.heading; curE = aiPlan.english;
            shoot(aiPlan.power);
        }
        break;
    }
    if (pathDirty && phase != ROLL && phase != SETTLE && ((phaseT & 3) == 1 || phase == AIM && !held)) {
        int32_t lx, ly;
        skee::predict(curX, curH, NOMINAL, curE, &lx, &ly, path, NPATH, &npath);
        while (npath && path[npath - 1].y >= skee::HUMP_Y) npath--;
        pathDirty = false;
        // where the line meets the top row: a hole lined up blinks in the alley cam
        lineHole = 0;
        if (npath) {
            const skee::Pt &e = path[npath - 1];
            int32_t dy = fix::sin16(curH);
            int32_t x = dy > 0 ? e.x + fix::cos16(curH) * (skee::HOLE_Y - e.y) / dy : 9999;
            for (int8_t sd = -1; sd <= 1; sd++)
                if (fix::iabs(x - sd * skee::HOLE_X) < (sd ? skee::HOLE_R + 30 : skee::FIFTY_R)) lineHole = (uint8_t)(sd + 2);
        }
    }
}

// ------------------------------------------------------------------ drawing

static void hudTop() {
    uint8_t np = players();
    for (uint8_t p = 0; p < 2; p++) {
        int x = p ? 65 : 0;
        bool on = g.turn == p && scr == PLAY && p < np;
        gfx_fillRect(x, 0, 63, 12, on ? playerColour(p) : NIGHT);
        if (on) gfx_hline(x, 12, 63, FX_A);
        char buf[8];
        if (p >= np) {
            text35(x + 2, 2, "BEST", VIOLET);
            fmtInt(buf, savegame::s.best);
            text35(x + 61 - text35Width(buf), 2, buf, GOLD);
            continue;
        }
        uint8_t ink = on ? INK : playerColour(p);
        text35(x + 2, 2, playerName(p), ink);
        uint16_t sc = g.score[p];
        if (g.turn == p && g.state == skee::DONE && g.value > 0 && scr == PLAY) sc = (uint16_t)(sc + g.value);
        fmtInt(buf, sc);
        text35(x + 61 - text35Width(buf), 2, buf, on ? INK : WHITE);
        uint8_t left = skee::ballsLeft(g, p);
        for (uint8_t i = 0; i < skee::BALLS; i++)
            gfx_hline(x + 2 + i * 3, 9, 2, i < left ? (on ? INK : WHITE) : (on ? PLUM : PLUM));
    }
}

static void powerBar(int y) {
    gfx_fillRect(14, y, 100, 7, INK);
    gfx_rect(13, y - 1, 102, 9, VIOLET);
    int w = power * 98 / 255;
    for (int i = 0; i < w; i += 2) {
        uint8_t c = i < 50 ? AQUA : i < 80 ? GOLD : HOT;
        gfx_vline(15 + i, y + 1, 5, c);
    }
    // where the last ball was let go: a hair more or less than that
    if (uint8_t lp = lastPow[g.turn]) gfx_vline(15 + lp * 98 / 255, y - 2, 11, WHITE);
    // EASY: let go on a number
    if (savegame::s.level == 0 && phase == CHARGE)
        for (uint8_t k = 0; k < 2; k++) {
            if (!sweetV[k]) continue;
            int x = 15 + sweetP[k] * 98 / 255;
            uint8_t c = sweetV[k] == 100 ? GOLD : sweetV[k] == 50 ? AQUA : WHITE;
            char buf[4];
            fmtInt(buf, sweetV[k]);
            text35s(x - text35Width(buf) / 2, y - 9, buf, c, INK);
            gfx_vline(x, y - 3, 3, c);
        }
}

// A first-time hint, centred over the lane, until the player has done it.
static void hint(const char *t, int y) {
    text35s(64 - text35Width(t) / 2, y, t, (chgame.frameCount >> 3) & 1 ? WHITE : GOLD, INK);
}

static void spinBall(int x, int y) {
    fix::M3 m;
    m.identity();
    sphere::Look l = {sphere::PLAIN, WHITE, 0, 0};
    sphere::draw(x * 16, y * 16, 6 * 16, m, l);
    gfx_fillCircle(x + curE * 2, y, 1, HOT);
}

static void hudBottom() {
    bool charging = phase == CHARGE || phase == AI_CHARGE;
    if (charging) {
        powerBar(119);
        if (phase == CHARGE && rolls < 2) hint(savegame::s.level == 0 ? "LET GO ON A NUMBER" : "LET GO!", 86);
        return;
    }
    char buf[12], *p = buf;
    p = fmtStr(p, "BALL "); p = fmtInt(p, (int32_t)g.thrown[g.turn] + 1); p = fmtStr(p, "/9");
    if (phase == AI_THINK || phase == AI_AIM) {
        if (!view3d) gfx_fillRect(0, 116, 128, 12, NIGHT);
        text35(2, 120, playerName(1), playerColour(1));
        text35(4 + text35Width(playerName(1)), 120, "IS UP", CHROME);
        text35(126 - text35Width(buf), 120, buf, CHROME);
        return;
    }
    if (phase != AIM) return;
    if (view3d) {
        if (rolls < 2) hint(aimed ? "HOLD A, LET GO" : "<> AIM  HOLD A", 112);
        text35s(2, 121, buf, WHITE, INK);
        spinBall(119, 119);
        return;
    }
    if (rolls < 2) {
        gfx_fillRect(0, 117, 128 - 24 - text35Width(buf), 11, NIGHT);
        text35(2, 120, aimed ? "HOLD A, LET GO" : "<> AIM  HOLD A", (chgame.frameCount >> 3) & 1 ? WHITE : GOLD);
    } else {
        text35(2, 120, "HOLD A", CHROME);
        text35(32, 120, "B+<> SPIN", CHROME);
    }
    text35(111 - text35Width(buf), 120, buf, WHITE);
    spinBall(121, 121);
}

static void playRender(uint32_t frame) {
    lane::Show s;
    bool aiming = phase == AIM || phase == CHARGE || phase == AI_AIM || phase == AI_CHARGE;
    s.aim = aiming;
    s.path = path;
    s.npath = npath;
    s.heading = curH;
    s.ghost = phase == CHARGE && savegame::s.level == 0;
    s.gx = ghostX; s.gy = ghostY;
    s.markX = markX[g.turn]; s.markY = aiming ? markY[g.turn] : 0;
    s.lit = litT ? litVal : 0;
    s.ballColour = playerColour(g.turn);
    s.ball = true;
    s.drop = g.state == skee::DONE && dropT && dropT < 16 ? dropT : 0;
    s.hole = lineHole;
    s.noSign = false;
    if (view3d) lane::drawPersp(cam, g, s, frame);
    else lane::drawTop(g, s, frame);
    ticketsDraw(frame);
    pop::draw();
    fx::drawFloats();
    if (view3d) dither(0, 0, 128, 13, INK, 0);
    hudTop();
    hudBottom();
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

// The title is the game itself: the computer rolls ball after ball at the 40,
// the 50 and the 100s, the alley cam behind each. Silent, and nothing of it is
// kept. The picture sits lower than in play, clear of the lettering.
static view::Cam titleCam() {
    view::Cam c = cam;
    c.cy = (int16_t)(c.cy + 21);
    return c;
}

// The next ball waits at its release point while the camera comes back to it.
static void titleBall() {
    seed = seed * 1103515245u + 12345u;
    aiPlan = skee::plan(g, 255, 255, seed);
    g.releaseX = curX = aiPlan.x;
    skee::finishBall(g);
    dropT = 0;
    slow = false;
    enterPhase(AIM);
}

static void titleStart() {
    clearShow();
    neon::setCycle(neon::SWEEP);
    skee::newGame(g, 1, seed);
    view3d = true;
    titleBall();
    phaseT = 20;
    scr = TITLE;
}

static void titleUpdate() {
    phaseT++;
    ticketsTick();
    if (litT) litT--;
    if (phase == AIM) {
        if (phaseT > 30) { skee::beginShot(g, aiPlan.x, aiPlan.heading, aiPlan.power, 0); enterPhase(ROLL); }
    } else if (g.state == skee::DONE) {
        if (dropT && dropT < 16) dropT++;
        if (phaseT > 50) titleBall();
    } else if (!slow || ++slowTick % 3 == 0) {
        uint8_t ev = skee::tick(g);
        int px, py;
        if (ev && lane::screenOf(titleCam(), g.ball.x >> 8, g.ball.y >> 8, skee::R, px, py)) {
            if (ev & (skee::EV_LAUNCH | skee::EV_RIM)) pop::burst(px, py, 4, 14, GOLD);
            if (ev & skee::EV_RIM) slow = true;
            if (ev & skee::EV_SCORE) {
                char buf[6], *q = buf;
                *q++ = '+'; fmtInt(q, g.value);
                fx::banner(buf, g.value == 100 ? fx::B_RAINBOW : g.value == 50 ? fx::B_GOLD : fx::B_CYAN, 104, 44);
                pop::rainbow(px, py, (uint8_t)(g.value / 4));
                if (g.value == 100) spawnTickets(px, py, 12);
            }
        }
        if (g.state == skee::DONE) { litVal = (uint8_t)g.value; litT = 45; dropT = 1; phaseT = 0; }
    }
    updateCam();
}

static void titleRender(uint32_t frame) {
    static const uint8_t C[3] = {HOT, AQUA, GOLD};
    lane::Show s = {};
    s.ball = true;
    s.ballColour = C[g.thrown[0] % 3];
    s.lit = litT ? litVal : 0;
    s.drop = dropT < 16 ? dropT : 0;
    lane::drawPersp(titleCam(), g, s, frame);
    ticketsDraw(frame);
    pop::draw();
    fx::drawBanner();
    hud::logo(LOGO, 7);
    dbg::prof(5);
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
        case 0: s.rival = (uint8_t)((s.rival + 8 + d) % 8); break;
        case 1: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 2: s.sound = (uint8_t)(s.sound ^ 1); audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 3) { sfx(Sfx::SELECT); savegame::store(); newGame(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 3; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { savegame::store(); titleStart(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::logo(LOGO, 2);
    Settings &s = savegame::s;
    const char *riv = s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : s.rival == savegame::SOLO ? "SOLO" : "2 PLAYERS";
    const char *val[4] = {riv, LEVELS[s.level], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[4] = {"RIVAL", "LEVEL", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 4; i++) {
        int y = 36 + i * 15;
        bool on = cursor == i;
        int t = y - 3 - (i == 3), h = i == 3 ? 14 : 11;      // PLAY! is twice as tall
        if (on) { fillRound(4, t, 120, h, 2, PLUM); roundRect(4, t, 120, h, 2, FX_A); }
        if (i == 3) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        uint8_t vc = i == 0 && s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].colour : AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    if (s.rival < rivals::COUNT && cursor == 0) rivals::portrait(s.rival, 52, 30, rivals::CALM);
    char buf[24], *p;
    p = buf; p = fmtStr(p, "BEST "); p = fmtInt(p, s.best); *p = 0;
    text35(4, 106, buf, GOLD);
    p = buf; p = fmtStr(p, "TICKETS "); p = fmtInt(p, (int32_t)s.tickets); *p = 0;
    text35(124 - text35Width(buf), 106, buf, ORANGE);
    if (s.rival < rivals::COUNT) {
        p = buf; p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 118, "RECORD", VIOLET);
        text35(32, 118, buf, WHITE);
        const char *hi = rivals::bark(s.rival, rivals::HELLO, (uint8_t)(frame >> 8));
        text35(124 - text35Width(hi), 118, hi, rivals::ROSTER[s.rival].colour);
    } else {
        const char *t = s.rival == savegame::SOLO ? "9 BALLS: HIGH SCORE" : "9 BALLS EACH, TAKE TURNS";
        text35(64 - text35Width(t) / 2, 118, t, CHROME);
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
        case 1: view3d = !view3d; savegame::s.view3d = view3d; camCut = true; scr = PLAY; break;
        case 2: newGame(); break;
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
    ticketsTick();
    if (phaseT > 30 && ticketsShown < ticketsWon && (phaseT & 1)) {
        ticketsShown++;
        spawnTickets(98, 100, 1);
        if ((ticketsShown & 1) == 0) sfx(Sfx::TICKET);
    }
    if (phaseT > 40 && chgame.justPressed(A_BUTTON)) {
        if (ticketsShown < ticketsWon) { ticketsShown = ticketsWon; return; }
        neon::setCycle(neon::SWEEP); sfx(Sfx::SELECT); newGame();
    }
    if (phaseT > 40 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    lane::Show s = {};
    s.ballColour = AQUA;
    s.noSign = true;
    view::Cam bc;
    lane::boardCam(bc, 0, 0, false);
    lane::drawPersp(bc, g, s, frame);
    remapRect(0, 0, 128, 128, DARKER);
    uint8_t np = players();
    uint8_t edge = winner < 2 ? playerColour(winner) : CHROME;
    panel(8, 52, 112, 66, 3, NIGHT, edge);
    char buf[24], *p;
    for (uint8_t q = 0; q < np; q++) {
        int y = 58 + q * 10;
        text35(14, y, playerName(q), playerColour(q));
        p = buf; p = fmtInt(p, g.score[q]); *p = 0;
        text35(70 - text35Width(buf), y, buf, WHITE);
        if (g.hundreds[q]) {
            p = buf; p = fmtInt(p, g.hundreds[q]); p = fmtStr(p, "X100"); *p = 0;
            text35(76, y, buf, GOLD);
        }
        // a record in company: solo says it in the banner
        if (np == 2 && newBest && g.score[q] == savegame::s.best && !(q && vsRival()) && (frame >> 4) & 1)
            text35(98, y, "BEST!", GOLD);
    }
    int ty = np == 2 ? 80 : 70;
    text35(14, ty, "TICKETS", ORANGE);
    p = buf; p = fmtInt(p, ticketsShown); *p = 0;
    text35x2(60, ty - 2, buf, GOLD);
    // the slot they pour out of
    gfx_fillRect(92, 98, 14, 3, INK);
    gfx_hline(92, 101, 14, ORANGE);
    ticketsDraw(frame);
    if (vsRival()) {
        uint8_t face = winner == 1 ? rivals::HAPPY : winner == 0 ? rivals::CROSS : rivals::CALM;
        rivals::portrait(savegame::s.rival, 96, 22, face);
        const char *b = rivals::bark(savegame::s.rival, winner == 1 ? rivals::WIN : rivals::LOSE, (uint8_t)g.score[0]);
        text35(14, 94, b, rivals::ROSTER[savegame::s.rival].colour);
    } else if (np == 1) {
        p = buf; p = fmtStr(p, "BEST "); p = fmtInt(p, savegame::s.best); *p = 0;
        text35(14, 94, buf, newBest ? GOLD : CHROME);
    }
    if (phaseT > 40) text35(64 - text35Width("A AGAIN  B MENU") / 2, 108, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    pop::draw();
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(neon::LANE);
    titleStart();
}

void update() {
    neon::tick();
    fx::update();
    pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 3; sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); if (scr == PLAY) updateCam(); break;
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
static int32_t parseSigned(const char *&p) {
    while (*p == ' ' || *p == ',') p++;
    bool neg = *p == '-';
    if (neg) p++;
    int32_t v = (int32_t)dbg::parseNum(p, 10);
    return neg ? -v : v;
}

bool debugCommand(char cmd, const char *args) {
    char buf[72], *p = buf;
    switch (cmd) {
    case 'H': {     // state: screen phase turn ready thrown0 thrown1 score0 score1
        bool ready = scr == OVER || (scr == PLAY && phase == AIM && !aiTurn());
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, g.turn); *p++ = ' ';
        p = fmtInt(p, ready); *p++ = ' ';
        p = fmtInt(p, g.thrown[0]); *p++ = ' ';
        p = fmtInt(p, g.thrown[1]); *p++ = ' ';
        p = fmtInt(p, g.score[0]); *p++ = ' ';
        p = fmtInt(p, g.score[1]); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    }
    case 'J':       // jump: T title, M menu, P<rival 0-7> play, V view toggle
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') titleStart();
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            savegame::s.rival = (uint8_t)(args[1] >= '0' && args[1] <= '7' ? args[1] - '0' : 0);
            seed = 12345;
            newGame();
        } else if (args[0] == 'V') { view3d = !view3d; camCut = true; }
        return true;
    case 'C':       // the computer rolls the human's ball (tests)
        if (scr == PLAY && phase == AIM && !aiTurn()) {
            uint8_t sk = (uint8_t)(args[0] ? dbg::parseNum(args, 10) : 230);
            aiPlan = skee::plan(g, sk, 120, seed ^ (chgame.frameCount * 2654435761u));
            curX = aiPlan.x; curH = aiPlan.heading; curE = aiPlan.english;
            shoot(aiPlan.power);
        }
        return true;
    case 'A': {     // A <x mm> <heading offset> <power> [english]: aim (and roll if power > 0)
        if (scr != PLAY || phase != AIM) return true;
        const char *q = args;
        curX = (int16_t)fix::clamp(parseSigned(q), -skee::MAX_X, skee::MAX_X);
        curH = (uint16_t)(skee::STRAIGHT + fix::clamp(parseSigned(q), -(int32_t)skee::MAX_DEV, (int32_t)skee::MAX_DEV));
        int32_t pw = parseSigned(q);
        curE = (int8_t)fix::clamp(parseSigned(q), -3, 3);
        pathDirty = true;
        if (pw > 0) shoot((uint8_t)fix::clamp(pw, 1, 255));
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
