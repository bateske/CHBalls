// BLDodge's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Dodge.h"
#include "Court.h"
#include "Bodies.h"
#include "Portraits.h"
#include "Noises.h"
#include "Save.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/Pop.h"
#include "src/kit/RivalArt.h"
#include "Logo.h"

namespace screens {

using dodge::Game;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };

static Scr scr = TITLE;
static Game g;
static view::Cam cam;
static int32_t focX = dodge::MID;
static court::Show show;
static uint16_t phaseT;
static uint8_t cursor;
static uint8_t hitstop;
static uint8_t orbitT, orbitCool;   // real-time cinematic age and retrigger guard
static int16_t orbitX, orbitY;
static int8_t orbitDir;
static uint8_t slowTick;
static bool slow;
static uint8_t latchA, latchB;
static bool autopilot;              // team 0 plays itself (debug C, the demo)
static uint32_t seed = 12345;
static uint8_t learned;             // what the player has done (prompts stop): 1 thrown, 2 caught, 4 run, 8 special
static uint8_t wasReady;            // the selected player was in its power window last tick
static uint8_t streak;              // your hits in a row (the hit sound climbs)
static const char *callout;         // a line of small text across the court, for a while
static uint8_t calloutT;

// The impact flash: a ring of debris blown out from a hit.
struct Ring { int16_t x, y, z; uint8_t t, col; };
static Ring rings[3];

static uint8_t rival() { return savegame::s.rival; }
static uint8_t teamColour(uint8_t t) {
    uint8_t rc = rivals::ROSTER[rival()].colour;
    if (t) return rc;
    return rc == AQUA ? HOT : AQUA;
}
static const char *teamName(uint8_t t) { return t ? rivals::ROSTER[rival()].name : "YOU"; }

static void sfx(Snd s) { audio::sfx((uint8_t)s); }
static void centred(int y, const char *t, uint8_t c) { text35(64 - text35Width(t) / 2, y, t, c); }

// ------------------------------------------------------------------ setup

static void buildLooks() {
    static const uint8_t HAIR0[6] = {NIGHT, ORANGE, INK, ORANGE, NIGHT, INK};
    static const uint8_t HAIR1[6] = {INK, NIGHT, PLUM, NIGHT, INK, PLUM};
    static const uint8_t LEADER_HAIR[6] = {VIOLET, HOT, GOLD, VIOLET, CHROME, NIGHT};
    for (uint8_t i = 0; i < dodge::N; i++) {
        uint8_t *r = show.remap[i];
        for (uint8_t k = 0; k < 16; k++) r[k] = k;
        uint8_t t = i / 6, c = teamColour(t);
        r[HOT] = c;
        r[PLUM] = neon::ramp(c).dk;
        uint8_t hair = t ? (i == dodge::LEADER ? LEADER_HAIR[rival()] : HAIR1[i % 6]) : HAIR0[i % 6];
        r[NIGHT] = hair;
        r[VIOLET] = t ? PLUM : NIGHT;
        if (c == VIOLET) r[VIOLET] = NIGHT;
        // the shading steps (tools/art/bodies.py): jersey light, hair light, shorts dark
        r[SURF_LT] = neon::ramp(c).lt;
        r[SURF] = hair == INK ? NIGHT : neon::ramp(hair).lt;
        r[SURF_DK] = neon::ramp(r[VIOLET]).dk;
        show.flash[i] = 0;
    }
    show.leaderMark = rivals::ROSTER[rival()].accent;
}

static void newMatch() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    const rivals::Rival &r = rivals::ROSTER[rival()];
    uint8_t lv = savegame::s.level;
    dodge::Config c = {rival(), rivals::skill(rival(), rivals::GYM, lv), r.power, r.nerve, (uint8_t)(120 + lv * 25), lv};
    dodge::newMatch(g, c, seed);
    g.cpu[0] = autopilot;
    buildLooks();
    fx::clear();
    pop::clear();
    neon::begin(neon::ARENA);
    neon::setCycle(neon::SWEEP);
    focX = dodge::MID;
    hitstop = orbitT = orbitCool = slowTick = calloutT = streak = 0;
    slow = false;
    latchA = latchB = 0;
    for (uint8_t i = 0; i < 3; i++) rings[i].t = 255;
    scr = VERSUS;
    phaseT = 0;
}

