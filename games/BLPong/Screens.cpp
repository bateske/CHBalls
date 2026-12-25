// BLPong's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Pong.h"
#include "Court.h"
#include "Sounds.h"
#include "Save.h"
#include "src/kit/Neon.h"
#include "src/kit/Rivals.h"
#include "src/kit/Hud.h"
#include "src/kit/RivalArt.h"
#include "src/kit/Pop.h"
#include "Logo.h"

namespace screens {

using pong::Game;

enum Scr : uint8_t { TITLE, MENU, PLAY, PAUSE, OVER, VERSUS };

static Scr scr = TITLE;
static Game g;
static pong::Ai ai[2];
static bool view3d = true;
static view::Cam cam;
static uint16_t phaseT;             // ticks on this screen
static uint8_t cursor;              // menus
static uint8_t hitstop;             // frozen frames after a big hit
static uint8_t glowSide = 0xFF, glowT;
static bool slow;                   // slow motion: the deciding point is slipping past a paddle
static uint8_t slowTick;
static bool serveQueued;            // A pressed for the next serve
static uint8_t autoplay;            // debug: the AI plays side 0 at this skill (0 off)
static uint32_t seed = 12345;
// first-timer coaching, for this power-on: shown until the player has done the thing
static uint8_t movedT;              // ticks you have moved your paddle (the <  > arrows go at 24)
static bool returned, smashed;      // your first return / first smash (NICE! / the UP prompt)

static bool vsRival() { return savegame::s.rival < rivals::COUNT; }
static bool human(uint8_t side) { return side == 0 ? !autoplay : !vsRival(); }
static const char *playerName(uint8_t p) {
    if (p == 0) return vsRival() ? "YOU" : "P1";
    return vsRival() ? rivals::ROSTER[savegame::s.rival].name : "P2";
}
static uint8_t playerColour(uint8_t p) {
    if (p == 0) return AQUA;
    return vsRival() ? rivals::ROSTER[savegame::s.rival].colour : HOT;
}

static void sfx(Sfx s) { audio::sfx(s); }

static void updateCam() {
    if (view3d) court::arenaCam(cam, g);
    else court::topCam(cam);
}

// ------------------------------------------------------------------ flow

static void newMatch() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    pong::newGame(g, savegame::s.mode, seed);
    pong::aiReset(ai[0], seed ^ 0x5A5A);
    pong::aiReset(ai[1], seed ^ 0x1234);
    // EASY: a slower rally and a rival who feeds the ball back to you
    g.easy = vsRival() && savegame::s.level == 0;
    ai[1].gentle = g.easy;
    if (vsRival()) g.server = 0;        // you serve first: A, A, A and the ball is in play
    pong::readyServe(g);
    fx::clear();
    pop::clear();
    neon::begin(neon::ARENA);
    neon::setCycle(neon::SWEEP);
    view3d = savegame::s.view3d;
    hitstop = 0; slow = false; glowT = 0; glowSide = 0xFF;
    serveQueued = false;
    updateCam();
    scr = PLAY;
    phaseT = 0;
    if (vsRival()) scr = VERSUS;
}

static void versusUpdate() {
    phaseT++;
    if (phaseT > 150 || (phaseT > 4 && chgame.justPressed(A_BUTTON))) { scr = PLAY; phaseT = 0; sfx(Sfx::SELECT); }
    if (phaseT == 1) sfx(Sfx::SMASH);
}

static const char *const MODES[2] = {"CLASSIC", "REMIX"};
static const char *const LEVELS[3] = {"EASY", "CLUB", "PRO"};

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
    text35(10 - slide, 46, MODES[savegame::s.mode], CHROME);
    text35(10 - slide, 54, "FIRST TO 11", VIOLET);
    if (phaseT > 16) hud::neonTitle("VS", 52, 66, 3);
    if (phaseT > 40) {
        const char *b = rivals::bark(savegame::s.rival, rivals::HELLO, (uint8_t)seed);
        int w = text35Width(b);
        panel(124 - w - 8, 98, w + 8, 11, 2, WHITE, r.colour);
        text35(124 - w - 4, 101, b, INK);
    }
}

