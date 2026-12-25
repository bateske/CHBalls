// BLBowl's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Bowl.h"
#include "Score.h"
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

using bowl::L;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, SHEET, OVER, VERSUS };
enum Phase : uint8_t { STANCE, AIM, POWER, ROLL, RESULT, AI_THINK, AI_MOVE, AI_POWER, ACC };

static Scr scr = TITLE;
static Phase phase = STANCE;
static bowl::Game g;
static score::Card cards[2];
static uint8_t cur;                     // whose ball
static int16_t stanceX[2];              // mm across the foul line
static uint16_t aimA[2];                // the line (bowl::STRAIGHT = down the boards)
static int8_t hookS[2];                 // -2..4
static int16_t lineX[2];                // each bowler's last first-ball line: a fresh rack starts from it
static uint16_t lineA[2];
static int8_t lineH[2];
static uint8_t power;
static int8_t powerDir = 1;
static int8_t accT;                     // ACC: ticks until the marker reaches the mark (< 0: past it)
static const uint8_t ACC_MARK = 16;     // the accuracy mark on the power bar (0..255)
static bool view3d = true;
static view::Cam cam, camFrom, camTo;
static uint8_t camT = 255;
static uint16_t phaseT;
static uint8_t held;
static uint8_t cursor;
static uint8_t hitstop;
static uint16_t rackMask;               // standing when the ball was rolled
static uint8_t streak[2];
static int16_t pathX[40], pathY[40];
static uint8_t pathN;
static bowl::Plan aiPlan;
static int16_t aiFromX;
static uint16_t aiFromA;
static uint32_t seed = 12345;
static int8_t slowPin = -1;             // the pin a close call hangs on (slow motion)
static uint8_t slowTick, slowLeft;
static int8_t camSide = 1;
static bool impacted;
static uint8_t barkMoment = 0xFF;       // the rival's line on this result
static bool frameDone, sheetThenBall;
static score::Pos shown;                // the ball the HUD counts (still this one while its result shows)
static uint8_t winner;                  // OVER: 0, 1, or 2 for a tie
static char bannerBuf[12];
static bool saveDue;                    // store at the next render (the save uses the flush's scratch)
static uint8_t resultPins;
static bool resultBig;

static uint8_t nf() { return savegame::s.length ? 5 : 10; }
static bool solo() { return savegame::s.rival == rivals::COUNT + 1; }
static uint8_t nplayers() { return solo() ? 1 : 2; }
static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static bool aiTurn() { return vsRival() && cur == 1; }
static const char *playerName(uint8_t p) {
    if (p == 0) return vsRival() || solo() ? "YOU" : "P1";
    return vsRival() ? rivals::ROSTER[savegame::s.rival].name : "P2";
}
static uint8_t playerColour(uint8_t p) {
    if (p == 0) return AQUA;
    return vsRival() ? rivals::ROSTER[savegame::s.rival].colour : HOT;
}
// Each bowler's ball: picked to read against the orange lane.
static sphere::Look ballOf(uint8_t p) {
    static const uint8_t COL[6][2] = {{VIOLET, AQUA}, {HOT, GOLD}, {CHROME, VIOLET}, {PLUM, HOT}, {WHITE, PEACH}, {INK, VIOLET}};
    if (p == 0) return lane::ballLook(AQUA, VIOLET);
    if (!vsRival()) return lane::ballLook(HOT, GOLD);
    return lane::ballLook(COL[savegame::s.rival][0], COL[savegame::s.rival][1]);
}

static void sfx(Sfx s) { audio::sfx(s); }
static void face(int x, int y, uint8_t mood) { rivals::portrait(savegame::s.rival, x, y, mood); }
static void textRight(int x, int y, const char *t, uint8_t c) { text35(x - text35Width(t), y, t, c); }
static void textMid(int y, const char *t, uint8_t c) { text35(64 - text35Width(t) / 2, y, t, c); }

// ------------------------------------------------------------------ cameras

static void targetCam(view::Cam &c) {
    switch (phase) {
    case ROLL:
        if (slowPin >= 0) lane::pinCam(c, camSide, slowPin, g);
        else if (impacted || (g.balls[0].y >> 8) > L - 900) lane::pinCam(c, camSide, -1, g);
        else lane::followCam(c, g);
        break;
    case RESULT:
        lane::pinCam(c, camSide, -1, g);
        break;
    default:
        lane::stanceCam(c, stanceX[cur], aimA[cur]);
        break;
    }
}

static void swoop() {
    camFrom = cam;
    targetCam(camTo);
    camT = 0;
}

static void cut() {
    targetCam(cam);
    camT = 255;
}

static void updateCam() {
    targetCam(camTo);
    camT = camT > 255 - 10 ? 255 : (uint8_t)(camT + 10);
    cam = camT < 255 ? view::blend(camFrom, camTo, fx::ease(fx::IN_OUT, camT, 255)) : camTo;
}

// ------------------------------------------------------------------ flow

static void computePath() {
    static const int32_t REACH[3] = {L, bowl::OIL + 3000, 5200};
    int32_t ex;
    uint8_t pw = (phase == POWER || phase == AI_POWER || phase == ACC) ? power : 200;
    pathN = bowl::predict(stanceX[cur], aimA[cur], pw, hookS[cur], REACH[savegame::s.level], pathX, pathY, 40, 6, &ex);
}

static void parkBall() {
    phys::Ball &b = g.balls[0];
    b.x = (int32_t)stanceX[cur] * 256;
    b.y = 0;
    b.flags = phys::ACTIVE | phys::STILL | phys::GHOST;
}