// ------------------------------------------------------------------ the show

// The bullet time round (x, y), swinging first behind a player facing dir.
static void orbit(int x, int y, int8_t dir, bool last = false) {
    // the last knock-out always gets its replay, but a turn under way carries on through it
    if (orbitT > court::ORBIT_T - court::ORBIT_SLOW || (!last && orbitCool)) return;
    orbitT = court::ORBIT_T; orbitCool = 255;
    orbitX = (int16_t)x; orbitY = (int16_t)y; orbitDir = dir;
}

static void ring(int x, int y, int z, uint8_t col) {
    uint8_t k = 0;
    for (uint8_t i = 1; i < 3; i++) if (rings[i].t > rings[k].t) k = i;
    rings[k] = {(int16_t)x, (int16_t)y, (int16_t)z, 0, col};
}

static const char *const SPECIAL[dodge::SHOTS] = {
    nullptr, nullptr, nullptr, nullptr, "BLAST!", "METEOR!", "WAVE!", "ZIGZAG!", "BURST!", "UPPERCUT!",
};

static void showEvents() {
    for (uint8_t i = 0; i < g.nev; i++) {
        const dodge::Event &e = g.ev[i];
        int x = 64, y = 64;
        court::screenOf(cam, e.x, e.y, e.z, x, y);
        bool mine = e.p < 6;
        int ty = y < 58 ? 18 : y - 40;          // floating words stay under the HUD
        switch (e.type) {
        case dodge::E_THROW:
            if (e.p == g.sel) learned |= 1;
            if (e.v >= dodge::S_BLAST) {
                // a special: its name, a flash and a ring of light
                fx::floatText(SPECIAL[e.v], x - 14, ty + 8, mine ? AQUA : GOLD);
                if (mine && e.p == g.sel) learned |= 8;
                sfx(Snd::POWER);
                ring(e.x, e.y, e.z, FX_A);
                pal::flash(NIGHT, 0x625, 3);
                hitstop = 3;
            } else sfx(Snd::THROW);
            break;
        case dodge::E_PASS:
            sfx(Snd::PASS);
            break;
        case dodge::E_HIT: {
            // the payoff: freeze, shake and flash by the damage; flying bodies hardest
            bool fly = e.f & 1, ko = e.f & 2, last = e.f & 8;
            hitstop = (uint8_t)(last ? 18 : ko ? 12 : fly ? 8 : 4);
            fx::shake(last ? 26 : fly ? 16 : 8, last ? 5 : fly ? 4 : 2);
            pal::flash(NIGHT, fly ? 0xF37 : 0x95F, fly ? 6 : 3);
            ring(e.x, e.y, e.z, ko || (e.f & 4) ? FX_A : fly ? HOT : WHITE);
            pop::burst(x, y - 6, fly ? 14 : 6, fly ? 40 : 22, ko ? pop::RAINBOW : WHITE);
            char t[6], *p = t;
            *p++ = '-';
            fmtInt(p, e.v);
            fx::floatText(t, x - 6, ty + 8, mine ? HOT : GOLD);
            if (ko) fx::floatText("K.O.!", x - 9, ty, mine ? HOT : GOLD);
            show.flash[e.p] = 12;
            if (mine) streak = 0;
            else if (streak < 5) streak++;
            audio::sfx((uint8_t)(fly ? Snd::SMASH : Snd::HIT), (uint8_t)(mine ? 0 : streak * 2));
            if (last) orbit(e.x, e.y, g.a[g.b.from].face, true);     // behind the thrower
            break;
        }
        case dodge::E_CATCH: {
            // the ball turns round: the game's skill moment
            bool big = e.v >= dodge::S_BLAST;
            fx::banner(big ? "NICE CATCH!" : "CATCH!", mine ? (big ? fx::B_RAINBOW : fx::B_GOLD) : fx::B_RED, 26, big ? 55 : 35);
            ring(e.x, e.y, e.z, mine ? FX_A : GOLD);
            if (mine && big) orbit(e.x, e.y, g.a[e.p].face);     // behind the catcher
            hitstop = 4;
            fx::shake(6, 2);
            sfx(Snd::CATCH);
            if (e.p == g.sel) learned |= 2;
            break;
        }
        case dodge::E_THUD:
            pop::burst(x, y, e.v ? 6 : 4, 18, CHROME);
            if (e.v) fx::shake(6, 2);
            sfx(Snd::THUD);
            break;
        case dodge::E_BOUNCE:
            if (e.v > 3) audio::sfx((uint8_t)Snd::BOUNCE, (uint8_t)(e.v > 12 ? 0 : 12 - e.v));
            break;
        case dodge::E_WALL:
            sfx(Snd::WALL);
            break;
        case dodge::E_RECV:
        case dodge::E_PICK:
            sfx(Snd::PICK);
            break;
        case dodge::E_GO:
            fx::banner("GO!", fx::B_RAINBOW, 30, 30);
            sfx(Snd::WHISTLE);
            break;
        case dodge::E_END:
            sfx(Snd::KO);
            break;
        default:
            break;
        }
    }
}

