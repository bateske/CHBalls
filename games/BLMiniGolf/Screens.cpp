// BLMiniGolf's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Golf.h"
#include "Green.h"
#include "Sounds.h"
#include "Save.h"
#include "Logo.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"

namespace screens {

using golf::Game;
using golf::hole;

enum Scr : uint8_t { TITLE, MENU, VERSUS, PLAY, PAUSE, CARD, OVER };
enum Phase : uint8_t { INTRO, AIM, CHARGE, ROLL, SETTLE, AI_THINK, AI_AIM, AI_CHARGE };

static Scr scr = TITLE;
static Phase phase = INTRO;
static Game g;
static golf::Search srch;
static uint16_t aim;                // 65536 per turn
static uint8_t power;
static int8_t powerDir = 1;
static bool view3d = true;
static view::Cam cam;
static int32_t camX, camY, camS;    // the iso view's centre (mm) and scale (Q16 px per mm), eased
static uint16_t phaseT;
static uint8_t held, cursor, hitstop;
static golf::Outcome lastOut;
static uint8_t dropP, dropT;
static bool slowMo;
static uint8_t slowTick;
static uint8_t fireworks;           // ticks of a hole in one's fireworks left
static uint8_t barkT, barkMoment;   // the rival's word after a shot
static uint8_t tapT;                // a tap of A that did not putt: the hint flashes
static uint8_t putts;               // the human's putts since power-on (the first few get a "LET GO" prompt)
static uint16_t aiFrom, fireClock;
static golf::Plan aiPlan;
static uint32_t seed = 12345;
#if CHGAME_DEBUG
static uint16_t dbgSlow;            // frames of slow motion (debug H)
#endif

static const int32_t ISO_S = 4700;  // the iso view's working scale: a tile ~18 px

static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static bool aiTurn() { return vsRival() && g.turn == 1; }
static uint8_t players() { return savegame::s.rival == SOLO ? 1 : 2; }
static const char *playerName(uint8_t p) {
    if (p == 0) return savegame::s.rival == TWO_PLAYERS ? "P1" : "YOU";
    return vsRival() ? rivals::ROSTER[savegame::s.rival].name : "P2";
}
static uint8_t playerColour(uint8_t p) {
    if (p == 0) return AQUA;
    if (!vsRival()) return HOT;
    // never the human's aqua (CHIP's neon): the two balls and turns must differ
    const rivals::Rival &r = rivals::ROSTER[savegame::s.rival];
    return r.colour == AQUA ? r.accent : r.colour;
}
static void sfx(Sfx s) { audio::sfx(s); }

static uint8_t courseHoles() { return golf::NHOLES >= 18 ? (savegame::s.course == 2 ? 18 : 9) : golf::NHOLES; }
static uint8_t courseFirst() { return golf::NHOLES >= 18 && savegame::s.course == 1 ? 9 : 0; }

// ------------------------------------------------------------------ cameras

static void ballXY(uint8_t p, int32_t &x, int32_t &y) { golf::ballPos(g, p, x, y); }

// Where the iso view wants to be this tick.
static void camWant(int32_t &x, int32_t &y, int32_t &s) {
    int32_t bx, by;
    ballXY(g.turn, bx, by);
    s = ISO_S;
    if (phase == INTRO && phaseT < 50) {
        s = green::isoFit(x, y);
        return;
    }
    if (phase == ROLL || phase == SETTLE) {
        // follow what is moving, the shooter's ball first
        for (uint8_t k = 0; k < 2; k++) {
            uint8_t p = (uint8_t)((g.turn + k) & 1);
            const phys::Ball &b = g.balls[p];
            if ((b.flags & (phys::ACTIVE | phys::STILL)) == phys::ACTIVE) { bx = b.x >> 8; by = b.y >> 8; break; }
        }
        if (dropT) { bx = hole.cupX; by = hole.cupY; }
        if (slowMo) {
            x = (bx + hole.cupX) / 2; y = (by + hole.cupY) / 2;
            s = ISO_S * 7 / 4;
            return;
        }
        x = bx; y = by;
        return;
    }
    // aiming: look a little way down the line
    x = bx + ((fix::cos16(aim) * 420) >> 14);
    y = by + ((fix::sin16(aim) * 420) >> 14);
}

static void updateCam(bool snap) {
    int32_t x, y, s;
    camWant(x, y, s);
    if (snap) { camX = x; camY = y; camS = s; }
    else {
        camX += (x - camX) / 8; camY += (y - camY) / 8;
        camS += (s - camS) / 8;
    }
    if (view3d) green::isoCam(cam, camX, camY, camS);
    else green::topCam(cam);
}

// ------------------------------------------------------------------ flow

static void enterPhase(Phase p) {
    phase = p;
    phaseT = 0;
    held = 0;
}

static void beginHole() {
    green::prepare();
    golf::assist = savegame::s.level == 0 && savegame::s.rival != TWO_PLAYERS ? 16 : 0;   // EASY: the cup pulls harder
    fx::clear();
    pop::clear();
    neon::setCycle(neon::SWEEP);
    dropT = 0; slowMo = false; fireworks = 0; barkT = 0;
    enterPhase(INTRO);
    updateCam(true);
}

static void startTurn() {
    golf::prepareTurn(g);
    int32_t bx, by;
    ballXY(g.turn, bx, by);
    aim = fix::atan2(hole.cupY - by, hole.cupX - bx);
    power = 0;
    if (aiTurn()) {
        enterPhase(AI_THINK);
        fireClock = (uint16_t)(g.clock + 170);
        golf::aiBegin(srch, g, rivals::skill(savegame::s.rival, rivals::GOLF, savegame::s.level), fireClock,
                      seed ^ g.clock ^ ((uint32_t)g.holeNo << 8));
    } else {
        enterPhase(AIM);
    }
}

static void newRound() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    golf::newRound(g, players(), courseFirst(), courseHoles());
    view3d = savegame::s.view3d;
    beginHole();
    scr = vsRival() ? VERSUS : PLAY;
    phaseT = 0;
}

