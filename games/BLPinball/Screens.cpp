// BLPinball's screens (Screens.h).
#pragma GCC optimize("Os")
#include "Screens.h"
#include <CHGame.h>
#include <string.h>
#if defined(CHSIM) && defined(FLOW_TRACE)
#include <cstdio>
#endif
#include "config.h"
#include "Fx.h"
#include "Pin.h"
#include "UiState.h"
#include "Goals.h"
#include "Marquee.h"
#include "Board.h"
#include "ImpactFx.h"
#include "Sounds.h"
#include "Save.h"
#include "Card.h"
#include "Text.h"
#include "src/kit/Neon.h"
#include "src/kit/Hud.h"
#include "src/kit/Pop.h"
#ifdef CHSIM
#include "sim.h"
#endif

namespace screens {

using pin::Game;

// Keep protocol screen IDs stable; 2 was the removed versus card.
enum Scr : uint8_t { TITLE, MENU, PLAY=3, PAUSE, OVER, ENTRY, CARD, OPTIONS };
enum Phase : uint8_t { BALL, BETWEEN_BALLS };

static Scr scr = TITLE;
static Phase phase = BALL;
static Game g;
static pin::Ai ai;
static board::Camera cam = {128,false};
static uint16_t phaseT;
static uint8_t cursor;
static impactfx::State impactFx;
#if CHGAME_DEBUG
static uint16_t drainBursts;            // QA: drain sprays shown (capture_sprites.py)
#endif
static uint8_t autopilot;               // debug: the AI plays the ball (skill)
#if CHGAME_DEBUG
static uint8_t capturePull;             // host-calibrated launch; never in release
#endif
#if defined(CHSIM) && CHGAME_DEBUG
static int16_t reviewTop = -1; // Native art export only; absent from hardware builds.
#endif
static uint8_t strobeT;
static char announcement[24];
static uint8_t announcementT;
// Bumpers and slings in a row climb in pitch and in sparks (a chain).
static uint8_t chain, chainT;
// The plunger listens only to a press made on the table (not the one that closed a card).
static bool plungeFresh;
static uint16_t laneT;                  // ticks your ball has waited on the plunger
static uint32_t seed = 4242;
// the high-score initials
static bool entryDue;
static uint8_t entryPos, entryRank;
static char entryName[4] = "AAA";
// Saving uses CHGfx's chunk buffers: only between gfx_wait() and the next flush (render).
static bool saveDue;

static void sfx(Sfx s) { audio::sfx(s); }

// Menus and initials use the same wrapping up/down selection. Letters rise
// on UP; menu rows run downward. Opposing inputs leave the choice unchanged.
static uint8_t cycleChoice(uint8_t value,uint8_t count,bool letters=false) {
    bool up=chgame.repeat(UP_BUTTON), down=chgame.repeat(DOWN_BUTTON);
    if(up || down) {
        int d=(int)down-(int)up;
        value=(uint8_t)((value+count+(letters?-d:d))%count);
        sfx(Sfx::CURSOR);
    }
    return value;
}

// "1,234,560"
static char *fmtScore(char *p, uint32_t v) {
    char t[13];  // UINT32_MAX is 4,294,967,295 including separators.
    uint8_t n = 0;
    do {
        if (n && n % 4 == 3) t[n++] = ',';
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

static char *fmtK(char *p, uint32_t v) {
    if (v >= 1000000) { p = fmtInt(p, (int32_t)(v / 1000000)); *p++ = 'M'; }
    else { p = fmtInt(p, (int32_t)(v / 1000)); *p++ = 'K'; }
    *p = 0;
    return p;
}

// Text centred on the screen.
static void mid(int y, const char *t, uint8_t c) { text35(64 - text35Width(t) / 2, y, t, c); }
static void mid2(int y, const char *t, uint8_t c) { text35x2(64 - text35x2Width(t) / 2, y, t, c); }
// Text ending at x.
static void right(int x, int y, const char *t, uint8_t c) { text35(x - text35Width(t), y, t, c); }

// ------------------------------------------------------------------ flow

static void newGame() {
    seed = seed * 1103515245u + 12345u + chgame.frameCount;
    pin::newGame(g, savegame::s.level, seed);
    board::clearTrails();
    pin::aiReset(ai, seed ^ 0x5A5A);
    impactFx.clear(); fx::clear();
    pop::clear();
    plungeFresh = false;
    laneT = 0;
    neon::begin(savegame::s.table ? neon::ARENA : neon::VIOLET_FELT);
    if(card::ready()) card::palette(savegame::s.table);
    neon::setCycle(neon::SWEEP);
    pin::startBall(g);
    phase = BALL;
    phaseT = 0;
    chain = chainT = strobeT = 0;
    announcementT=0;
    cam = {(int16_t)board::paddleLimit(),false};
    scr = PLAY;
}

// The browser reuses the game storage, with no live ball or stale table state.
static void tableBrowser() {
    pin::newGame(g,savegame::s.level,seed);
    board::clearTrails();
    board::topCam(cam);
    impactFx.clear(); fx::clear(); pop::clear();
    neon::setCycle(neon::SWEEP);
    phase=BALL; phaseT=0;
    scr=MENU;
}

static void endGame() {
    entryDue = savegame::rank(g.p.score) < NHI;
    saveDue = true;
    phaseT = 0;
    scr = OVER;
    fx::banner(entryDue?text::HIGH_SCORE:text::GAME_OVER,fx::B_RAINBOW,40,255);
    pop::fountain(64,70,30);
    neon::setCycle(neon::STROBE);
    sfx(Sfx::WIN);
    audio::led(audio::LED_PARTY);
}

static void startEntry() {
    entryDue=false;
    entryRank = savegame::rank(g.p.score);
    entryPos = 0;
    entryName[0] = entryName[1] = entryName[2] = 'A';
    scr = ENTRY;
    phaseT = 0;
}

// ------------------------------------------------------------------ the show

static bool at(const pin::Ev &e, int &x, int &y) { return board::screenOf(cam, e.x, e.y, 20, x, y); }

static void floatPts(const pin::Ev &e, uint8_t col) {
    int x, y;
    if (!e.pts || !at(e, x, y)) return;
    char buf[10], *p = buf;
    *p++ = '+';
    if (e.pts >= 10000) fmtK(p, (uint32_t)e.pts);
    else fmtInt(p, e.pts);
    fx::floatText(buf, x - 6, y - 6, col);
}

static void announce(const char *t,uint8_t hold) {
    strncpy(announcement,t,sizeof announcement-1);
    announcement[sizeof announcement-1]=0;announcementT=hold;
}
static void ban(const char *t, fx::BannerStyle st, uint8_t hold) {
    announce(t,hold);fx::banner(t, st, 60, hold);
}

// The big ones: a rainbow banner, its sound, a shake, a flash, the strobe.
static void bigMoment(const char *t, Sfx s, uint8_t extra) {
    announce(t,(uint8_t)(50+extra*10));
    fx::banner(t, fx::B_RAINBOW, 56, (uint8_t)(50 + extra * 10));
    sfx(s);
    fx::shake(16, 3);
    pal::flash(NIGHT, 0x95F, 8);
    neon::setCycle(neon::STROBE);
    strobeT = 60;
}


// Each event's pop: dots (| 0x80: the rainbow, any where), speed, colour (in EvType order).
static const uint8_t POPS[][3] = {
    {5, 18, HOT}, {3, 18, WHITE}, {5, 16, GOLD}, {10, 28, GOLD},            // bumper sling target bank
    {4, 14, AQUA}, {10, 28, AQUA}, {0, 0, 0}, {8, 24, WHITE},              // lane lanes spin loop
    {8, 24, VIOLET}, {3, 10, VIOLET}, {6, 12, GOLD}, {12, 30, GOLD},       // ramp ramp-fail scoop lock
    {0x80 | 16, 0, 0}, {0x80 | 24, 0, 0}, {12, 30, FX_A}, {0x80 | 24, 0, 0}, // multiball jackpot mode-start mode-done
    {0, 0, 0}, {0, 0, 0}, {0x80 | 16, 0, 0}, {0, 0, 0},                     // mode-fail champion skill launch
    {10, 26, WHITE}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {3, 16, WHITE},       // drain save warn tilt flip
};

static void showEvents() {
    char buf[16];
    for (uint8_t i = 0; i < g.nev; i++) {
        const pin::Ev &e = g.ev[i];
        impactFx.hit(e);
        int x = 64, y = 64;
        bool on = at(e, x, y);
        // Celebrate the paid switch. Do not dispatch a second scoring event.
        bool jackpot=g.multiball && (pin::machine.id==127 ?
            (e.type==pin::E_BANK && e.arg==0 && e.pts>=40000) :
            pin::devices.nRoutes ? (e.type==pin::E_RAMP && e.pts>=40000) :
            (e.type==pin::E_TARGET && e.pts>=12500));
        switch (jackpot ? pin::E_JACKPOT : e.type) {
        case pin::E_BUMPER:
        case pin::E_SLING: {
            if (chainT) { if (chain < 12) chain++; } else chain = 0;
            chainT = 50;
            bool bump = e.type == pin::E_BUMPER;
            audio::sfx(bump ? Sfx::BUMPER : Sfx::SLING, chain);
            fx::shake(4, 1);
            if (bump) floatPts(e, GOLD);
            break;
        }
        case pin::E_TARGET:
            sfx(Sfx::TARGET);
            floatPts(e, GOLD);
            break;
        case pin::E_BANK: ban("BANK CLEAR", fx::B_GOLD, 40); floatPts(e,GOLD); break;
        case pin::E_LANE: sfx(Sfx::LANE); floatPts(e, AQUA); break;
        case pin::E_LANES: floatPts(e, AQUA); break;
        case pin::E_SPIN: sfx(Sfx::SPIN); floatPts(e, CHROME); break;
        case pin::E_RAMP: sfx(Sfx::RAMP); floatPts(e,GOLD); break;
        case pin::E_RAMP_FAIL:
            // a ramp shot that fell short: a nod, much less than the real thing
            if (on) fx::floatText(text::CLOSE, x < 16 ? 4 : x - 12, y - 8, CHROME);
            sfx(Sfx::DENY);
            break;
        case pin::E_SCOOP: sfx(Sfx::SCOOP); floatPts(e,GOLD); break;
        case pin::E_KICKOUT: sfx(Sfx::KICK); break;
        case pin::E_LOCK: {
            char *p = fmtStr(buf, text::BALL);
            p = fmtInt(p, e.arg); fmtStr(p, text::LOCKED);
            ban(buf, fx::B_GOLD, 60);
            break;
        }
        case pin::E_MULTIBALL:
            bigMoment(text::MULTIBALL, Sfx::MULTIBALL, 4);
            pop::fountain(64, 90, 24);
            break;
        case pin::E_JACKPOT:
            bigMoment(text::JACKPOT, Sfx::JACKPOT, 5);
            floatPts(e, FX_B);
            pop::fountain(64, 120, 16);
            break;
        case pin::E_MODE_START: {
            ban(pin::MODE_NAME[e.arg], fx::B_CYAN, 90);
            sfx(Sfx::MODE);
            break;
        }
        case pin::E_MODE_DONE: {
            char *p = fmtStr(buf,pin::MODE_NAME[e.arg]);
            fmtStr(p," CLEAR");
            bigMoment(buf, Sfx::JACKPOT, 4);
            floatPts(e, FX_B);
            break;
        }
        case pin::E_MODE_FAIL:
            // one shot short of the goal is a near miss, not a flat TIME UP
            ban(g.modeCount + 1 >= pin::machine.modeGoal[e.arg] ? text::SO_CLOSE : text::TIME_UP, fx::B_RED, 50);
            sfx(Sfx::DENY);
            break;
        case pin::E_CHAMPION:
            bigMoment(text::CHAMPION, Sfx::WIN, 6);
            pop::fountain(64, 90, 30);
            pop::rainbow(64, 60, 16);
            break;
        case pin::E_LAUNCH: sfx(Sfx::LAUNCH); break;
        case pin::E_FLIP:
            // a flipper meeting the ball: sparks and a kick, by how hard
            if (e.pts < 5000) on = false;
            if (e.pts > 9000) fx::shake(4, 1);
            break;
        case pin::E_DRAIN:
            // The ball hits the floor below the screen: a thud, a jolt, a spray
            // up from the bottom edge where it left.
            y = 124; on = x >= 0 && x < 128;
            sfx(Sfx::DRAIN); fx::shake(12, 3);
#if CHGAME_DEBUG
            ++drainBursts;
#endif
            break;
        case pin::E_SAVE:
            ban(text::BALL_SAVED, fx::B_CYAN, 60);
            sfx(Sfx::SAVE);
            break;
        case pin::E_WARN: ban(text::DANGER, fx::B_RED, 40); sfx(Sfx::WARN); fx::shake(10, 3); break;
        case pin::E_TILT:
            ban(text::TILT, fx::B_RED, 120);
            sfx(Sfx::TILT);
            fx::shake(20, 4);
            pal::flash(NIGHT, 0xF00, 12);
            break;
        case pin::E_MODE_LIT:
            // The next shot challenge waits at the scoop.
            ban(text::MODE_LIT, fx::B_GOLD, 60);
            sfx(Sfx::MODE);
            break;
        default: break;
        }
        // the pops: one colour, sized to the event; the rainbow for the big ones
        if (e.type < sizeof(POPS) / 3) {
            const uint8_t *q = POPS[e.type];
            uint8_t n = q[0], c = q[2];
            if (n & 0x80) pop::rainbow(x < 24 ? 24 : x > 104 ? 104 : x, y, (uint8_t)(n & 0x7F));
            else if (n && on) {
                if (e.type <= pin::E_SLING) n = (uint8_t)(n + chain / 3);
                if (e.type == pin::E_BUMPER && e.arg == 2) c = AQUA;
                pop::burst(x, y, n, q[1] + chain, c);
            }
        }
    }
}

// ------------------------------------------------------------------ play

static bool laneWaiting() {
    for (uint8_t i = 0; i < pin::MAXB; i++) if (pin::inLane(g.balls[i])) return true;
    return false;
}

static uint8_t humanKeys() {
    uint8_t k = 0;
    if (chgame.anyPressed(LEFT_BUTTON | B_BUTTON)) k |= pin::K_LEFT;
    if (chgame.anyPressed(RIGHT_BUTTON | A_BUTTON)) k |= pin::K_RIGHT;
    if (!chgame.anyPressed(A_BUTTON | DOWN_BUTTON)) plungeFresh = true;
    else if (plungeFresh) k |= pin::K_PLUNGE;
    if (chgame.pressed(UP_BUTTON)) {
        // UP bumps the cabinet; with the d-pad held left or right, from that side
        k |= pin::K_NUDGE;
        if (chgame.pressed(LEFT_BUTTON)) k |= pin::K_SIDE_L;
        else if (chgame.pressed(RIGHT_BUTTON)) k |= pin::K_SIDE_R;
    }
    if (chgame.justPressed(LEFT_BUTTON | B_BUTTON | RIGHT_BUTTON | A_BUTTON)) sfx(Sfx::FLIP);
    if (chgame.justPressed(UP_BUTTON)) fx::shake(5, 2);
    return k;
}

static void updateCam() {
    int old=cam.top;
    board::track(cam,g);
    int dy=old-cam.top;
    if(dy) { pop::scroll(dy);fx::scrollTable(dy); }
}

static void ballTick() {
    // a ball not out of the lane after 5 s launches itself (a newcomer who only taps A still plays)
    if (!autopilot && !g.saveArmed && !g.autoLaunch && ++laneT > 300) { g.autoLaunch = 40; laneT = 0; }
    if (chainT) chainT--;
    uint8_t keys = autopilot ? pin::aiKeys(g,ai,autopilot) : humanKeys();
#if CHGAME_DEBUG
    if(autopilot && capturePull && laneWaiting() && !g.autoLaunch)
        keys=(keys & ~pin::K_PLUNGE) | (g.plunger<capturePull?pin::K_PLUNGE:0);
#endif
    if(autopilot && (keys & ~g.keys & (pin::K_LEFT | pin::K_RIGHT))) sfx(Sfx::FLIP);
    bool wasMultiball=g.multiball;
    uint8_t oldPull=g.plunger;
    pin::tick(g,keys);
#if defined(CHSIM) && defined(FLOW_TRACE)
    if(g.prevKeys!=keys) fprintf(stderr,"button %u %u %u %d %d %u\n",g.ticks,keys,g.p.score,
        g.balls[0].x>>8,g.balls[0].y>>8,g.p.rules.flags);
#endif
    if(oldPull<255 && g.plunger==255)fx::shake(6,1);
    board::sampleTrails(g);
    if(!wasMultiball && g.multiball && g.nev<pin::MAXEV) {
        bool announced=false;
        for(uint8_t i=0;i<g.nev;i++)
            if(g.ev[i].type==pin::E_MULTIBALL || g.ev[i].type==pin::E_CHAMPION) announced=true;
        // Presentation only: do not redispatch this notification into SD rules.
        if(!announced) g.ev[g.nev++]={pin::E_MULTIBALL,0,pin::machine.scoopX,pin::machine.scoopY,0};
    }
    showEvents();
    // Continuous motion uses the table-space ribbon. Screen-space pop particles
    // are reserved for impacts/events; they would drift away during scrolling.
}

static void playUpdate() {
    phaseT++;
    if(announcementT)announcementT--;
    if (chgame.justPressed(START_BUTTON)) {
        // The A that closes the menu must not pull the plunger as well.
        scr = PAUSE; cursor = 0; plungeFresh = false; sfx(Sfx::SELECT); return;
    }
    if (strobeT && !--strobeT) neon::setCycle(neon::SWEEP);
    switch (phase) {
    case BALL:
        ballTick();
        if (pin::ballOver(g)) {
            pin::endBall(g);
            phase = BETWEEN_BALLS;
            phaseT = 0;
            impactFx.clear(); fx::clear();      // the drain's spray fades on its own
            neon::setCycle(neon::SWEEP);
        }
        break;
    case BETWEEN_BALLS:
        if (phaseT > 48 || (phaseT > 15 && chgame.justPressed(A_BUTTON))) {
            if (!pin::nextBall(g)) { endGame(); return; }
            pin::startBall(g);
            board::clearTrails();
            pin::aiReset(ai, seed + g.ticks);
            plungeFresh = false;
            laneT = 0;
            phase = BALL;
            phaseT = 0;
            sfx(Sfx::SELECT);
        }
        break;
    }
}

// ------------------------------------------------------------------ HUD


static uint8_t liveBalls() { return pin::ballsInPlay(g) + g.serve + g.ejects; }

static void multiballLabel(int x,int y,uint32_t frame) {
    char buf[16], *p=fmtStr(buf,text::MULTIBALL_2);
    *p++=' '; fmtInt(p,liveBalls());
    text35(x,y,buf,(frame&8)?FX_B:GOLD);
}

// Both views share the shot challenge, progress and seconds remaining.
static void modeBox(int x, int y, uint32_t frame, bool wide) {
    text35(x,y,pin::MODE_NAME[g.mode],board::modeColour(g.mode));
    char buf[24], *p=fmtInt(buf,g.modeCount); *p++='/';
    p=fmtInt(p,pin::machine.modeGoal[g.mode]); *p++=' ';
    p=fmtInt(p,(g.modeT+59)/60); *p++='S'; *p=0;
    text35(wide?x+62:x,wide?y:y+7,buf,g.modeT<300 && (frame&8)?HOT:GOLD);
    if(wide && g.multiball) {
        fmtStr(fmtInt(buf,liveBalls()),"B");
        right(126,y,buf,AQUA);
    }
}

// The scoop's next reward: a lock or a shot challenge.
static const char *scoopPrize(char *buf) {
    const pin::Player &p = g.p;
    if (g.tilted || g.multiball || pin::devices.rulesMode) return nullptr;
    if (p.locks) return fmtStr(buf, text::SCOOP_LOCK), buf;
    if (p.modeLit && g.mode == pin::NO_MODE) return fmtStr(fmtStr(buf, text::SCOOP), pin::MODE_NAME[pin::nextMode(p)]), buf;
    return nullptr;
}

static void bankProgress(char *buf) {
    char *p=fmtStr(buf,"BANK ");
    for(uint8_t i=0;i<pin::devices.nBanks;i++) {
        if(i) *p++=' ';
        uint8_t mask=pin::devices.bankMask[i];
        p=fmtInt(p,__builtin_popcount((unsigned)(g.p.targets&mask))); *p++='/';
        p=fmtInt(p,__builtin_popcount((unsigned)mask));
    }
}

static void kickbackStatus(char *buf) {
    char *p=fmtStr(buf,"KICK ");
    *p++=(g.p.kickbackMask&1)?'L':'-';
    *p++=(g.p.kickbackMask&2)?'R':'-'; *p=0;
}

// Two diamonds, then the scoop. Read live counts directly from the
// qualifying SD clauses, including distinct drops still down in a bank.
static bool objectiveLine(char *buf,uint8_t bit) {
    const pin::Rule *r=multiballQualifier(bit);
    if(!r || card::index()>=sizeof goals/sizeof *goals) return false;
    char *p=fmtStr(buf,goals[card::index()][bit-1]);
    if(g.p.rules.flags&bit) fmtStr(p," DONE");
    else {
        int have=0,need=1;
        if(r->event==pin::E_BANK && r->arg<pin::devices.nBanks) {
            unsigned mask=pin::devices.bankMask[r->arg];
            have=__builtin_popcount(mask&g.p.targets);
            need=__builtin_popcount(mask);
        } else if(r->event==pin::E_LANES) {
            have=__builtin_popcount(g.p.lanes);
            need=pin::devices.nLanes;
        } else if(r->counter!=pin::RULE_ANY) {
            have=g.p.rules.counters[r->counter];need=r->threshold;
        }
        *p++=' ';p=fmtInt(p,have);*p++='/';fmtInt(p,need);
    }
    return true;
}

static bool multiballGoal(char *buf,bool caption) {
    if(g.multiball) return false;
    const pin::Rule *r=scoopMultiballGoal();
    if(!r) return false;
    if(scoopMultiballReady(g,*r)) fmtStr(buf,"SCOOP FOR MB");
    else if(caption && r->requireFlags==3 && objectiveLine(buf,(g.ticks/120)&1?2:1)) {}
    else {
        char *p=caption?fmtStr(buf,"MB "):buf;
        p=fmtInt(p,__builtin_popcount((unsigned)(g.p.rules.flags&r->requireFlags))); *p++='/';
        fmtInt(p,__builtin_popcount((unsigned)r->requireFlags));
    }
    return true;
}


static void overlayText(int x,int y,const char *t,uint8_t colour) {
    // Outline only the glyphs: the playfield remains visible between letters.
    text35(x-1,y,t,INK);text35(x+1,y,t,INK);
    text35(x,y-1,t,INK);text35(x,y+1,t,INK);
    text35(x,y,t,colour);
}

static void hudPlay(uint32_t frame) {
    char buf[24];fmtScore(buf,g.p.score);overlayText(2,2,buf,WHITE);
    fmtInt(fmtStr(buf,"BALL "),g.p.ball>3?3:g.p.ball);
    overlayText(126-text35Width(buf),2,buf,WHITE);
    if(!g.multiball && !g.autoLaunch && laneWaiting()) {
        const char *hint=g.plunger?"RELEASE TO SHOOT":"HOLD DOWN TO LAUNCH";
        overlayText(60-text35Width(hint)/2,118,hint,g.plunger==255?GOLD:WHITE);
    }
    if(g.plunger) {
        // The narrow launch gauge overlays cabinet rails, just like the score.
        gfx_fillRect(124,78,3,27,INK);
        int fill=1+g.plunger*23/255;
        gfx_vline(125,103-fill,fill,4);
        for(int y=79;y<=103;y+=6)gfx_pixel(126,y,6);
        if(g.plunger==255)gfx_pixel(125,79,WHITE);
    }
    {
        // The tilt bob, shown while it swings: gold, then red, near its ring.
        int bx=g.bob[0],by=g.bob[1],m=bx<0?-bx:bx,n=by<0?-by:by;
        if(n>m)m=n;
        if(m>250 && !g.tilted) {
            uint8_t c=m>800?HOT:m>550?GOLD:WHITE;
            gfx_fillCircle(120,16,5,c);gfx_fillCircle(120,16,4,INK);
            gfx_fillRect(119+bx*3/pin::TILT_RING,15-by*3/pin::TILT_RING,2,2,c);
        }
    }
    if(g.tilted)overlayText(2,11,text::TILT,HOT);
    else if(announcementT)overlayText(2,11,announcement,GOLD);
    else if(g.multiball) {
        char *p=fmtStr(buf,pin::machine.id==127?"TOP BANK":pin::devices.nRoutes?"RAMP":"DROPS");
        fmtStr(p," JACKPOT");
        overlayText(2,11,buf,(frame&8)?GOLD:WHITE);
    } else if((g.p.rules.flags&3)==3) {
        overlayText(2,11,"SCOOP FOR MB",(frame&16)?GOLD:WHITE);
    } else {
        for(uint8_t bit=1;bit<=2;bit++) if(objectiveLine(buf,bit))
              overlayText(bit==1?2:126-text35Width(buf),11,buf,g.p.rules.flags&bit?GOLD:WHITE);
    }
}

static void endBallPanel() {
    char buf[24], *p;
    overlayText(64-text35Width(text::END_OF_BALL)/2,49,text::END_OF_BALL,WHITE);
    p = fmtStr(buf, "SCORE ");
    fmtScore(p, g.p.score);
    overlayText(64-text35Width(buf)/2,59,buf,GOLD);
    if(g.tilted)overlayText(64-text35Width(text::TILTED)/2,70,text::TILTED,HOT);
}

static void playRender(uint32_t frame) {
    board::draw(cam, g, frame);
    pop::draw();
    impactFx.draw(cam,frame);
    board::drawFlippers(cam,g);
    fx::drawFloats();
    hudPlay(frame);
    // At the very top of the arch the ball may cross a HUD glyph.
    board::drawBalls(cam,g);
    if (phase == BETWEEN_BALLS) endBallPanel();
    // Every screen pixel belongs to the table; only outlined text overlays it.
    fx::applyShake(0, 128, INK);
}

// ------------------------------------------------------------------ title & menu

static const char *const LEVELS[3] = {"15 SEC", "10 SEC", "6 SEC"};
static const char *const TABLES[2] = {"NORMAL", "DARK"};

static void attract() {
    for(int i=0;i<12;i++)pal::setFx(2+i,titleInk[i]);
    scr=TITLE;
}

static void glint(int x,int y,int t) {
    if(t<0 || t>12)return;
    int r=t<=6?t:12-t;
    gfx_hline(x-r,y,r*2+1,WHITE);
    gfx_vline(x,y-r,r*2+1,WHITE);
    if(r>2) {
        gfx_pixel(x-1,y-1,7);
        gfx_pixel(x+1,y+1,7);
    }
}

// Up, each column hangs mirrored about the pin, lit from above as before.
static void flipper(bool right,bool up) {
    static const uint8_t ink[]={0,9,1,6};
    for(int c=0;c<24;c++) {
        uint8_t v[14],top=14,foot=0;
        for(uint8_t r=0;r<14;r++) {
            v[r]=(FLIPPER[r][c>>2]>>((c&3)*2))&3;
            if(v[r]) { if(top>r)top=r; foot=r; }
        }
        int y=up?117-top-foot:109;
        for(uint8_t r=top;r<=foot;r++)gfx_pixel(right?125-c:2+c,y+r,ink[v[r]]);
    }
    gfx_fillRect(right?119:6,112,3,3,4);
}

static void titleRender(uint32_t frame) {
    card::drawTitle();
    int t=frame%144;
    glint(49,15,t);
    glint(109,8,t-42);
    glint(82,30,t-76);
    glint(20,50,t-98);
    glint(116,72,t-116);
    // Two flippers beside PRESS A, over the picture's arrows: left, right, both.
    for(int i=0;i<2;i++) {
        gfx_fillRect(i?102:2,104,24,19,2);
        flipper(i,(unsigned)(t-20-i*24)<9 || (unsigned)(t-92)<9);
    }
    // Keep the wordmark in view while the per-table leaderboard cycles.
    if((frame%720)>=510 && savegame::scores()[0].score) {
        panel(10,3,108,42,3,2,5);
        mid(7,pin::machine.name,12);
        for(int i=0;i<4 && savegame::scores()[i].score;i++) {
            char buf[16];
            fmtScore(buf,savegame::scores()[i].score);
            text35(17,15+7*i,savegame::scores()[i].name,7);
            right(111,15+7*i,buf,WHITE);
        }
    }
}

static void menuUpdate() {
    int d = chgame.repeat(RIGHT_BUTTON) ? 1 : chgame.repeat(LEFT_BUTTON) ? -1 : 0;
    if (d) {
        sfx(Sfx::CURSOR);
        if(!card::select((uint8_t)((card::index()+card::count()+d)%card::count()))) { scr=CARD;return; }
        savegame::select(pin::machine.id); card::palette(savegame::s.table);
        tableBrowser();
    }
    if(chgame.justPressed(A_BUTTON)) { sfx(Sfx::SELECT); saveDue=true; newGame(); }
    else if(chgame.justPressed(START_BUTTON)) { scr=OPTIONS; cursor=0; sfx(Sfx::SELECT); }
    else if(chgame.justPressed(B_BUTTON)) { attract(); sfx(Sfx::CURSOR); }
}

static void menuRender(uint32_t) {
    card::drawStrategy();
    char buf[20];
    static const char *const tiers[]={"EASY","CLUB","EXPERT"};
    uint8_t grade=challenge[card::index()];
    text35(68,52,tiers[grade-1],SURF_LT);
    for(int i=0;i<3;i++)gfx_fillRect(94+4*i,55-i,3,2+i,i<grade?SURF_LT:SURF);
    char *p=fmtInt(buf,card::index()+1); *p++='/'; fmtInt(p,card::count());
    right(126,52,buf,CHROME);
    for(uint8_t bit=1;bit<=2;bit++) {
        int y=57+8*bit;
        text35(76,y,goals[card::index()][bit-1],WHITE);
        const pin::Rule *r=multiballQualifier(bit);
        if(!r)continue;
        uint8_t n=r->event==pin::E_BANK && r->arg<pin::devices.nBanks ?
            __builtin_popcount(pin::devices.bankMask[r->arg]) : r->counter!=pin::RULE_ANY ? r->threshold : 1;
        if(n>1) {
            fmtInt(fmtStr(buf,"X"),n);
            right(124,y,buf,SURF_LT);
        }
    }
    text35(76,81,"THEN SCOOP",GOLD);
    fmtScore(buf,savegame::scores()[0].score);
    if(text35Width(buf)<40)text35(68,95,"BEST",CHROME);
    right(124,95,buf,WHITE);
    text35(68,106,"< >",CHROME);
    right(122,106,"START OPT",CHROME);
    text35(70,118,"A PLAY",WHITE);
    text35(101,118,"B BACK",CHROME);
}

static void optionsUpdate() {
    cursor=cycleChoice(cursor,3);
    Settings &s = savegame::s;
    int d=chgame.repeat(RIGHT_BUTTON)?1:chgame.repeat(LEFT_BUTTON)?-1:0;
    if(d) {
        sfx(Sfx::CURSOR);
        switch(cursor) {
        case 0: s.level=(uint8_t)((s.level+3+d)%3); break;
        case 1: s.table^=1; neon::begin(s.table?neon::ARENA:neon::VIOLET_FELT); card::palette(s.table); break;
        case 2: s.sound^=1; audio::setOn(s.sound); break;
        }
    }
    if(chgame.justPressed(A_BUTTON|B_BUTTON|START_BUTTON)) { saveDue=true; card::palette(s.table); tableBrowser(); sfx(Sfx::SELECT); }
}

static void optionsRender(uint32_t frame) {
    gfx_clear(NIGHT);
    pal::setFx(AQUA,0x3FC); pal::setFx(VIOLET,0x95F);          // the sign's, whatever the table's inks are
    hud::neonTitle("OPTIONS",64,7,3);
    const Settings &s=savegame::s;
    const char *val[3]={LEVELS[s.level],TABLES[s.table],s.sound?text::ON:text::OFF};
    static const char *const LABEL[3]={"BALL SAVE","PRINT",text::SOUND};
    for(uint8_t i=0;i<3;i++) {
        int y=36+i*15;
        bool on = cursor == i;
        if (on) fillRound(4, y - 3, 120, 11, 2, PLUM);
        text35(9, y, LABEL[i], on ? WHITE : CHROME);
        int w = text35Width(val[i]);
        text35(118 - w, y, val[i], on ? GOLD : SURF_LT);      // AQUA is too dark in some tables' inks
        if (on) { text35(118 - w - 6, y, text::EMPTY_2, GOLD); text35(120, y, text::EMPTY_3, GOLD); }
    }
    mid(82,"FLIP    B AND A",GOLD);
    mid(91,"NUDGE       UP",CHROME);
    mid(104,"U/D CHOOSE  L/R SET",CHROME);
    mid(118,"A/B BACK",WHITE);
}

// ------------------------------------------------------------------ pause, over, initials

static void pauseUpdate() {
    cursor=cycleChoice(cursor,3);
    if (chgame.justPressed(START_BUTTON) || chgame.justPressed(B_BUTTON)) { scr = PLAY; return; }
    if (chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        switch (cursor) {
        case 0: scr = PLAY; break;
        case 1: newGame(); break;
        case 2: tableBrowser(); break;
        }
    }
}

static void pauseRender(uint32_t frame) {
    playRender(frame);
    remapRect(0, 0, 128, 128, DARKER);
    panel(24, 34, 80, 50, 3, NIGHT, VIOLET);
    static const char *const ITEMS[3] = {text::RESUME, text::RESTART, text::QUIT};
    for (uint8_t i = 0; i < 3; i++) {
        int y = 42 + i * 12;
        if (cursor == i) fillRound(28, y - 2, 72, 9, 2, PLUM);
        mid(y, ITEMS[i], cursor == i ? GOLD : CHROME);
    }
}

static void overUpdate() {
    phaseT++;
    if (phaseT > 30 && chgame.justPressed(A_BUTTON)) {
        sfx(Sfx::SELECT);
        if (entryDue) { startEntry(); return; }
        neon::setCycle(neon::SWEEP);
        newGame();
    }
    if (phaseT > 30 && chgame.justPressed(B_BUTTON) && !entryDue) tableBrowser();
}

static void overRender(uint32_t frame) {
    board::draw(cam, g, frame);
    if(!cam.overview)board::drawFlippers(cam,g);
    remapRect(0, 0, 128, 128, DARKER);
    pop::draw();
    panel(8,60,112,58,3,NIGHT,AQUA);
    char buf[24];
    fmtScore(buf,g.p.score); mid2(67,buf,WHITE);
    if(entryDue) mid(90,text::ON_THE_TABLE,GOLD);
    else { char *p=fmtStr(buf,text::BEST); *p++=' '; fmtScore(p,savegame::scores()[0].score); mid(90,buf,GOLD); }
    if (phaseT > 30) {
        const char *t = entryDue ? text::A_ENTER_NAME : text::A_AGAIN_B_MENU;
        mid(106, t, (frame >> 4) & 1 ? WHITE : CHROME);
    }
    fx::drawBanner();
}

static void entryUpdate() {
    phaseT++;
    char &c = entryName[entryPos];
    c=(char)('A'+cycleChoice((uint8_t)(c-'A'),26,true));
    if (chgame.justPressed(LEFT_BUTTON | B_BUTTON) && entryPos) { entryPos--; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(RIGHT_BUTTON) && entryPos < 2) { entryPos++; sfx(Sfx::CURSOR); }
    if (chgame.justPressed(A_BUTTON)) {
        if (entryPos < 2) { entryPos++; sfx(Sfx::SELECT); return; }
        savegame::insert(savegame::rank(g.p.score), entryName, g.p.score);
        saveDue = true;
        sfx(Sfx::JACKPOT);
        scr = OVER; phaseT = 60;
    }
}

static void entryRender(uint32_t frame) {
    gfx_clear(NIGHT);
    mid2(10,text::HIGH_SCORE_2,GOLD);
    mid(26,pin::machine.name,CHROME);
    char buf[16];
    fmtScore(buf, g.p.score);
    mid2(36,buf,WHITE);
    mid2(60,entryName,SURF_LT);
    gfx_hline(52+entryPos*8,74,8,(frame&16)?GOLD:VIOLET);
    char *p=fmtStr(buf,text::RANK); *p++=' '; fmtInt(p,entryRank+1);
    mid(88,buf,GOLD);
    mid(112, text::UD_LETTER_A_OK, CHROME);
}

// ------------------------------------------------------------------ entry points

void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, savegame::s.sound);
    neon::begin(savegame::s.table ? neon::ARENA : neon::VIOLET_FELT);
    // Clear uninitialised LCD memory before checking the card.
    pal::commit();gfx_wait();gfx_clear(INK);
    mid2(51,"SILVER CIRCUIT",WHITE);mid(70,"READING SD",CHROME);
    gfx_flushAsync();gfx_wait();
    if(!card::begin(savegame::s.machine)) { scr=CARD;return; }
    savegame::select(pin::machine.id);
    card::palette(savegame::s.table);
    pin::newGame(g, savegame::s.level, seed);
    board::topCam(cam);
    attract();
}

void update() {
    if(!card::ready()) {
        scr=CARD;
        if(chgame.justPressed(A_BUTTON)) begin();
        return;
    }
    neon::tick();
    fx::update();
    pop::update();
    impactFx.update();
    switch (scr) {
    case TITLE:
        if (chgame.justPressed(A_BUTTON) || chgame.justPressed(START_BUTTON)) { card::palette(savegame::s.table);tableBrowser(); sfx(Sfx::SELECT); }
        break;
    case MENU: menuUpdate(); break;
    case OPTIONS: optionsUpdate(); break;
    case PLAY: playUpdate(); updateCam(); break;
    case PAUSE: pauseUpdate(); break;
    case OVER: overUpdate(); break;
    case ENTRY: entryUpdate(); break;
    }
}

void render(uint32_t frame) {
#if defined(CHSIM) && CHGAME_DEBUG
    if(reviewTop >= 0) {
        Game still = g;
        for(auto &b:still.balls)b.state=pin::OFF;
        still.ballSave=0;
        board::Camera view={reviewTop,false};
        board::clearTrails();
        board::draw(view,still,0);
        board::drawBalls(view,still);
        board::drawFlippers(view,still);
        return;
    }
#endif
    if(!card::ready()) {
        // The palette may still be a table's, so only slots bright in all of them.
        static const char *const WHY[3][2]={{"INSERT THE SD CARD","WITH PNSILVER.DAT"},
            {"PNSILVER.DAT IS DAMAGED","COPY IT TO THE CARD AGAIN"},{"COPY PNSILVER.DAT","TO THIS SD CARD"}};
        const char *const *why=WHY[card::error()-1];
        gfx_clear(INK);
        mid2(20,"SILVER CIRCUIT",WHITE);
        mid(54,why[0],GOLD);mid(66,why[1],GOLD);
        mid(98,"A RETRY",(frame>>4)&1?WHITE:CHROME);
        return;
    }
    if (saveDue) { saveDue = false; savegame::store(); }
    switch (scr) {
    case TITLE: titleRender(frame); break;
    case MENU: menuRender(frame); break;
    case OPTIONS: optionsRender(frame); break;
    case PLAY: playRender(frame); break;
    case PAUSE: pauseRender(frame); break;
    case OVER: overRender(frame); break;
    case ENTRY: entryRender(frame); break;
    }
}

#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[96], *p = buf;
    switch (cmd) {
#if defined(CHSIM)
    case 'q': // q0..128 exports an unscaled playfield slice; q999 restores UI.
        reviewTop=(int16_t)dbg::parseNum(args,10);
        if(reviewTop>128)reviewTop=-1;
        return true;
    case 'z': // z1 pulls the card out, z0 puts it back.
        sim_cardEject(*args=='1');return true;
#endif
    case 'p': // Capture harness: repeat this calibrated physical plunger pull.
        capturePull=(uint8_t)fix::clamp(dbg::parseNum(args,10),0,255);return true;
    case 'n': // QA: let a staged ball drain without a ball save (N is frame-step).
        g.ballSave=0;return true;
    case 'v': // QA: drain sprays shown so far, and the ball save's state.
        p=fmtInt(fmtStr(p,"DRAIN_FX "),drainBursts);*p++=' ';
        p=fmtInt(p,g.ballSave);*p++=' ';p=fmtInt(p,g.saveArmed);
        fmtStr(p,"\n");dbg::print(buf);return true;
    case 'R': { // QA: inject a bank/ramp event through the real SD rules.
        int event=dbg::parseNum(args,10),arg=dbg::parseNum(args,10);
        if(event==pin::E_BANK || event==pin::E_RAMP)pin::ruleEvent(g,(uint8_t)event,(uint8_t)arg);
        return true;
    }
    case 'F':
        p=fmtStr(p,"INSERTS ");p=fmtInt(p,g.p.inserts);*p++=' ';
        p=fmtInt(p,g.p.rules.flags);*p++=' ';p=fmtInt(p,g.p.rules.counters[0]);*p++=' ';
        p=fmtInt(p,pin::table.features.count);*p++=' ';p=fmtInt(p,pin::spinnerX());fmtStr(p,"\n");dbg::print(buf);return true;
    case 'X':
        p=fmtInt(fmtStr(p,"CAMERA "),cam.top);*p++=' ';
        p=fmtInt(p,cam.overview);*p++=' ';
        fmtStr(fmtInt(p,card::hasArt()),"\n");dbg::print(buf);return true;
    case 'Z':
        fmtStr(fmtInt(fmtStr(buf,"COVER "),card::hasCover()),"\n");
        dbg::print(buf);return true;
    case 'Y':
        p=fmtStr(p,"DEVICES ");
        p=fmtInt(p,pin::devices.nFlippers);*p++=' ';
        p=fmtInt(p,pin::devices.nTargets);*p++=' ';
        p=fmtInt(p,pin::devices.nBanks);*p++=' ';
        p=fmtInt(p,pin::devices.nRoutes);*p++=' ';
        p=fmtInt(p,pin::devices.nLanes);*p++=' ';
        p=fmtInt(p,pin::devices.rulesMode);fmtStr(p,"\n");
        dbg::print(buf);return true;
    case 'U':
        p=fmtStr(p,"SD ");p=fmtInt(p,card::ready());*p++=' ';
        p=fmtInt(p,card::error());*p++=' ';p=fmtInt(p,card::count());*p++=' ';
        p=fmtInt(p,card::index());*p++=' ';p=fmtInt(p,pin::machine.id);*p++=' ';
        fmtStr(p,card::ready()?pin::machine.name:"");p+=strlen(p);fmtStr(p,"\n");dbg::print(buf);return true;
    case 'I':
        if(card::ready() && card::select((uint8_t)dbg::parseNum(args,10))) {
            savegame::select(pin::machine.id);card::palette(savegame::s.table);tableBrowser();
        }
        return true;
    case 'W':
        p=fmtStr(p,"MACHINE ");p=fmtInt(p,pin::machine.bumpY[0]);*p++=' ';
        p=fmtInt(p,pin::machine.gravity);*p++=' ';p=fmtInt(p,pin::machine.modeTicks);*p++=' ';
        p=fmtInt(p,pin::machine.modeGoal[1]);*p++=' ';p=fmtInt(p,pin::rampLength());
        fmtStr(p,"\n");dbg::print(buf);return true;
    case 'H':       // state: screen phase reserved ball balls score reserved mode multiball waiting
        p = fmtStr(p, "STATE ");
        p = fmtInt(p, scr); *p++ = ' ';
        p = fmtInt(p, phase); *p++ = ' ';
        p = fmtInt(p, 0); *p++ = ' ';
        p = fmtInt(p, g.p.ball); *p++ = ' ';
        p = fmtInt(p, pin::ballsInPlay(g)); *p++ = ' ';
        p = fmtInt(p, (int32_t)g.p.score); *p++ = ' ';
        p = fmtInt(p, 0); *p++ = ' ';
        p = fmtInt(p, g.mode == pin::NO_MODE ? -1 : g.mode); *p++ = ' ';
        p = fmtInt(p, g.multiball); *p++ = ' ';
        p = fmtInt(p, phase == BALL && laneWaiting());
        fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    case 'J':       // jump: T title, M menu, P solo play, O result, E initials
        if(!card::ready()) return true;
        chgame.frameCount = 0;
        fx::reseed();
        if (args[0] == 'T') scr = TITLE;
        else if (args[0] == 'M') tableBrowser();
        else if (args[0] == 'P') {
            seed = 4242;
            newGame();
        } else if (args[0] == 'V') { /* retired view command: intentionally inert */ }
        else if (args[0] == 'O') { endGame(); }
        else if (args[0] == 'E') { g.p.score = 2000000; startEntry(); }
        return true;
    case 'C':       // autopilot: play the ball at this skill (0 off)
        autopilot = (uint8_t)dbg::parseNum(args, 10);
        return true;
    case 'G': {     // put ball 0 at x y (mm) moving vx vy (Q8 mm/tick)
        board::clearTrails();
        pin::Ball &b = g.balls[0];
        b.state = pin::PLAY; b.insertInside=0;
        b.x = (int32_t)dbg::parseNum(args, 10) * 256;
        b.y = (int32_t)dbg::parseNum(args, 10) * 256;
        b.vx = (int32_t)dbg::parseNum(args, 10) - 20000;
        b.vy = (int32_t)dbg::parseNum(args, 10) - 20000;
        g.serve = 0;
        g.saveArmed = true;
        return true;
    }
    case 'M':       // multiball now
        board::clearTrails();
        pin::multiball(g);
        return true;
    case 'O':       // O<mode> starts a generic shot challenge
        if(args[0]<'0' || args[0]>='0'+pin::NMODES) return true;
        g.mode = (uint8_t)(args[0] - '0');
        g.modeT = pin::machine.modeTicks;
        g.modeCount = 1;
        return true;
    case 'D':       // drain every ball now (and no save)
        g.ballSave = 0;
        for (uint8_t i = 0; i < pin::MAXB; i++) g.balls[i].state = pin::OFF;
        g.serve = g.ejects = 0;
        return true;
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
