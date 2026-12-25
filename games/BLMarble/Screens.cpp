// BLMarble's screens (Screens.h).
//
// The race (the reconstruction guide's rules): six courses on one clock.
// The first two set it (60, 65 seconds), the others add to what is left
// (35, 30, 20, 20), never past 99; a "second" is 70 updates. Losing a
// marble costs only time. Each goal scores 100 a second left; the end of
// the sixth adds 20,000, 1,000 a second left and takes 1,000 a marble lost.
// Knocking the steel marble (INKY) off a ledge scores 1,000. As in the
// original's one-player game nobody else is on the course: the race is
// against the clock, and the record is the hi-score.
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include "config.h"
#include "Fx.h"
#include "Course.h"
#include "Iso.h"
#include "Sounds.h"
#include "Save.h"
#include "Logo.h"
#include "src/kit/Neon.h"
#include "src/kit/Hud.h"
#include "src/kit/Pop.h"

namespace screens {

using course::Game;
using course::YOU;
using course::INKY;

// (2 was the versus card; the numbers are the scripts' `until`)
enum Scr : uint8_t { TITLE, MENU, UNUSED, INTRO, PLAY, GOALS, PAUSE, OVER };

static Scr scr = TITLE;
static Game g;
static uint8_t cursor;
static uint16_t phaseT;
static bool autopilot;
static uint8_t clock;               // seconds
static uint8_t clockAcc;            // updates toward the next second (70)
static int32_t courseT;             // ticks on this course
static uint8_t cur;                 // the course
static uint32_t score;
static uint8_t deaths;              // marbles lost this race (counts to 20)
static uint8_t starsGame;
static uint16_t bonusShown;         // the goal's time bonus, counted up
static uint8_t hitstop;
static uint8_t overWhy;             // 0 every course cleared, 1 time up, 2 a practice course done
static bool newBest, newHi;
static uint8_t cleared;
static bool saveDue;
static bool turboHeld;
static int32_t panX0, panY0, panH0;  // the intro's pan: from the goal

static void sfx(Sfx s) { audio::sfx(s); }
static void centred(const char *t, int y, uint8_t c) { text35(64 - text35Width(t) / 2, y, t, c); }

// A label and a number, for one text() call.
__attribute__((noinline)) static const char *num(const char *label, int32_t v) {
    static char buf[24];
    fmtInt(fmtStr(buf, label), v);
    return buf;
}

static const bool SHOW = true, BACKDROP = false;        // with the particles, without

static void addClock(uint8_t sec) {
    clock = (uint8_t)(clock + sec > 99 ? 99 : clock + sec);
    if (clock > 10) neon::setCycle(neon::SWEEP);            // out of the last ten seconds: their strobe stops
}

// ------------------------------------------------------------------ flow

static void startCourse(uint8_t i) {
    static const uint8_t THEME[6] = {neon::TEAL_FELT, neon::VIOLET_FELT, neon::GRASS, neon::ICE, neon::VIOLET_FELT, neon::ARENA};
    cur = i;
    iso::setZoom(savegame::s.zoom);
    course::load(g, i);
    g.starsGame = starsGame;
    neon::begin(THEME[i]);
    iso::begin();
    if ((course::LEVELS[i].flags & course::LF_SET) || savegame::s.mode == 1) clock = 0;
    addClock(course::courseTime(i, savegame::s.level));
    clockAcc = 0;
    courseT = 0;
    hitstop = 0;
    newBest = false;
    fx::clear();
    pop::clear();
    uint8_t n = (uint8_t)(g.L->nroute - 1);
    panX0 = course::routeX(g, n);
    panY0 = course::routeY(g, n);
    course::Floor f;
    panH0 = course::floorAt(g, panX0 * 256, panY0 * 256, f) ? f.h >> 8 : 0;
    iso::lookAt(g, panX0, panY0, panH0, true);
    scr = INTRO;
    phaseT = 0;
}

static void newRace() {
    cleared = 0;
    score = 0;
    deaths = 0;
    starsGame = 0;
    clock = 0;
    autopilot = false;
    startCourse(savegame::s.mode == 1 ? savegame::s.course : 0);
}

static void endRace(bool win, uint8_t why) {
    overWhy = why;
    scr = OVER;
    phaseT = 0;
    if (why == 0) {
        // the finish: 20,000, 1,000 a second left, less 1,000 a marble lost
        int32_t fin = 20000 + clock * 1000 - deaths * 1000;
        score += (uint32_t)(fin > 0 ? fin : 0);
    }
    newHi = savegame::s.mode == 0 && score > savegame::s.hiscore;
    if (newHi) savegame::s.hiscore = score;
    neon::setCycle(win ? neon::STROBE : neon::SWEEP);
    saveDue = true;
    if (win) {
        fx::banner(why == 2 ? "CLEAR!" : "ALL CLEAR!", fx::B_RAINBOW, 40, 255);
        pop::fountain(64, 70, 30);
        sfx(Sfx::WIN);
        audio::led(audio::LED_PARTY);
    } else {
        fx::banner("TIME UP", fx::B_RED, 40, 255);
        sfx(Sfx::LOSE);
    }
}

__attribute__((noinline)) static void goalReached() {
    scr = GOALS;
    phaseT = 0;
    cleared++;
    starsGame = g.starsGame;
    sfx(Sfx::GOAL);
    fx::banner("GOAL!", fx::B_RAINBOW, 44, 120);
    int x, y;
    if (iso::screenOf(course::px(g, YOU), course::py(g, YOU), course::pz(g, YOU), x, y)) pop::rainbow(x, y, 28);
    fx::shake(6, 2);
    neon::setCycle(neon::STROBE);
    bonusShown = 0;
    uint16_t t10 = (uint16_t)(courseT / 6);
    uint16_t &best = savegame::s.best[cur];
    if (best == 0 || t10 < best) { best = t10; newBest = true; }
    saveDue = true;
}


// ------------------------------------------------------------------ the show

static void showEvents() {
    for (uint8_t i = 0; i < g.nev; i++) {
        const course::Ev &e = g.ev[i];
        int x = 64, y = 64;
        bool on = iso::screenOf(e.x, e.y, e.h + 4, x, y);
        bool me = e.who == YOU;
        switch (e.type) {
        case course::E_LOST: {
            if (on) {
                pop::burst(x, y, me ? 10 : 5, 30, WHITE);
                pop::burst(x, y, me ? 10 : 6, 22, me ? AQUA : VIOLET);
            }
            if (!me) break;
            if (deaths < 20) deaths++;
            hitstop = 4;
            fx::shake(10, 3);
            // shatter, fall, eaten, sucked, pecked
            static const char *const TXT[5] = {"SMASH!", "", "GOO!", "SUCKED IN!", "PECKED!"};
            static const uint8_t SND[5] = {(uint8_t)Sfx::SHATTER, (uint8_t)Sfx::FALL, (uint8_t)Sfx::EATEN,
                                           (uint8_t)Sfx::SUCK, (uint8_t)Sfx::PECK};
            static const uint16_t FLASHES[5] = {0xBBE, 0, 0x3FC, 0x95F, 0xFD2};
            uint8_t k = e.arg;
            audio::sfx(SND[k]);
            if (k == course::L_FALL) { fx::floatText("LOST!", 52, 40, HOT); break; }
            pal::flash(NIGHT, FLASHES[k], 6);
            fx::banner(TXT[k], fx::B_CYAN, 52, 50);
            break;
        }
        case course::E_LAND:
            if (me) {
                audio::sfx(Sfx::LAND, (uint8_t)(e.arg > 18 ? 0 : e.arg > 12 ? 4 : 8));
                if (e.arg > 14) { fx::shake(3, 1); if (on) pop::burst(x, y + 2, 4, 12, CHROME); }
            }
            break;
        case course::E_WALL:
            if (me) {
                audio::sfx(Sfx::WALL, (uint8_t)(e.arg > 40 ? 0 : 5));
                if (e.arg > 40 && on) pop::burst(x, y, 3, 14, CHROME);
            }
            break;
        case course::E_KNOCK:
            sfx(Sfx::KNOCK);
            hitstop = 3;
            fx::shake(6, 2);
            if (on) pop::burst(x, y, 7, 22, WHITE);
            break;
        case course::E_RESPAWN:
            if (me) { sfx(Sfx::RESPAWN); if (on) pop::burst(x, y, 6, 16, AQUA); }
            break;
        case course::E_PIPE:
            sfx(Sfx::PIPE);
            if (on) pop::burst(x, y, 5, 18, CHROME);
            break;
        case course::E_POP: case course::E_THROW:
            sfx(Sfx::POP);
            fx::shake(4, 1);
            if (on) pop::burst(x, y, 6, 20, GOLD);
            break;
        case course::E_STUN:
            sfx(Sfx::STUN);
            fx::shake(6, 2);
            hitstop = 3;
            fx::floatText("STUNNED", 46, 40, GOLD);
            break;
        case course::E_STRUCK:
            sfx(Sfx::HAMMER);
            fx::shake(8, 2);
            hitstop = 3;
            if (on) pop::burst(x, y, 6, 20, ORANGE);
            break;
        case course::E_BONUS:
            addClock(e.arg);
            sfx(Sfx::BONUS);
            fx::floatText("+3 SEC", x - 12, y - 12, GOLD);
            if (on) pop::burst(x, y, 8, 20, pop::RAINBOW);
            break;
        case course::E_INKY_OFF:
            score += 1000;
            sfx(Sfx::BONUS);
            fx::floatText("+1000", 52, 30, GOLD);
            fx::banner("BYE INKY!", fx::B_RAINBOW, 48, 60);
            break;
        case course::E_STAR:
            sfx(Sfx::STAR);
            fx::banner("TIME STAR!", fx::B_RAINBOW, 46, 90);
            neon::setCycle(neon::STROBE);
            break;
        case course::E_STAR_END:
            addClock(10);
            sfx(Sfx::BONUS);
            fx::floatText("+10 SEC", 44, 30, GOLD);
            if (on) pop::rainbow(x, y, 16);
            break;
        default:
            break;
        }
    }
}

// ------------------------------------------------------------------ play

// The D-pad (guide §5): SCREEN, the original's default, pushes along the
// screen (RIGHT: +x and -y); GRID, its other option, along the course's own
// axes (RIGHT: +x, down-right). A held: turbo.
static uint8_t readPad() {
    using namespace course;
    static const uint8_t WAY[4][3] = {{RIGHT_BUTTON, P_PX | P_NY, P_PX}, {LEFT_BUTTON, P_PY | P_NX, P_NX},
                                      {DOWN_BUTTON, P_PX | P_PY, P_PY}, {UP_BUTTON, P_NX | P_NY, P_NY}};
    uint8_t p = chgame.pressed(A_BUTTON) ? P_TURBO : 0;
    for (const uint8_t *w : WAY) if (chgame.pressed(w[0])) p |= w[1 + savegame::s.pad];
    return p;
}

#if CHGAME_DEBUG && defined(CHSIM)
// A recorded run played back (debug, the simulator): the engine's pads (P_
// bits), one a tick; `R` loads and starts it. Bit 32 toggles the view, as
// SELECT does (the recordings' camera work).
static uint8_t replay[8192];
static uint16_t replayN, replayAt;
static bool replaying;

static uint8_t replayPad() {
    uint8_t b = replayAt < replayN ? replay[replayAt++] : 0;
    if (b & 32) {
        savegame::s.zoom ^= 1;
        iso::setZoom(savegame::s.zoom);
        iso::follow(g, YOU, true);
    }
    return b & 31;
}
#endif

// The title's marble: a gentle push toward the route's next point (the first
// course has no jumps and wants no better driver).
static uint8_t push(int32_t to, int32_t v, bool neg) {
    int32_t d = fix::clamp(to * 8, -150, 150) - (neg ? -v : v);
    return d > 12 ? 1 : d < -12 ? 4 : 0;                    // (P_NX is P_PX * 4, and so in y)
}
static uint8_t titlePad() {
    const course::Marble &m = g.m[YOU];
    uint8_t w = m.steer < g.L->nroute ? m.steer : (uint8_t)(g.L->nroute - 1);
    return (uint8_t)(push(course::routeX(g, w) - (m.x >> 8), m.vx, m.neg & 1) * course::P_PX |
                     push(course::routeY(g, w) - (m.y >> 8), m.vy, m.neg & 2) * course::P_PY);
}

static void worldTick(bool control, bool events = true) {
    uint8_t you = scr == TITLE ? titlePad() : 0;
#if CHGAME_DEBUG
    if (control) you = autopilot ? course::aiPad(g, YOU, 255) : readPad();
#if defined(CHSIM)
    if (control && replaying) you = replayPad();
#endif
#else
    if (control) you = readPad();
#endif
    if ((you & course::P_TURBO) && !turboHeld) sfx(Sfx::TURBO);
    turboHeld = you & course::P_TURBO;
    course::tick(g, you);
    if (events) showEvents();
    if (g.m[YOU].state != course::M_PIPE) iso::follow(g, YOU, false);
}

static void playUpdate() {
    if (chgame.justPressed(START_BUTTON)) { scr = PAUSE; cursor = 0; sfx(Sfx::SELECT); return; }
    if (hitstop) { hitstop--; return; }
    worldTick(true);
    courseT++;
    {
        int x, y;
        const course::Marble &m = g.m[YOU];
        if ((turboHeld || m.vx + m.vy > 360) && (courseT & 1) && m.state == course::M_PLAY &&
            iso::screenOf(course::px(g, YOU), course::py(g, YOU), course::pz(g, YOU) + 7, x, y))
            pop::trail(x, y, AQUA);
    }
    if (g.m[YOU].state == course::M_DONE) { goalReached(); return; }
    // the clock: frozen while the time star holds the marble
    if (!g.star && ++clockAcc >= 70 && !(g.ticks & 7)) {
        clockAcc = (uint8_t)(clockAcc - 70);
        if (clock) clock--;
        if (clock <= 10 && clock) { sfx(Sfx::TICK); if (clock == 10) neon::setCycle(neon::STROBE); }
        if (!clock) endRace(false, 1);
    }
}

static void introUpdate() {
    phaseT++;
    if (phaseT < 120 && chgame.justPressed(A_BUTTON)) phaseT = 120;
    if (phaseT <= 120) {
        // from the goal back up the course to the start
        int e = fx::ease(fx::IN_OUT, phaseT, 120);
        const course::Marble &m = g.m[YOU];
        int32_t x = panX0 + (((m.x >> 8) - panX0) * e) / 256, y = panY0 + (((m.y >> 8) - panY0) * e) / 256;
        int32_t h = panH0 + (((m.h >> 8) - panH0) * e) / 256;
        iso::lookAt(g, x, y, h, true);
    }
    if (phaseT == 120 || phaseT == 150 || phaseT == 180) sfx(Sfx::COUNT3);
    if (phaseT == 210) { sfx(Sfx::GO); scr = PLAY; }
}

static void goalsUpdate() {
    phaseT++;
    worldTick(false);
    // the time bonus: 100 a second left, counted up
    uint16_t want = (uint16_t)(clock * 100);
    if (phaseT > 30 && bonusShown < want) {
        uint16_t step = want - bonusShown > 300 ? 300 : (uint16_t)(want - bonusShown);
        bonusShown = (uint16_t)(bonusShown + step);
        score += step;
        if ((phaseT & 3) == 0) audio::sfx(Sfx::TICK, 4);
    }
    if (phaseT > 200 || (phaseT > 60 && chgame.justPressed(A_BUTTON))) {
        score += want - bonusShown;
        bonusShown = want;
        if (savegame::s.mode == 1) endRace(true, 2);
        else if (cur + 1 < course::NLEVELS) startCourse((uint8_t)(cur + 1));
        else endRace(true, 0);
    }
}

// ------------------------------------------------------------------ drawing

static void hudTop(uint32_t frame) {
    remapRect(0, 0, 128, 11, DARKER);
    // the clock, big; the course; the score
    const char *n = num("", clock);
    text35x2(64 - text35x2Width(n) / 2, 0, n, clock <= 10 && ((frame >> 3) & 1) ? HOT : WHITE);
    text35(3, 3, num("C", cur + 1), AQUA);
    n = num("", (int32_t)score);
    text35(125 - text35Width(n), 3, n, GOLD);
}

static void playRender(uint32_t frame) {
    iso::draw(g, SHOW, frame);
    fx::drawFloats();
    dbg::prof(3);
    hudTop(frame);
    dbg::prof(4);
    if (scr == PLAY && courseT < 40) hud::neonTitle("GO!", 64, 18, 4);
    if (scr == GOALS && phaseT > 30) {
        panel(14, 88, 100, 13, 2, NIGHT, VIOLET);
        centred(num("TIME BONUS ", bonusShown), 92, GOLD);
    }
    fx::drawBanner();
    fx::applyShake(0, 128, INK);
    dbg::prof(5);
}

static void introRender(uint32_t frame) {
    iso::draw(g, SHOW, frame);
    hudTop(frame);
    panel(20, 98, 88, 27, 2, NIGHT, VIOLET);
    centred(num("COURSE ", cur + 1), 102, AQUA);
    centred(course::LEVELS[cur].name, 110, WHITE);
    char buf[24], *p = buf;
    *p++ = (course::LEVELS[cur].flags & course::LF_SET) || savegame::s.mode ? ' ' : '+';
    p = fmtInt(p, course::courseTime(cur, savegame::s.level));
    fmtStr(p, " SEC");
    centred(buf, 118, GOLD);
    if (phaseT >= 120) {
        static const char *const N[3] = {"3", "2", "1"};
        uint8_t k = (uint8_t)((phaseT - 120) / 30);
        if (k < 3) hud::neonTitle(N[k], 64, 16, 5);
    }
}

// ------------------------------------------------------------------ title & menu

static const char *const MODES[2] = {"RACE", "PRACTICE"};
static const char *const LEVELS_TXT[2] = {"EASY", "CLUB"};
static const char *const PADS[2] = {"SCREEN", "GRID"};

// The cover's lettering, its two words one over the other.
__attribute__((noinline)) static void lettering(int y) {
    hud::logo(LOGO, y);
    hud::logo(LOGO2, y + 21);
}

static void toTitle() {
    course::load(g, 0);
    neon::begin(neon::TEAL_FELT);
    iso::begin();
    iso::setZoom(true);
    iso::follow(g, YOU, true);
    scr = TITLE;
    phaseT = 0;
}

// The title: a marble rolling down the first course, silent, under the
// cover's lettering; a little after the goal it starts again.
static void titleUpdate() {
    worldTick(false, false);
    if (g.m[YOU].state == course::M_DONE && ++phaseT > 90) toTitle();
}

static void titleRender(uint32_t frame) {
    iso::draw(g, BACKDROP, frame);
    remapRect(0, 0, 128, 46, DARKER);
    gfx_hline(0, 46, 128, FX_A);
    lettering(5);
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
        case 0: s.mode ^= 1; break;
        case 1: s.course = (uint8_t)((s.course + course::NLEVELS + d) % course::NLEVELS); if (!s.mode) s.mode = 1; break;
        case 2: s.level ^= 1; break;
        case 3: s.pad ^= 1; break;
        case 4: s.sound ^= 1; audio::setOn(s.sound); break;
        }
    }
    if (chgame.justPressed(A_BUTTON) && cursor == 5) { sfx(Sfx::SELECT); saveDue = true; newRace(); }
    else if (chgame.justPressed(A_BUTTON)) { cursor = 5; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(B_BUTTON)) { saveDue = true; toTitle(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t frame) {
    gfx_clear(NIGHT);
    lettering(3);
    Settings &s = savegame::s;
    char cbuf[20], *p = cbuf;
    if (s.mode) { p = fmtInt(p, s.course + 1); *p++ = ' '; fmtStr(p, course::LEVELS[s.course].name); }
    else fmtStr(p, "ALL 6");
    const char *val[6] = {MODES[s.mode], cbuf, LEVELS_TXT[s.level], PADS[s.pad], s.sound ? "ON" : "OFF", ""};
    static const char *const LABEL[6] = {"MODE", "COURSE", "LEVEL", "PAD", "SOUND", "PLAY!"};
    for (uint8_t i = 0; i < 6; i++) {
        int y = 47 + i * 11;
        bool on = cursor == i;
        int t = y - 3 - (i == 5), h = i == 5 ? 14 : 11;      // PLAY! is twice as tall
        if (on) { fillRound(4, t, 120, h, 2, PLUM); roundRect(4, t, 120, h, 2, FX_A); }
        if (i == 5) {
            text35x2(64 - text35x2Width("PLAY!") / 2, y - 2, "PLAY!", on ? GOLD : AQUA);
            continue;
        }
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], AQUA);
    }
    text35(4, 114, num("HI ", (int32_t)s.hiscore), GOLD);
    char buf[24];
    uint8_t c = s.mode ? s.course : 0;
    p = fmtStr(buf, "BEST C");
    p = fmtInt(p, c + 1);
    *p++ = ' ';
    if (s.best[c]) fmtInt(p, s.best[c] / 10);
    else fmtStr(p, "--");
    text35(4, 121, buf, GOLD);
}