static void enterPhase(Phase p) {
    phase = p;
    phaseT = 0;
    held = 0;
}

static void startBall() {
    shown = score::pos(cards[cur], nf());
    if (score::pinsUp(cards[cur], nf()) == 10) {
        rackMask = bowl::ALL;
        stanceX[cur] = lineX[cur]; aimA[cur] = lineA[cur]; hookS[cur] = lineH[cur];
    } else {
        rackMask = bowl::standing(g);
    }
    bowl::rack(g, rackMask);
    parkBall();
    power = 0;
    slowPin = -1;
    impacted = false;
    barkMoment = 0xFF;
    neon::setCycle(neon::SWEEP);
    enterPhase(aiTurn() ? AI_THINK : STANCE);
    computePath();
    swoop();
}

static void newGame() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    for (uint8_t p = 0; p < 2; p++) {
        score::reset(cards[p]);
        lineX[p] = 180; lineA[p] = bowl::STRAIGHT - 100; lineH[p] = 2;
        streak[p] = 0;
    }
    cur = 0;
    fx::clear();
    pop::clear();
    neon::begin(neon::LANE);
    view3d = savegame::s.view3d;
    scr = PLAY;
    startBall();
    cam = camTo; camT = 255;
    if (vsRival()) { scr = VERSUS; phaseT = 0; }
}

static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 10 && chgame.justPressed(A_BUTTON))) { scr = PLAY; phaseT = 0; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::CRASH);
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
    text35(10 - slide, 46, nf() == 10 ? "10 FRAMES" : "5 FRAMES", CHROME);
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

static void roll(uint8_t pw, int16_t off = 0) {
    power = pw;
    if (rackMask == bowl::ALL) { lineX[cur] = stanceX[cur]; lineA[cur] = aimA[cur]; lineH[cur] = hookS[cur]; }
    bowl::release(g, stanceX[cur], (uint16_t)(aimA[cur] + off), pw, hookS[cur]);
    sfx(Sfx::RELEASE);
    enterPhase(ROLL);
    slowLeft = 150;
    slowPin = -1;
    impacted = false;
    camSide = stanceX[cur] >= 0 ? 1 : -1;
    swoop();
}

static bool allDone() {
    for (uint8_t p = 0; p < nplayers(); p++)
        if (!score::pos(cards[p], nf()).done) return false;
    return true;
}