static void shoot(uint8_t pw) {
    golf::putt(g, aim, pw);
    audio::sfx(Sfx::PUTT, (uint8_t)(pw / 40));     // the harder the putt, the higher the tock
    if (pw > 200) fx::shake(6, 1);          // a full-blooded putt kicks
    int x, y;
    int32_t bx, by;
    ballXY(g.turn, bx, by);
    if (green::screenOf(cam, bx, by, golf::floorZ(bx, by), x, y)) pop::burst(x, y + 2, (uint8_t)(2 + pw / 64), 6 + pw / 16, WHITE);
    enterPhase(ROLL);
}

// ------------------------------------------------------------------ the show

static bool evScreen(int &x, int &y) {
    return green::screenOf(cam, g.evX, g.evY, golf::floorZ(g.evX, g.evY), x, y);
}

static void showHoled(uint8_t p) {
    dropP = p; dropT = 1;
    hitstop = 5;                            // a beat as it drops
    uint8_t st = g.pl[p].strokes;
    int diff = (int)st - hole.par;
    sfx(Sfx::CUP);
    int x, y;
    if (green::screenOf(cam, hole.cupX, hole.cupY, golf::floorZ(hole.cupX, hole.cupY), x, y)) {
        // in the cup: rainbow, bigger the better the score; over par, the ball's colour
        if (diff <= 0) pop::rainbow(x, y, (uint8_t)(st == 1 ? 28 : 18 - diff * 4));
        else pop::burst(x, y, 10, 26, playerColour(p));
    }
    if (st == 1) {
        fx::banner("HOLE IN ONE!", fx::B_RAINBOW, 52, 150);
        fireworks = 160;
        neon::setCycle(neon::STROBE);
        pal::flash(NIGHT, 0xFFF, 8);
        fx::shake(16, 3);
        audio::led(audio::LED_PARTY);
        sfx(Sfx::ACE);
    } else if (diff <= -2) { fx::banner("EAGLE!", fx::B_RAINBOW, 52, 90); sfx(Sfx::BIRDIE); }
    else if (diff == -1) { fx::banner("BIRDIE!", fx::B_GOLD, 52, 80); sfx(Sfx::BIRDIE); }
    else if (diff == 0) fx::banner("PAR", fx::B_CYAN, 52, 60);
    else if (diff == 1) { fx::banner("BOGEY", fx::B_RED, 52, 60); sfx(Sfx::BOGEY); }
    else { fx::banner("DOUBLE BOGEY", fx::B_RED, 52, 60); sfx(Sfx::BOGEY); }
    if (vsRival()) {
        barkMoment = p == 1 ? (diff <= 0 ? rivals::GOOD : rivals::MISS) : (diff < 0 ? rivals::MISS : rivals::HELLO);
        if (p == 1 || diff < 0) barkT = 110;
    }
}

