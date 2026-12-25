// BLGolf's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include <string.h>
#include "config.h"
#include "Fx.h"
#include "Golf.h"
#include "Card.h"
#include "Links.h"
#include "Sounds.h"
#include "Save.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"
#ifdef CHSIM
#include "sim.h"
#endif

namespace screens {

using golf::Q;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS, CARD };
enum Phase : uint8_t { INTRO, AIM, SWING, FLIGHT, LIE, AI_THINK, AI_SWING, HOLED };

struct Player {
    golf::Ball ball;
    fix::M3 rot;
    int32_t fromX, fromY;       // where the last stroke was played from (dm)
    uint8_t strokes;            // this hole
    uint8_t lie;
    bool done;
    uint8_t card[18];           // strokes per hole of the round (0 = not played)
};

static Scr scr = TITLE;
static uint8_t lastPainted = 255;
static Phase phase = INTRO;
static uint16_t phaseT;
static course::Hole hole;
static golf::Wind wind;
static Player pl[2];
static uint8_t np = 2, turn, honour;
static uint8_t firstHole, holesInRound, holeI;  // holeI: 0.. within the round
static uint8_t club;
static uint16_t aim;
static uint8_t held;
static bool view3d = true;
static view::Cam cam, camFrom;
static uint8_t camT = 255;
static uint8_t cursor;
static uint32_t seed = 12345;
// the swing meter
static uint8_t mstage;
static int16_t meter, mPower, mErr;
static uint8_t mShift;              // putts: the meter's power is the swing's << mShift (golf::putShift)
static int16_t aimPower=1000;
static uint16_t mapHeading;
static int32_t aimX, aimY, aimR;    // where the reticle is heading (it glides there)
static uint8_t ringHot;             // ticks of HOT ring: the distance hit a stop
static uint16_t scan;                // the scanner's phase (golf::scanMeter)
static uint8_t fade;
static const char *notice;
static bool eventWait;
// the estimate and the scene
static links::Scene scene;
static bool estDirty = true;
// the shot in the air
static golf::Outcome shotOut;
static uint16_t shotDir;
static int32_t shotX, shotY, shotRange;
static bool greenCam;
static uint8_t hitstop;
// the rival
static golf::Planner planner;
static int16_t aiPower, aiErr;
static uint8_t barkMoment = 0xFF;
static uint8_t barkT;
// the result screen
static bool newBest;
static bool saveDue;                // the flash write waits for render (after gfx_wait)
// the newcomer: the human's swings this session (the prompts teach the first 3), PERFECTs in a row
static uint8_t swings, streak;

// Small helpers kept out of line, for flash: inlined, they cost 400 B.
#define SHARED __attribute__((noinline)) static
SHARED const card::Opponent &foe() { return card::opponent(savegame::s.rival); }
static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static bool solo() { return savegame::s.rival == rivals::COUNT + 1; }
static bool aiTurn() { return vsRival() && turn == 1; }
static const char *playerName(uint8_t p) {
    if (p == 0) return np == 1 || vsRival() ? "YOU" : "P1";
    return vsRival() ? foe().name : "P2";
}
static uint8_t playerColour(uint8_t p) {
    if (p == 0) return AQUA;
    return vsRival() ? foe().colour : HOT;
}
static void sfx(Sfx s) { audio::sfx(s); }
static uint8_t skill() {
return foe().skill[savegame::s.level];
}
SHARED Player &cur() { return pl[turn]; }
static int32_t curX() { return golf::dmX(cur().ball); }
static int32_t curY() { return golf::dmY(cur().ball); }
SHARED int32_t toCup() { return golf::cupDist(hole, curX(), curY()); }
SHARED bool onScreen(const view::Cam &c, int32_t x, int32_t y, int &px, int &py) {
    return links::screenOf(c, x, y, course::height(hole, x, y), px, py);
}
static bool putting() { return club == golf::PT; }
static bool greenPutt() { return putting() && cur().lie==course::GREEN; }
static int16_t total(uint8_t p) {
    int16_t t = 0;
    for (uint8_t i = 0; i < holesInRound; i++) t += pl[p].card[i];
    return t;
}
// "YOU", "P1", the rival's name
static const char *shortName(uint8_t p) { return playerName(p); }
// +3 / -2 / E (or EVEN)
static char *fmtPar(char *q, int16_t tp, bool word) {
    if (tp == 0) return fmtStr(q, word ? "EVEN" : "E");
    if (tp > 0) *q++ = '+';
    return fmtInt(q, tp);
}
static uint8_t parColour(int16_t tp) { return tp < 0 ? AQUA : tp > 0 ? PEACH : WHITE; }
static int16_t toPar(uint8_t p) {
    int16_t t = 0;
    for (uint8_t i = 0; i < holesInRound; i++)
        if (pl[p].card[i]) t += pl[p].card[i] - course::totalPar((uint8_t)(firstHole + i), 1);
    return t;
}

// ------------------------------------------------------------------ the estimate

static void estimate() {
    estDirty = false;
    Player &p = cur();
    golf::Ball b;
    int32_t x = curX(), y = curY();
    golf::place(b, x, y);
    // the shot the meter's gold tick asks for (full power when the flag is out of reach)
    int32_t reach = golf::clubReach(club, p.lie), d = toCup();
    int16_t power = aimPower;
    mShift = putting() ? golf::putShift(reach, d) : 0;
    if(greenPutt()) mShift=0;
    int32_t distance=reach*power/1000;
    aimX=greenPutt()?hole.cupX:x+(fix::cos16(aim)*distance>>14);
    aimY=greenPutt()?hole.cupY:y+(fix::sin16(aim)*distance>>14);
    aimR=golf::aimSpread(distance,club,p.lie,hole.windMph,savegame::s.level);
    if(!view3d || greenPutt()) { scene.npath=0; scene.land=false; return; }
    golf::launch(b, club, aim, power, 0, p.lie);
    scene.npath = 0;
    scene.land = !putting();
    scene.landX = x; scene.landY = y;
    uint16_t t = 0;
    uint8_t every = putting() ? 6 : 10;
    while (golf::moving(b) && t < 3000) {
        uint16_t ev = golf::step(b, hole, wind);
        if (ev & golf::EV_LAND) { scene.landX = golf::dmX(b); scene.landY = golf::dmY(b); }
        if (++t % every == 0 && scene.npath < links::PATH_N) {
            scene.px[scene.npath] = (int16_t)golf::dmX(b);
            scene.py[scene.npath] = (int16_t)golf::dmY(b);
            scene.pz[scene.npath++] = (int16_t)(b.z >> 16);
        }
    }
}

static int32_t viewRange() {
    if (putting()) return fix::clamp(toCup() * 3 / 2, 140, 800);
    int32_t r = golf::clubReach(club, cur().lie) * 11 / 10;
    return r < 300 ? 300 : r;
}

// ------------------------------------------------------------------ cameras

static bool overviewHeld() {
    return phase == INTRO && !view3d;
}