static void endGame() {
    int16_t t0 = score::total(cards[0], nf()), t1 = score::total(cards[1], nf());
    winner = solo() ? 0 : t0 > t1 ? 0 : t1 > t0 ? 1 : 2;
    scr = OVER;
    phaseT = 0;
    Settings &s = savegame::s;
    if (vsRival() && winner < 2) {
        if (winner == 0) s.wins[s.rival]++;
        else s.losses[s.rival]++;
    }
    bool best = nf() == 10 && t0 > (int16_t)s.best;
    if (best) s.best = (uint16_t)t0;
    saveDue = true;
    bool humanWon = !vsRival() || winner == 0;
    const char *t = "PERFECT!";
    fx::BannerStyle style = fx::B_RAINBOW;
    if (t0 == 300 && nf() == 10) {}
    else if (solo()) { t = "NEW BEST!"; if (!best) { t = "GAME OVER"; style = fx::B_CYAN; } }
    else if (winner == 2) { t = "TIE GAME!"; style = fx::B_GOLD; }
    else if (humanWon) t = vsRival() ? "YOU WIN!" : winner ? "P2 WINS!" : "P1 WINS!";
    else { t = "YOU LOSE"; style = fx::B_RED; }
    fx::banner(t, style, 68, 255);
    if (humanWon && winner < 2) {
        pop::fountain(64, 70, 30);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else if (!humanWon) {
        sfx(Sfx::LOSE);
    }
}

// The next ball: same bowler, the next bowler, the scoresheet, or the end.
static void nextBall() {
    if (!frameDone) { startBall(); return; }
    bool roundDone = cur + 1 >= nplayers();
    cur = (uint8_t)((cur + 1) % nplayers());
    if (allDone()) { endGame(); return; }
    if (roundDone) { scr = SHEET; phaseT = 0; sheetThenBall = true; neon::setCycle(neon::SWEEP); return; }
    startBall();
}

// ------------------------------------------------------------------ the show

static const char *const STREAK[4] = {"STRIKE!", "DOUBLE!", "TURKEY!", "HAMBONE!"};

static void announce(char m, uint8_t knocked, uint16_t left, bool firstBall) {
    resultPins = knocked;
    resultBig = m == 'X' || m == '/';
    uint8_t &st = streak[cur];
    const char *t = "MISS!";
    fx::BannerStyle style = fx::B_RED;
    uint8_t hold = 60, moment = rivals::MISS;
    Sfx sound = Sfx::MISS;
    int px = 64, py = 80;       // the pins on screen: the rainbow bursts there
    lane::screenOf(cam, !view3d, 0, L + 400, 0, px, py);
    if (m == 'X') {
        st++;
        if (st <= 4) t = STREAK[st - 1];
        else {
            char *p = fmtInt(bannerBuf, st);
            fmtStr(p, "-BAGGER!");
            t = bannerBuf;
        }
        style = fx::B_RAINBOW;
        hold = 80;
        pop::fountain(px, py, 28);
        pop::rainbow(px, py);
        neon::setCycle(neon::STROBE);
        sound = Sfx::STRIKE;
        audio::led(audio::LED_PARTY);
        moment = rivals::GOOD;
    } else if (m == '/') {
        st = 0;
        t = bowl::isSplit(rackMask) ? "SPLIT PICKED!" : "SPARE!";
        style = fx::B_CYAN;
        hold = 70;
        pop::rainbow(px, py, 12);
        sound = Sfx::SPARE;
        moment = rivals::GOOD;
    } else {
        st = 0;
        if (!knocked && g.gutter) t = "GUTTER!";
        else if (firstBall && bowl::isSplit(left)) t = left == 0x240 ? "7-10 SPLIT!" : "SPLIT!";
        else if (!knocked) { hold = 50; moment = 0xFF; }
        else {
            char *p = fmtInt(bannerBuf, knocked);
            fmtStr(p, knocked == 1 ? " PIN" : " PINS");
            t = firstBall && knocked == 9 ? "SO CLOSE!" : bannerBuf;
            style = fx::B_GOLD;
            hold = 45;
            sound = Sfx::COUNT;             // the pins say it themselves
            if (firstBall) moment = 0xFF;
        }
    }
    fx::banner(t, style, 60, hold);
    if (sound != Sfx::COUNT) sfx(sound);
    if (aiTurn()) barkMoment = moment;
}

static void finishBall() {
    uint16_t left = bowl::standing(g);
    uint8_t knocked = (uint8_t)(__builtin_popcount(rackMask) - __builtin_popcount(left));
    score::Pos before = score::pos(cards[cur], nf());
    frameDone = score::add(cards[cur], knocked, nf());
    uint8_t k = before.frame < nf() - 1 ? 1 : before.ball;
    char m = score::mark(cards[cur], before.frame, k, nf());
    if (slowPin >= 0) neon::setCycle(neon::SWEEP);
    slowPin = -1;
    announce(m, knocked, left, before.ball == 0);
    enterPhase(RESULT);
}

// A close call: a standing pin (of the last two) with something about to
// reach it, or wobbling hard. Returns the pin or -1.
static int8_t closeCall() {
    if (!slowLeft) return -1;
    uint16_t st = bowl::standing(g);
    uint8_t n = (uint8_t)__builtin_popcount(st);
    if (!n || n > 2) return -1;
    if (!g.touched && !(rackMask != bowl::ALL && bowl::isSplit(rackMask))) return -1;
    for (uint8_t q = 0; q < bowl::NPINS; q++) {
        if (!(st >> q & 1)) continue;
        const bowl::Pin &pq = g.pins[q];
        if (pq.state == bowl::WOBBLE && pq.wob > 700) return (int8_t)q;
        int32_t qx = g.balls[1 + q].x >> 8, qy = g.balls[1 + q].y >> 8;
        for (uint8_t k = 0; k <= bowl::NPINS; k++) {
            const phys::Ball &b = g.balls[k];
            if (k == 1 + q || !(b.flags & phys::ACTIVE) || (b.flags & phys::GHOST)) continue;
            bool falling = k > 0 && g.pins[k - 1].state == bowl::TOPPLE;
            int32_t sp = phys::speed(b);
            if (!falling && (sp < 400 || (k > 0 && g.pins[k - 1].state == bowl::STAND))) continue;
            int32_t dx = qx - (b.x >> 8), dy = qy - (b.y >> 8), d = fix::hypot(dx, dy);
            // the ball is watched from further off: half a second of its travel
            int32_t reach = k ? 520 : 520 + sp / 8;
            if (d > reach) continue;
            if (falling && d < 460) return (int8_t)q;
            int32_t dot = ((b.vx >> 4) * dx + (b.vy >> 4) * dy) / (d ? d : 1);
            if (dot * 10 > (sp >> 4) * (k ? 7 : 9)) return (int8_t)q;
        }
    }
    return -1;
}

static void showEvents(uint8_t ev) {
    int x, y;
    if (ev & bowl::EV_IMPACT) {
        impacted = true;
        if (view3d) cut();
        uint16_t s = g.impactSpeed;
        bool big = s > 16000;
        hitstop = big ? 5 : 3;
        fx::shake(big ? 14 : 8, big ? 3 : 2);
        pal::flash(NIGHT, 0x95F, 6);
        if (lane::screenOf(cam, !view3d, g.impactX, g.impactY, 200, x, y)) {
            pop::burst(x, y, big ? 14 : 8, big ? 40 : 28, WHITE);
            pop::burst(x, y, big ? 8 : 4, 24, HOT);
        }
        audio::sfx(Sfx::CRASH, big ? 0 : 5);
    }
    if (ev & bowl::EV_CLACK) audio::sfx(Sfx::CLACK, (uint8_t)(phaseT & 3));
    if (ev & bowl::EV_GUTTER) sfx(Sfx::GUTTER);
    if (ev & bowl::EV_FALL) {
        // a puff of sparks where a pin hit the deck
        for (uint8_t i = 0; i < bowl::NPINS; i++) {
            const bowl::Pin &p = g.pins[i];
            if (p.state != bowl::DOWN || p.tilt != 16384 || p.spin == 0) continue;
            if (lane::screenOf(cam, !view3d, g.balls[1 + i].x >> 8, g.balls[1 + i].y >> 8, 60, x, y))
                pop::burst(x, y, 2, 14, AQUA);
            break;
        }
    }
    const phys::Ball &b = g.balls[0];
    if ((b.flags & phys::ACTIVE) && !(b.flags & phys::STILL) && !g.touched && !g.gutter && phaseT % 9 == 0)
        sfx(Sfx::RUMBLE);
}

// ------------------------------------------------------------------ play

static void toggleView() {
    view3d = !view3d;
    savegame::s.view3d = view3d;
    sfx(Sfx::CURSOR);
    cut();
}

// A tap moves one fine step; held, it waits, then runs and speeds up.
static int16_t stepOf(uint8_t h, int16_t a, int16_t b, int16_t c) {
    return h == 1 ? a : h < 12 ? 0 : h < 30 ? a : h < 55 ? b : c;
}

// noinline: folded into main() (as LTO likes to on rev1) it costs 200 B.
static __attribute__((noinline)) void playUpdate() {
    phaseT++;
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return; }
    if (chgame.justPressed(SELECT_BUTTON)) toggleView();
    bool l = chgame.pressed(LEFT_BUTTON), r = chgame.pressed(RIGHT_BUTTON);
    if (l || r) { if (held < 250) held++; } else held = 0;
    if ((phase == AI_MOVE || phase == AI_POWER || (phase == AI_THINK && phaseT > 1)) && chgame.justPressed(A_BUTTON)) {
        // A: the rival bowls now
        stanceX[cur] = aiPlan.x;
        aimA[cur] = aiPlan.angle;
        hookS[cur] = aiPlan.hook;
        roll(aiPlan.power);
        return;
    }
    switch (phase) {
    case STANCE:
        if (l || r) {
            int16_t s = stepOf(held, 9, 9, 18);
            stanceX[cur] = (int16_t)fix::clamp(stanceX[cur] + (r ? s : -s), -bowl::HALF + bowl::BALL_R, bowl::HALF - bowl::BALL_R);
            parkBall();
            computePath();
        }
        if (chgame.justPressed(A_BUTTON)) { sfx(Sfx::SELECT); enterPhase(AIM); }
        break;
    case AIM:
        if (l || r) {
            int16_t s = stepOf(held, 3, 10, 24);
            aimA[cur] = (uint16_t)fix::clamp((int32_t)aimA[cur] + (l ? s : -s), bowl::STRAIGHT - 1500, bowl::STRAIGHT + 1500);
            computePath();
        }
        if (chgame.repeat(UP_BUTTON) && hookS[cur] < 4) { hookS[cur]++; sfx(Sfx::CURSOR); computePath(); }
        if (chgame.repeat(DOWN_BUTTON) && hookS[cur] > -2) { hookS[cur]--; sfx(Sfx::CURSOR); computePath(); }
        if (chgame.justPressed(B_BUTTON)) { sfx(Sfx::CURSOR); enterPhase(STANCE); }
        if (chgame.justPressed(A_BUTTON)) { power = 120; powerDir = 1; enterPhase(POWER); }   // a mashed press still rolls a real ball
        break;
    case POWER: {
        if (chgame.justPressed(B_BUTTON)) { enterPhase(AIM); computePath(); break; }
        int p = power + powerDir * 4;
        if (p >= 255) { p = 255; powerDir = -1; }
        if (p <= 0) { p = 0; powerDir = 1; }
        power = (uint8_t)p;
        if ((phaseT & 3) == 0) computePath();
        if (chgame.justPressed(A_BUTTON) && phaseT > 2) {
            // power set: the marker runs back to the mark for the release
            int t = (power - ACC_MARK + 5) / 6;
            accT = (int8_t)(t < 3 ? 3 : t);
            sfx(Sfx::CURSOR);
            enterPhase(ACC);
        }
        break;
    }
    case ACC:
        if (chgame.justPressed(A_BUTTON) || accT <= bowl::ACC_LATE) {
            int8_t c = accT;
            uint8_t a = (uint8_t)(c < 0 ? -c : c);
            int fxX = view3d ? 64 : 96;
            fx::floatText(!c ? "PERFECT" : a == 1 ? "GOOD" : c > 0 ? "EARLY" : "LATE", fxX, 84,
                          !c ? GOLD : a == 1 ? AQUA : HOT);
            if (a < 2) pop::burst(fxX, 84, a ? 4 : 8, 22, a ? AQUA : GOLD);
            roll(power, bowl::pull(c, savegame::s.level));
            break;
        }
        accT--;
        break;
    case ROLL: {
        if (hitstop) { hitstop--; break; }
        int8_t sp = closeCall();
        if (sp != slowPin) {
            if (sp >= 0 && slowPin < 0) { neon::setCycle(neon::STROBE); slowPin = sp; if (view3d) swoop(); }
            else if (sp < 0) { neon::setCycle(neon::SWEEP); slowPin = -1; if (view3d) swoop(); }
            else slowPin = sp;
        }
        if (slowPin >= 0) {
            if (slowLeft) slowLeft--;
            if ((++slowTick % 3) != 0) break;
        }
        // dead time runs fast: a ball in the gutter, or the rival's roll while A is held
        uint8_t n = (g.gutter || (aiTurn() && !impacted && chgame.pressed(A_BUTTON))) ? 3 : 1;
        while (n--) showEvents(bowl::tick(g));
        if (!bowl::rolling(g) && phaseT > 30) finishBall();
        break;
    }
    case RESULT:
        if (phaseT > 90 || (phaseT > 25 && chgame.justPressed(A_BUTTON))) nextBall();
        break;
    case AI_THINK:
        if (phaseT == 1) {
            const rivals::Rival &rv = rivals::ROSTER[savegame::s.rival];
            aiPlan = bowl::plan(rackMask, rivals::skill(savegame::s.rival, rivals::LANES, savegame::s.level), rv.power,
                                seed ^ chgame.frameCount);
            aiFromX = stanceX[cur];
            aiFromA = aimA[cur];
        }
        if (phaseT > 12) enterPhase(AI_MOVE);
        break;
    case AI_MOVE: {
        int t = phaseT * 256 / 36;
        if (t > 256) t = 256;
        int e = fx::ease(fx::OUT_CUBIC, t, 256);
        stanceX[cur] = (int16_t)(aiFromX + (aiPlan.x - aiFromX) * e / 256);
        aimA[cur] = (uint16_t)(aiFromA + ((int32_t)aiPlan.angle - aiFromA) * e / 256);
        if (phaseT == 18) hookS[cur] = aiPlan.hook;
        parkBall();
        if ((phaseT & 1) == 0) computePath();
        if (phaseT > 44) { power = 0; enterPhase(AI_POWER); }
        break;
    }
    case AI_POWER:
        power = (uint8_t)(power + 6 > aiPlan.power ? aiPlan.power : power + 6);
        if ((phaseT & 3) == 0) computePath();
        if (power >= aiPlan.power && phaseT > 12) {
            stanceX[cur] = aiPlan.x;
            aimA[cur] = aiPlan.angle;
            roll(aiPlan.power);
        }
        break;
    }
}