static void endMatch() {
    scr = OVER;
    phaseT = 0;
    bool won = !g.winner;
    if (won) savegame::s.wins[rival()]++;
    else savegame::s.losses[rival()]++;
    savegame::store();
    if (won) {
        fx::banner("YOU WIN!", fx::B_RAINBOW, 30, 255);
        pop::fountain(64, 70, 30);
        neon::setCycle(neon::STROBE);
        sfx(Snd::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner("YOU LOSE", fx::B_RED, 30, 255);
        sfx(Snd::LOSE);
    }
}

// ------------------------------------------------------------------ play

static void updateCam() {
    // the camera slides along the court after the ball, as the original's did
    int32_t tx = (g.b.x >> 4) + g.b.vx / 2;     // a little ahead of a ball in flight
    focX += (tx - focX) / 8;
    court::actionCam(cam, focX, dodge::H / 2 - 150, orbitT ? court::ORBIT_T - orbitT : 0, orbitDir, orbitX, orbitY);
}

// Blasted clean off the screen: back in from the other side before landing
// (the NES's sprite wrap, remembered).
static void aroundTheWorld() {
    if (orbitT) return;
    for (uint8_t i = 0; i < dodge::N; i++) {
        const dodge::Actor &m = g.a[i];
        int32_t sx, sy, d;
        if (m.act != dodge::FLY || fix::iabs(m.vx) < 60 * 16 || !cam.project(fix::V3{dodge::ax(m), dodge::ay(m), dodge::az(m)}, sx, sy, d))
            continue;
        int x = (int)(sx >> 4);
        if (x > 136 || x < -8) {
            int32_t span = 144 * 16 * 1000 / cam.size16(1000, d);      // mm across the screen at its depth
            dodge::shift(g, i, x > 136 ? -span : span);
            callout = "AROUND THE WORLD!";
            calloutT = 70;
        }
    }
}

static void playUpdate() {
    phaseT++;
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Snd::SELECT); return; }
    if (orbitT) --orbitT;
    if (orbitCool) --orbitCool;
    latchA |= chgame.justPressed(A_BUTTON);
    latchB |= chgame.justPressed(B_BUTTON);
    for (uint8_t i = 0; i < dodge::N; i++) if (show.flash[i]) show.flash[i]--;
    if (calloutT) calloutT--;
    if (hitstop) { hitstop--; return; }
    // quarter speed through the slow turn; the whip back is at full speed
    bool want = orbitT > court::ORBIT_T - court::ORBIT_SLOW;
    if (want != slow) {
        slow = want;
        neon::setCycle(slow ? neon::STROBE : neon::SWEEP);
    }
    if (slow && (++slowTick & 3) != 0) return;
    for (uint8_t i = 0; i < 3; ++i) if (rings[i].t < 255) ++rings[i].t;
    dodge::Pad pad;
    pad.dx = (int8_t)((chgame.pressed(RIGHT_BUTTON) ? 1 : 0) - (chgame.pressed(LEFT_BUTTON) ? 1 : 0));
    pad.dy = (int8_t)((chgame.pressed(UP_BUTTON) ? 1 : 0) - (chgame.pressed(DOWN_BUTTON) ? 1 : 0));
    pad.a = chgame.pressed(A_BUTTON);
    pad.b = chgame.pressed(B_BUTTON);
    pad.aDown = latchA;
    pad.bDown = latchB;
    latchA = latchB = 0;
    uint8_t before = g.phase;
    dodge::tick(g, pad);
    showEvents();
    aroundTheWorld();
    // the ball rolls as it travels (the kit's rolling sphere)
    const dodge::Ball &B = g.b;
    int32_t sp = fix::hypot(B.vx, B.vy);
    // (angle = distance / radius, Q14; the kit's roll wants it under ~0.5)
    if (sp > 16) fix::roll(show.spin, (-B.vy * 16384) / sp, (B.vx * 16384) / sp, fix::clamp(sp * 1024 / dodge::BR, 0, 7000));
    if ((g.t & 31) == 0) fix::orthonormalise(show.spin);
    // a special in flight leaves a trail; a body skidding along the floor raises dust
    int x, y;
    for (uint8_t i = 0; i < dodge::N; i++) {
        const dodge::Actor &m = g.a[i];
        if (m.act == dodge::DOWN && fix::iabs(m.vx) > 10 * 16 && !(g.t & 3) &&
            court::feet(cam, m, 0, x, y))
            pop::spawn(x, y, -m.vx >> 6, -24, 10, CHROME, 3, 4);
    }
    if (B.state == dodge::FLIGHT && B.shot >= dodge::S_BLAST && court::screenOf(cam, B.x >> 4, B.y >> 4, (B.z >> 4) + dodge::BR, x, y))
        pop::trail(x, y, B.shot == dodge::S_METEOR ? ORANGE : pop::RAINBOW);
    uint8_t ready = autopilot ? 0 : dodge::powerShot(g, g.sel);
    if (ready && !wasReady) sfx(Snd::READY);
    if (g.a[g.sel].act == dodge::RUN) learned |= 4;
    wasReady = ready;
    if (before == dodge::READY && g.t == 1) fx::banner("DODGEBALL!", fx::B_CYAN, 60, 60);
    if (g.phase == dodge::OVER) endMatch();
}