static void showEvents(uint16_t ev) {
    int x, y;
    if (ev & golf::EV_WALL) {
        // the knock is pitched and sized by how hard the ball hit
        int32_t sp = phys::speed(g.balls[g.turn]);
        audio::sfx(Sfx::WALL, (uint8_t)(sp > 3000 ? 7 : sp / 500));
        if (evScreen(x, y)) pop::burst(x, y, (uint8_t)(2 + sp / 1500), 8 + sp / 300, WHITE);
        if (sp > 3500) fx::shake(4, 1);
    }
    if (ev & golf::EV_BALL) sfx(Sfx::WALL);
    if ((ev & golf::EV_BUMPER) && evScreen(x, y)) {
        sfx(Sfx::BUMPER);
        pop::burst(x, y, 8, 26, HOT);
        fx::shake(5, 1);
        pal::flash(NIGHT, 0x625, 3);
        hitstop = 3;
    }
    if ((ev & golf::EV_MILL) && evScreen(x, y)) {
        sfx(Sfx::MILL);
        pop::burst(x, y, 6, 20, GOLD);
        fx::shake(4, 1);
    }
    if ((ev & golf::EV_SAND) && evScreen(x, y)) pop::burst(x, y, 3, 10, PEACH);
    if ((ev & golf::EV_BOOST) && evScreen(x, y)) { sfx(Sfx::BOOST); pop::burst(x, y, 4, 16, FX_B); }
    if ((ev & golf::EV_TUNNEL_IN) && evScreen(x, y)) { sfx(Sfx::TUNNEL); pop::burst(x, y, 6, 16, VIOLET); }
    if ((ev & golf::EV_TUNNEL_OUT) && evScreen(x, y)) pop::burst(x, y, 6, 20, AQUA);
    if (ev & golf::EV_SPLASH) {
        sfx(Sfx::SPLASH);
        if (evScreen(x, y)) {
            pop::burst(x, y, 12, 30, AQUA);
        }
        fx::banner("SPLASH!", fx::B_CYAN, 52, 60);
        fx::shake(8, 2);
    }
    if (ev & golf::EV_LIPOUT) {
        sfx(Sfx::LIPOUT);
        fx::banner("LIP OUT!", fx::B_RED, 52, 60);
        fx::shake(6, 2);
        if (evScreen(x, y)) pop::burst(x, y, 6, 14, WHITE);
    }
    if ((ev & golf::EV_HOP) && evScreen(x, y)) pop::burst(x, y, 4, 14, WHITE);
    if (ev & golf::EV_HOLED) {
        for (uint8_t p = 0; p < 2; p++)
            if (g.pl[p].holed && !(g.balls[p].flags & phys::ACTIVE) && g.pl[p].card[g.holeNo] == 0 && p < g.np) {
                showHoled(p);
                break;
            }
    }
}

// Is a ball creeping toward the cup? Then slow motion.
static bool creeping() {
    for (uint8_t p = 0; p < 2; p++) {
        const phys::Ball &b = g.balls[p];
        if ((b.flags & (phys::ACTIVE | phys::STILL)) != phys::ACTIVE || g.pl[p].tunnel) continue;
        int32_t sp = phys::speed(b);
        if (sp > 3200 || sp < 150) continue;
        int32_t dx = hole.cupX - (b.x >> 8), dy = hole.cupY - (b.y >> 8), d = fix::hypot(dx, dy);
        if (d > 520 || d < golf::CUP_R / 2) continue;
        if (sp * sp / (2 * golf::DECEL * 256) < d - golf::CUP_R - 80) continue;    // it will die well short
        int32_t dot = ((b.vx >> 4) * dx + (b.vy >> 4) * dy) / (d ? d : 1);
        if (dot * 1000 > (sp >> 4) * 930) return true;
    }
    return false;
}

static void endRound();

static void settleShot() {
    uint8_t shooter = g.turn;
    lastOut = golf::endShot(g);
    if (lastOut == golf::O_PICKUP) fx::banner("PICKED UP", fx::B_RED, 52, 70);
    else if (!(g.shotEv & (golf::EV_LIPOUT | golf::EV_HOLED | golf::EV_SPLASH))) {
        // stopped by the cup without dropping: so close (quieter than a lip-out)
        const phys::Ball &b = g.balls[shooter];
        if (fix::hypot((b.x >> 8) - hole.cupX, (b.y >> 8) - hole.cupY) < golf::CUP_R * 3) fx::banner("SO CLOSE!", fx::B_CYAN, 52, 50);
    }
    if (vsRival() && shooter == 1 && lastOut == golf::O_SPLASH) { barkMoment = rivals::MISS; barkT = 90; }
    enterPhase(SETTLE);
}

// ------------------------------------------------------------------ play