// ------------------------------------------------------------------ the scoresheet

static void drawCard(int y, uint8_t p, bool lit) {
    uint8_t n = nf();
    int wN = n == 10 ? 12 : 22, wL = n == 10 ? 16 : 26;
    int x0 = (128 - ((n - 1) * wN + wL + 1)) / 2;
    score::Pos at = score::pos(cards[p], n);
    text35(x0, y, playerName(p), playerColour(p));
    char buf[8];
    fmtInt(buf, score::total(cards[p], n));
    textRight(x0 + (n - 1) * wN + wL, y, buf, WHITE);
    for (uint8_t f = 0; f < n; f++) {
        int x = x0 + f * wN, w = f == n - 1 ? wL : wN;
        if (lit && !at.done && f == at.frame) gfx_fillRect(x + 1, y + 7, w - 1, 16, PLUM);
        gfx_rect(x, y + 6, w + 1, 18, VIOLET);
        uint8_t marks = f == n - 1 ? 3 : 2;
        for (uint8_t k = 0; k < marks; k++) {
            char m = score::mark(cards[p], f, k, n);
            int mx = f == n - 1 ? x + 2 + k * 5 : x + w - 9 + k * 5;
            if (f < n - 1 && k == 1) gfx_rect(x + w - 5, y + 6, 6, 8, VIOLET);
            if (m == ' ') continue;
            char s[2] = {m, 0};
            text35(mx, y + 8, s, m == 'X' ? GOLD : m == '/' ? AQUA : m == '-' ? CHROME : WHITE);
        }
        int16_t t = score::frameTotal(cards[p], f, n);
        if (t >= 0) {
            fmtInt(buf, t);
            textRight(x + w, y + 16, buf, CHROME);
        }
    }
}