// ------------------------------------------------------------------ drawing

// A rival's 40 x 40 face (tools/art/portraits.py): the CALM base, and for
// HAPPY or CROSS up to two patches over it (each: x, y, then sprite4 data).
static void bigPortrait(uint8_t id, int x, int y, uint8_t face, const uint8_t *remap = nullptr) {
    sprite4(portraits::BASE[id], x, y, remap);
    for (uint8_t k = 0; face && k < 2; k++) {
        const uint8_t *p = portraits::PATCH[id][(face - 1) * 2 + k];
        if (p) sprite4(p + 2, x + p[0], y + p[1], remap);
    }
}

static void hud(uint32_t frame) {
#if BLDG_HUD_BAR
    gfx_fillRect(0, 0, 128, 12, INK);
#endif
    for (uint8_t t = 0; t < 2; t++) {
        const char *nm = teamName(t);
        int w = text35Width(nm);
        text35(t ? 126 - w : 2, 1, nm, teamColour(t));
        // a bar per inner player: its hit points, blinking when nearly out
        for (uint8_t k = 0; k < 3; k++) {
            uint8_t i = (uint8_t)(t * 6 + k);
            const dodge::Actor &m = g.a[i];
            int bx = t ? 92 - k * 14 : 16 + k * 14, mx = dodge::maxHp(g, i);
            int fill = m.hp * 12 / mx;
            gfx_fillRect(bx, 3, 12, 4, NIGHT);
            uint8_t c = m.hp * 4 < mx ? ((frame >> 2) & 1 ? HOT : WHITE) : teamColour(t);
            if (fill) gfx_fillRect(t ? bx + 12 - fill : bx, 3, fill, 4, show.flash[i] && (frame & 2) ? WHITE : c);
            if (!m.hp) { gfx_pixel(bx + 5, 4, PLUM); gfx_pixel(bx + 6, 5, PLUM); }
            if (!t && i == g.sel && !autopilot) gfx_hline(bx, 8, 12, WHITE);
        }
    }
}