static void aimKeys() {
    bool l = chgame.pressed(LEFT_BUTTON), r = chgame.pressed(RIGHT_BUTTON);
    if (l || r) {
        held = held < 250 ? held + 1 : held;
        uint16_t step = held < 12 ? 40 : held < 30 ? 110 : held < 60 ? 260 : 520;
        aim = (uint16_t)(aim + (l ? step : -step));
    } else {
        held = 0;
    }
    if (chgame.repeat(UP_BUTTON, 14, 2)) { aim = (uint16_t)(aim + 16); }
    if (chgame.repeat(DOWN_BUTTON, 14, 2)) { aim = (uint16_t)(aim - 16); }
    if (chgame.justPressed(B_BUTTON)) {
        // B: point straight at the cup
        int32_t bx, by;
        ballXY(g.turn, bx, by);
        aim = fix::atan2(hole.cupY - by, hole.cupX - bx);
        sfx(Sfx::CURSOR);
    }
}

static void fireworksTick() {
    if (!fireworks) return;
    fireworks--;
    if ((fireworks % 12) == 0) {
        pop::rainbow(fx::rndRange(16, 112), fx::rndRange(20, 70), 12);
        sfx(Sfx::BOOST);
    }
    if (fireworks == 0) neon::setCycle(neon::SWEEP);
}