// ------------------------------------------------------------------ pause & over

static void pauseUpdate() {
    if (chgame.repeat(UP_BUTTON)) { cursor = (uint8_t)((cursor + 2) % 3); sfx(Sfx::CURSOR); }
    if (chgame.repeat(DOWN_BUTTON)) { cursor = (uint8_t)((cursor + 1) % 3); sfx(Sfx::CURSOR); }
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        switch (cursor) {
        case 0: scr = PLAY; break;
        case 1: newRace(); break;
        case 2: neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(24, 34, 80, 50, 3, NIGHT, VIOLET);
    static const char *const ITEMS[3] = {"RESUME", "RESTART", "QUIT"};
    for (uint8_t i = 0; i < 3; i++) {
        int y = 42 + i * 12;
        centred(ITEMS[i], y, cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    phaseT++;
    if (phaseT < 200) worldTick(false, false);
    if (phaseT > 40 && chgame.justPressed(A_BUTTON)) { neon::setCycle(neon::SWEEP); sfx(Sfx::SELECT); newRace(); }
    if (phaseT > 40 && chgame.justPressed(B_BUTTON)) { neon::setCycle(neon::SWEEP); scr = MENU; cursor = 0; }
}

static void overRender(uint32_t frame) {
    iso::draw(g, BACKDROP, frame);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    panel(8, 58, 112, 62, 3, NIGHT, overWhy == 1 ? HOT : AQUA);
    char buf[28], *p;
    p = fmtStr(buf, "COURSES ");
    p = fmtInt(p, cleared);
    if (savegame::s.mode == 0) { *p++ = '/'; p = fmtInt(p, course::NLEVELS); }
    *p = 0;
    text35(14, 64, buf, WHITE);
    text35(80, 64, num("LOST ", deaths), deaths ? HOT : CHROME);
    text35(14, 73, overWhy == 2 ? num("TIME ", courseT / 60) : num("CLOCK ", clock), GOLD);
    if (newBest && overWhy == 2) text35(70, 73, "NEW BEST!", (frame >> 3) & 1 ? GOLD : WHITE);
    text35x2(14, 83, num("SCORE ", (int32_t)score), newHi && ((frame >> 3) & 1) ? GOLD : WHITE);
    centred(newHi ? "NEW HI SCORE!" : num("HI ", (int32_t)savegame::s.hiscore), 98, GOLD);
    if (phaseT > 40) centred("A AGAIN  B MENU", 109, (frame >> 4) & 1 ? WHITE : CHROME);
    fx::drawBanner();
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    toTitle();
}

void update() {
    neon::tick();
    fx::update();
    pop::update();
    if (scr >= INTRO && scr <= PAUSE && chgame.justPressed(SELECT_BUTTON)) {
        // SELECT: the original's framing (the whole width) or closer
        savegame::s.zoom ^= 1;
        iso::setZoom(savegame::s.zoom);
        if (scr != INTRO) iso::follow(g, YOU, true);
        sfx(Sfx::CURSOR);
        saveDue = true;
    }
    switch (scr) {
    case TITLE:
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { scr = MENU; cursor = 5; sfx(Sfx::SELECT); }
        else titleUpdate();
        break;
    case MENU: menuUpdate(); break;
    case INTRO: introUpdate(); break;
    case PLAY: playUpdate(); break;
    case GOALS: goalsUpdate(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    default: break;
    }
}

#if CHGAME_DEBUG && defined(CHSIM)
static int32_t reviewTop = 9743;        // a slice of the whole course, for its picture (command q)
#endif

void render(uint32_t frame) {
#if CHGAME_DEBUG && defined(CHSIM)
    if (reviewTop != 9743) {
        // lookAt puts a point 56 px down the screen (78 on a course that climbs)
        int32_t at = (reviewTop + ((g.L->flags & course::LF_UP) ? 78 : 56)) * 2;
        iso::lookAt(g, at, at, 0, true);
        iso::draw(g, BACKDROP, 0);
        return;
    }
#endif
    if (saveDue) { saveDue = false; savegame::store(); }
    switch (scr) {
    case TITLE: titleRender(frame); break;
    case MENU: menuRender(frame); break;
    case INTRO: introRender(frame); break;
    case PLAY: case GOALS: playRender(frame); break;
    case PAUSE: pauseRender(frame); break;
    case OVER: overRender(frame); break;
    default: break;
    }
}

#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[80], *p = buf;
    switch (cmd) {
    case 'H':       // state: screen course clock marble route-point course-ticks score lost x y h
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, cur); *p++ = ' ';
        p = fmtInt(p, clock); *p++ = ' ';
        p = fmtInt(p, g.m[YOU].state); *p++ = ' ';
        p = fmtInt(p, g.m[YOU].steer); *p++ = ' ';
        p = fmtInt(p, courseT); *p++ = ' ';
        p = fmtInt(p, (int32_t)score); *p++ = ' ';
        p = fmtInt(p, deaths); *p++ = ' ';
        p = fmtInt(p, g.m[YOU].x >> 8); *p++ = ' ';
        p = fmtInt(p, g.m[YOU].y >> 8); *p++ = ' ';
        p = fmtInt(p, g.m[YOU].h >> 8); fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, R<n> a race from course n's intro, Q<n> straight into course n, P<n> practice
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') toTitle();
        else if (args[0] == 'M') { scr = MENU; cursor = 0; }
        else if (args[0] == 'R' || args[0] == 'Q' || args[0] == 'P') {
            uint8_t n = (uint8_t)(args[1] >= '1' && args[1] <= '6' ? args[1] - '1' : 0);
            savegame::s.mode = args[0] == 'P' ? 1 : 0;
            savegame::s.course = n;
            newRace();
            if (n && args[0] != 'P') { clock = 60; startCourse(n); }
            if (args[0] == 'Q') { scr = PLAY; iso::follow(g, YOU, true); }
        }
        return true;
    case 'C':       // autopilot: C1 on, C0 off (scripts play whole races)
        autopilot = args[0] != '0';
        return true;
    case 'W': {     // warp the player near the goal (the route's last points)
        uint8_t k = (uint8_t)(g.L->nroute > 3 ? g.L->nroute - 3 : 0);
        course::Marble &m = g.m[YOU];
        m.cp = k;
        m.steer = (uint8_t)(k + 1);
        m.x = course::routeX(g, k) * 256;
        m.y = course::routeY(g, k) * 256;
        course::Floor f;
        if (course::floorAt(g, m.x, m.y, f)) m.h = f.h;
        m.vx = m.vy = 0;
        iso::follow(g, YOU, true);
        return true;
    }
    case 'G': {     // go: put the marble at x y (units), at rest
        const char *q = args;
        int32_t x = (int32_t)dbg::parseNum(q, 10);
        while (*q && *q != ' ') q++;
        int32_t y = (int32_t)dbg::parseNum(q, 10);
        course::Marble &m = g.m[YOU];
        course::Floor f;
        if (course::floorAt(g, x * 256, y * 256, f)) {
            m.x = x * 256; m.y = y * 256; m.h = f.h;
            m.vx = m.vy = 0; m.ground = 1; m.state = course::M_PLAY;
        }
        iso::follow(g, YOU, true);
        return true;
    }
    case 'T':       // set the clock (seconds)
        clock = (uint8_t)dbg::parseNum(args, 10);
        return true;
    case 'X':       // break the player's marble: up high and let go
        g.m[YOU].ground = 0;
        g.m[YOU].h += 60 * 256;
        g.m[YOU].vz = -128;
        g.m[YOU].air = 0;
        return true;
#if defined(CHSIM)
    case 'q':       // q<y>: only the course, a screen from y px down it (256 is its first corner), in the original's framing; q9999 ends it
        reviewTop = dbg::parseNum(args, 10) - 256;
        iso::setZoom(false);
        return true;
    case 'R':       // a replay: R C clear, R A <hex bytes> append, R G play from its start, R S stop
        if (args[0] == 'C') replayN = 0;
        else if (args[0] == 'G') { replayAt = 0; replaying = true; }
        else if (args[0] == 'S') replaying = false;
        else if (args[0] == 'A') {
            for (const char *q = args + 1; *q && q[1]; ) {
                if (*q == ' ') { q++; continue; }
                auto hex = [](char c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; };
                if (replayN < sizeof replay) replay[replayN++] = (uint8_t)(hex(q[0]) * 16 + hex(q[1]));
                q += 2;
            }
        }
        return true;
#endif
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