static void targetCam(view::Cam &c) {
    if (overviewHeld()) { links::topCam(c,hole,0,0,course::ang(hole.cupY,hole.cupX),hole.len*6/5); return; }
    Player &p = cur();
    switch (phase) {
    case INTRO:
        links::flyCam(c, hole, (phaseT<200?phaseT:200) * 256 / 200);
        return;
    case FLIGHT: case LIE: case HOLED:
        if (view3d) {
            if (greenCam) links::greenCam(c, hole, shotOut.cx, shotOut.cy, shotDir);
            else links::chaseCam(c, hole, p.ball.x, p.ball.y, p.ball.z, shotDir, putting());
        } else {
            links::topCam(c, hole, shotX, shotY, shotDir, shotRange);
            int px, py;
            if (!onScreen(c, curX(), curY(), px, py) || px < 6 || px > 121 || py < 14 ||
                py > 104)
                links::topCam(c, hole, curX() - ((fix::cos16(shotDir) * (shotRange / 2)) >> 14),
                              curY() - ((fix::sin16(shotDir) * (shotRange / 2)) >> 14), shotDir, shotRange);
        }
        return;
    default:
        if (view3d) links::behindCam(c, hole, curX(), curY(), aim, putting());
        else links::topCam(c, hole, curX(), curY(), mapHeading, viewRange());
    }
}

// 0..256 -> 0..256, slow at both ends (the camera swoop, the rival's aim swing)
static int smooth(int t) { return t * t * (768 - 2 * t) / 65536; }

static void swoop() {
    camFrom = cam;
    camT = 0;
}

static void changeView(bool three) {
    if(view3d==three) return;
    camFrom=cam; view3d=three; fade=24;
    estDirty=true;
}

static void toggleView() {
    changeView(!view3d);
    savegame::s.view3d = view3d;
    sfx(Sfx::CURSOR);
    swoop();
}