static void endMatch() {
    uint8_t who = g.winner;
    scr = OVER;
    phaseT = 0;
    slow = false;
    bool humanWon = !vsRival() || who == 0;
    if (vsRival() && !autoplay) {
        if (who == 0) savegame::s.wins[savegame::s.rival]++;
        else savegame::s.losses[savegame::s.rival]++;
        savegame::store();
    }
    if (humanWon) {
        fx::banner(vsRival() ? "YOU WIN!" : (who ? "P2 WINS!" : "P1 WINS!"), fx::B_RAINBOW, 30, 255);
        pop::fountain(64, 70, 30);
        pop::rainbow(64, 40);
        neon::setCycle(neon::STROBE);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner("YOU LOSE", fx::B_RED, 30, 255);
        neon::setCycle(neon::SWEEP);
        sfx(Sfx::LOSE);
    }
}

// ------------------------------------------------------------------ the show

static void showEvents() {
    for (uint8_t i = 0; i < g.nev; i++) {
        const pong::Event &e = g.ev[i];
        int x, y;
        bool on = court::screenOf(cam, e.x, e.y, e.z + pong::R, x, y);
        switch (e.type) {
        case pong::E_PADDLE: {
            int32_t sp = e.speed >> 8;
            audio::sfx(Sfx::PADDLE, (uint8_t)fix::clamp((sp - 18) / 3, 0, 12));
            glowSide = e.side; glowT = 6;
            uint8_t col = playerColour(e.side);
            int tx = fix::clamp(x - 12, 2, 100), ty = fix::clamp(y - 10, 14, 110);
            // a pop sized to the hit, growing with the rally
            if (on) pop::burst(x, y, (uint8_t)fix::clamp(sp / 8 + g.hits / 3, 3, 12), 18 + sp / 2, col);
            if (e.flags & 1) {
                // a smash: freeze a beat, shake, flash the hall, the rainbow
                hitstop = 5;
                fx::shake(10, 3);
                pal::flash(NIGHT, 0xF37, 5);
                sfx(Sfx::SMASH);
                if (on) {
                    pop::rainbow(x, y, 16);
                    fx::floatText("SMASH!", tx, ty, GOLD);
                }
                if (e.side == 0) smashed = true;
            } else if (sp > 46) {
                // a blistering return late in a rally: a kick, no freeze
                fx::shake(5, 1);
                if (on) pop::burst(x, y, 4, 30, WHITE);
            }
            else if ((e.flags & 2) && on) fx::floatText("CURVE!", tx, ty + 2, AQUA);
            else if (e.side == 0 && !returned && human(0) && on) {
                // your first return: tell them it was good
                returned = true;
                fx::shake(4, 1);
                pop::burst(x, y, 10, 34, GOLD);
                fx::floatText("NICE!", tx, ty, GOLD);
            }
            if (g.hits == 5 || g.hits == 10 || g.hits == 15 || g.hits == 20 || g.hits == 30 || g.hits == 50) {
                char buf[14], *p = fmtStr(buf, "RALLY ");
                p = fmtInt(p, g.hits); *p++ = '!'; *p = 0;
                fx::banner(buf, g.hits >= 10 ? fx::B_RAINBOW : fx::B_CYAN, 64, 50);
                if (g.hits >= 10 && on) pop::rainbow(x, y, (uint8_t)(g.hits >= 20 ? 20 : 12));
            }
            break;
        }
        case pong::E_WALL:
            sfx(Sfx::WALL);
            if (on) pop::burst(x, y, 3, 14, VIOLET);
            break;
        case pong::E_BOUNCE:
            if (e.speed > 4 * 256) sfx(Sfx::BOUNCE);
            if (on && court::screenOf(cam, e.x, e.y, 0, x, y)) pop::burst(x, y, 2, 8, SURF_LT);
            break;
        case pong::E_GOAL: {
            uint8_t s = e.side;
            bool mine = vsRival() ? s == 0 : true;
            fx::banner(s == 0 ? (vsRival() ? "POINT!" : "P1 POINT!") : (vsRival() ? "OUCH!" : "P2 POINT!"),
                       s == 0 ? fx::B_CYAN : fx::B_RED, 60, 60);
            fx::shake(14, 3);
            pal::flash(NIGHT, s == 0 ? 0x3FC : 0xF37, 6);
            if (court::screenOf(cam, e.x, s ? 0 : pong::L, 0, x, y)) {
                x = fix::clamp(x, 8, 120); y = fix::clamp(y, 8, 120);
                // your point: the rainbow; theirs: a burst in their colour
                if (mine) pop::rainbow(x, y);
                else pop::burst(x, y, 12, 30, playerColour(s));
            }
            {
                // the loser's paddle only just missed it: say so (softer than a point)
                uint8_t m = (uint8_t)(1 - s);
                int32_t gap = fix::iabs(e.x - (g.p[m].x >> 8)) - g.p[m].half - pong::R;
                if (human(m) && gap < 70 && court::screenOf(cam, g.p[m].x >> 8, pong::paddleY(g, m), pong::PH, x, y))
                    fx::floatText("SO CLOSE!", fix::clamp(x - 18, 2, 90), fix::clamp(y - 12, 14, 110), GOLD);
            }
            sfx(mine ? Sfx::POINT : Sfx::LOST);
            slow = false;
            neon::setCycle(neon::SWEEP);
            break;
        }
        case pong::E_POWER: {
            static const char *const NAMES[4] = {"", "MULTI-BALL!", "WIDE PADDLE!", "FIRE!"};
            fx::banner(NAMES[e.flags & 3], fx::B_RAINBOW, 60, 50);
            sfx(Sfx::POWER);
            if (court::screenOf(cam, e.x, e.y, 60, x, y)) pop::burst(x, y, 14, 34, court::powerColour(e.flags));
            break;
        }
        case pong::E_SPAWN:
            sfx(Sfx::SPAWN);
            if (court::screenOf(cam, e.x, e.y, 60, x, y)) pop::burst(x, y, 6, 20, court::powerColour(e.flags));
            break;
        case pong::E_SERVE:
            sfx(Sfx::SERVE);
            break;
        }
    }
}