static void stripes() {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
}

static void sheetRender(uint32_t frame) {
    stripes();
    hud::neonTitle("SCORES", 64, 4, 3);
    for (uint8_t p = 0; p < nplayers(); p++) drawCard(28 + p * 34, p, p == cur);
    if ((frame >> 4) & 1) textMid(118, sheetThenBall ? "A NEXT" : "A BACK", WHITE);
}

// Between frames it moves on by itself; opened from the pause it waits, and
// goes back there (phaseT is still the ball's).
static void sheetUpdate() {
    bool key = chgame.justPressed(A_BUTTON | B_BUTTON);
    if (!sheetThenBall) { if (key) scr = PAUSE; return; }
    phaseT++;
    if (phaseT <= 150 && !(key && phaseT > 15)) return;
    sfx(Sfx::SELECT);
    scr = PLAY;
    sheetThenBall = false;
    startBall();
}

// ------------------------------------------------------------------ drawing

static void hudTop() {
    gfx_fillRect(0, 0, 128, 12, NIGHT);
    for (uint8_t p = 0; p < nplayers(); p++) {
        int x = p ? 66 : 0, w = solo() ? 128 : 62;
        bool on = cur == p && scr == PLAY;
        uint8_t c = playerColour(p);
        if (on) { gfx_fillRect(x, 0, w, 11, c); gfx_hline(x, 11, w, FX_A); c = INK; }
        text35(x + 3, 3, playerName(p), c);
        char buf[8];
        fmtInt(buf, score::total(cards[p], nf()));
        textRight(x + w - 3, 3, buf, on ? INK : WHITE);
    }
}

static void frameText(int x, int y, uint8_t c) {
    char buf[16], *p;
    if (phase == ROLL && g.balls[0].flags & phys::ACTIVE) {
        // the ball's speed on the lane, in mph (Q8 mm per tick * 60 * 2.237 / 256000)
        int32_t v = phys::speed(g.balls[0]) * 53 / 10120;
        p = fmtInt(buf, v / 10);
        *p++ = '.';
        p = fmtInt(p, v % 10);
        fmtStr(p, " MPH");
    } else {
        p = fmtStr(buf, "FRAME ");
        p = fmtInt(p, shown.frame + 1);
        p = fmtStr(p, " BALL ");
        fmtInt(p, shown.ball + 1);
    }
    if (view3d) gfx_fillRect(0, 12, text35Width(buf) + 6, 9, NIGHT);   // a plate: the marquee's lights run behind it
    text35s(x, y, buf, c, INK);
}