static void playRender(uint32_t frame) {
    show.sel = autopilot ? -1 : (int8_t)g.sel;
    show.aimAt = -1;
    bool holds = g.b.state == dodge::HELD && g.b.holder == (int8_t)g.sel;
    if (!autopilot && holds) {
        int8_t dy = (int8_t)((chgame.pressed(UP_BUTTON) ? 1 : 0) - (chgame.pressed(DOWN_BUTTON) ? 1 : 0));
        show.aimAt = dodge::aimTarget(g, g.sel, dy);
    }
    court::draw(cam, g, show, frame);
    for (uint8_t i = 0; i < 3; i++) {
        const Ring &r = rings[i];
        if (r.t >= 26) continue;
        // world-space debris stays put as the camera travels round it
        for (int k = 0; k < 10; ++k) {
            int a = k * 6553, age = r.t;
            int x, y, z = r.z + age * 60 - age * age * 2;
            if (!court::screenOf(cam, r.x + fix::cos16((uint16_t)a) * age * 24 / 16384,
                                 r.y + fix::sin16((uint16_t)a) * age * 24 / 16384, z, x, y)) continue;
            uint8_t col = age < 2 ? WHITE : r.col == FX_A ? (uint8_t)(HOT + (k + age / 4) % 5) : r.col;
            gfx_fillCircle(x, y, age < 10 ? 2 : 1, col);
        }
    }
    pop::draw();
    fx::drawFloats();
    hud(frame);
    // first-time prompts over your player's head, until you have done the thing
    const dodge::Actor &m = g.a[g.sel];
    int sx, sy;
    if (!autopilot && g.phase == dodge::PLAY && g.t > 30 && m.act < dodge::FLY &&
        court::feet(cam, m, dodge::az(m), sx, sy)) {
        const char *tip = nullptr;
        uint8_t tc = WHITE;
        int32_t tta = dodge::threat(g, g.sel);
        if (tta >= 0 && tta < 36) {
            if (!dodge::facing(g, g.sel)) { tip = "TURN!"; tc = HOT; }
            else if (!(learned & 2)) { tip = "B CATCH"; tc = GOLD; }
        } else if (holds) {
            if (dodge::powerShot(g, g.sel)) { tip = "B NOW!"; tc = GOLD; }
            else if (!(learned & 1)) tip = "B THROW A PASS";
            else if (!(learned & 4)) tip = ">> RUN";
            else if (!(learned & 8) && m.act == dodge::RUN) tip = "B ON THE FLASH";
        }
        if (tip) {
            int w = text35Width(tip), tx = (int)fix::clamp(sx - w / 2, 1, 127 - w);
            sy -= bodies::H + 14;
            if (sy < 14) sy = 14;
            gfx_fillRect(tx - 1, sy - 1, w + 2, 7, INK);
            text35(tx, sy, tip, tc);
        }
    }
    if (g.phase == dodge::READY) {
        gfx_fillRect(0, 110, 128, 18, NIGHT);
        centred(112, "B THROW / CATCH  A PASS / DUCK", CHROME);
        centred(120, ">> RUN   A+B JUMP", CHROME);
    }
    if (calloutT) {
        int w = text35Width(callout);
        gfx_fillRect(62 - w / 2, 17, w + 4, 8, INK);
        centred(18, callout, (frame >> 1) & 1 ? GOLD : WHITE);
    }
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ versus

static void versusUpdate() {
    phaseT++;
    if (phaseT > 170 || (phaseT > 20 && chgame.justPressed(A_BUTTON))) { scr = PLAY; sfx(Snd::SELECT); }
    if (phaseT == 1) sfx(Snd::WHISTLE);
}

static void versusRender(uint32_t frame) {
    const rivals::Rival &r = rivals::ROSTER[rival()];
    gfx_clear(INK);
    int slide = phaseT < 16 ? (16 - phaseT) * 8 : 0;
    for (int y = 0; y < 128; y++) {
        int split = 70 - y / 4;
        gfx_hline(-slide, y, split, NIGHT);
        gfx_hline(split + 2 + slide, y, 128 - split, (y >> 2) & 1 ? PLUM : NIGHT);
        gfx_pixel(split, y, FX_A);
    }
    bigPortrait(rival(), 78 + slide, 20, phaseT > 100 ? rivals::HAPPY : rivals::CALM);
    text35x2(118 - text35x2Width(r.name) + slide, 64, r.name, r.colour);
    text35x2(8 - slide, 14, "YOU", teamColour(0));
    for (uint8_t k = 0; k < 3; k++) {
        uint8_t pose = ((frame >> 4) + k) & 1 ? bodies::STAND : bodies::CHEER;
        sprite4(bodies::POSE[pose], 2 + k * 15 - slide, 32 + (k & 1) * 6, show.remap[k]);
    }
    if (phaseT > 16) {
        hud::neonTitle("VS", 54, 76, 3);
    }
    if (phaseT > 40) {
        const char *b = rivals::bark(rival(), rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 100, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 103, b, INK);
    }
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

// The title's gag, a rival a turn, on the game's own court: one pops up
// behind it grinning, our thrower lets fly, and the rival takes it in the
// face (and is livid; the ball comes back to the thrower's hands) or ducks
// it (and gloats; a teammate off the screen sends over another ball). 256
// ticks a turn; the outcome alternates from lap to lap. Silent.
static uint16_t titleT;
static fix::M3 titleSpin = {{{16384, 0, 0}, {0, 16384, 0}, {0, 0, 16384}}};
enum { T_EDGE = 85, T_FEET = 104, T_FACE = 62 };    // rows: the court's far edge, the thrower's feet, the rival's nose

static bool titleHit(uint8_t back = 0) { uint16_t lap = (titleT >> 8) + 6 - back; return ((lap + lap / 6) & 1); }

static void titleUpdate() {
    titleT++;
    uint8_t t = (uint8_t)titleT;
    if (t > 60) fix::roll(titleSpin, 0, titleHit() && t > 76 ? -16384 : 16384, 3000);   // back off the face: the other way
    if (t == 76 && titleHit()) {
        pop::burst(98, T_FACE, 14, 40, pop::RAINBOW);
        fx::shake(10, 3);
    }
}

static void titleRender(uint32_t frame) {
    // the court from low down: its far edge under the lettering
    court::actionCam(cam, dodge::MID, dodge::H / 2 - 150);
    cam.cy = 112;
    court::gym(cam, AQUA);
    uint8_t t = (uint8_t)titleT, id = (uint8_t)((titleT >> 8) % 6);
    bool hit = titleHit(), struck = hit && t >= 76;
    // the rival: in from the right grinning, out again at the end of the turn
    int px = t < 24 ? 128 - 2 * t : t >= 220 ? 80 + (t - 220) * 2 : 80, py = T_EDGE - 40;
    if (!hit && t >= 62 && t < 112) py += t < 68 ? (t - 62) * 4 : t < 96 ? 24 : 24 - (t - 96) * 3 / 2;  // the duck
    if (struck && t < 92) px += (t & 2) ? 2 : -2;                                                       // the shudder
    gfx_setClip(0, 0, 128, T_EDGE);
    bigPortrait(id, px, py, struck ? rivals::CROSS : rivals::HAPPY, struck && t < 80 ? court::WHITE_ALL : nullptr);
    gfx_resetClip();
    // our thrower, twice size: wind up, let go (and catch it off the face)
    static const uint8_t RM[16] = {INK, WHITE, INK, PLUM, WHITE, CHROME, AQUA, VIOLET, GOLD, ORANGE, NIGHT, NIGHT, PEACH,
                                   AQUA, FX_A, 15};
    uint8_t pose = t >= 32 && t < 60 ? bodies::WIND : t >= 60 && t < 84 ? bodies::THROW
                 : t < 24 || (hit && t >= 92 && t < 124) ? bodies::CATCH : bodies::STAND;
    sphere::shadow(20, T_FEET - 1, 12, 3, SURF_DK, 0);
    sprite4(bodies::POSE[pose], 20 - bodies::W, T_FEET - 2 * bodies::H, RM, 512);
    // the ball: in the hand; straight at the face; off it and back, or on over the ducked head
    int bx = 20 + bodies::HAND[pose][0] * 2, by = T_FEET + bodies::HAND[pose][1] * 2, u = t - 60;
    if (u >= 0 && (u < 52 || !hit)) {
        bx = 32 + u * 4;
        by = 80 - u * 18 / 16;
        if (struck) { u -= 16; bx = 100 - u * 2; by = T_FACE - u * 5 / 2 + u * u / 11; }
    } else if (t < 24 && !titleHit(1)) {
        bx -= (24 - t) * 2;             // the next one, from off the screen
        by -= t * (24 - t) / 12;
    }
    if (bx < 140) {
        sphere::Look l = {sphere::SOCCER, HOT, 0, 0};
        sphere::draw(bx * 16, by * 16, 6 * 16, titleSpin, l, 0);
    }
    // the rival's line once it is over: hit, a sore loser; missed, a gloat
    if (t >= 96 && t < 220) {
        const char *b = rivals::bark(id, hit ? rivals::MISS : rivals::GOOD, (uint8_t)(titleT >> 9));
        int w = text35Width(b), x = 120 - w;
        panel(x - 4, 90, w + 8, 11, 2, WHITE, rivals::ROSTER[id].colour);
        text35(x, 93, b, INK);
    }
    pop::draw();
    hud::logo(LOGO, 9);
    hud::pressA(118, frame);
    fx::applyShake(0, 128, INK);
}

static void menuUpdate() {
    Settings &s = savegame::s;
    const uint8_t ROWS = 4;
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + ROWS - 1) % ROWS); sfx(Snd::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % ROWS); sfx(Snd::CURSOR); }
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Snd::CURSOR);
        switch (cursor) {
        case 0: s.rival = (uint8_t)((s.rival + 6 + d) % 6); break;
        case 1: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 2: s.sound = (uint8_t)(s.sound ^ 1); audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 3) { sfx(Snd::SELECT); savegame::store(); newMatch(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 3; sfx(Snd::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { savegame::store(); scr = TITLE; sfx(Snd::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::logo(LOGO, 3);
    Settings &s = savegame::s;
    const char *val[4] = {rivals::ROSTER[s.rival].name, LEVELS[s.level], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[4] = {"RIVAL", "LEVEL", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 4; i++) {
        int y = 36 + i * 19;
        bool on = cursor == i;
        int t = y - 3 - (i == 3), h = i == 3 ? 14 : 11;
        if (on) { fillRound(4, t, 120, h, 2, FX_A); fillRound(5, t + 1, 118, h - 2, 2, PLUM); }
        if (i == 3) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        uint8_t vc = i == 0 ? rivals::ROSTER[s.rival].colour : AQUA;
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], vc);
        if (on) { text35(118 - w - 6, y, "<", GOLD); text35(120, y, ">", GOLD); }
    }
    if (cursor == 0) bigPortrait(s.rival, 44, 44, rivals::CALM);
    char buf[24];
    char *p = buf;
    p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
    text35(4, 121, "RECORD", VIOLET);
    text35(32, 121, buf, WHITE);
    const char *hi = rivals::bark(s.rival, rivals::HELLO, (uint8_t)(frame >> 8));
    text35(124 - text35Width(hi), 121, hi, rivals::ROSTER[s.rival].colour);
}

// ------------------------------------------------------------------ pause & over

static void pauseUpdate() {
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + 2) % 3); sfx(Snd::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % 3); sfx(Snd::CURSOR); }
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Snd::SELECT);
        switch (cursor) {
        case 0: scr = PLAY; break;
        case 1: newMatch(); scr = PLAY; updateCam(); break;
        case 2: scr = MENU; cursor = 0; neon::setCycle(neon::SWEEP); break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(24, 38, 80, 47, 3, NIGHT, VIOLET);
    static const char *const ITEMS[3] = {"RESUME", "RESTART", "QUIT"};
    for (uint8_t i = 0; i < 3; i++) {
        int y = 47 + i * 12;
        if (cursor == i) fillRound(28, y - 2, 72, 9, 2, PLUM);
        centred(y, ITEMS[i], cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    phaseT++;
    if (orbitT) --orbitT;
    dodge::Pad none = {0, 0, 0, 0, 0, 0};
    dodge::tick(g, none);          // the court keeps moving behind the panel (cheers)
    updateCam();
    if (phaseT > 40 && chgame.justPressed(A_BUTTON)) { neon::setCycle(neon::SWEEP); sfx(Snd::SELECT); newMatch(); }
    if (phaseT > 40 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    show.sel = -1;
    show.aimAt = -1;
    court::draw(cam, g, show, frame);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    bool won = !g.winner;
    panel(6, 48, 116, 70, 3, NIGHT, won ? teamColour(0) : teamColour(1));
    bigPortrait(rival(), 10, 54, won ? rivals::CROSS : rivals::HAPPY);
    const char *b = rivals::bark(rival(), won ? rivals::LOSE : rivals::WIN, (uint8_t)(g.throws[0]));
    int bx = 30 - text35Width(b) / 2;
    text35(bx < 8 ? 8 : bx, 97, b, rivals::ROSTER[rival()].colour);
    static const char *const ROW[3] = {"K.O.S", "HITS", "CATCHES"};
    text35(56, 54, teamName(0), teamColour(0));
    text35(118 - text35Width(teamName(1)), 54, teamName(1), teamColour(1));
    for (uint8_t k = 0; k < 3; k++) {
        int y = 64 + k * 9;
        text35(87 - text35Width(ROW[k]) / 2, y, ROW[k], CHROME);
        for (uint8_t t = 0; t < 2; t++) {
            char buf[8];
            fmtInt(buf, k == 0 ? 3 - dodge::alive(g, (uint8_t)(1 - t)) : k == 1 ? g.hits[t] : g.catches[t]);
            text35(t ? 116 - text35Width(buf) : 58, y, buf, WHITE);
        }
    }
    if (phaseT > 40) centred(108, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(NOISES, (uint8_t)Snd::COUNT, savegame::s.sound);
    neon::begin(neon::ARENA);
    show.spin.identity();
}

void update() {
    neon::tick();
    // banners, floats and the shake keep real time (frozen under the pause menu);
    // the debris keeps the world's (held in the hitstop, slowed in the bullet time)
    if (scr != PAUSE) fx::update();
    if (scr != PLAY ? scr != PAUSE : !hitstop && (!slow || (slowTick & 3) == 0)) pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 3; sfx(Snd::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    case VERSUS: versusUpdate(); updateCam(); break;
    }
    // the court's neon lines hold still, but for the bullet time and your win
    bool loud = (slow && scr != PAUSE) || (g.phase >= dodge::DONE && !g.winner);
    if ((scr == PLAY || scr == PAUSE || scr == OVER) && !loud) pal::setFx(FX_A, 0xCBF);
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
    char buf[80], *p = buf;
    switch (cmd) {
    case 'H': {     // state: screen phase alive0 alive1 sel holder ball-state orbit t hp0 hp1 hp2 hp6 hp7 hp8
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, g.phase); *p++ = ' ';
        p = fmtInt(p, dodge::alive(g, 0)); *p++ = ' ';
        p = fmtInt(p, dodge::alive(g, 1)); *p++ = ' ';
        p = fmtInt(p, g.sel); *p++ = ' ';
        p = fmtInt(p, g.b.state == dodge::HELD ? g.b.holder : -1); *p++ = ' ';
        p = fmtInt(p, g.b.state); *p++ = ' ';
        p = fmtInt(p, orbitT); *p++ = ' ';
        p = fmtInt(p, g.t);
        static const uint8_t HP[6] = {0, 1, 2, 6, 7, 8};
        for (uint8_t k = 0; k < 6; k++) { *p++ = ' '; p = fmtInt(p, g.a[HP[k]].hp); }
        fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    }
    case 'J':       // jump: T title, M menu, P play (rival digit), V cinematic, G skip to play
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') { scr = TITLE; titleT = 0; }
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            if (args[1] >= '0' && args[1] <= '5') savegame::s.rival = (uint8_t)(args[1] - '0');
            seed = 12345;
            newMatch();
        } else if (args[0] == 'V') { orbitCool = 0; orbit(dodge::ax(g.a[g.sel]), dodge::ay(g.a[g.sel]), g.a[g.sel].face); }
        else if (args[0] == 'G') { scr = PLAY; }
        return true;
    case 'C':       // autopilot: the computer plays your team (C 1 on, C 0 off)
        autopilot = args[0] != '0';
        g.cpu[0] = autopilot;
        return true;
    case 'R':       // skip the READY count
        if (g.phase == dodge::READY) g.t = 200;
        return true;
    case 'O': {     // knock actor n out (tests, screenshots): its hit points to 1
        uint8_t i = (uint8_t)dbg::parseNum(args, 10);
        if (i < dodge::N && dodge::inner(i)) g.a[i].hp = 1;
        return true;
    }
    case 'X': {     // actor n (default: yours) throws its ground special at once (screenshots)
        uint8_t i = args[0] ? (uint8_t)dbg::parseNum(args, 10) : g.sel;
        if (i >= dodge::N) return true;
        dodge::Actor &m = g.a[i];
        g.b.state = dodge::HELD; g.b.holder = (int8_t)i;
        m.act = dodge::THROW; m.t = 0; m.runAge = 18; m.air = 0; m.vx = 0;
        m.aim = dodge::aimTarget(g, i, 0);
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