// The deciding point slipping past a paddle: slow motion, strobing hall.
static bool deciderSlipping() {
    if (!pong::matchPoint(g)) return false;
    for (uint8_t i = 0; i < pong::NBALLS; i++) {
        const pong::Ball &b = g.b[i];
        if (!b.on) continue;
        for (uint8_t s = 0; s < 2; s++) {
            if (g.score[1 - s] != pong::WIN_SCORE - 1) continue;
            bool toward = s ? b.vy > 0 : b.vy < 0;
            if (!toward) continue;
            int32_t cy = s ? pong::faceY(g, s) - pong::R : pong::faceY(g, s) + pong::R;
            int32_t x, z, t;
            if (!pong::predict(b, cy, &x, &z, &t, g.mode) || t > 24) continue;
            int32_t gap = fix::iabs(x - (g.p[s].x >> 8)) - g.p[s].half - pong::R * 3 / 4;
            if (gap > 20 + t * 14) return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------ play

// The rally's speed from its serve to its top, 0..n.
static int speedOf(int n) {
    int32_t lo = g.easy ? pong::EASY_SPEED0 : pong::SPEED0, hi = g.easy ? pong::EASY_MAX : pong::SPEED_MAX;
    return (int)((g.speed - lo) * n / (hi - lo));
}


static pong::Input humanInput(uint8_t side) {
    pong::Input in = {0, 0, false};
    if (side == 0) {
        if (chgame.pressed(LEFT_BUTTON)) in.dx = -1;
        if (chgame.pressed(RIGHT_BUTTON)) in.dx = 1;
        if (in.dx && movedT < 255) movedT++;
        if (vsRival()) {
            if (chgame.pressed(UP_BUTTON)) in.dd = 1;
            if (chgame.pressed(DOWN_BUTTON)) in.dd = -1;
            // a press while the ball is still settling on the paddle counts
            if (chgame.justPressed(A_BUTTON)) serveQueued = true;
            in.serve = serveQueued || g.t > 60 * 4;
        }
    } else {
        // the second player shares the handheld: B left, A right
        if (chgame.pressed(B_BUTTON)) in.dx = -1;
        if (chgame.pressed(A_BUTTON)) in.dx = 1;
    }
    // two players serve on a count
    if (!vsRival() && g.state == pong::SERVE && g.t > 70) in.serve = true;
    return in;
}

static void playUpdate() {
    phaseT++;
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return; }
    if (chgame.justPressed(SELECT_BUTTON)) {
        view3d = !view3d;
        savegame::s.view3d = view3d;
        sfx(Sfx::CURSOR);
    }
    if (glowT && !--glowT) glowSide = 0xFF;
    if (hitstop) { hitstop--; return; }
    if (slow && (++slowTick % 3) != 0) return;
    const rivals::Rival &r = rivals::ROSTER[savegame::s.rival < rivals::COUNT ? savegame::s.rival : 0];
    pong::Input in[2];
    in[0] = human(0) ? humanInput(0)
                     : pong::aiThink(g, ai[0], 0, autoplay, 200, 160);
    in[1] = human(1) ? humanInput(1)
                     : pong::aiThink(g, ai[1], 1, rivals::skill(savegame::s.rival, rivals::ARCADE, savegame::s.level),
                                     r.power, r.nerve);
    uint8_t was = g.state;
    pong::step(g, in);
    if (g.state != pong::SERVE) serveQueued = false;
    showEvents();
    // a hot rally sheds sparks behind the ball
    if (g.state == pong::RALLY && (g.t & 3) == 0 && speedOf(56) >= 30) {
        for (uint8_t i = 0; i < pong::NBALLS; i++) {
            const pong::Ball &b = g.b[i];
            int x, y;
            if (b.on && court::screenOf(cam, b.x >> 8, b.y >> 8, (b.z >> 8) + pong::R, x, y))
                pop::trail(x, y, speedOf(56) >= 42 ? HOT : GOLD);
        }
    }
    if (g.state == pong::RALLY) {
        bool s = deciderSlipping();
        if (s != slow) { slow = s; neon::setCycle(s ? neon::STROBE : neon::SWEEP); }
    }
    if (g.state == pong::POINT && g.t > 80) {
        pong::readyServe(g);
        if (pong::matchPoint(g)) { fx::banner("MATCH POINT", fx::B_GOLD, 60, 70); sfx(Sfx::MATCHPT); }
    }
    if (g.state == pong::OVER && g.t > 90) endMatch();
    (void)was;
}

// ------------------------------------------------------------------ drawing

static void scoreText(char *buf, uint8_t v) { char *p = fmtInt(buf, v); *p = 0; }

static void hudTop() {
    char buf[8];
    // left margin: the far side (top) and you (bottom), each by their end
    for (uint8_t s = 0; s < 2; s++) {
        int y = s ? 14 : 92;
        uint8_t col = playerColour(s);
        text35(13 - text35Width(playerName(s)) / 2, s ? y : y + 22, playerName(s), col);
        scoreText(buf, g.score[s]);
        text35x2(13 - text35x2Width(buf) / 2, s ? y + 8 : y + 8, buf, s == g.winner && g.state == pong::POINT ? WHITE : col);
    }
    // right margin: the rally and its speed
    text35(107, 14, "RALLY", VIOLET);
    scoreText(buf, (uint8_t)(g.hits > 99 ? 99 : g.hits));
    text35x2(115 - text35x2Width(buf) / 2, 22, buf, WHITE);
    int h = speedOf(56);
    gfx_rect(110, 40, 10, 60, VIOLET);
    for (int i = 0; i < h; i += 2) gfx_hline(112, 97 - i, 6, i < 24 ? AQUA : i < 42 ? GOLD : HOT);
    text35(106, 103, "SPEED", PLUM);
    // your power-ups
    if (g.p[0].wideT) text35(106, 112, "WIDE", AQUA);
    else if (g.p[0].fire) text35(106, 112, "FIRE", (phaseT >> 2) & 1 ? HOT : GOLD);
}

static void hud3d() {
    char buf[8];
    dither(0, 0, 128, 11, INK, 0);
    gfx_fillRect(0, 0, 44, 11, playerColour(0));
    gfx_fillRect(84, 0, 44, 11, playerColour(1));
    gfx_hline(0, 11, 44, FX_A);
    gfx_hline(84, 11, 44, FX_A);
    text35(3, 3, playerName(0), INK);
    scoreText(buf, g.score[0]);
    text35x2(42 - text35x2Width(buf), 1, buf, WHITE);
    text35(125 - text35Width(playerName(1)), 3, playerName(1), INK);
    scoreText(buf, g.score[1]);
    text35x2(86, 1, buf, WHITE);
    if (g.hits >= 2) {
        scoreText(buf, (uint8_t)(g.hits > 99 ? 99 : g.hits));
        text35(64 - (text35Width(buf) + 4 + text35Width("RALLY")) / 2, 3, "RALLY", VIOLET);
        text35(64 + (text35Width("RALLY") + 4 - text35Width(buf)) / 2 + 2, 3, buf, WHITE);
    }
    // the speed: a strip along the bottom
    int w = speedOf(128);
    for (int x = 0; x < w; x += 2) gfx_vline(x, 126, 2, x < 56 ? AQUA : x < 96 ? GOLD : HOT);
    if (g.p[0].wideT) text35(2, 118, "WIDE", AQUA);
    else if (g.p[0].fire) text35(2, 118, "FIRE", (phaseT >> 2) & 1 ? HOT : GOLD);
}

// Coaching beside your paddle until you have done the thing: arrows until
// you move it, and in REMIX "UP!" while a ball is smashable over your box
// until your first smash.
static void coach(uint32_t frame) {
    if (!human(0) || g.state >= pong::POINT) return;
    const pong::Paddle &p = g.p[0];
    int lx, ly, rx, ry;
    int32_t py = pong::paddleY(g, 0);
    if (!court::screenOf(cam, (p.x >> 8) - p.half - 70, py, pong::PH, lx, ly) ||
        !court::screenOf(cam, (p.x >> 8) + p.half + 40, py, pong::PH, rx, ry)) return;
    uint8_t c = (frame >> 3) & 1 ? GOLD : WHITE;
    int nudge = (int)((frame >> 3) & 1);
    if (movedT < 24) {
        text35(lx - nudge, ly - 3, "<", c);
        text35(rx + nudge, ry - 3, ">", c);
    }
    if (g.mode != pong::REMIX || smashed || !vsRival() || g.state != pong::RALLY) return;
    int32_t box = pong::BASE + pong::STEP_MAX + pong::PT;
    for (uint8_t i = 0; i < pong::NBALLS; i++) {
        const pong::Ball &b = g.b[i];
        if (b.on && b.vy < 0 && (b.y >> 8) < box && (b.y >> 8) > pong::faceY(g, 0) && (b.z >> 8) >= pong::SMASH_Z) {
            text35((lx + rx) / 2 - 6, ly - 12 - nudge, "UP!", c);
            break;
        }
    }
}

static void prompts(uint32_t frame) {
    coach(frame);
    if (g.state != pong::SERVE) return;
    uint8_t s = g.server;
    if (!human(s)) return;
    const char *t = vsRival() ? "A SERVE" : (s ? "P2 SERVES" : "P1 SERVES");
    int y = view3d ? 118 : 122;
    if (!view3d) { gfx_fillRect(26, 121, 77, 7, NIGHT); }
    text35(64 - text35Width(t) / 2, y, t, (frame >> 3) & 1 ? GOLD : WHITE);
}

static void playRender(uint32_t frame) {
    court::Style st;
    st.colour[0] = playerColour(0);
    st.colour[1] = playerColour(1);
    st.glowSide = glowSide;
    st.grid = true;
    court::draw(cam, g, st, frame);
    pop::draw();
    fx::drawFloats();
    if (view3d) hud3d();
    else hudTop();
    prompts(frame);
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

// The title is the game itself: two paddles rally by themselves in REMIX,
// from a low camera behind the near one, so the ball comes at you and away.
static void titleServe() {
    g.score[0] = g.score[1] = 0;        // it never gets to a match point
    pong::readyServe(g);
    g.puT = 0xFFFF;                     // no power-ups
}

static void titleStart() {
    pong::newGame(g, pong::REMIX, seed);
    for (uint8_t s = 0; s < 2; s++) pong::aiReset(ai[s], seed + s * 77);
    fx::clear();
    pop::clear();
    glowSide = 0xFF; glowT = 0;
    titleServe();
    scr = TITLE;
}

static void titleUpdate() {
    if (glowT && !--glowT) glowSide = 0xFF;
    const pong::Input in[2] = {pong::aiThink(g, ai[0], 0, 215, 120, 160), pong::aiThink(g, ai[1], 1, 205, 120, 160)};
    pong::step(g, in);
    for (uint8_t i = 0; i < g.nev; i++) {
        const pong::Event &e = g.ev[i];
        int x, y;
        if (!court::screenOf(cam, e.x, e.y, e.z + pong::R, x, y)) continue;
        if (e.type == pong::E_PADDLE) {
            glowSide = e.side; glowT = 6;
            pop::burst(x, y, 6, 30, e.side ? HOT : AQUA);
        } else if (e.type == pong::E_GOAL) {
            pop::rainbow(fix::clamp(x, 8, 120), fix::clamp(y, 50, 116));
        }
    }
    if (g.state >= pong::POINT && g.t > 45) titleServe();
    cam.cx = 64; cam.cy = 88;
    cam.orbit(fix::V3{pong::W / 2 + ((g.p[0].x >> 8) - pong::W / 2) / 4, pong::L * 3 / 10, 0},
              (uint16_t)(16384 + fix::sin16((uint16_t)(chgame.frameCount * 85)) / 6), 4000, 1450, 112);
}

static void titleRender(uint32_t frame) {
    const court::Style st = {{AQUA, HOT}, glowSide, false};
    court::draw(cam, g, st, frame);
    pop::draw();
    hud::logo(LOGO, 5);
    hud::pressA(118, frame);
}

static void menuUpdate() {
    Settings &s = savegame::s;
    const uint8_t ROWS = 5;
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + ROWS - 1) % ROWS); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % ROWS); sfx(Sfx::CURSOR); }
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Sfx::CURSOR);
        switch (cursor) {
        case 0: s.mode = (uint8_t)(s.mode ^ 1); break;
        case 1: s.rival = (uint8_t)((s.rival + 7 + d) % 7); break;
        case 2: s.level = (uint8_t)((s.level + 3 + d) % 3); break;
        case 3: s.sound = (uint8_t)(s.sound ^ 1); audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 4) { sfx(Sfx::SELECT); savegame::store(); newMatch(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 4; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { savegame::store(); titleStart(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    for (int y = 0; y < 128; y += 4) gfx_hline(0, y, 128, (y & 4) ? NIGHT : INK);
    hud::logo(LOGO, 2);
    Settings &s = savegame::s;
    const char *val[5] = {MODES[s.mode], s.rival < rivals::COUNT ? rivals::ROSTER[s.rival].name : "2 PLAYERS",
                          s.rival < rivals::COUNT ? LEVELS[s.level] : "-", s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[5] = {"GAME", "RIVAL", "LEVEL", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 5; i++) {
        int y = 38 + i * 14;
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
    if (s.rival < rivals::COUNT && cursor == 1) rivals::portrait(s.rival, 52, 35, rivals::CALM);
    const char *hint = s.mode ? "HOPS, CURVE, POWER-UPS" : "PURE PONG. FIRST TO 11";
    text35(64 - text35Width(hint) / 2, 108, hint, VIOLET);
    if (s.rival < rivals::COUNT) {
        char buf[24];
        char *p = buf;
        p = fmtInt(p, s.wins[s.rival]); *p++ = '-'; p = fmtInt(p, s.losses[s.rival]); *p = 0;
        text35(4, 121, "RECORD", VIOLET);
        text35(32, 121, buf, WHITE);
        const char *hi = rivals::bark(s.rival, rivals::HELLO, (uint8_t)(frame >> 8));
        text35(124 - text35Width(hi), 121, hi, rivals::ROSTER[s.rival].colour);
    } else {
        text35(64 - text35Width("P2: B LEFT, A RIGHT") / 2, 121, "P2: B LEFT, A RIGHT", CHROME);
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
        case 1: view3d = !view3d; savegame::s.view3d = view3d; updateCam(); scr = PLAY; break;
        case 2: newMatch(); break;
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
    if (phaseT > 24 && chgame.justPressed(A_BUTTON)) { neon::setCycle(neon::SWEEP); sfx(Sfx::SELECT); newMatch(); }
    if (phaseT > 24 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    court::Style st = {{playerColour(0), playerColour(1)}, 0xFF, true};
    court::draw(cam, g, st, frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(8, 46, 112, 72, 3, NIGHT, playerColour(g.winner));
    char buf[24], *p;
    // the score, big
    p = fmtInt(buf, g.score[0]); *p = 0;
    text35x2(52 - text35x2Width(buf), 52, buf, playerColour(0));
    text35x2(60, 52, "-", WHITE);
    p = fmtInt(buf, g.score[1]); *p = 0;
    text35x2(76, 52, buf, playerColour(1));
    text35(14, 54, playerName(0), playerColour(0));
    p = fmtInt(fmtStr(buf, "BEST RALLY "), g.bestRally); *p = 0;
    text35(14, 68, buf, CHROME);
    p = fmtInt(fmtStr(buf, "SMASHES "), g.smashes[0]); *p++ = '-'; p = fmtInt(p, g.smashes[1]); *p = 0;
    if (g.mode == pong::REMIX) text35(14, 76, buf, CHROME);
    if (vsRival()) {
        rivals::portrait(savegame::s.rival, 92, 64, g.winner == 1 ? rivals::HAPPY : rivals::CROSS);
        const char *b = rivals::bark(savegame::s.rival, g.winner == 1 ? rivals::WIN : rivals::LOSE, (uint8_t)g.bestRally);
        text35(14, 92, b, rivals::ROSTER[savegame::s.rival].colour);
    }
    if (phaseT > 24) text35(64 - text35Width("A AGAIN  B MENU") / 2, 108, "A AGAIN  B MENU", (frame >> 4) & 1 ? WHITE : CHROME);
    pop::draw();
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(neon::ARENA);
    titleStart();
}

void update() {
    neon::tick();
    fx::update();
    if (scr != PAUSE) pop::update();
    switch (scr) {
    case TITLE:
        titleUpdate();
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 4; sfx(Sfx::SELECT); }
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
    case 'H':       // state: screen game-state server score0 score1 hits balls
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, g.state); *p++ = ' ';
        p = fmtInt(p, g.server); *p++ = ' ';
        p = fmtInt(p, g.score[0]); *p++ = ' ';
        p = fmtInt(p, g.score[1]); *p++ = ' ';
        p = fmtInt(p, g.hits); *p++ = ' ';
        p = fmtInt(p, pong::ballsOn(g)); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P play (mode digit, rival digit), V view toggle
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') titleStart();
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'P') {
            savegame::s.mode = (uint8_t)(args[1] == '0' ? 0 : 1);
            if (args[1] && args[2] >= '0' && args[2] <= '6') savegame::s.rival = (uint8_t)(args[2] - '0');
            seed = 12345;
            newMatch();
        } else if (args[0] == 'V') { view3d = !view3d; updateCam(); }
        return true;
    case 'C':       // the computer plays your paddle at a skill (C 0: you again)
        autoplay = (uint8_t)(args[0] ? dbg::parseNum(args, 10) : 230);
        return true;
    case 'Z': {     // set the score: Z <you> <them>
        g.score[0] = (uint8_t)dbg::parseNum(args, 10);
        g.score[1] = (uint8_t)dbg::parseNum(args, 10);
        return true;
    }
    case 'Y': {     // tune the arena cam: Y <target%> <cy> <pitch> <dist> <focal>
        using namespace court;
        camT = (int32_t)dbg::parseNum(args, 10); camCy = (int32_t)dbg::parseNum(args, 10);
        camPitch = (int32_t)dbg::parseNum(args, 10); camDist = (int32_t)dbg::parseNum(args, 10);
        camFocal = (int32_t)dbg::parseNum(args, 10);
        updateCam();
        return true;
    }
    case 'U': {     // REMIX: put a power-up on the court: U <kind> (in front of the last hitter's shot)
        g.pu = (uint8_t)fix::clamp((int32_t)dbg::parseNum(args, 10), 1, 3);
        g.pux = pong::W / 2; g.puy = pong::L / 2; g.puT = 0;
        return true;
    }
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