static void hookCells(int x, int y) {
    for (int8_t h = -2; h <= 4; h++) {
        int cx = x + (h + 2) * 6;
        bool sel = hookS[cur] == h;
        gfx_fillRect(cx, y, 5, 4, sel ? GOLD : h == 0 ? CHROME : PLUM);
    }
}

static void powerBar(int x, int y, int w) {
    gfx_fillRect(x, y, w, 6, INK);
    gfx_rect(x - 1, y - 1, w + 2, 8, VIOLET);
    int f = power * (w - 2) / 255;
    for (int i = 0; i < f; i += 2) gfx_vline(x + 1 + i, y + 1, 4, i < w / 2 ? AQUA : i < w * 4 / 5 ? GOLD : HOT);
    if (aiTurn()) return;
    gfx_vline(x + 1 + ACC_MARK * (w - 2) / 255, y - 2, 10, GOLD);
    if (phase == ACC) {
        int v = ACC_MARK + accT * 6;
        if (v > power) v = power;
        if (v < 0) v = 0;
        gfx_fillRect(x + v * (w - 2) / 255, y - 1, 3, 8, WHITE);
    }
}

static void barkBubble(int x, int y) {
    if (barkMoment == 0xFF || phase != RESULT || phaseT < 20) return;
    const char *b = rivals::bark(savegame::s.rival, barkMoment, (uint8_t)phaseT >> 7 ^ (uint8_t)seed);
    int w = text35Width(b);
    if (x + w + 8 > 127) x = 127 - w - 8;
    panel(x, y, w + 8, 11, 2, WHITE, playerColour(1));
    text35(x + 4, y + 3, b, INK);
}

static void hints(int x, int y, const char *a, const char *b) {
    uint8_t c = view3d ? WHITE : CHROME;
    text35s(x, y, a, c, INK);
    if (b) text35s(x, y + 8, b, c, INK);
}

static void panelTop() {
    // the right of the strategy view: frame, pins, hook, pace, keys
    frameText(68, 15, CHROME);
    uint16_t m = (phase == ROLL || phase == RESULT) ? bowl::standing(g) : rackMask;
    lane::diagram(96, 26, m, WHITE, PLUM);
    text35(68, 44, "HOOK", VIOLET);
    hookCells(86, 44);
    text35(68, 54, "POWER", VIOLET);
    powerBar(70, 62, 54);
    bool human = !aiTurn();
    switch (phase) {
    case STANCE: if (human) hints(68, 104, "<> STANCE", "A OK"); break;
    case AIM: if (human) { hints(68, 96, "<> AIM", "UD HOOK"); hints(68, 112, "A ROLL", "B BACK"); } break;
    case POWER: hints(68, 104, "A POWER", "B BACK"); break;
    case ACC: hints(68, 104, "A ON THE", "GOLD MARK"); break;
    default: break;
    }
    if (aiTurn() && phase != ROLL && phase != RESULT) {
        face(100, 78, rivals::CALM);
        text35(68, 104, playerName(1), playerColour(1));
        text35(68, 112, "IS UP", CHROME);
        text35(68, 120, "A GO", PLUM);
    }
    if (phase == ROLL || phase == RESULT) {
        text35(68, 112, "SEL VIEW", PLUM);
        if (aiTurn()) face(100, 78, barkMoment == rivals::GOOD ? rivals::HAPPY
                                             : barkMoment == rivals::MISS ? rivals::CROSS : rivals::CALM);
        barkBubble(68, 66 + 38);
    }
}

static void panel3d() {
    dither(0, 0, 128, 12, INK, 0);
    if (phase != ROLL) dither(0, 104, 128, 24, INK, 0);
    frameText(3, 14, WHITE);
    uint16_t m = (phase == ROLL || phase == RESULT) ? bowl::standing(g) : rackMask;
    gfx_fillRect(98, 108, 30, 20, INK);
    lane::diagram(112, 113, m, WHITE, PLUM);
    bool human = !aiTurn();
    if (phase == POWER || phase == AI_POWER || phase == ACC) powerBar(14, 120, 80);
    if (phase == POWER) text35s(3, 111, "A POWER", WHITE, INK);
    if (phase == ACC) text35s(3, 111, "A ON THE GOLD MARK", WHITE, INK);
    else if (human && phase == STANCE) hints(3, 112, "<> STANCE", "A OK");
    else if (human && phase == AIM) { hookCells(3, 106); hints(3, 112, "<> AIM  UD HOOK", "A ROLL"); }
    if (aiTurn() && (phase == AI_THINK || phase == AI_MOVE)) {
        face(3, 100, rivals::CALM);
        text35s(30, 112, "IS UP", WHITE, INK);
        text35s(30, 120, "A GO", CHROME, INK);
    }
    if (aiTurn() && phase == RESULT && barkMoment != 0xFF) {
        face(3, 100, barkMoment == rivals::GOOD ? rivals::HAPPY : rivals::CROSS);
        barkBubble(30, 112);
    }
}