static void playUpdate() {
    phaseT++;
    fireworksTick();
    if (barkT) barkT--;
    if (tapT) tapT--;
    if (chgame.justPressed(START_BUTTON)) {
        if (phase == CHARGE) { enterPhase(AIM); power = 0; }     // else the putt goes off by itself on RESUME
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
    if (phase != ROLL) golf::animate(g);
    switch (phase) {
    case INTRO:
        if (phaseT > 110 || (phaseT > 10 && chgame.justPressed(A_BUTTON))) startTurn();
        break;
    case AIM:
        aimKeys();
        if (chgame.justPressed(A_BUTTON)) { power = 0; powerDir = 1; enterPhase(CHARGE); }
        break;
    case CHARGE: {
        if (chgame.justPressed(B_BUTTON)) { enterPhase(AIM); power = 0; break; }
        int p = power + powerDir * (golf::assist ? 3 : 4);     // EASY: a slower meter
        if (p >= 255) { p = 255; powerDir = -1; }
        if (p <= 0) { p = 0; powerDir = 1; }
        power = (uint8_t)p;
        if (!chgame.pressed(A_BUTTON)) {
            // a tap before the first putt: not a stroke, just the hint again
            if (power < 4 || (!putts && phaseT < 8)) { enterPhase(AIM); tapT = 90; sfx(Sfx::DENY); break; }
            putts++;
            shoot(power);
        }
        break;
    }
    case ROLL: {
        if (hitstop) { hitstop--; break; }
        if (dropT && dropT < 24) dropT++;
        bool cr = creeping();
        if (cr != slowMo) {
            slowMo = cr;
            neon::setCycle(cr ? neon::STROBE : (fireworks ? neon::STROBE : neon::SWEEP));
        }
#if CHGAME_DEBUG
        if (slowMo) dbgSlow++;
#endif
        if (slowMo && (++slowTick % 3) != 0) break;
        // hold A: the roll at three times the speed (never the creep to the cup)
        uint16_t ev = 0;
        for (uint8_t k = !slowMo && chgame.pressed(A_BUTTON) ? 3 : 1; k; k--) ev |= golf::tick(g);
        if (ev) showEvents(ev);
        if (!golf::rolling(g) && (dropT == 0 || dropT >= 24) && phaseT > 12) {
            if (slowMo) { slowMo = false; neon::setCycle(fireworks ? neon::STROBE : neon::SWEEP); }
            settleShot();
        }
        break;
    }
    case SETTLE: {
        uint16_t wait = lastOut == golf::O_HOLED ? (fireworks ? 150 : 80) : lastOut == golf::O_NONE ? 24 : 60;
        if (phaseT > wait) {
            dropT = 0;
            if (golf::holeOver(g)) {
                scr = CARD;
                phaseT = 0;
                fireworks = 0;
                neon::setCycle(neon::SWEEP);
            } else {
                startTurn();
            }
        }
        break;
    }
    case AI_THINK:
        // a few probe putts each tick; stop in time to swing round and putt on the clock
        if (golf::aiStep(srch, g, 40) || (int16_t)(fireClock - g.clock) < 80) {
            aiPlan = golf::aiResult(srch);
            aiFrom = aim;
            // nothing moves: putt as soon as the rival has lined up
            if (!hole.moving) fireClock = (uint16_t)(g.clock + 48 + aiPlan.power / 5);
            enterPhase(AI_AIM);
        }
        break;
    case AI_AIM: {
        int t = phaseT * 256 / 44;
        if (t > 256) t = 256;
        int32_t d = (int16_t)(uint16_t)(aiPlan.angle - aiFrom);
        aim = (uint16_t)(aiFrom + d * (t * (512 - t) / 256) / 256);   // ease out
        if (t >= 256 && (int16_t)(fireClock - g.clock) <= aiPlan.power / 5 + 2) { power = 0; enterPhase(AI_CHARGE); }
        break;
    }
    case AI_CHARGE:
        aim = aiPlan.angle;
        power = (uint8_t)(power + 5 > aiPlan.power ? aiPlan.power : power + 5);
        if ((int16_t)(g.clock - fireClock) >= 0) shoot(aiPlan.power);
        break;
    }
}

// ------------------------------------------------------------------ drawing

static void hudTop() {
    char buf[24], *p;
    gfx_fillRect(0, 0, 128, 9, NIGHT);
    gfx_hline(0, 9, 128, FX_A);
    p = buf; p = fmtStr(p, "HOLE "); p = fmtInt(p, g.holeNo + 1); *p = 0;
    text35(2, 2, buf, GOLD);
    p = buf; p = fmtStr(p, "PAR "); p = fmtInt(p, hole.par); *p = 0;
    text35(36, 2, buf, CHROME);
    uint8_t t = g.turn;
    const char *nm = playerName(t);
    p = buf; p = fmtStr(p, nm); *p++ = ' '; p = fmtInt(p, g.pl[t].strokes + (phase <= CHARGE || phase >= AI_THINK ? 1 : 0));
    *p = 0;
    int w = text35Width(buf);
    fillRound(126 - w - 4, 1, w + 4, 7, 1, playerColour(t));
    text35(126 - w - 2, 2, buf, INK);
}

static void powerBar(int y) {
    gfx_fillRect(14, y, 100, 7, INK);
    gfx_rect(13, y - 1, 102, 9, VIOLET);
    int w = power * 98 / 255;
    for (int i = 0; i < w; i += 2) gfx_vline(15 + i, y + 1, 5, i < 44 ? AQUA : i < 76 ? GOLD : HOT);
}

static void hudBottom() {
    if (phase == CHARGE || phase == AI_CHARGE) {
        // the first putts: say how to let it go
        bool hint = phase == CHARGE && putts < 3;
        gfx_fillRect(0, hint ? 108 : 116, 128, 20, NIGHT);
        powerBar(119);
        if (hint) text35(64 - text35Width("LET GO OF A TO PUTT") / 2, 110, "LET GO OF A TO PUTT", GOLD);
        return;
    }
    if (barkT && vsRival()) {
        gfx_fillRect(0, 112, 128, 16, NIGHT);
        uint8_t r = savegame::s.rival;
        rivals::portrait(r, 2, 104, barkMoment == rivals::GOOD || barkMoment == rivals::WIN ? rivals::HAPPY
                                     : barkMoment == rivals::MISS ? rivals::CROSS : rivals::CALM);
        text35(30, 118, rivals::bark(r, barkMoment, (uint8_t)g.holeNo), rivals::ROSTER[r].colour);
        return;
    }
    if (phase == AIM || (phase == ROLL && !slowMo)) {
        gfx_fillRect(0, 119, 128, 9, NIGHT);
        const char *t = phase != AIM ? "HOLD A: FAST" : putts < 2 ? "<> AIM   HOLD A TO PUTT" : "HOLD A PUTT  B CUP  SEL VIEW";
        text35(2, 121, t, tapT & 8 ? WHITE : phase == AIM && putts < 2 ? GOLD : CHROME);
    } else if (phase == AI_THINK || phase == AI_AIM) {
        gfx_fillRect(0, 112, 128, 16, NIGHT);
        uint8_t r = savegame::s.rival;
        rivals::portrait(r, 2, 104, rivals::CALM);
        text35(30, 118, phase == AI_THINK ? "READING THE GREEN" : "LINING UP", CHROME);
    }
}

static void introPanel() {
    panel(14, 73, 100, 45, 3, NIGHT, FX_A);
    char buf[12], *p = buf;
    p = fmtStr(p, "HOLE "); p = fmtInt(p, g.holeNo + 1); *p = 0;
    hud::neonTitle(buf, 64, 78, 3);
    const char *nm = golf::NAMES[hole.index];
    text35(64 - text35Width(nm) / 2, 98, nm, AQUA);
    p = buf; p = fmtStr(p, "PAR "); p = fmtInt(p, hole.par); *p = 0;
    text35(64 - text35Width(buf) / 2, 107, buf, WHITE);
}

static void playRender(uint32_t frame) {
    green::Aim a;
    a.show = phase == AIM || phase == CHARGE || phase == AI_AIM || phase == AI_CHARGE;
    a.angle = aim;
    a.power = (phase == CHARGE || phase == AI_CHARGE) ? power : 0;
    if (aiTurn() && savegame::s.level > 0 && phase != AI_CHARGE) a.power = 0;
    green::Show sh;
    sh.glow[0] = playerColour(0); sh.glow[1] = playerColour(1);
    sh.dropP = dropP; sh.dropT = dropT && dropT < 24 ? dropT : 0;
    sh.hide = 0;
    green::draw(cam, g, a, sh, frame);
    pop::draw();
    hudTop();
    if (phase == INTRO) introPanel();
    else hudBottom();
    fx::drawBanner();
    fx::applyShake(10, 127, INK);
}

// ------------------------------------------------------------------ title & menu

// Behind the title: the windmill hole, over and over. One putt, always the
// same, banks round the sails and drops; the camera pans along with it, stays
// on the cup, and sweeps back to a new ball on the tee. The round starts again
// when the sails stand as they did at its start (a quarter turn is 60.2 ticks),
// so nothing jumps.
static void titleCam(int ease) {
    int32_t x = hole.cupX, y = hole.cupY;
    if (!dropT) ballXY(0, x, y);
    x = (x * 3 + 896) / 4; y = (y * 3 + 1152) / 4;      // leaning toward the mill
    camX += (x - camX) / ease; camY += (y - camY) / ease;
    green::isoCam(cam, camX, camY, ISO_S);
    cam.cy = 88;
}

static void titleHole() {
    golf::assist = 0;
    golf::newRound(g, 1, 3, 1);
    golf::prepareTurn(g);
    green::prepare();
    phaseT = 0;
    dropP = dropT = 0;
}

static void titleStart() {
    pop::clear();
    titleHole();
    titleCam(1);
}

static void titleUpdate() {
    enum { PUTT = 38, AGAIN = 361 };
    if (phaseT++ == PUTT) golf::putt(g, 10634, 150);
    if (phaseT <= PUTT || dropT) golf::animate(g);
    else {
        uint16_t ev = golf::tick(g);
        int x, y;
        if ((ev & golf::EV_WALL) && evScreen(x, y)) pop::burst(x, y, 4, 14, WHITE);
        if (ev & golf::EV_HOLED) {
            dropT = 1;
            if (green::screenOf(cam, hole.cupX, hole.cupY, 0, x, y)) pop::rainbow(x, y, 18);
        }
    }
    if (dropT && dropT < 24) dropT++;
    if (phaseT == AGAIN) titleHole();
    titleCam(12);
}

// The cover's lettering, its two words one over the other.
__attribute__((noinline)) static void lettering(int y) {
    hud::logo(LOGO, y);
    hud::logo(LOGO2, y + 19);
}

static void titleRender(uint32_t frame) {
    green::Aim a;
    a.show = false;
    green::Show sh;
    sh.glow[0] = sh.glow[1] = AQUA;
    sh.dropP = 0; sh.dropT = dropT < 24 ? dropT : 0;
    sh.hide = 0;
    green::draw(cam, g, a, sh, frame);
    pop::draw();
    lettering(6);
    hud::pressA(118, frame);
}

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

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
    if (chgame.justPressed(A_BUTTON) && cursor == 3) { sfx(Sfx::SELECT); savegame::store(); newRound(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 3; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { savegame::store(); titleStart(); scr = TITLE; sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    lettering(3);
    Settings &s = savegame::s;
    const char *who = s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : s.rival == SOLO ? "SOLO" : "2 PLAYERS";
    // alone too, the level sets the cup's pull and the meter's speed
    const char *val[4] = {who, s.rival == TWO_PLAYERS ? "-" : LEVELS[s.level], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[4] = {"RIVAL", "LEVEL", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 4; i++) {
        int y = 49 + i * 15;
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
    if (s.rival < rivals::COUNT && cursor == 0) rivals::portrait(s.rival, 52, 43, rivals::CALM);
    char buf[24], *p = buf;
    if (s.rival < rivals::COUNT) {
        p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 121, "RECORD", VIOLET);
        text35(32, 121, buf, WHITE);
    } else if (s.rival == SOLO && s.best[s.course]) {
        p = fmtInt(p, s.best[s.course]); *p = 0;
        text35(4, 121, "BEST ROUND", VIOLET);
        text35(48, 121, buf, WHITE);
    }
}

// ------------------------------------------------------------------ versus card

static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 20 && chgame.justPressed(A_BUTTON))) { scr = PLAY; phaseT = 0; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::BOOST);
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
    if (phaseT > 16) hud::neonTitle("VS", 52, 58, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

// ------------------------------------------------------------------ scorecard, pause, result

static uint8_t scoreColour(int st, int par) {
    return st == 1 ? FX_B : st < par ? GOLD : st == par ? WHITE : HOT;
}

static void cardTable(int y0) {
    // the nine holes that hold the current one
    uint8_t base = (uint8_t)(g.holeNo / 9 * 9);
    uint8_t n = (uint8_t)(g.nholes - base < 9 ? g.nholes - base : 9);
    char buf[8];
    panel(2, y0, 124, 22 + g.np * 9, 2, NIGHT, VIOLET);
    text35(5, y0 + 3, "HOLE", CHROME);
    text35(5, y0 + 11, "PAR", CHROME);
    int parSum = 0;
    for (uint8_t i = 0; i < n; i++) {
        int x = 33 + i * 8;
        uint8_t hi = (uint8_t)((g.first + base + i) % golf::NHOLES);
        fmtInt(buf, base + i + 1)[0] = 0;
        text35(x, y0 + 3, buf, base + i == g.holeNo ? GOLD : VIOLET);
        int par = golf::parOf(hi);
        parSum += par;
        fmtInt(buf, par)[0] = 0;
        text35(x, y0 + 11, buf, CHROME);
    }
    text35(106, y0 + 3, "TOT", CHROME);
    fmtInt(buf, parSum)[0] = 0;
    text35(108, y0 + 11, buf, CHROME);
    for (uint8_t p = 0; p < g.np; p++) {
        int y = y0 + 20 + p * 9;
        gfx_hline(4, y - 2, 120, PLUM);
        text35(5, y, playerName(p), playerColour(p));
        int sum = 0;
        for (uint8_t i = 0; i < n; i++) {
            uint8_t st = g.pl[p].card[base + i];
            if (!st) continue;
            sum += st;
            int par = golf::parOf((uint8_t)((g.first + base + i) % golf::NHOLES));
            fmtInt(buf, st)[0] = 0;
            int x = 33 + i * 8;
            text35(x, y, buf, scoreColour(st, par));
        }
        fmtInt(buf, sum)[0] = 0;
        text35(108, y, buf, WHITE);
    }
}

static int16_t roundTotal(uint8_t p) {
    int16_t t = 0;
    for (uint8_t i = 0; i < g.nholes; i++) t += g.pl[p].card[i];
    return t;
}

static uint8_t winner;
static bool newBest;

static void endRound() {
    scr = OVER;
    phaseT = 0;
    Settings &s = savegame::s;
    int16_t a = roundTotal(0), b = roundTotal(1);
    winner = g.np == 1 ? 0 : a < b ? 0 : a > b ? 1 : 2;
    newBest = false;
    bool humanWon = winner == 0 || (s.rival == TWO_PLAYERS && winner == 1);
    if (vsRival() && winner != 2) {
        if (winner == 0) s.wins[s.rival]++;
        else s.losses[s.rival]++;
    }
    if (g.np == 1 && (s.best[s.course] == 0 || a < s.best[s.course])) { s.best[s.course] = (uint8_t)a; newBest = true; }
    savegame::store();
    if (winner == 2) {
        fx::banner("ALL SQUARE", fx::B_CYAN, 30, 255);
    } else if (humanWon) {
        fx::banner(g.np == 1 ? (newBest ? "NEW BEST!" : "ROUND DONE") : vsRival() ? "YOU WIN!" : winner ? "P2 WINS!" : "P1 WINS!",
                   fx::B_RAINBOW, 30, 255);
        pop::fountain(64, 60, 30);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        // the reason, in strokes
        static char lost[12];
        fmtInt(fmtStr(lost, "LOST BY "), b - a > 0 ? b - a : a - b)[0] = 0;
        fx::banner(lost, fx::B_RED, 30, 255);
        sfx(Sfx::LOSE);
    }
}

static void nextHole() {
    g.holeNo++;
    if (g.holeNo >= g.nholes) { endRound(); return; }
    golf::startHole(g);
    beginHole();
    scr = PLAY;
}

static void cardUpdate() {
    phaseT++;
    if ((phaseT > 30 && chgame.justPressed(A_BUTTON)) || phaseT > 300) { sfx(Sfx::SELECT); nextHole(); }
}

static void cardRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::neonTitle("SCORECARD", 64, 5, 3);
    cardTable(28);
    if (vsRival()) rivals::portrait(savegame::s.rival, 52, 90, g.pl[1].card[g.holeNo] <= g.pl[0].card[g.holeNo] ? rivals::HAPPY : rivals::CROSS);
    if (phaseT > 30 && ((frame >> 4) & 1)) {
        const char *t = g.holeNo + 1 >= g.nholes ? "A RESULTS" : "A NEXT HOLE";
        text35(64 - text35Width(t) / 2, 120, t, WHITE);
    }
}

static void pauseUpdate() {
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + 3) % 4); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % 4); sfx(Sfx::CURSOR); }
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        switch (cursor) {
        case 0: scr = PLAY; break;
        case 1: view3d = !view3d; savegame::s.view3d = view3d; scr = PLAY; break;
        case 2: newRound(); break;
        case 3: scr = MENU; cursor = 0; neon::setCycle(neon::SWEEP); savegame::store(); break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(24, 30, 80, 66, 3, NIGHT, VIOLET);
    static const char *const ITEMS[4] = {"RESUME", "VIEW", "RESTART", "QUIT"};
    for (uint8_t i = 0; i < 4; i++) {
        int y = 38 + i * 13;
        if (cursor == i) fillRound(28, y - 2, 72, 9, 2, PLUM);
        text35(64 - text35Width(ITEMS[i]) / 2, y, ITEMS[i], cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    phaseT++;
    if (phaseT > 40 && chgame.justPressed(A_BUTTON)) { neon::setCycle(neon::SWEEP); sfx(Sfx::SELECT); newRound(); }
    if (phaseT > 40 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    pop::draw();
    uint8_t keep = g.holeNo;
    g.holeNo = (uint8_t)(g.nholes - 1);
    cardTable(46);
    g.holeNo = keep;
    if (vsRival()) {
        rivals::portrait(savegame::s.rival, 98, 86, winner == 1 ? rivals::HAPPY : winner == 0 ? rivals::CROSS : rivals::CALM);
        const char *b = rivals::bark(savegame::s.rival, winner == 1 ? rivals::WIN : winner == 0 ? rivals::LOSE : rivals::HELLO, (uint8_t)roundTotal(0));
        text35(4, 108, b, rivals::ROSTER[savegame::s.rival].colour);
    }
    if (phaseT > 40) text35(64 - text35Width("A AGAIN  B MENU") / 2, 120, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(neon::GRASS);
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
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 3; sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case VERSUS: versusUpdate(); break;
    case PLAY: playUpdate(); if (scr == PLAY) updateCam(false); break;
    case PAUSE: pauseUpdate(); break;
    case CARD: cardUpdate(); break;
    case OVER: overUpdate(); break;
    }
}

void render(uint32_t frame) {
    switch (scr) {
    case TITLE: titleRender(frame); break;
    case MENU: menuRender(frame); break;
    case VERSUS: versusRender(frame); break;
    case PLAY: playRender(frame); break;
    case PAUSE: pauseRender(frame); break;
    case CARD: cardRender(frame); break;
    case OVER: overRender(frame); break;
    }
}

#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[80], *p = buf;
    switch (cmd) {
    case 'H':       // state: screen phase turn rolling hole strokes0 strokes1 total0 total1 slow-motion frames
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, g.turn); *p++ = ' ';
        p = fmtInt(p, golf::rolling(g)); *p++ = ' ';
        p = fmtInt(p, g.holeNo); *p++ = ' ';
        p = fmtInt(p, g.pl[0].strokes); *p++ = ' ';
        p = fmtInt(p, g.pl[1].strokes); *p++ = ' ';
        p = fmtInt(p, roundTotal(0)); *p++ = ' ';
        p = fmtInt(p, roundTotal(1)); *p++ = ' ';
        p = fmtInt(p, dbgSlow); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P<r> a round against rival r (6 two players, 7 solo), H<n> solo at hole n, V view
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') { scr = TITLE; titleStart(); }
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            if (args[1] >= '0' && args[1] <= '7') savegame::s.rival = (uint8_t)(args[1] - '0');
            seed = 12345;
            newRound();
        } else if (args[0] == 'H') {
            const char *q = args + 1;
            uint8_t n = (uint8_t)dbg::parseNum(q, 10);
            savegame::s.rival = SOLO;
            seed = 12345;
            golf::newRound(g, 1, (uint8_t)(n ? n - 1 : 0), 1);
            view3d = savegame::s.view3d;
            beginHole();
            scr = PLAY;
        } else if (args[0] == 'V') { view3d = !view3d; }
        return true;
    case 'C':       // the computer plays the human's putt (tests)
        if (scr == PLAY && (phase == AIM || phase == INTRO) && !aiTurn()) {
            if (phase == INTRO) startTurn();
            golf::aiBegin(srch, g, (uint8_t)(args[0] ? dbg::parseNum(args, 10) : 230), g.clock, seed ^ g.clock);
            while (!golf::aiStep(srch, g, 60000)) {}
            golf::Plan pl = golf::aiResult(srch);
            aim = pl.angle;
            shoot(pl.power);
        }
        return true;
    case 'A': {     // aim at angle (65536 per turn) and putt at power
        aim = (uint16_t)dbg::parseNum(args, 10);
        uint8_t pw = (uint8_t)dbg::parseNum(args, 10);
        if (scr == PLAY && phase == INTRO) startTurn();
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
