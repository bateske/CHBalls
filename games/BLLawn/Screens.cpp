// BLLawn's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Lawn.h"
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

using lawn::Game;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };
enum Phase : uint8_t { AIM, CHARGE, ROLL, SETTLE, SCORE, AI_THINK, AI_AIM, AI_CHARGE };

static const uint16_t AIM_MAX = 3400;    // non-croquet: how far the aim turns from straight down the field
// The AI's search per tick, in Lawn's work units (a full physics tick is 10;
// one is roughly 0.45 ms on the device, so 250 is about 11 ms).
static const uint16_t AI_BUDGET = 250;

static Scr scr = TITLE;
static Phase phase = AIM;
static Game g;
static uint16_t aim;
static int16_t yoff;
static int8_t spin;
static uint8_t power;
static int8_t powerDir = 1;
static bool view3d = true;
static view::Cam cam;
static uint16_t phaseT;
static uint8_t held;
static uint8_t cursor;
static uint8_t hitstop;
static bool slow, ff;
static uint8_t slowTick;
static lawn::Result result;
static uint8_t winner;
static lawn::Planner planner;
static lawn::Shot aiShot;
static uint16_t aiFrom;
static uint32_t seed = 12345;
static bool autoplay;
static uint16_t seenShot, seenOut;
static const char *barkText;
static uint8_t barkT;
static uint8_t col[2];
static uint16_t glow;
static uint8_t thrown;              // the human's throws since power-on (the first-time prompts)
static uint8_t streak, greats;      // the human's great shots in a row / in all
static bool saveDue;                // the save waits for render(): it borrows the flush's chunk buffer

static const char *const MODES[lawn::MODES] = {"BOCCE", "SHUFFLE", "CURLING", "CROQUET"};

static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static bool aiTurn() { return autoplay || (vsRival() && g.turn == 1); }
static const char *playerName(uint8_t p) {
    if (p == 0) return vsRival() ? "YOU" : "P1";
    return vsRival() ? rivals::ROSTER[savegame::s.rival].name : "P2";
}
static void setColours() {
    if (!vsRival()) { col[0] = AQUA; col[1] = HOT; return; }
    uint8_t rc = rivals::ROSTER[savegame::s.rival].colour;
    col[1] = rc;
    col[0] = rc == AQUA ? HOT : AQUA;
}
static void sfx(Sfx s) { audio::sfx(s); }
static bool croquet() { return g.mode == lawn::CROQUET; }
static bool humanShot(uint8_t shooter) { return !autoplay && !(vsRival() && shooter == 1); }

// ------------------------------------------------------------------ cameras

static uint8_t followBall() {
    uint8_t best = g.cur;
    int32_t bs = (g.balls[g.cur].flags & (phys::ACTIVE | phys::STILL)) == phys::ACTIVE ? phys::speed(g.balls[g.cur]) + 300 : 0;
    for (uint8_t i = 0; i < lawn::MAXB; i++) {
        const phys::Ball &b = g.balls[i];
        if ((b.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE) continue;
        int32_t s = phys::speed(b);
        if (s > bs) { bs = s; best = i; }
    }
    return best;
}

static void targetCam(view::Cam &c) {
    if (!view3d) { field::topCam(c, g); return; }
    int32_t fx, fy, x, y, zoom = 80;
    lawn::focus(g, fx, fy);
    if (phase == ROLL || phase == SETTLE) {
        const phys::Ball &b = g.balls[followBall()];
        int32_t bx = b.x >> 8, by = b.y >> 8;
        if (slow) { x = (bx + fx) / 2; y = (by + fy) / 2; zoom = 130; }
        else { x = bx + (b.vx >> 8) * 16; y = by + (b.vy >> 8) * 16; zoom = 70; }
    } else if (phase == SCORE) {
        x = fx; y = fy; zoom = 88;
    } else {
        // aiming: frame the thrower and the target together
        const phys::Ball &b = g.balls[g.cur];
        int32_t bx = b.x >> 8, by = b.y >> 8, lead = croquet() ? 500 : 1250;
        x = bx + ((fix::cos16(aim) * lead) >> 14);
        y = by + ((fix::sin16(aim) * lead) >> 14);
        zoom = croquet() ? 66 : 50;
    }
    field::isoCam(c, x, y, zoom);
}

static void updateCam() {
    view::Cam want;
    targetCam(want);
    if (want.ortho || cam.ortho) cam = want;
    else cam = view::blend(cam, want, phase == ROLL && !slow ? 60 : 34);
}

// ------------------------------------------------------------------ flow

static void enterPhase(Phase p) {
    phase = p;
    phaseT = 0;
    held = 0;
}

static void aimAtFocus() {
    int32_t fx, fy;
    lawn::focus(g, fx, fy);
    const phys::Ball &b = g.balls[g.cur];
    aim = fix::atan2(fy - (b.y >> 8), fx - (b.x >> 8));
    if (croquet()) {
        // a hoop: aim at the approach point in front of it
        uint8_t h = g.hoop[g.turn];
        if (h < lawn::NHOOPS) {
            const lawn::Hoop &H = lawn::HOOPS[h];
            int32_t dx = H.dir == 0 ? 1 : H.dir == 2 ? -1 : 0, dy = H.dir == 1 ? 1 : H.dir == 3 ? -1 : 0;
            int32_t ax = H.x - dx * 220, ay = H.y - dy * 220;
            if (fix::hypot(ax - (b.x >> 8), ay - (b.y >> 8)) > 120) aim = fix::atan2(ay - (b.y >> 8), ax - (b.x >> 8));
        }
    } else {
        aim = 0;
    }
}

static void startTurn() {
    lawn::prepare(g);
    yoff = 0;
    spin = 0;
    power = 0;
    slow = false;
    seenShot = seenOut = 0;
    glow = 0;
    aimAtFocus();
    enterPhase(aiTurn() ? AI_THINK : AIM);
}

static void newMatch() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    lawn::newMatch(g, savegame::s.mode, 0);
    fx::clear();
    pop::clear();
    neon::begin(field::surfaceOf(g.mode));
    neon::setCycle(neon::SWEEP);
    setColours();
    view3d = savegame::s.view3d;
    barkT = 0;
    scr = PLAY;
    startTurn();
    targetCam(cam);
    if (vsRival()) { scr = VERSUS; phaseT = 0; }
}