// A little full-body bowler: anticipation, release and a hopping fist pump.
// The rival's existing portrait carries the expression in the result cut-in.
static void bowler(uint32_t frame) {
    if (!view3d || (phase == ROLL && phaseT > 24)) return;
    bool happy = phase == RESULT && resultBig;
    int x = 20, y = 95 - (happy ? (frame / 7 % 2) * 4 : 0);
    int arm = phase == POWER || phase == AI_POWER ? 5 : phase == ACC ? -2 : phase == ROLL || happy ? -9 : 2;
    uint8_t c = playerColour(cur);
    gfx_fillRect(x-4,y-17,8,12,c);
    gfx_fillRect(x-3,y-24,7,7,PEACH);
    gfx_hline(x-3,y-25,7,aiTurn() && savegame::s.rival == rivals::NANA ? CHROME : NIGHT);
    gfx_pixel(x+2,y-21,INK);
    gfx_line(x-3,y-6,x-5,y+2,VIOLET); gfx_line(x+2,y-6,x+5,y+2,VIOLET);
    gfx_line(x+3,y-15,x+9,y-15+arm,PEACH);
    gfx_line(x-4,y-15,x-8,y-12-arm,PEACH);
    if (phase != ROLL && phase != RESULT) {
        fix::M3 rot; rot.identity();
        sphere::draw((x+10)*16,(y-13+arm)*16,45,rot,ballOf(cur));
    }
}