static void updateCam() {
    if(fade>12) { cam=camFrom; return; }
    view::Cam want;
    targetCam(want);
    if (want.ortho || cam.ortho) { cam = want; camT = 255; return; }
    if (camT < 255) {
        camT = camT > 255 - 10 ? 255 : (uint8_t)(camT + 10);
        cam = view::blend(camFrom, want, smooth(camT + 1));
        if (camT == 255) cam = want;
    } else if (phase == FLIGHT || phase == LIE || phase == HOLED) {
        cam = view::blend(cam, want, putting() ? 60 : 40);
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

static void startCard();

// The player farthest from the cup plays (on the tee: the honour).
static void startTurn() {
    int32_t best = -1;
    uint8_t who = 0xFF;
    for (uint8_t k = 0; k < np; k++) {
        uint8_t i = (uint8_t)((honour + k) % np);
        if (pl[i].done) continue;
        int32_t d = golf::cupDist(hole, golf::dmX(pl[i].ball), golf::dmY(pl[i].ball));
        if (d > best) { best = d; who = i; }
    }
    if (who == 0xFF) { startCard(); return; }
    bool changed = who != turn;
    turn = who;
    Player &p = cur();
    p.lie = course::terrain(hole, curX(), curY());
    club = golf::autoClub(hole, curX(), curY(), p.lie);
    aim = golf::autoAim(hole, curX(), curY(), club, p.lie);
    mapHeading=aim;
    int32_t reach=golf::clubReach(club,p.lie);
    aimPower=(int16_t)fix::clamp(toCup()*1000/(reach?reach:1),20,1000);
    notice=nullptr; eventWait=false;
    mstage = 0; meter = 0;
    estDirty = true;
    greenCam = false;
    scene.targetX = curX(); scene.targetY = curY(); scene.spread = 0;
    if (aiTurn()) {
        golf::planBegin(planner, hole, curX(), curY(), p.lie, skill(), foe().nerve);
        enterPhase(AI_THINK);
    } else {
        enterPhase(AIM);
    }
    swoop();
    changeView(aiTurn());
    if (changed && np > 1) audio::sfx(Sfx::CURSOR);
}

static void startHole() {
    course::make(hole, (uint8_t)(firstHole + holeI), seed);
    if(!card::ready()) return;
    wind = golf::wind(hole);
    for (uint8_t i = 0; i < 2; i++) {
        Player &p = pl[i];
        golf::place(p.ball, i ? 18 : -10, 0);
        p.rot.identity();
        p.strokes = 0;
        p.done = i >= np;
        p.lie = course::TEE;
        p.fromX = p.fromY = 0;
    }
    turn = honour;
    club = golf::autoClub(hole, 0, 0, course::TEE);
    aim = golf::autoAim(hole, 0, 0, club, course::TEE);
    estDirty = true;
    fx::clear();
    pop::clear();
    enterPhase(INTRO);
    view3d=true; fade=0; notice=nullptr; eventWait=false;
    targetCam(cam);
    camT = 255;
    scr = PLAY;
}

static void newRound() {
    neon::setCycle(neon::SWEEP);
    if(!card::select(savegame::s.pack)) return;
    if(vsRival()) foe();
    if(!card::ready()) return;
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    np = solo() ? 1 : 2;
    firstHole = savegame::s.course == 1 ? 9 : 0;
    holesInRound = savegame::s.course == 2 ? 18 : 9;
    holeI = 0;
    honour = 0;
    turn = 0;
    memset(pl, 0, sizeof pl);
    view3d = savegame::s.view3d;
    neon::begin(neon::GRASS);
    card::palette();
    startHole();
    if(card::ready()) { scr = VERSUS; phaseT = 0; lastPainted=255; }
}

static void endRound() {
    scr = OVER;
    phaseT = 0;
    newBest = false;
    int16_t a = total(0), b = np > 1 ? total(1) : 0;
    bool humanWon = np == 1 || a <= b || !vsRival();
    if (vsRival()) {
        if (a < b) savegame::s.wins[savegame::s.rival]++;
        else if (a > b) savegame::s.losses[savegame::s.rival]++;
    }
    int16_t tp = toPar(0);
    int8_t &best = savegame::s.best[savegame::s.pack][savegame::s.course];
    if (tp < best) { best = (int8_t)fix::clamp(tp, -60, 120); newBest = true; }
    saveDue = true;
    notice = !humanWon ? "YOU LOSE"
                        : np == 1 ? (tp < 0 ? "UNDER PAR!" : tp == 0 ? "LEVEL PAR!" : "ROUND OVER")
                        : !vsRival() ? (a < b ? "P1 WINS!" : a > b ? "P2 WINS!" : "ALL SQUARE")
                        : a < b ? "YOU WIN!" : "ALL SQUARE";
    fx::banner(notice, humanWon ? fx::B_RAINBOW : fx::B_RED, 12, 255);
    if (humanWon) {
        pop::fountain(64, 70, 30);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        sfx(Sfx::LOSE);
    }
}

static void startCard() {
    scr = CARD;
    phaseT = 0;
    neon::setCycle(neon::SWEEP);
    // the honour goes to the better score on this hole
    int d = pl[1].card[holeI] - pl[0].card[holeI];
    if (np > 1 && d) honour = d < 0;
}

static void nextHole() {
    if (holeI + 1 >= holesInRound) { endRound(); return; }
    holeI++;
    startHole();
}

// ------------------------------------------------------------------ the shot

static void shoot(int16_t power, int16_t err) {
    Player &p = cur();
    p.fromX = curX(); p.fromY = curY();
    p.strokes++;
    shotX = p.fromX; shotY = p.fromY; shotDir = aim; shotRange = viewRange();
    if(greenPutt()) {
        golf::putt(p.ball,hole,power,savegame::s.level,seed^chgame.frameCount^(p.strokes*977u));
        shotOut.cx=hole.cupX; shotOut.cy=hole.cupY;
    } else {
        shotOut = golf::simulate(hole, p.fromX, p.fromY, club, aim, power, err, p.lie, wind);
        golf::launch(p.ball, club, aim, power, err, p.lie);
    }
    greenCam = false;
    int px, py;
    if (putting()) {
        sfx(Sfx::PUTT);
    } else {
        audio::sfx(Sfx::STRIKE, (uint8_t)(power > 900 ? 0 : power > 500 ? 2 : 5));
        if (power > 900 || hitstop) fx::shake(hitstop?9:6, hitstop?2:1);
        if (onScreen(cam, p.fromX, p.fromY, px, py)) {
            if (hitstop) pop::rainbow(px, py, 16);  // a PERFECT full swing
            else pop::burst(px, py, 8, 18, p.lie == course::SAND ? PEACH : WHITE);
        }
    }
    enterPhase(FLIGHT);
    swoop();
#if CHGAME_DEBUG
    if (links::fx & 1) scene.npath = 0;
#endif
    if(!aiTurn() && !greenPutt() && mstage==3) {
        notice=err==0?"PERFECT!":err>0?"SLICE":"HOOK"; eventWait=true;
    }
}

static void rollBall(Player &p) {
    golf::Ball &b = p.ball;
    int32_t sp = course::hyp(b.vx, b.vy);
    if (sp < 200) return;
    int32_t ax = -(b.vy >> 6) * 16384 / (sp >> 6 ? sp >> 6 : 1), ay = (b.vx >> 6) * 16384 / (sp >> 6 ? sp >> 6 : 1);
    int32_t ang = fix::clamp(sp / 5, 0, 6000);
    fix::roll(p.rot, ax, ay, ang);
    if ((b.ticks & 31) == 0) fix::orthonormalise(p.rot);
}

static void afterShot() {
    Player &p = cur();
    golf::Ball &b = p.ball;
    if (b.mode == golf::SPLASH || b.mode == golf::OUT) {
        notice=b.mode==golf::SPLASH?"WATER: +1 STROKE":"OUT: +1 STROKE";
        p.strokes++;
        int32_t x, y;
        golf::dropPoint(hole, golf::dmX(b), golf::dmY(b), p.fromX, p.fromY, x, y);
        golf::place(b, x, y);

    } else {
        notice=nullptr;
        // to whole decimetres, where the planner and the estimate start from
        golf::place(b, golf::dmX(b), golf::dmY(b));
    }
    p.lie = course::terrain(hole, golf::dmX(b), golf::dmY(b));
    if(!notice) notice=course::TERRAIN_NAME[p.lie];
    if (p.strokes >= hole.par + 5) {
        // a picked-up ball scores par + 5
        p.done = true;
        p.card[holeI] = (uint8_t)(hole.par + 5);
        fx::banner("PICKED UP", fx::B_RED, 64, 60);
        notice="PICKED UP: PAR +5";
    }
    enterPhase(LIE);
}

static void holed(int px, int py) {
    Player &p = cur();
    p.done = true;
    p.card[holeI] = p.strokes;
    int8_t d = (int8_t)(p.strokes - hole.par);
    const char *name = golf::scoreName(d, p.strokes);
    notice=name;
    sfx(Sfx::CUP);

    if (d < 0) {
        fx::banner(name, fx::B_RAINBOW, 60, 120);
        pop::rainbow(px, py);
        pop::fountain(64, 80, 24);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::BIRDIE);
        fx::shake((uint8_t)(10 - d * 8), (uint8_t)(1 - d));     // an eagle or an ace shakes harder and longer
        pal::flash(NIGHT, 0x95F, 6);
    } else {
        fx::banner(name, d == 0 ? fx::B_GOLD : fx::B_RED, 60, 110);
        if (d > 0) sfx(Sfx::BOGEY);
        else pop::burst(px, py, 12, 30, GOLD);
    }
    if (vsRival()) {
        barkMoment = turn == 1 ? (d < 0 ? rivals::GOOD : d > 0 ? rivals::MISS : 0xFF) : (d < 0 ? rivals::MISS : 0xFF);
        barkT = 0;
    }
    enterPhase(HOLED);
}

static void flightUpdate() {
    Player &p = cur();
    if (hitstop) { hitstop--; return; }
    uint8_t steps = chgame.pressed(A_BUTTON) && phaseT > 10 ? 3 : 1;     // held A also cancels the slow motion
    for (uint8_t s = 0; s < steps && golf::moving(p.ball); s++) {
        uint16_t ev = golf::step(p.ball, hole, wind);
        if(!greenPutt()) rollBall(p);
#if CHGAME_DEBUG
        // the tracer's record of the flight (links::fx 1): the latest PATH_N points
        if ((links::fx & 1) && p.ball.mode == golf::FLY && !(p.ball.ticks & 7)) {
            uint8_t n = scene.npath;
            if (n == links::PATH_N) {
                n--;
                for (uint8_t i = 0; i < n; i++) { scene.px[i] = scene.px[i + 1]; scene.py[i] = scene.py[i + 1]; scene.pz[i] = scene.pz[i + 1]; }
            }
            scene.px[n] = (int16_t)golf::dmX(p.ball); scene.py[n] = (int16_t)golf::dmY(p.ball); scene.pz[n] = (int16_t)(p.ball.z >> 16);
            scene.npath = (uint8_t)(n + 1);
        }
#endif
        int px = 64, py = 64;
        bool on = onScreen(cam, curX(), curY(), px, py);
        if (ev & golf::EV_TREE) {
            sfx(Sfx::TREE);
            if (on) pop::burst(px, py - 6, 10, 20, SURF_LT);
            fx::banner("TIMBER!", fx::B_GOLD, 40, 50);
            fx::shake(6, 1);
        }
        if (ev & golf::EV_SPLASH) {
            sfx(Sfx::SPLASH);
            if (on) pop::burst(px, py, 14, 30, AQUA);
            fx::banner("SPLASH!", fx::B_CYAN, 50, 70);
        } else if (ev & golf::EV_OUT) {
            sfx(Sfx::DENY);
            fx::banner("OUT OF PLAY", fx::B_RED, 50, 70);
        } else if (ev & golf::EV_SAND) {
            sfx(Sfx::SAND);
            if (on) pop::burst(px, py, 10, 16, PEACH);
        } else if (ev & golf::EV_BOUNCE) {
            if (p.ball.bounces < 4) audio::sfx(Sfx::BOUNCE, (uint8_t)(p.ball.bounces * 2));
            if ((ev & golf::EV_LAND) && on) pop::burst(px, py, 5, 10, SURF_LT);
        }
        if (ev & golf::EV_LIP) sfx(Sfx::BOUNCE);
        if (ev & golf::EV_HOLED) { holed(px, py); return; }
        if(ev & (golf::EV_TREE|golf::EV_LAND|golf::EV_LIP|golf::EV_SPLASH|golf::EV_OUT)) {
            notice=ev&golf::EV_SPLASH?"SPLASH!":ev&golf::EV_OUT?"OUT OF PLAY":ev&golf::EV_TREE?"TREE HIT":ev&golf::EV_LIP?"LIP OUT!":ev&golf::EV_SAND?"IN THE SAND":"TOUCHDOWN";
            eventWait=true; return;
        }
    }
    // the green cam: an approach coming down near the flag
    if (view3d && !greenCam && club != golf::PT && p.ball.mode == golf::FLY && p.ball.vz < 0 &&
        golf::cupDist(hole, shotOut.cx, shotOut.cy) < 450 &&
        course::hyp(golf::dmX(p.ball) - shotOut.cx, golf::dmY(p.ball) - shotOut.cy) < 650) {
        greenCam = true;
        swoop();
    }
    if (!golf::moving(p.ball) && phaseT > 8) afterShot();
}

// ------------------------------------------------------------------ play

static void aimKeys() {
    bool l = chgame.pressed(LEFT_BUTTON), r = chgame.pressed(RIGHT_BUTTON);
    if (l || r) {
        held = held < 250 ? held + 1 : held;
        uint16_t step = putting() ? (held < 12 ? 12 : held < 40 ? 40 : 160) : (held < 12 ? 30 : held < 40 ? 110 : 380);
        if (held == 1) step = putting() ? 20 : 40;
        aim = (uint16_t)(aim + (l ? step : -step));
        if(fix::iabs((int16_t)(aim-mapHeading))>7000) mapHeading=aim;
        estDirty = true;
    } else {
        held = 0;
    }
    if(greenPutt()) { aim=golf::autoAim(hole,curX(),curY(),club,cur().lie); return; }
    if(chgame.pressed(UP_BUTTON) || chgame.pressed(DOWN_BUTTON)) {
        int16_t want=(int16_t)(aimPower+(chgame.pressed(UP_BUTTON)?8:-8));
        aimPower=(int16_t)fix::clamp(want,20,1000);
        if(aimPower!=want) ringHot=8;
        estDirty=true;
    }
    if(chgame.justPressed(B_BUTTON)) {
        do { club=(uint8_t)((club+1)%golf::CLUBS); } while(!golf::clubAllowed(club,cur().lie));
        estDirty=true; sfx(Sfx::CURSOR);
    }
}

static void swingUpdate() {
    int16_t back = golf::METER_SPEED[savegame::s.level] * 5 / 4;
    if(chgame.justPressed(B_BUTTON)) { mstage=0; enterPhase(AIM); changeView(false); return; }
    if (mstage == 1) {
        scan += golf::SCAN_STEP[savegame::s.level];
        meter = golf::scanMeter(scan, greenPutt() ? 1000 : golf::POWER_MAX);
    }
    if(greenPutt()) {
        if(chgame.justPressed(A_BUTTON)) {
            int32_t d=toCup();
            mPower=meter; mErr=meter-golf::puttTarget(d); mstage=3;
            if(golf::puttChance(d,meter,savegame::s.level)==255) {
                mErr=0; sfx(Sfx::PERFECT);
            }
            shoot(meter,0);
        }
        return;
    }
    if (mstage == 1) {
        if (chgame.justPressed(A_BUTTON)) {
            mPower = meter;
            if (mPower < 12) return;
            meter = (int16_t)(meter - meter % back);     // the return meets the mark exactly
            mstage = 2;
            sfx(Sfx::METER);
        }
    } else if (mstage == 2) {
        meter = (int16_t)(meter - back);
        if (chgame.justPressed(A_BUTTON) || meter <= -golf::ERR_MAX) {
            if (meter < -golf::ERR_MAX) meter = -golf::ERR_MAX;
            mErr = meter;
            mstage = 3;
            if (fix::iabs(mErr) <= golf::PERFECT_WIN[savegame::s.level]) {
                mErr = 0;
                audio::sfx(Sfx::PERFECT, (uint8_t)(streak < 3 ? streak * 3 : 9));     // climbs with a streak
                streak++;
                if(!putting())fx::shake(7,1);
                if (!putting() && (mPower >= 950 || swings < 3)) {          // the big one; a newcomer's first too
                    hitstop = 4;
                    pal::flash(NIGHT, 0x3FC, 5);
                }
            } else {
                streak = 0;

            }
            swings++;
            shoot((int16_t)(mPower >> mShift), mErr);
        }
    }
}

static void playUpdate() {
    if(phaseT<60000) phaseT++;
    if (estDirty && (phase == AIM || phase == SWING || phase == AI_THINK || phase == AI_SWING)) estimate();
    if(fade) { fade--; return; }
    // the reticle glides to its target, out from the ball at the start of a turn
    scene.targetX += (aimX - scene.targetX) >> 2;
    scene.targetY += (aimY - scene.targetY) >> 2;
    scene.spread += (aimR - scene.spread) >> 2;
    if (ringHot) ringHot--;
    if (chgame.justPressed(SELECT_BUTTON)) { toggleView(); return; }
    if(eventWait) {
        if(chgame.justPressed(A_BUTTON)) { eventWait=false; notice=nullptr; }
        return;
    }
    if (chgame.justPressed(START_BUTTON) && phase != SWING && phase != FLIGHT) {
        scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return;
    }
    switch (phase) {
    case INTRO:
        if (phaseT > 210 || (phaseT > 15 && chgame.justPressed(A_BUTTON))) {
            startTurn();
        }
        break;
    case AIM:
        aimKeys();
        // a beat before A swings, so a press mashed through the flyover does not start the meter
        if (phaseT > 8 && chgame.justPressed(A_BUTTON)) { if(estDirty) estimate(); mstage = 1; meter = 0; mPower = 0; scan = 0; enterPhase(SWING); changeView(true); sfx(Sfx::METER); }
        break;
    case SWING:
        swingUpdate();
        break;
    case FLIGHT:
        flightUpdate();
        break;
    case LIE:
        if (phaseT > 20 && chgame.justPressed(A_BUTTON)) startTurn();
        break;
    case HOLED:
        if (barkMoment != 0xFF && barkT<250) barkT++;
        if (phaseT > 40 && chgame.justPressed(A_BUTTON)) {
            barkMoment = 0xFF;
            neon::setCycle(neon::SWEEP);
            startTurn();
        }
        break;
    case AI_THINK: {
        bool done = golf::planStep(planner);
        // the aim swings round to the plan as the rival makes up their mind
        if (done) {
            const golf::Plan &pl2 = planner.best;
            if (chgame.pressed(A_BUTTON)) phaseT += 2;     // hold A: fast forward the rival's turn
            if (club != pl2.club) { club = pl2.club; estDirty = true; }
            if(aim!=pl2.aim) { aim=pl2.aim; estDirty=true; }
            if (phaseT > 44 && chgame.justPressed(A_BUTTON)) {
                aim = pl2.aim;
                golf::scatter(pl2, skill(), seed ^ (cur().strokes * 977u) ^ (holeI * 131u), toCup(),
                              aiPower, aiErr);
                mstage = 1; meter = 0;
                enterPhase(AI_SWING);
            }
        } else {
            phaseT = 0;
        }
        break;
    }
    case AI_SWING: {
        int16_t sp = 32;                // the rival swings at one brisk pace
        if (mstage == 1) {
            meter = (int16_t)(meter + sp);
            if (meter >= aiPower << mShift) {
                meter = mPower = (int16_t)(aiPower << mShift);
                if(greenPutt()) { mstage=3; shoot(aiPower,0); }
                else { mstage = 2; sfx(Sfx::METER); }
            }
        } else if (mstage == 2) {
            meter = (int16_t)(meter - sp * 5 / 4);
            if (meter <= aiErr) { meter = aiErr; mErr = aiErr; mstage = 3; shoot(aiPower, aiErr); }
        }
        break;
    }
    }
}

// ------------------------------------------------------------------ drawing

static void fillScene() {
    scene.h = &hole;
    scene.nballs = np;
    for (uint8_t i = 0; i < np; i++) {
        links::Scene::B &b = scene.balls[i];
        b.x = pl[i].ball.x; b.y = pl[i].ball.y; b.z = pl[i].ball.z;
        b.rot = pl[i].rot;
        b.look.kind = i == 0 ? sphere::GOLF : sphere::PLAIN;
        b.look.colour = i == 0 ? WHITE : playerColour(1);
        b.look.accent = 0; b.look.number = 0;
        b.show = pl[i].ball.mode != golf::HOLED && !(pl[i].done && i != turn);
    }
    scene.active = turn;
    scene.ring = ringHot ? HOT : WHITE;
    scene.aim = (phase == AIM || phase == SWING || phase == AI_THINK || phase == AI_SWING) && !overviewHeld();
    scene.aimAngle = aim;
}

static void windArrow(int cx, int cy, uint32_t frame) {
    // the wind relative to the aim (aim = up the screen)
    uint16_t rel = (uint16_t)(hole.windDir - (view3d?aim:mapHeading));
    int32_t dx = -fix::sin16(rel), dy = -fix::cos16(rel);
    gfx_circle(cx, cy, 6, PLUM);
    if (hole.windMph == 0) { gfx_pixel(cx, cy, CHROME); return; }
    int x1 = cx + (int)((dx * 6) >> 14), y1 = cy + (int)((dy * 6) >> 14);
    int x0 = cx - (int)((dx * 5) >> 14), y0 = cy - (int)((dy * 5) >> 14);
    gfx_line(x0, y0, x1, y1, (frame >> 4) & 1 ? WHITE : AQUA);
    gfx_fillCircle(x1, y1, 1, AQUA);
}

static void centred(int y, const char *t, uint8_t col) { text35(64 - text35Width(t) / 2, y, t, col); }
SHARED void flushRight(int x, int y, const char *t, uint8_t col) { text35(x - text35Width(t), y, t, col); }

// The meter: Golf Sunday's stepped ramp (Johan Peitz) in this venue's
// colours. One asset along u (0 low .. 87 high) and across v (0 is the flat
// edge, with its drop shadow at -1). Putts lay it flat above the HUD; full
// swings stand it up at the right edge, u running up the screen. The tiers
// step at the swing's mark (0) and at full power (1000): the top tier is
// the overswing.
#if CHGAME_DEBUG
static uint8_t meterLook;           // X <n>: compare ramps in the simulator
static const uint8_t RAMPS[4][10] = {
    {NIGHT, VIOLET, SURF, GOLD, HOT,  INK, NIGHT, SURF_DK, ORANGE, PLUM},
    {NIGHT, VIOLET, AQUA, GOLD, HOT,  INK, NIGHT, VIOLET, ORANGE, PLUM},
    {HOT, PLUM, VIOLET, SURF, GOLD,   PLUM, NIGHT, NIGHT, SURF_DK, ORANGE},
    {NIGHT, PLUM, HOT, ORANGE, GOLD,  INK, NIGHT, PLUM, PLUM, ORANGE},
};
#define RAMP (RAMPS[meterLook])
#else
static const uint8_t RAMP[10] = {NIGHT, VIOLET, SURF, GOLD, HOT, INK, NIGHT, SURF_DK, ORANGE, PLUM};
#endif
static int rampTier(int u) { return u < 12 ? 3 : u < 48 ? 5 : u < 80 ? 7 : 9; }
static bool rampFlat;
static int rampSlide;               // both slide in from the right, as Golf Sunday's putting bar
__attribute__((noinline)) static void rampPixel(int u, int v, uint8_t c) {
    if (rampFlat) gfx_pixel(20 + rampSlide + u, 101 - v, c);
    else gfx_pixel(122 + rampSlide - v, 103 - u, c);
}
// meter units -> u (the swing's bar also holds the mark's 160 units below 0)
__attribute__((noinline)) static int rampU(int m) {
    return (int)fix::clamp(rampFlat ? 1 + m * 86 / 1000 : 1 + (m + 160) * 86 / 1260, 1, 86);
}

static void meterBar() {
    bool flat = rampFlat = greenPutt();
    // it slides in as the fade clears and out after the shot; a PERFECT gilds the frame
    int t = phase == FLIGHT ? phaseT : 30 - phaseT;
    rampSlide = t > 0 ? t * t * (flat ? 4 : 1) / 30 : 0;
    uint8_t rim = mstage == 3 && mErr == 0 ? GOLD : WHITE;
    for (int u = 0; u < 88; u++) {
        int h = rampTier(u), top = u < 87 && rampTier(u + 1) > h ? rampTier(u + 1) : h;
        rampPixel(u, -1, NIGHT);
        for (int v = 0; v <= top + 1; v++) {
            uint8_t c = rim;
            if (u && u < 87 && v && v <= h) {
                int s = u + v / 2 - 1, b = s / 18;      // the bands lean with v
                if (b > 4) b = 4;
                c = RAMP[b];
                if (b && s % 18 < 3 && ((u ^ v) & 1)) c = RAMP[b - 1];     // a checker seam
                if (v == h) c = RAMP[b + 5];                                // the frame's lip shades the top row
            }
            rampPixel(u, v, c);
        }
    }
    int32_t d = toCup();
    int target = flat ? golf::puttTarget(d) : aimPower << mShift;
    if (flat) {
        // the putt's window lights the frame above it
        int w = golf::puttWindow(d, savegame::s.level);
        for (int u = rampU(target - w); u <= rampU(target + w); u++) rampPixel(u, rampTier(u) + 1, GOLD);
    } else {
        int um = rampU(mPower);
        for (int v = 0; v <= 4; v++) rampPixel(rampU(0), v, rim);              // the mark
        if (mstage >= 2) for (int v = 0; v <= rampTier(um); v++) rampPixel(um, v, rim);
    }
    // the target: an arrow over the frame
    int ut = rampU(target), vt = rampTier(ut) + 3;
    for (int k = -2; k <= 2; k++) {
        rampPixel(ut + k, vt + 1, k == -2 || k == 2 ? ORANGE : GOLD);
        if (k * k < 2) rampPixel(ut + k, vt + 2, GOLD);
    }
    rampPixel(ut, vt, GOLD);
    // the scanner: the ball itself
    int ub = rampU(meter);
    sphere::Look look = {sphere::GOLF, WHITE, 0, 0};
    sphere::draw((rampSlide + (flat ? 20 + ub : 119)) * 16 + 8, (flat ? 98 : 103 - ub) * 16 + 8, 48, cur().rot, look, rim == GOLD ? GOLD : NIGHT);
}

static void hudTop() {
    gfx_fillRect(0, 0, 128, 11, NIGHT);
    gfx_hline(0, 11, 128, FX_A);
    char buf[16], *p = buf;
    *p++ = 'H'; p = fmtInt(p, hole.index + 1); *p++ = ' '; *p++ = 'P'; p = fmtInt(p, hole.par); *p = 0;
    text35(2, 3, buf, CHROME);
    // the player and their shot
    Player &pp = cur();
    const char *nm = playerName(turn);
    int x = 34;
    text35(x, 3, nm, playerColour(turn));
    x += text35Width(nm) + 4;
    int16_t tp = toPar(turn);
    *fmtPar(buf, tp, false) = 0;
    text35(x, 3, buf, parColour(tp));
    // distance to the pin
    int32_t d = toCup();
    p = buf;
    if (pp.lie == course::GREEN || d < 90) { p = fmtInt(p, (d * 328 + 500) / 1000); p = fmtStr(p, "FT"); }
    else { p = fmtInt(p, course::yards(d)); *p++ = 'Y'; *p = 0; }
    flushRight(126, 3, buf, GOLD);
}

static void hudBottom(uint32_t frame) {
    gfx_fillRect(0, 108, 128, 20, NIGHT);
    gfx_hline(0, 107, 128, VIOLET);
    Player &p = cur();
    text35x2(3, 111, golf::CLUB[club].name, WHITE);
    char buf[16], *q;
    // The stage remains explicit after the introductory swings, too.
    if (phase == SWING) text35(30, 110, mstage == 1 ? "POWER" : "STRIKE", GOLD);
    else text35(30, 110, course::TERRAIN_NAME[p.lie], p.lie == course::GREEN || p.lie <= course::FAIRWAY ? SURF_LT : PEACH);
    windArrow(117, 116, frame);
    q = buf; q = fmtInt(q, hole.windMph); *q = 0;
    flushRight(103, 110, buf, CHROME);
    text35(91, 116, "MPH", CHROME);
    if (phase == SWING || phase == AI_SWING || (phase == FLIGHT && phaseT < 30 && mstage == 3)) {
        meterBar();
        if (phase == SWING) text35(30, 118, mstage == 1 ? "A AT GOLD" : "A AT WHITE", WHITE);
    }
    else if (phase == AIM) {
        text35(30, 118, greenPutt()?"A PUTT":"A SHOT B CLUB", (frame >> 5) & 1 ? WHITE : CHROME);
    } else if (phase == AI_THINK || phase == FLIGHT) {
        // holding A fast-forwards whatever is not the player's to decide
        text35(30, 118, phase == FLIGHT ? "HOLD A: FAST" : "A WATCH SHOT", CHROME);
    }
}

static void playRender(uint32_t frame) {
    fillScene();
    links::draw(cam, scene, frame);
    pop::draw();

    if (phase == INTRO) {
        // the hole card
        char buf[24], *p = buf;
        p = fmtStr(p, "HOLE "); p = fmtInt(p, hole.index + 1); *p = 0;
        panel(14, 78, 100, 40, 3, NIGHT, VIOLET);
        hud::neonTitle(buf, 64, 84, 2);
        p = buf; p = fmtStr(p, "PAR "); p = fmtInt(p, hole.par); p = fmtStr(p, "  "); p = fmtInt(p, course::yards(hole.len));
        p = fmtStr(p, " YDS"); *p = 0;
        centred(99, buf, GOLD);
        p = buf; p = fmtStr(p, "WIND "); p = fmtInt(p, hole.windMph); p = fmtStr(p, " MPH"); *p = 0;
        centred(108, buf, CHROME);
        fx::drawBanner();
        return;
    }
    hudTop();
    hudBottom(frame);
    if (aiTurn() && (phase == AI_THINK || phase == AI_SWING)) card::portrait(savegame::s.rival, 2, 82, rivals::CALM);
    if (barkMoment != 0xFF && phase == HOLED && barkT > 30) {
        const char *b = card::bark(savegame::s.rival, barkMoment, (uint8_t)(holeI + pl[1].strokes));
        int w = text35Width(b);
        card::portrait(savegame::s.rival, 2, 80, barkMoment == rivals::GOOD ? rivals::HAPPY : rivals::CROSS);
        panel(28, 86, w + 8, 11, 2, WHITE, foe().colour);
        text35(32, 89, b, INK);
    }
    fx::drawBanner();
    fx::applyShake(12, 107, INK);
    // the persistent result: a card in the lower third, under the banner's pop
    if(notice && (eventWait || phase==LIE || phase==HOLED)) {
        panel(14,76,100,25,3,NIGHT,VIOLET);
        centred(80,notice,GOLD); centred(90,"A CONTINUE",(frame>>4)&1?WHITE:CHROME);
    }
    if(fade) {
        int cover=fade>12?24-fade:fade;
        static const uint8_t bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
        uint32_t keep[4]={};
        for(int i=0;i<16;i++) if(bayer[i]*12>=cover*16) keep[i>>2]|=0xF000Fu<<((i&3)*4);
        // INK is palette slot zero. Mask the existing framebuffer eight
        // pixels at a time; the transition allocates no second screen buffer.
        uint32_t *px=(uint32_t *)gfx_fb;
        for(int y=0;y<128;y++) for(int x=0;x<16;x++) *px++&=keep[y&3];
    }
}

// ------------------------------------------------------------------ scorecard

static void scoreCell(int x, int y, uint8_t strokes, uint8_t par) {
    if (!strokes) { gfx_pixel(x + 3, y + 2, PLUM); return; }
    char buf[4];
    *fmtInt(buf, strokes) = 0;
    int d = strokes - par;
    uint8_t col = d <= -2 ? GOLD : d == -1 ? AQUA : d == 0 ? WHITE : d == 1 ? PEACH : HOT;
    int w = text35Width(buf);
    if (d < 0) gfx_circle(x + 4, y + 2, 4, col);
    if (d >= 2) gfx_rect(x, y - 2, 9, 9, col);
    text35(x + 5 - w / 2, y, buf, col);
}

static void cardRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, INK);
    if (scr != OVER || !fx::bannerActive()) hud::neonTitle("SCORECARD", 64, 5, 2);     // the result's banner replaces it
    uint8_t nine = holeI >= 9 ? 9 : 0;
    uint8_t cols = holesInRound - nine < 9 ? (uint8_t)(holesInRound - nine) : 9;
    int y0 = 22;
    gfx_fillRect(27+(holeI-nine)*11,20,11,46,PLUM);
    gfx_fillRect(0, y0 - 2, 128, 9, PLUM);
    text35(2, y0, "HOLE", WHITE);
    text35(2, y0 + 11, "PAR", CHROME);
    for (uint8_t p = 0; p < np; p++) text35(2, y0 + 22 + p * 12, shortName(p), playerColour(p));
    for (uint8_t i = 0; i < cols; i++) {
        int x = 28 + i * 11;
        uint8_t hi = (uint8_t)(firstHole + nine + i);
        char buf[4];
        *fmtInt(buf, hi + 1) = 0;
        text35(x + 5 - text35Width(buf) / 2, y0, buf, nine + i == holeI ? GOLD : WHITE);
        uint8_t par = (uint8_t)course::totalPar(hi, 1);
        *fmtInt(buf, par) = 0;
        text35(x + 3, y0 + 11, buf, CHROME);
        for (uint8_t p = 0; p < np; p++) scoreCell(x, y0 + 22 + p * 12, pl[p].card[nine + i], par);
    }
    // totals against par
    for (uint8_t p = 0; p < np; p++) {
        char buf[12];
        int y = 78 + p * 10;
        text35(8, y, shortName(p), playerColour(p));
        *fmtInt(buf, total(p)) = 0;
        text35(60, y, buf, WHITE);
        int16_t tp = toPar(p);
        *fmtPar(buf, tp, true) = 0;
        text35(84, y, buf, parColour(tp));
    }
    if(scr==CARD) centred(101,golf::scoreName((int8_t)(pl[0].card[holeI]-hole.par),pl[0].card[holeI]),GOLD);
    if (scr == CARD && phaseT > 30) {
        const char *t = holeI + 1 >= holesInRound ? "A FINISH" : "A NEXT HOLE";
        centred(116, t, (frame >> 4) & 1 ? WHITE : CHROME);
    }
}