static void burstAt(int32_t x, int32_t y, uint8_t n, uint8_t colour);

static void shoot(uint8_t pw) {
    lawn::Shot s = {aim, pw, spin, yoff};
    lawn::throwBall(g, s);
    sfx(Sfx::THROW);
    // the release: a puff at the hand sized by the power, a kick on a big one
    burstAt(g.balls[g.cur].x >> 8, g.balls[g.cur].y >> 8, (uint8_t)(2 + pw / 64), WHITE);
    if (pw > 200) fx::shake(4, 1);
    if (!aiTurn() && thrown < 255) thrown++;
    for (uint8_t i = 0; i < lawn::MAXB; i++) field::spin[i] = (uint16_t)(i * 9000);
    enterPhase(ROLL);
}

// ------------------------------------------------------------------ the show

static void bark(uint8_t moment) {
    if (!vsRival()) return;
    barkText = rivals::bark(savegame::s.rival, moment, (uint8_t)(seed >> 3 ^ g.nb));
    barkT = 90;
}

static void burstAt(int32_t x, int32_t y, uint8_t n, uint8_t colour) {
    int px, py;
    if (field::screenOf(cam, x, y, 40, px, py)) pop::burst(px, py, n, 22, colour);
}

// The big one on a ball: a rainbow pop where it lies.
static void rainbowAt(uint8_t b, uint8_t n) {
    int px, py;
    if (field::screenOf(cam, g.balls[b].x >> 8, g.balls[b].y >> 8, 40, px, py)) pop::rainbow(px, py, n);
}

static void showEvents() {
    const phys::World &w = g.world;
    for (uint8_t i = 0; i < w.nevents; i++) {
        const phys::Event &e = w.events[i];
        if (e.type == phys::HIT_BALL) {
            uint8_t semis = (uint8_t)(e.speed > 4000 ? 0 : e.speed > 1500 ? 3 : 7);
            if (e.speed > 250) audio::sfx(Sfx::CLACK, semis);
            if (e.speed > 2200) {
                burstAt(e.x, e.y, e.speed > 4500 ? 10 : 5, e.speed > 4500 ? GOLD : WHITE);
                fx::shake(e.speed > 4500 ? 10 : 4, e.speed > 4500 ? 2 : 1);
            }
            if (e.speed > 4500 && !hitstop) {
                hitstop = 4;
                pal::flash(NIGHT, 0x95F, 5);
            }
        } else if (e.type == phys::HIT_WALL || e.type == phys::BOUNCE) {
            if (e.speed > 600) sfx(Sfx::THUD);
            if (e.type == phys::BOUNCE) burstAt(e.x, e.y, 3, SURF_LT);
        }
    }
    uint16_t now = (uint16_t)(g.outMask & ~seenOut);
    for (uint8_t b = 0; b < lawn::MAXB; b++) {
        if (!(now >> b & 1)) continue;
        burstAt(g.balls[b].x >> 8, g.balls[b].y >> 8, 12, g.owner[b] != g.turn ? pop::RAINBOW : col[g.owner[b] & 1]);
        sfx(Sfx::KNOCK);
        fx::shake(8, 2);
        if (g.owner[b] != g.turn) fx::banner("KNOCKED OUT!", g.turn == 0 || !vsRival() ? fx::B_GOLD : fx::B_RED, 64, 60);
    }
    seenOut = g.outMask;
    uint16_t sh = (uint16_t)(g.shot & ~seenShot);
    seenShot = g.shot;
    if (sh & lawn::S_HOOP) {
        fx::banner("HOOP!", fx::B_GOLD, 64, 50);
        sfx(Sfx::HOOP);
        int px, py;
        const lawn::Hoop &H = lawn::HOOPS[g.hoop[g.cur] - 1];
        if (field::screenOf(cam, H.x, H.y, 100, px, py)) pop::rainbow(px, py, 16);
    }
    if (sh & lawn::S_ROQUET) { fx::banner("ROQUET!", fx::B_CYAN, 64, 50); sfx(Sfx::BIG); }
    if (sh & lawn::S_PEG) { fx::banner("PEGGED OUT!", fx::B_RAINBOW, 64, 90); sfx(Sfx::BIG); fx::shake(12, 2); rainbowAt(g.cur, 32); }
}