static void playRender(uint32_t frame) {
    lane::Aim a;
    a.show = phase != ROLL && phase != RESULT && (!aiTurn() || phase != AI_THINK);
    a.x = stanceX[cur];
    a.px = pathX; a.py = pathY; a.n = pathN;
    a.colour = AQUA;
    lane::draw(cam, !view3d, g, a, ballOf(cur), frame);
    bowler(frame);
    pop::draw();
    fx::drawFloats();
    if (view3d) panel3d(); else panelTop();
    hudTop();
    if (phase == RESULT && phaseT > 15 && phaseT < 100) {
        panel(32,76,92,27,2,NIGHT,resultBig ? GOLD : CHROME);
        if (vsRival()) face(98, 78,
            (cur == 1) == resultBig ? rivals::HAPPY : rivals::CROSS);
        char tally[12]; char *p = fmtInt(tally,resultPins); fmtStr(p," PINS!");
        text35x2(36,81,tally,resultBig ? GOLD : WHITE);
        text35(36,95,resultBig ? "NICE ROLL!" : "NEXT ONE!",AQUA);
    }
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

// Behind the title: the camera flies back from the pins to a ball that hooks
// into them for a strike, then a fresh rack comes down on the spots.
static void titleBall() {
    bowl::rack(g, bowl::ALL);
    bowl::release(g, 180, 16284, 210, 2);
    phaseT = 0;
}

static void titleUpdate() {
    enum { FLY = 36, RACK = 236, DOWN = 32, NEXT = 290 };
    static const int32_t DECK = L - 200;    // the camera stops here
    phaseT++;
    if (phaseT < RACK) bowl::tick(g);
    else if (phaseT == RACK) bowl::rack(g, bowl::ALL);
    else if (phaseT == NEXT) titleBall();
    int32_t t = phaseT - RACK, y = g.balls[0].y >> 8;
    if (t >= 0) {
        y = DECK;
        for (uint8_t i = 1; i <= bowl::NPINS; i++) g.balls[i].z = t < DOWN ? (DOWN - t) * (24 * 256) : 0;
    }
    if (y > DECK || !(g.balls[0].flags & phys::ACTIVE)) y = DECK;
    if (phaseT < FLY) y += (DECK - y) * fx::ease(fx::IN_OUT, FLY - phaseT, FLY) / 256;
    lane::lookAt(cam, fix::V3{(g.balls[0].x >> 8) / 3, y - 2700, 900}, fix::V3{0, y + 700, 0}, 230);
    cam.cy = 84;
}

static void titleRender(uint32_t frame) {
    lane::draw(cam, false, g, lane::Aim{}, lane::ballLook(HOT, GOLD), frame);
    hud::logo(LOGO, 10);
    hud::pressA(118, frame);
}

// UP and DOWN through the five rows of the menu, and of the pause menu.
static void cursorKeys() {
    int d = chgame.repeat(UP_BUTTON) ? 4 : chgame.repeat(DOWN_BUTTON) ? 1 : 0;
    if (d) { cursor = (uint8_t)((cursor + d) % 5); sfx(Sfx::CURSOR); }
}

static void menuUpdate() {
    Settings &s = savegame::s;
    cursorKeys();
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Sfx::CURSOR);
        switch (cursor) {
        case 0: s.length ^= 1; break;
        case 1: s.rival = (uint8_t)((s.rival + 8 + d) % 8); break;
        case 2: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 3: s.sound ^= 1; audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 4) { sfx(Sfx::SELECT); saveDue = true; newGame(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 4; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { scr = TITLE; titleBall(); saveDue = true; sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    stripes();
    hud::logo(LOGO, 2);
    Settings &s = savegame::s;
    const char *rv = s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : s.rival == rivals::COUNT ? "2 PLAYERS" : "SOLO";
    const char *val[5] = {s.length ? "5 FRAMES" : "10 FRAMES", rv, LEVELS[s.level], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[5] = {"GAME", "RIVAL", "LEVEL", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 5; i++) {
        int y = 34 + i * 15;
        bool on = cursor == i;
        if (on) { fillRound(4, y - 4, 120, 14, 2, PLUM); roundRect(4, y - 4, 120, 14, 2, FX_A); }      // room for PLAY!
        if (i == 4) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        uint8_t vc = i == 1 && s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].colour : AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    if (s.rival < rivals::COUNT && cursor == 1) face(52, 30, rivals::CALM);
    char buf[24], *p = buf;
    if (s.rival < rivals::COUNT) {
        p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 121, "RECORD", VIOLET);
        text35(32, 121, buf, WHITE);
    }
    if (!s.best) return;                    // none yet: only a ten-frame game sets one
    p = fmtStr(buf, "BEST ");
    fmtInt(p, s.best);
    textRight(124, 121, buf, GOLD);
}

// ------------------------------------------------------------------ pause & over

static const char *const ITEMS[5] = {"RESUME", "VIEW", "SCORES", "RESTART", "QUIT"};

static void pauseUpdate() {
    cursorKeys();
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        switch (cursor) {
        case 0: scr = PLAY; break;
        case 1: scr = PLAY; toggleView(); break;
        case 2: scr = SHEET; sheetThenBall = false; break;
        case 3: newGame(); break;
        case 4: scr = MENU; cursor = 0; saveDue = true; neon::setCycle(neon::SWEEP); break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(24, 30, 80, 70, 3, NIGHT, VIOLET);
    for (uint8_t i = 0; i < 5; i++) {
        int y = 38 + i * 12;
        if (cursor == i) fillRound(28, y - 2, 72, 9, 2, PLUM);
        textMid(y, ITEMS[i], cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    if (++phaseT <= 40) return;
    bool again = chgame.justPressed(A_BUTTON);
    if (!again && !chgame.justPressed(B_BUTTON)) return;
    neon::setCycle(neon::SWEEP);
    if (again) { sfx(Sfx::SELECT); newGame(); }
    else { scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    stripes();
    for (uint8_t p = 0; p < nplayers(); p++) drawCard(2 + p * 28, p, false);
    pop::draw();
    panel(4, 58, 120, 66, 3, NIGHT, winner < 2 ? playerColour(winner) : GOLD);
    if (vsRival()) {
        face(94, 80, winner == 1 ? rivals::HAPPY : winner == 0 ? rivals::CROSS : rivals::CALM);
        const char *b = rivals::bark(savegame::s.rival, winner == 1 ? rivals::WIN : winner == 0 ? rivals::LOSE : rivals::HELLO,
                                     (uint8_t)seed);
        text35(10, 98, b, rivals::ROSTER[savegame::s.rival].colour);
    }
    char buf[16], *p = fmtStr(buf, "BEST ");
    fmtInt(p, savegame::s.best);
    if (savegame::s.best) text35(10, 86, buf, GOLD);
    if (phaseT > 40) textMid(114, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(neon::LANE);
    titleBall();
    scr = TITLE;
}

void update() {
    neon::tick();
    fx::update();
    pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 4; sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case SHEET: sheetUpdate(); break;
    case OVER: overUpdate(); break;
    case VERSUS: versusUpdate(); break;
    }
}

void render(uint32_t frame) {
    if (saveDue) { saveDue = false; savegame::store(); }
    switch (scr) {
    case TITLE: titleRender(frame); break;
    case MENU: menuRender(frame); break;
    case PLAY: playRender(frame); break;
    case PAUSE: pauseRender(frame); break;
    case SHEET: sheetRender(frame); break;
    case OVER: overRender(frame); break;
    case VERSUS: versusRender(frame); break;
    }
}

#if CHGAME_DEBUG
static int32_t num(const char *&a) {
    while (*a == ' ') a++;
    bool neg = *a == '-';
    if (neg) a++;
    int32_t v = (int32_t)dbg::parseNum(a, 10);
    return neg ? -v : v;
}

bool debugCommand(char cmd, const char *args) {
    char buf[80], *p = buf;
    switch (cmd) {
    case 'H': {     // state: screen phase bowler ai frame ball standing total0 total1
        score::Pos at = score::pos(cards[cur], nf());
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, cur); *p++ = ' ';
        p = fmtInt(p, aiTurn()); *p++ = ' ';
        p = fmtInt(p, at.frame); *p++ = ' ';
        p = fmtInt(p, at.ball); *p++ = ' ';
        p = fmtInt(p, bowl::standing(g)); *p++ = ' ';
        p = fmtInt(p, score::total(cards[0], nf())); *p++ = ' ';
        p = fmtInt(p, score::total(cards[1], nf()));
        fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    }
    case 'J':       // jump: T title, M menu, P play (length digit), V view toggle
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') { scr = TITLE; titleBall(); }
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            savegame::s.length = (uint8_t)(args[1] == '1');
            seed = 12345;
            newGame();
        } else if (args[0] == 'V') toggleView();
        return true;
    case 'C':       // the computer rolls the human's ball (tests)
        if (scr == PLAY && phase <= POWER && !aiTurn()) {
            aiPlan = bowl::plan(rackMask, (uint8_t)(args[0] ? dbg::parseNum(args, 10) : 220), 200, seed ^ chgame.frameCount);
            stanceX[cur] = aiPlan.x; aimA[cur] = aiPlan.angle; hookS[cur] = aiPlan.hook;
            roll(aiPlan.power);
        }
        return true;
    case 'A': {     // roll: x angle power hook
        int32_t x = num(args);
        uint16_t a = (uint16_t)num(args);
        uint8_t pw = (uint8_t)num(args);
        int32_t h = num(args);
        if (scr == PLAY && phase <= POWER) {
            stanceX[cur] = (int16_t)x; aimA[cur] = a; hookS[cur] = (int8_t)h;
            roll(pw);
        }
        return true;
    }
    case 'R':       // stand only these pins for the next ball (a mask)
        if (scr == PLAY && phase <= POWER) {
            rackMask = (uint16_t)dbg::parseNum(args, 10);
            bowl::rack(g, rackMask);
            parkBall();
            computePath();
        }
        return true;
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