// ------------------------------------------------------------------ title, menu, versus

static const char *const COURSES[3] = {"FRONT 9", "BACK 9", "18 HOLES"};
static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

static void titleRender(uint32_t frame) {
if(lastPainted!=TITLE) { neon::begin(neon::GRASS); if(!card::title()) return; }
    gfx_fillRect(0,112,128,16,NIGHT);
    centred(118,"PRESS A",(frame>>4)&1?WHITE:CHROME);
}

// UP and DOWN through a list of n lines.
static void moveCursor(uint8_t n) {
    int d=chgame.repeat(DOWN_BUTTON)-chgame.repeat(UP_BUTTON);
    if(d) { cursor=(uint8_t)((cursor+n+d)%n); sfx(Sfx::CURSOR); }
}

static void menuUpdate() {
Settings &s=savegame::s;
    moveCursor(6);
    int d=chgame.repeat(RIGHT_BUTTON)?1:chgame.repeat(LEFT_BUTTON)?-1:0;
    if(d) {
        sfx(Sfx::CURSOR);
        switch(cursor) {
        case 0: s.pack=(s.pack+card::count()+d)%card::count(); card::select(s.pack); break;
        case 1: s.course=(s.course+3+d)%3; break;
        case 2: s.rival=(s.rival+8+d)%8; break;
        case 3: s.level=(s.level+3+d)%3; break;
        case 4: s.sound^=1; audio::setOn(s.sound); break;
        }
    }
    if(chgame.justPressed(A_BUTTON)) {
        sfx(cursor==5?Sfx::SELECT:Sfx::CURSOR);
        if(cursor==5) { saveDue=true; newRound(); }
        cursor=5;
    }
    if(chgame.justPressed(B_BUTTON)) { scr=TITLE; sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    // Over the menu the title's own lettering: the top of its picture, painted
    // once, all but the letters' five colours turned to NIGHT.
    if(lastPainted!=MENU) {
        static const uint8_t LETTERS[16]={INK,WHITE,NIGHT,NIGHT,NIGHT,NIGHT,NIGHT,NIGHT,NIGHT,NIGHT,VIOLET,NIGHT,NIGHT,AQUA,FX_A,NIGHT};
        neon::begin(neon::GRASS);           // back from a round: its course's colours
        if(!card::title(5)) return;
        remapRect(0,0,128,39,LETTERS);
    }
    gfx_fillRect(0,39,128,89,NIGHT);
    Settings &s=savegame::s;
    const char *rv=s.rival<6?card::opponent(s.rival).name:s.rival==6?"2 PLAYERS":"SOLO";
    const char *val[6]={card::courseName(),COURSES[s.course],rv,LEVELS[s.level],s.sound?"ON":"OFF","TEE OFF"};
    static const char *const label[6]={"","ROUND","RIVAL","LEVEL","SOUND",""};
    for(uint8_t i=0;i<6;i++) {
        int y=43+i*11; bool on=i==cursor;
        if(on) fillRound(3,y-3,122,12,2,PLUM);
        text35(8,y,label[i],CHROME);
        if(i==0 || i==5) centred(y,val[i],on?GOLD:AQUA);
        else flushRight(119,y,val[i],on?WHITE:AQUA);
    }
    // the records: the best round here, and the score against this rival
    char buf[24],*p=buf;
    if(s.best[s.pack][s.course]<127) { p=fmtStr(p,"BEST "); p=fmtPar(p,s.best[s.pack][s.course],false); }
    if(s.rival<6) {
        if(p>buf) p=fmtStr(p,"   ");
        p=fmtStr(p,"WON "); p=fmtInt(p,s.wins[s.rival]); p=fmtStr(p," LOST "); p=fmtInt(p,s.losses[s.rival]);
        centred(119,card::bark(s.rival,rivals::HELLO,(uint8_t)(frame>>8)),CHROME);
    }
    *p=0;
    centred(110,buf,GOLD);
}

static void versusUpdate() {
    if (phaseT > 20 && chgame.justPressed(A_BUTTON)) { scr = PLAY; phaseT = 0; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::STRIKE);
}

static void versusRender(uint32_t frame) {
    if(lastPainted!=VERSUS && !card::postcard()) return;
    gfx_fillRect(0,104,128,24,NIGHT);
    if(vsRival()) {
        card::portrait(savegame::s.rival,4,104,rivals::CALM);
        text35(36,106,foe().name,AQUA);
    } else text35(36,106,solo()?"SOLO":"2 PLAYERS",AQUA);
    text35(36,116,"A TEE OFF",(frame>>4)&1?WHITE:CHROME);
}

// ------------------------------------------------------------------ pause & over

static void toMenu() { scr = MENU; cursor = 0; neon::setCycle(neon::SWEEP); }

static void pauseUpdate() {
    moveCursor(3);
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        switch (cursor) {
        case 0: scr = PLAY; break;
        case 1: toggleView(); scr = PLAY; break;
        case 2: toMenu(); break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(24, 40, 80, 46, 3, NIGHT, VIOLET);
    static const char *const ITEMS[3] = {"RESUME", "VIEW", "QUIT"};
    for (uint8_t i = 0; i < 3; i++) {
        int y = 48 + i * 12;
        if (cursor == i) fillRound(28, y - 2, 72, 9, 2, PLUM);
        centred(y, ITEMS[i], cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    if (phaseT <= 40) return;
    if (chgame.justPressed(A_BUTTON)) { sfx(Sfx::SELECT); newRound(); }
    else if (chgame.justPressed(B_BUTTON)) toMenu();
}

static void overRender(uint32_t frame) {
    cardRender(frame);
    if(notice) centred(67,newBest && (frame>>5&1) ? "NEW BEST!" : notice,GOLD);
    pop::draw();
    if (vsRival()) {
        int16_t a = total(0), b = total(1);
        card::portrait(savegame::s.rival, 4, 98, b < a ? rivals::HAPPY : a == b ? rivals::CALM : rivals::CROSS);
        const char *bk = card::bark(savegame::s.rival, b < a ? rivals::WIN : rivals::LOSE, (uint8_t)a);
        text35(32, 104, bk, foe().colour);
    }
    if (phaseT > 40) text35(65, 116, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

// The title, with the saved venue. A pack without it falls back to the first.
static void openCard() {
    if(card::begin()) {
        if(savegame::s.pack>=card::count()) savegame::s.pack=0;
        card::select(savegame::s.pack);
    }
    scr=TITLE; lastPainted=255;
}

void begin() {
    savegame::load();
    audio::begin(SOUNDS,(uint8_t)Sfx::COUNT,savegame::s.sound);
    neon::begin(neon::GRASS);
    openCard();
}

void update() {
    if(!card::ready()) {
        if(chgame.justPressed(A_BUTTON)) openCard();
        return;
    }
    neon::tick();
    fx::update();
    pop::update();
    if(scr>=OVER && phaseT<60000) phaseT++;          // OVER, VERSUS, CARD: how long they have been up
    switch (scr) {
    case TITLE:
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 5; sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    case VERSUS: versusUpdate(); break;
    case CARD:
        if (phaseT > 30 && chgame.justPressed(A_BUTTON)) { sfx(Sfx::SELECT); nextHole(); }
        break;
    }
}

void render(uint32_t frame) {
    if(!card::ready()) {
        gfx_clear(NIGHT); centred(30,"GOLF",GOLD);
        centred(54,card::error()==1?"INSERT CARD":"CHECK GOLF.DAT",WHITE);
        centred(72,"GOLF.DAT REQUIRED",CHROME); centred(102,"A RETRY",AQUA);
        lastPainted=255; return;
    }
    if (saveDue) { saveDue = false; savegame::store(); }
    switch (scr) {
    case TITLE: titleRender(frame); break;
    case MENU: menuRender(frame); break;
    case PLAY: playRender(frame); break;
    case PAUSE: pauseRender(frame); break;
    case OVER: overRender(frame); break;
    case VERSUS: versusRender(frame); break;
    case CARD: cardRender(frame); break;
    }
    lastPainted=scr;
}

#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[72], *p = buf;
    switch (cmd) {
    case 'U':
        p=fmtStr(p,"UI "); p=fmtInt(p,view3d); *p++=' ';
        p=fmtInt(p,fade); *p++=' '; p=fmtInt(p,meter); *p++=' ';
        p=fmtInt(p,golf::puttTarget(golf::cupDist(hole,curX(),curY()))); *p++=' ';
        p=fmtInt(p,eventWait); fmtStr(p,"\n"); dbg::print(buf); return true;
    case 'I': {
        int d=fix::clamp(dbg::parseNum(args,10),2,150);
        golf::place(cur().ball,hole.cupX,hole.cupY-d);
        startTurn(); return true;
    }
    case 'D':
        p=fmtStr(p,"SD "); p=fmtInt(p,card::ready()); *p++=' ';
        p=fmtInt(p,card::error()); *p++=' '; p=fmtInt(p,card::count()); *p++=' ';
        p=fmtInt(p,course::selected); fmtStr(p,"\n"); dbg::print(buf); return true;
    case 'X': meterLook=(uint8_t)(dbg::parseNum(args,10)&3); return true;
    case 'E': links::fx=(uint8_t)dbg::parseNum(args,10); return true;
    case 'W': // reproducible water/flight art checks, without changing the SD record
        hole.windMph=(uint8_t)fix::clamp(dbg::parseNum(args,10),0,14);
        wind=golf::wind(hole);estDirty=true;return true;
#ifdef CHSIM
    case 'Z': sim_cardEject(*args=='1'); return true;
#endif
    case 'H':       // state: screen phase turn hole strokes0 strokes1 moving total0 total1
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, turn); *p++ = ' ';
        p = fmtInt(p, holeI); *p++ = ' ';
        p = fmtInt(p, pl[0].strokes); *p++ = ' ';
        p = fmtInt(p, pl[1].strokes); *p++ = ' ';
        p = fmtInt(p, golf::moving(cur().ball)); *p++ = ' ';
        p = fmtInt(p, total(0)); *p++ = ' ';
        p = fmtInt(p, total(1)); *p++ = ' ';
        p = fmtInt(p, aiTurn()); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P<rival digit, H hotseat, S solo>[hole] a round, V view, K card
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') {scr = TITLE; lastPainted=255;}
        else if(args[0]=='G') { const char *q=args+1; uint8_t id=(uint8_t)dbg::parseNum(q,10); if(id<card::count()) {savegame::s.pack=id; card::select(id);} }
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            uint8_t r = args[1] == 'S' ? rivals::COUNT + 1 : args[1] == 'H' ? rivals::COUNT
                       : (args[1] >= '0' && args[1] <= '5' ? (uint8_t)(args[1] - '0') : rivals::BIRDIE);
            savegame::s.rival = r;
            seed = 12345;
            newRound();
            if (args[2] >= '0' && args[2] <= '9') {
                const char *q = args + 2;
                uint8_t h = (uint8_t)dbg::parseNum(q, 10);
                savegame::s.course = h >= 9 ? 2 : savegame::s.course;
                newRound();
                holeI = (uint8_t)(h < 18 ? h : 0);
                if (holesInRound == 9 && holeI >= 9) holeI = 0;
                startHole();
            }
            scr = vsRival() ? VERSUS : PLAY;
            phaseT = 0;
        } else if (args[0] == 'V') { view3d = !view3d; swoop(); }
        else if (args[0] == 'K') startCard();
        return true;
    case 'C': if(!card::ready()) return true; // the computer plays the human's shot (tests and scripts)
        if (scr == PLAY && phase == INTRO) startTurn();
        if (scr == PLAY && phase == AIM && !aiTurn()) {
            golf::Plan pn = golf::plan(hole, curX(), curY(), cur().lie, (uint8_t)(args[0] ? dbg::parseNum(args, 10) : 230), 90);
            club = pn.club; aim = pn.aim;
            int16_t pw = pn.power, er = 0;
            if (args[0]) golf::scatter(pn, (uint8_t)dbg::parseNum(args, 10), seed + chgame.frameCount, golf::cupDist(hole, curX(), curY()), pw, er);
            shoot(pw, er);
        }
        return true;
    case 'A': {     // aim (65536 per turn), club, power, error: shoot exactly that
        if (scr != PLAY || phase != AIM) return true;
        aim = (uint16_t)dbg::parseNum(args, 10);
        club = (uint8_t)fix::clamp(dbg::parseNum(args, 10), 0, golf::CLUBS - 1);
        int16_t pw = (int16_t)dbg::parseNum(args, 10), er = (int16_t)dbg::parseNum(args, 10);
        estDirty = true;
        if (pw) shoot(pw, er);
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