// Is the thrown ball creeping toward the target? (slow motion)
static bool creeping() {
    const phys::Ball &b = g.balls[g.cur];
    if ((b.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE || b.z) return false;
    if (lawn::isJack(g, g.cur)) return false;
    int32_t sp = phys::speed(b);
    if (sp > 2600 || sp < 120) return false;
    int32_t fx, fy;
    lawn::focus(g, fx, fy);
    int32_t dx = fx - (b.x >> 8), dy = fy - (b.y >> 8), d = fix::hypot(dx, dy);
    if (d > 420 || d < 20) return false;
    int32_t dot = ((b.vx >> 4) * dx + (b.vy >> 4) * dy) / d;
    return dot * 1000 > (sp >> 4) * 850;
}

static void announce(uint8_t shooter) {
    uint16_t sh = g.shot;
    bool me = humanShot(shooter);
    if (sh & lawn::S_JACKRESET) fx::banner("JACK RESET", fx::B_WHITE, 64, 50);
    else if (sh & lawn::S_SHORT) { fx::banner("SHORT!", fx::B_RED, 64, 50); sfx(Sfx::DENY); }
    else if (sh & (lawn::S_BUTTON | lawn::S_KISS | lawn::S_TEN)) {
        // the great shot: rainbow, and more of it for a streak or the first one
        char t[12], *p = fmtStr(t, sh & lawn::S_BUTTON ? "BUTTON!" : sh & lawn::S_KISS ? "KISS!" : "TEN!");
        if (me && ++streak > 1) { p = fmtStr(p, " x"); fmtInt(p, streak); }
        fx::banner(t, fx::B_RAINBOW, 64, 60);
        sfx(Sfx::BIG);
        rainbowAt(g.cur, (uint8_t)(streak > 3 ? 40 : 16 + streak * 8));
        if (me && (streak > 1 || !greats++)) { pop::fountain(64, 108, 20); audio::led(audio::LED_PARTY); }
        me = false;
    }
    else if (sh & lawn::S_OUT) { fx::banner("OUT!", fx::B_RED, 64, 50); sfx(Sfx::DENY); }
    if (me && !lawn::isJack(g, g.cur) && !(sh & (lawn::S_HOOP | lawn::S_ROQUET))) {
        streak = 0;
        // a near miss: a smaller cheer than the real thing
        int32_t tx = 0, ty = 0;
        uint8_t h = g.hoop[shooter];
        if (!croquet()) lawn::focus(g, tx, ty);
        else if (h < lawn::NHOOPS) { tx = lawn::HOOPS[h].x; ty = lawn::HOOPS[h].y; }
        const phys::Ball &b = g.balls[g.cur];
        if (!(sh & (lawn::S_OUT | lawn::S_SHORT)) && (b.flags & phys::ACTIVE) && fix::hypot(tx - (b.x >> 8), ty - (b.y >> 8)) < (croquet() ? 150 : 330)) {
            fx::banner("SO CLOSE!", fx::B_CYAN, 64, 45);
            burstAt(b.x >> 8, b.y >> 8, 6, AQUA);
            sfx(Sfx::POINT);
        }
    }
    if (!vsRival() || autoplay || lawn::isJack(g, g.cur)) return;
    // the rival's reaction to their own shot
    if (shooter == 1) {
        uint8_t who, pts;
        lawn::standing(g, who, pts);
        if (croquet()) bark(sh & (lawn::S_HOOP | lawn::S_ROQUET) ? rivals::GOOD : rivals::MISS);
        else if (who == 1) bark(rivals::GOOD);
        else if (sh & lawn::S_SHORT) bark(rivals::MISS);
    }
}

static void endMatch(uint8_t who) {
    winner = who;
    scr = OVER;
    phaseT = 0;
    bool humanWon = !vsRival() || who == 0;
    if (vsRival()) {
        if (who == 0) savegame::s.wins[savegame::s.rival]++;
        else savegame::s.losses[savegame::s.rival]++;
        saveDue = true;
    }
    if (humanWon) {
        fx::banner(vsRival() ? "YOU WIN!" : (who ? "P2 WINS!" : "P1 WINS!"), fx::B_RAINBOW, 18, 255);
        pop::fountain(64, 70, 30);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner("YOU LOSE", fx::B_RED, 18, 255);
        sfx(Sfx::LOSE);
    }
}

// The end's score, ball by ball.
static void scoreUpdate() {
    uint8_t k = 0;
    for (uint8_t b = 0; b < lawn::MAXB; b++) {
        if (!(g.counted >> b & 1)) continue;
        if (phaseT == 24 + k * 14) {
            glow |= (uint16_t)(1u << b);
            char t[5], *p = t;
            int8_t z = g.mode == lawn::SHUFFLE ? lawn::zone(g.balls[b].x >> 8, g.balls[b].y >> 8) : 1;
            if (z > 0) *p++ = '+';
            p = fmtInt(p, z);
            *p = 0;
            int px, py;
            if (field::screenOf(cam, g.balls[b].x >> 8, g.balls[b].y >> 8, 100, px, py)) {
                fx::floatText(t, px - 4, py - 8, z < 0 ? HOT : GOLD);
                pop::burst(px, py, z < 0 ? 4 : 6, 16, z < 0 ? HOT : GOLD);
            }
            sfx(z < 0 ? Sfx::DENY : Sfx::POINT);
        }
        k++;
    }
    if (phaseT == 30 + k * 14) {
        char t[16], *p = t;
        uint8_t w = g.endWho;
        if (g.mode == lawn::SHUFFLE) {
            // both sides score their own discs: show each (left: P1, right: P2, as in the HUD)
            int16_t p2[2];
            uint8_t pts;
            lawn::standing(g, w, pts, nullptr, p2);
            p = fmtInt(p, p2[0]);
            p = fmtStr(p, " : ");
            fmtInt(p, p2[1]);
        } else if (w != lawn::NOBODY) {
            p = fmtStr(p, playerName(w));
            p = fmtStr(p, " +");
            fmtInt(p, g.endPts);
        } else {
            fmtStr(p, "BLANK END");
        }
        bool good = w != lawn::NOBODY && (w == 0 || !vsRival());
        fx::banner(t, w == lawn::NOBODY ? fx::B_WHITE : good ? fx::B_GOLD : fx::B_RED, 94, 80);
        if (good) pop::fountain(64, 108, 18);
        sfx(Sfx::END);
        fx::shake(6, 1);
    }
    if (phaseT > 130 + k * 14 || (phaseT > 50 && chgame.justPressed(A_BUTTON) && !autoplay)) {
        if (result == lawn::R_OVER) { endMatch(lawn::winner(g)); return; }
        lawn::startEnd(g);
        startTurn();
    }
}

// ------------------------------------------------------------------ play

static void aimKeys() {
    bool b = chgame.pressed(B_BUTTON);
    if (b) {
        int8_t lo = g.mode == lawn::CURLING ? -2 : 0, hi = lawn::SPECS[g.mode].spinMax;
        if (chgame.justPressed(UP_BUTTON) && spin < hi) { spin++; sfx(Sfx::CURSOR); }
        if (chgame.justPressed(DOWN_BUTTON) && spin > lo) { spin--; sfx(Sfx::CURSOR); }
        return;
    }
    bool l = chgame.pressed(LEFT_BUTTON), r = chgame.pressed(RIGHT_BUTTON);
    if (l || r) {
        held = held < 250 ? held + 1 : held;
        int16_t step = held < 12 ? 16 : held < 40 ? 48 : croquet() ? 300 : 110;
        if (held == 1) step = 20;
        int32_t a = (int16_t)aim + (l ? step : -step);
        if (!croquet()) a = fix::clamp(a, -(int32_t)AIM_MAX, AIM_MAX);
        aim = (uint16_t)a;
    } else {
        held = 0;
    }
    if (croquet()) {
        if (chgame.justPressed(UP_BUTTON) || chgame.justPressed(DOWN_BUTTON)) {
            // snap between the hoop's approach and the other ball
            int32_t bx = g.balls[g.cur].x >> 8, by = g.balls[g.cur].y >> 8;
            const phys::Ball &o = g.balls[g.cur ^ 1];
            uint16_t toBall = fix::atan2((o.y >> 8) - by, (o.x >> 8) - bx);
            uint16_t was = aim;
            aimAtFocus();
            if ((uint16_t)(aim - was + 300) < 600) aim = toBall;
            sfx(Sfx::CURSOR);
        }
    } else {
        int16_t m = lawn::deliveryMax(g);
        if (chgame.pressed(UP_BUTTON) && yoff < m) yoff = (int16_t)(yoff + 8);
        if (chgame.pressed(DOWN_BUTTON) && yoff > -m) yoff = (int16_t)(yoff - 8);
        lawn::setDelivery(g, yoff);
    }
}

static void playUpdate() {
    phaseT++;
    // hold B while the balls run or the rival lines up: fast-forward
    ff = chgame.pressed(B_BUTTON) && (phase == ROLL || phase == SETTLE || phase >= AI_THINK);
    if (ff && phase != ROLL && phaseT > 1) phaseT += 2;
    if (barkT) barkT--;
    if (chgame.justPressed(START_BUTTON)) {
        if (phase == CHARGE) { enterPhase(AIM); power = 0; }     // else the throw goes off by itself on RESUME
        scr = PAUSE;
        cursor = 0;
        sfx(Sfx::SELECT);
        return;
    }
    if (chgame.justPressed(SELECT_BUTTON)) {
        view3d = !view3d;
        savegame::s.view3d = view3d;
        sfx(Sfx::CURSOR);
    }
    switch (phase) {
    case AIM:
        aimKeys();
        if (chgame.justPressed(A_BUTTON)) { power = 0; powerDir = 1; enterPhase(CHARGE); }
        break;
    case CHARGE: {
        if (chgame.justPressed(B_BUTTON)) { enterPhase(AIM); power = 0; break; }
        // EASY: a slower bar (a wider window to let go on the ring)
        int p = power + powerDir * (savegame::s.level ? 3 : 2);
        if (p >= 255) { p = 255; powerDir = -1; }
        if (p <= 0) { p = 0; powerDir = 1; }
        power = (uint8_t)p;
        if (!chgame.pressed(A_BUTTON)) {
            // a tap is not a throw: say what to do instead
            if (phaseT < 7) { enterPhase(AIM); fx::banner("HOLD A!", fx::B_WHITE, 64, 40); sfx(Sfx::DENY); break; }
            shoot(power);
        }
        break;
    }
    case ROLL: {
        // curling: mash A to sweep the thrown stone
        if (g.mode == lawn::CURLING && !aiTurn() && chgame.justPressed(A_BUTTON) &&
            (g.balls[g.cur].flags & (phys::ACTIVE | phys::STILL)) == phys::ACTIVE) {
            g.sweep = (uint8_t)(g.sweep > 255 - 45 ? 255 : g.sweep + 45);
            sfx(Sfx::SWEEP);
            const phys::Ball &b = g.balls[g.cur];
            int32_t s = phys::speed(b);
            if (s) burstAt((b.x >> 8) + (b.vx * 140 / s), (b.y >> 8) + (b.vy * 140 / s), 3, WHITE);
        }
        if (hitstop) { hitstop--; break; }
        bool c = creeping() && !ff;
        if (c != slow) {
            slow = c;
            neon::setCycle(c ? neon::STROBE : neon::SWEEP);
        }
        if (slow && (++slowTick % 3) != 0) break;
        // hold B: fast-forward
        for (uint8_t k = ff ? 4 : 1; k--;) {
            lawn::tick(g);
            showEvents();
            // the stones turn as they go (their handles), by their curl
            for (uint8_t i = 0; i < lawn::MAXB; i++) {
                const phys::Ball &b = g.balls[i];
                if ((b.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE) continue;
                field::spin[i] = (uint16_t)(field::spin[i] + (i == g.cur && g.curlA ? g.curlA / 40 : 0) + 60);
            }
        }
        if (!lawn::rolling(g) && phaseT > 20) {
            if (slow) neon::setCycle(neon::SWEEP);
            slow = false;
            uint8_t shooter = g.turn;
            result = lawn::judge(g);
            announce(shooter);
            if (result == lawn::R_OVER && croquet()) { enterPhase(SETTLE); break; }
            if (result == lawn::R_END || result == lawn::R_OVER) { enterPhase(SCORE); glow = 0; break; }
            enterPhase(SETTLE);
        }
        break;
    }
    case SETTLE:
        if (result == lawn::R_OVER) { if (phaseT > 70) endMatch(lawn::winner(g)); break; }
        if (phaseT > 30) startTurn();
        break;
    case SCORE:
        scoreUpdate();
        break;
    case AI_THINK: {
        if (phaseT == 1) {
            uint8_t sk = autoplay && g.turn == 0 ? 230 : rivals::skill(savegame::s.rival, rivals::LAWN, savegame::s.level);
            uint8_t pw = vsRival() ? rivals::ROSTER[savegame::s.rival].power : 128;
            lawn::plan(planner, g, sk, pw, seed ^ (chgame.frameCount * 2654435761u));
            aiFrom = aim;
        }
        bool done = lawn::planStep(planner, g, AI_BUDGET);
        // the aim wanders while they think
        aim = (uint16_t)(aiFrom + (fix::sin16((uint16_t)(phaseT * 700)) * (croquet() ? 2400 : 900) >> 14));
        if (done && phaseT > 30) {
            aiShot = lawn::best(planner, g);
            aiFrom = aim;
            enterPhase(AI_AIM);
        }
        break;
    }
    case AI_AIM: {
        int t = phaseT * 256 / 40;
        if (t > 256) t = 256;
        int e = fx::ease(fx::OUT_CUBIC, t, 256);
        int32_t d = (int16_t)(uint16_t)(aiShot.angle - aiFrom);
        aim = (uint16_t)(aiFrom + (d * e) / 256);
        yoff = (int16_t)(aiShot.yoff * e / 256);
        spin = aiShot.spin;
        lawn::setDelivery(g, yoff);
        if (phaseT > 44) { power = 0; enterPhase(AI_CHARGE); }
        break;
    }
    case AI_CHARGE:
        power = (uint8_t)(power + 4 > aiShot.power ? aiShot.power : power + 4);
        if (power >= aiShot.power && phaseT > 15) {
            aim = aiShot.angle;
            shoot(aiShot.power);
        }
        break;
    }
}

// ------------------------------------------------------------------ drawing

static void miniBall(int x, int y, uint8_t c) {
    gfx_fillCircle(x, y, 1, c);
}

static void hudTop() {
    gfx_fillRect(0, 0, 128, 11, NIGHT);
    for (uint8_t p = 0; p < 2; p++) {
        int x = p ? 66 : 0;
        bool on = g.turn == p && scr == PLAY && phase != SCORE;
        if (on) { gfx_fillRect(x, 0, 62, 11, col[p]); gfx_hline(x, 11, 62, FX_A); }
        text35(x + 3, 3, playerName(p), on ? INK : col[p]);
        char buf[8];
        if (croquet()) { buf[0] = 'H'; char *q = fmtInt(buf + 1, g.hoop[p]); *q = 0; }
        else *fmtInt(buf, g.score[p]) = 0;
        text35(x + 59 - text35Width(buf), 3, buf, on ? INK : WHITE);
        // balls still to throw
        if (!croquet()) {
            for (uint8_t k = 0; k < g.left[p]; k++) miniBall(p ? 124 - k * 5 : 3 + k * 5, 15, col[p]);
        }
    }
    char buf[16], *q = buf;
    *q = 0;
    if (croquet()) {
        if (phase != SCORE) {
            q = fmtStr(q, "STROKES ");
            q = fmtInt(q, g.strokes);
        }
    } else {
        if (g.mode != lawn::CURLING) {
            q = fmtStr(q, "TO ");
            q = fmtInt(q, lawn::SPECS[g.mode].target);
        }
        if (g.mode != lawn::BOCCE) {
            q = fmtStr(q, g.mode == lawn::SHUFFLE ? "  END " : "END ");
            q = fmtInt(q, phase == SCORE ? g.end : g.end + 1);
        }
        if (g.mode == lawn::SHUFFLE) fmtStr(q, "/8");
        // curling's hammer: the side throwing second
        else if (g.mode == lawn::CURLING) text35(g.starter ? 100 : 25, 13, "H", GOLD);
    }
    text35(64 - text35Width(buf) / 2, 13, buf, CHROME);
}

static void powerBar(int y) {
    gfx_fillRect(14, y, 100, 7, INK);
    gfx_rect(13, y - 1, 102, 9, VIOLET);
    int w = power * 98 / 255;
    for (int i = 0; i < w; i += 2) gfx_vline(15 + i, y + 1, 5, i < 50 ? AQUA : i < 80 ? GOLD : HOT);
}

static void hudBottom(uint32_t frame) {
    int y = 112;
    if (view3d) { gfx_fillRect(0, 110, 128, 18, NIGHT); gfx_hline(0, 110, 128, PLUM); }
    if (phase == AI_CHARGE) { powerBar(y + 4); return; }
    if (phase == CHARGE) {
        // the first throws: what the ring means
        powerBar(y + 7);
        if (thrown < 4) {
            static const char *const AT[lawn::MODES] = {"ON THE JACK", "ON THE 10", "ON THE HOUSE", "ON THE HOOP"};
            text35(4, y, "LET GO: RING", GOLD);
            text35(56, y, lawn::isJack(g, g.cur) ? "FAR OUT" : AT[g.mode], WHITE);
        }
        return;
    }
    if (phase == ROLL && g.mode == lawn::CURLING && !aiTurn() && (g.balls[g.cur].flags & phys::STILL) == 0) {
        if ((frame >> 3) & 1) text35(4, y + 5, "MASH A: SWEEP!", GOLD);
        gfx_fillRect(84, y + 5, g.sweep * 40 / 255, 5, AQUA);
        gfx_rect(83, y + 4, 42, 7, VIOLET);
        return;
    }
    if (barkT && vsRival()) {
        int w = text35Width(barkText);
        rivals::portrait(savegame::s.rival, 2, 102, rivals::HAPPY);
        panel(28, y + 1, w + 8, 11, 2, WHITE, col[1]);
        text35(32, y + 4, barkText, INK);
        return;
    }
    if (phase == ROLL || phase == SETTLE || phase >= AI_THINK) text35(4, 122, "HOLD B: FAST", VIOLET);
    if (phase == AIM && !aiTurn()) {
        static const char *const SPIN[lawn::MODES] = {"LOFT", "", "CURL", ""};
        text35(2, y + 1, lawn::isJack(g, g.cur) ? "HOLD A: THROW THE JACK" : croquet() ? "HOLD A  <> AIM  UD TARGET" : "HOLD A  <> AIM  UD MOVE", CHROME);
        if (*SPIN[g.mode]) {
            char buf[10], *q = fmtStr(buf, SPIN[g.mode]);
            *q++ = ' ';
            if (spin > 0 && g.mode == lawn::CURLING) *q++ = '<';
            if (spin < 0) *q++ = '>';
            q = fmtInt(q, spin < 0 ? -spin : spin);
            *q = 0;
            text35(2, y + 9, "B+UD", VIOLET);
            text35(22, y + 9, buf, GOLD);
        }
        text35(126 - text35Width("SEL VIEW"), y + 9, "SEL VIEW", VIOLET);
    }
    if (phase == AI_THINK || phase == AI_AIM) {
        if (vsRival() && !autoplay) rivals::portrait(savegame::s.rival, 102, 103, rivals::CALM);
        text35(4, y + 4, playerName(g.turn), col[g.turn]);
        text35(4 + text35Width(playerName(g.turn)) + 4, y + 4, "IS LINING UP", CHROME);
    }
}

static void drawField(uint32_t frame) {
    field::Aim a;
    bool aiming = phase == AIM || phase == CHARGE || phase == AI_AIM || phase == AI_CHARGE;
    a.show = aiming;
    a.angle = aim;
    a.len = croquet() ? 900 : 1300;
    a.reach = 0;
    if (phase == CHARGE || (phase == AI_CHARGE && savegame::s.level == 0)) a.reach = lawn::reach(g, power, spin);
    a.side = lawn::reachSide;
    field::draw(cam, g, a, col, glow, frame);
}

static void playRender(uint32_t frame) {
    drawField(frame);
    pop::draw();
    fx::drawFloats();
    if (view3d) { gfx_fillRect(0, 0, 128, 20, NIGHT); dither(0, 20, 128, 3, NIGHT, 0); }
    hudTop();
    hudBottom(frame);
    int px, py;
    if (!thrown && phase == AIM && !aiTurn() && (frame >> 4 & 1) &&
        field::screenOf(cam, g.balls[g.cur].x >> 8, g.balls[g.cur].y >> 8, 0, px, py))
        text35(px - 12, py - 14, "HOLD A", GOLD);
    if (slow && (frame >> 2) & 1) { gfx_rect(0, 0, 128, 128, FX_A); gfx_rect(1, 1, 126, 126, FX_A); }
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title, menu, versus

// Behind the title: an end of bocce plays itself, close in, always the same
// throws. Two balls are down when it starts; the balls that would score light
// up at its close.
static uint8_t titleN;

static void titleThrow() {
    static const int16_t THROWS[5][2] = {{-60, 114}, {-282, 105}, {238, 123}, {-776, 255}, {-460, 255}};
    const int16_t *t = THROWS[titleN++];
    lawn::prepare(g);
    lawn::throwBall(g, lawn::Shot{(uint16_t)t[0], (uint8_t)t[1], 0, 0});
    phaseT = 0;
}

static void titleCam() {
    // on the jack, leaning toward the ball that is coming in
    const phys::Ball &b = g.balls[g.cur], &j = g.balls[0];
    field::isoCam(cam, (b.x / 4 + j.x / 4 * 3) >> 8, (b.y / 4 + j.y / 4 * 3) >> 8, 136);
    cam.cy = 84;
}

static void titleStart() {
    neon::begin(neon::GRASS);
    lawn::newMatch(g, lawn::BOCCE, 0);
    col[0] = HOT; col[1] = VIOLET;
    glow = 0;
    titleN = 0;
    while (titleN < 2) {
        titleThrow();
        while (lawn::rolling(g)) lawn::tick(g);
        lawn::judge(g);
    }
    titleThrow();
    titleCam();
}

static void titleUpdate() {
    if (lawn::rolling(g)) lawn::tick(g);
    else if (++phaseT == 1) {
        lawn::judge(g);
        uint8_t who, pts;
        if (titleN == 5) lawn::standing(g, who, pts, &glow);
    } else if (titleN < 5) {
        if (phaseT > 16) titleThrow();
    } else if (phaseT > 90) titleStart();
    titleCam();
}

// The cover's lettering, its two words one over the other.
__attribute__((noinline)) static void lettering(int y) {
    hud::logo(LOGO, y);
    hud::logo(LOGO2, y + 21);
}

static void titleRender(uint32_t frame) {
    field::draw(cam, g, field::Aim{}, col, glow, frame);
    // dusk: the far side of the lawn goes dark behind the letters
    for (int y = 0; y < 46; y++) if ((y & 3) < (48 - y) / 4) remapRect(0, y, 128, 1, DARKER);
    lettering(6);
    hud::pressA(118, frame);
}

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

static void menuUpdate() {
    Settings &s = savegame::s;
    const uint8_t ROWS = 5;
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + ROWS - 1) % ROWS); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % ROWS); sfx(Sfx::CURSOR); }
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Sfx::CURSOR);
        switch (cursor) {
        case 0: s.mode = (uint8_t)((s.mode + 4 + d) % 4); neon::begin(field::surfaceOf(s.mode)); break;
        case 1: s.rival = (uint8_t)((s.rival + 7 + d) % 7); break;
        case 2: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 3: s.sound = (uint8_t)(s.sound ^ 1); audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 4) { sfx(Sfx::SELECT); saveDue = true; newMatch(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 4; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { scr = TITLE; saveDue = true; titleStart(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    lettering(3);
    Settings &s = savegame::s;
    // the chosen game's field colours
    gfx_fillRect(0, 108, 128, 6, SURF);
    dither(0, 108, 128, 6, SURF_LT, (uint8_t)(frame >> 4 & 1));
    const char *val[5] = {MODES[s.mode], s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : "2 PLAYERS",
                          LEVELS[s.level], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[4] = {"GAME", "RIVAL", "LEVEL", "SOUND"};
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
        uint8_t vc = i == 1 && s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].colour : AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    if (s.rival < rivals::COUNT && cursor == 1) rivals::portrait(s.rival, 52, 43, rivals::CALM);
    if (s.rival < rivals::COUNT) {
        char buf[24], *p = buf;
        p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 121, "RECORD", VIOLET);
        text35(32, 121, buf, WHITE);
        const char *hi = rivals::bark(s.rival, rivals::HELLO, (uint8_t)(frame >> 8));
        text35(124 - text35Width(hi), 121, hi, rivals::ROSTER[s.rival].colour);
    }
}

static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 20 && chgame.justPressed(A_BUTTON))) { scr = PLAY; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::BIG);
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
    text35x2(10 - slide, 30, "YOU", col[0]);
    text35(10 - slide, 46, MODES[g.mode], CHROME);
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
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
        case 3: scr = MENU; cursor = 0; saveDue = true; neon::setCycle(neon::SWEEP); break;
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
    field::Aim a = {};
    field::draw(cam, g, a, col, glow, frame);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    panel(10, 62, 108, 54, 3, NIGHT, col[winner]);
    text35(16, 67, MODES[g.mode], CHROME);
    char buf[16], *p;
    for (uint8_t q = 0; q < 2; q++) {
        int y = 77 + q * 9;
        text35(16, y, playerName(q), col[q]);
        p = buf;
        if (croquet()) { p = fmtStr(p, "HOOPS "); p = fmtInt(p, g.hoop[q]); }
        else p = fmtInt(p, g.score[q]);
        *p = 0;
        text35(60, y, buf, WHITE);
    }
    if (vsRival()) {
        rivals::portrait(savegame::s.rival, 94, 36, winner == 1 ? rivals::HAPPY : rivals::CROSS);
        const char *b = rivals::bark(savegame::s.rival, winner == 1 ? rivals::WIN : rivals::LOSE, (uint8_t)g.nb);
        text35(64 - text35Width(b) / 2, 96, b, rivals::ROSTER[savegame::s.rival].colour);
    }
    if (phaseT > 40) text35(64 - text35Width("A AGAIN  B MENU") / 2, 106, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    titleStart();
    scr = TITLE;
}

void update() {
    neon::tick();
    fx::update();
    pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) {
            scr = MENU;
            cursor = 4;
            sfx(Sfx::SELECT);
            neon::begin(field::surfaceOf(savegame::s.mode));
        }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); if (scr == PLAY) updateCam(); break;
    case PAUSE: pauseUpdate(); break;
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
    case OVER: overRender(frame); break;
    case VERSUS: versusRender(frame); break;
    }
}

#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[64], *p = buf;
    switch (cmd) {
    case 'H':       // state: screen phase turn rolling score0 score1 end mode
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, g.turn); *p++ = ' ';
        p = fmtInt(p, lawn::rolling(g)); *p++ = ' ';
        p = fmtInt(p, g.score[0]); *p++ = ' ';
        p = fmtInt(p, g.score[1]); *p++ = ' ';
        p = fmtInt(p, g.end); *p++ = ' ';
        p = fmtInt(p, g.mode); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P play (game digit), V view toggle
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') { scr = TITLE; titleStart(); }
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            savegame::s.mode = (uint8_t)(args[1] >= '0' && args[1] <= '3' ? args[1] - '0' : 0);
            seed = 12345;
            newMatch();
        } else if (args[0] == 'V') { view3d = !view3d; }
        return true;
    case 'X':       // autoplay: the AI plays the human's side too (scripts play whole matches)
        autoplay = !autoplay;
        if (scr == PLAY && phase == AIM && autoplay) enterPhase(AI_THINK);
        return true;
    case 'C':       // the computer plays the human's shot now
        if (scr == PLAY && phase == AIM) {
            lawn::plan(planner, g, (uint8_t)(args[0] ? dbg::parseNum(args, 10) : 230), 128, seed + g.nb);
            while (!lawn::planStep(planner, g, 60000)) {}
            lawn::Shot s = lawn::best(planner, g);
            aim = s.angle; spin = s.spin; yoff = s.yoff;
            shoot(s.power);
        }
        return true;
    case 'A': {     // aim (65536 per turn) and throw at power [spin + 2]
        aim = (uint16_t)dbg::parseNum(args, 10);
        uint8_t pw = (uint8_t)dbg::parseNum(args, 10);
        spin = (int8_t)((args[0] ? (int)dbg::parseNum(args, 10) : 2) - 2);
        if (pw && scr == PLAY && phase == AIM) shoot(pw);
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
