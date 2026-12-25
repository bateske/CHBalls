// BLFootball's screens (Screens.h).
//
//   TITLE (a live play, the CPU against itself) -> MENU -> CALL (yours) ->
//   REVEAL (theirs, and who read whom) -> SET (the kick meter on kicks) ->
//   LIVE -> WHISTLE -> RESULT -> CALL ... -> HALF -> FINAL.  START pauses.
// You are the NEON; the CPU is the BOLTS, as strong as the level.
// Every screen has a default: pressing A from power-on plays a game.
// Smaller code (measured on the release build, P1-11): switches as compare
// chains, not jump tables, and no tree forward propagation (it fattens -Os).
// P2: more passes off, each measured smaller (NOTES.md, size log p2); Screens
// and Field keep the same set so field::draw still inlines into render.
#pragma GCC optimize("no-partial-inlining", "no-move-loop-invariants", "no-ipa-sra", "no-caller-saves", "no-tree-loop-im", "no-tree-dominator-opts", "no-jump-tables", "no-tree-forwprop", "Os")
#include "Screens.h"
#include <CHGame.h>
#include <string.h>
#include "config.h"
#include "Game.h"
#include "Field.h"
#include "Fx.h"
#include "Save.h"
#include "Sounds.h"
#include "Sprites.h"
#include "src/kit/Neon.h"
#include "src/kit/Hud.h"
#include "src/kit/Pop.h"
#include "src/kit/Fix.h"
#include "Logo.h"

namespace screens {
using namespace fb;
using savegame::s;

// (2 was VERSUS, cut with the rivals: the H line's numbers hold.)
enum Scr : uint8_t { TITLE, MENU, CALL = 3, REVEAL, SET, LIVE, WHISTLE, RESULT, HALF, FINAL, PAUSE };
static uint8_t scr, back, cursor, hitstop, wipe, meter, meterOn, perfect;
static uint8_t blown;                       // 18 at the whistle, down to 1 once its 270 ms have sounded
// Slow motion: ticks left (the play steps on the even ones).
static uint8_t slow;
static uint8_t slam;                        // ticks of the wall slam's celebration (60: RESULT waits it out)
static uint16_t t;
static Game g;
static Play play;
static uint8_t myCall, cpuCall;
static const uint8_t colours[2][3] = {{AQUA, VIOLET, WHITE}, {HOT, NIGHT, WHITE}};   // helmet, jersey, trim: the NEON (you), the BOLTS
static uint32_t seed = 12345;
#ifdef CHSIM
static int popDX, popDY;                    // the pops' last scroll (the hook's W line: tools/jitter.py)
#endif

static uint32_t rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static void sfx(Sfx e) { if (scr) audio::sfx((uint8_t)e); }   // the title's play is silent
// (The title's play sits under its band; the menu opens on PLAY!, the strobe of a touchdown quit in the middle over.)
static void go(uint8_t to) {
    scr = to; t = 0; cursor = 0; field::focus = to ? 72 : 78;
    if (to == MENU) { cursor = 3; neon::setCycle(neon::SWEEP); }
}
// Centred text; PLATE in the colour sets it on a plate, an INK bar with an
// FX_A underline (the prompts: never bare over the players).
static const uint8_t PLATE = 0x80;
static void centre(const char *str, int y, uint8_t c) {
    int w = text35Width(str), x = 64 - w / 2;
    if (c & PLATE) { gfx_fillRect(x - 3, y - 2, w + 6, 9, INK); gfx_hline(x - 3, y + 7, w + 6, FX_A); }
    text35(x, y, str, c & 15);
}
static void big(const char *str, int y, uint8_t c) { text35x2(64 - text35Width(str), y, str, c); }
static bool pressed(uint8_t b) { return chgame.justPressed(b); }
static bool kickNext() { return g.next == N_KICKOFF || g.next == N_PAT; }

static const char *const CALLS[6] = {"PASS", "HANDOFF", "QB RUN", "PUNT", "FIELD GOAL", "KICKOFF"};
static const char *const DEFS[3] = {"CLOSE", "DEEP", "RUSH"};

// ------------------------------------------------------------------ the game
static void newGame() {
    fx::clear(); pop::clear();   // the title play's banner, floats and pops stay on the title
    resetHabits();
    start(g, s.qlen, (uint8_t)(rnd() & 1));
}

// The sides as the engine sees them: the human's steady team; the CPU's by
// the level alone (Rookie {7, 6, 5}, Pro {9, 6, 9}, All-Pro {11, 6, 13}).
static Side sideOf(uint8_t who) {
    if (!who) return Side{9, 8, 10};
    return Side{(uint8_t)(7 + s.level * 2), 6, (uint8_t)(5 + s.level * 4)};
}

static void setPlay() {
    uint8_t off = g.poss;
    uint8_t call = g.next == N_KICKOFF ? KICKOFF : g.next == N_PAT ? FIELDGOAL : off ? cpuCall : myCall;
    uint8_t def = off ? myCall : cpuCall;
    if (call >= PUNT) def = 0;
    int32_t los, x, toGain;
    place(g, los, x, toGain);
    // The title's play (scr TITLE): nobody's, the CPU plays both sides.
    setup(play, call, def, los, x, toGain, sideOf(off), sideOf(off ^ 1), scr ? off : 2, rnd());
    // A kick by the human uses the meter; the CPU's foot is steady, better on harder levels.
    meterOn = call >= PUNT && !off;
    meter = 0; perfect = 0; hitstop = 0; slow = 0; blown = 0;
    memset(field::dec, 0, sizeof field::dec);                 // the turf forgets the last play
    field::spike = 0; slam = 0;
    // Your side at the bottom: the view turns when you defend or receive a
    // kick (a turn between plays comes in behind the wipe).
    uint8_t f = play.humanSide == 1;
    if (f != field::flip) { field::flip = f; wipe = 14; }
    uint16_t kp = (uint16_t)(150 + s.level * 30 + rnd() % 50);
    play.kickPower = (uint8_t)(kp > 255 ? 255 : kp);   // All-Pro tops out (it used to wrap to a 40-yard kick)
    field::aim(x, los + (scr ? 5 : 0) * YD, wipe);
    if (scr) go(SET);
}

// The calls are in: the reveal says who read whom.
static void reveal() {
    uint8_t off = g.poss;
    cpuCall = off ? cpuOffense(g, s.level, rnd()) : cpuDefense(g, s.level, rnd());
    learn(g, myCall, !off);
    go(REVEAL);
    int8_t a = off ? matchup(cpuCall, myCall) : matchup(myCall, cpuCall);
    sfx(a == (off ? -1 : 1) ? Sfx::FIRST : a ? Sfx::DENY : Sfx::PAGE);
}

static void beginCall() {
    runoff(g);
    if (g.next == N_HALFTIME) { go(HALF); return; }
    if (g.next == N_FINAL) { go(FINAL); return; }
    // Kicks need no call: kickoffs and tries go straight to the meter (or the return).
    if (kickNext()) { setPlay(); return; }
    go(CALL);
    cursor = g.poss ? (uint8_t)(rnd() % 3) : suggest(g);
}

// ------------------------------------------------------------------ the hit's look
// Pops by recipe: radial at s..s+15 (1/16 px a tick), plus `along` the knock,
// minus `up`; flat halves the ring's height (dust on the ground); the colours
// alternate (c1 0: the hit's colour), and the size (size, size + 1); life l..l+7.
struct Recipe { uint8_t s, l, c0, c1, size, grav, along, up, flat; };
enum { R_SPARKS, R_TURF, R_DUST, R_THUMP };
static const Recipe RECIPE[4] = {
    {44, 7, WHITE, 0, 1, 0, 24, 0, 0},                // sparks off the contact
    {0, 17, SURF_LT, PEACH, 2, 3, 16, 32, 0},         // turf clods thrown up and on
    {16, 16, CHROME, CHROME, 3, 0, 0, 0, 1},          // the dust ring
    {8, 11, CHROME, CHROME, 3, 0, 0, 0, 1},           // a body landing
};
static int8_t kux, kuy;                     // the knock on the screen, a unit vector x16
static uint8_t hitC;                        // the hit's colour: GOLD ours, HOT theirs
static void spray(int x, int y, uint8_t n, uint8_t which) {
    const Recipe &q = RECIPE[which];
    for (uint8_t i = 0; i < n; i++) {
        uint32_t r = fx::rnd();
        int a = i * 256 / n + (int)(r & 15), sp = q.s + (int)(r >> 4 & 15);
        int vx = (fx::isin(a + 64) * sp >> 8) + (kux * q.along >> 4);
        int vy = (fx::isin(a) * sp >> (8 + q.flat)) + (kuy * q.along >> 4) - q.up;
        pop::spawn(x, y, vx, vy, (uint8_t)(q.l + (r >> 8 & 7)), i & 1 ? (q.c1 ? q.c1 : hitC) : q.c0,
                   (uint8_t)(q.size + (i & 1)), q.grav);
    }
}

// The tier table: row 0 a broken tackle, then the tiers (1 wrap, 2 big, 3
// crush, 4 perfect). Hitstop in ticks; the flashes in rendered frames; the
// spark's radius and the camera kick in px; pops; the grass pulses; the shake.
enum { K_STOP, K_FV, K_FH, K_R, K_KICK, K_SPARK, K_TURF, K_DUST, K_REWARD, K_DAMAGE, K_SHAKE, K_N };
static const uint8_t TIER[5][K_N] = {
    {3, 1, 1, 3, 2, 3, 0, 3, 0, 0, 0},
    {3, 1, 0, 3, 1, 0, 2, 3, 0, 0, 0},
    {5, 2, 1, 5, 2, 4, 4, 4, 0, 3, 0},
    {8, 3, 1, 7, 4, 6, 6, 6, 4, 5, 8},
    {10, 3, 2, 7, 5, 8, 8, 6, 6, 6, 12},
};

// A nod of the camera down (dy > 0) or up the screen, whichever way the view
// is turned (field::kick is in the unturned picture's axes).
static void nod(int dy) { field::kick(0, field::flip ? -dy : dy); }

// Contact: a tackle (its tier) or a broken tackle (row 0). A hit the human
// deals or takes gets everything; CPU on CPU is held to tier 2 (no smash or
// shake, at most 4 ticks of hitstop). No words: each row has its own sound
// (Sounds.h), and a break off your hitter is BOUNCED, not BREAK. Reward (our side hit him)
// is GOLD and pulses the light grass; damage is HOT and pulses the dark.
// A sack of or by the human: 2 more ticks, a smash frame, a 4 px kick back.
__attribute__((noinline)) static void impact(uint32_t e) {
    uint8_t tier = e & V_TACKLE ? play.tier : 0;
    int8_t vi = tier ? play.victim : play.carrier, hi = play.hitter;
    const Man &v = play.m[vi], &h = play.m[hi];
    bool me = vi == play.human || hi == play.human, sack = me && (e & V_SACK);
    bool reward = (uint8_t)!offense((uint8_t)(tier ? hi : vi)) == play.humanSide;   // a break: the runner's side
    uint8_t row = me || tier < 2 ? tier : 2;
    const uint8_t *k = TIER[row];
    uint8_t stop = (uint8_t)(k[K_STOP] + sack * 2);
    hitstop = me || stop < 4 ? stop : 4;
    hitC = reward ? GOLD : HOT;
    field::Impact &m = field::imp;
    m.x = (v.x + h.x) >> 1; m.y = (v.y + h.y) >> 1; m.v = vi; m.h = hi;
    m.flashV = k[K_FV]; m.hotV = reward || !tier ? 0 : 2; m.flashH = k[K_FH];
    m.spark = 3; m.r = k[K_R]; m.c = hitC;
    m.smash = me ? (row > 2 ? row - 2 : sack) : 0;
    m.vib = row >= 2 ? hitstop : 0;
    // The kick and the debris go with the knock (a break: the way the hitter came).
    int32_t kx = tier ? v.vx : -h.vx, ky = tier ? v.vy : -h.vy, kd = dist(kx, ky) + 1;
    int peak = (sack ? 4 : k[K_KICK]) * 13;
    // Turned (field::flip), the knock on the screen is reversed; the camera's
    // kick is the unturned picture's, so it takes it back.
    if (field::flip) { kx = -kx; ky = -ky; peak = -peak; }
    kux = (int8_t)(kx * 16 / kd); kuy = (int8_t)(-ky * 16 / kd);
    bool across = (kux < 0 ? -kux : kux) >= (kuy < 0 ? -kuy : kuy);
    m.dx = across; m.dy = !across;
    field::kick(kux * peak >> 4, kuy * peak >> 4);
    // The camera goes to where he comes to rest (on screen: at most 36 px on);
    // a wrap's slide along the turf (his tackler rides him) scuffs it.
    if (tier) { field::aim(v.gx, v.gy); if (h.act == A_RIDE) field::decal(v, 6); }
    int cx = field::sx(m.x), cy = field::sy(m.y) - 9, fx0 = field::sx(v.x), fy0 = field::sy(v.y);
    spray(cx, cy, k[K_SPARK], R_SPARKS);
    spray(fx0, fy0, k[K_TURF], R_TURF);
    spray(fx0, fy0, k[K_DUST], R_DUST);
    if (row == 4) { pop::rainbow(cx, cy, 16); slow = 56; }    // the perfect hit settles at half speed to S28 (the flight and the hop)
    sfx(!row && hi == play.human ? Sfx::BOUNCED : (Sfx)((uint8_t)Sfx::BREAK + row));
    uint8_t n = sack ? (reward ? 6 : 8) : k[reward ? K_REWARD : K_DAMAGE];
    if (n) pal::flash(reward ? SURF : SURF_DK, reward ? 0x5D8 : 0x713, n);
    if (me) {
        uint8_t sh = sack ? 10 : k[K_SHAKE];
        if (sh) fx::shake(sh, sh > 8 ? 2 : 1);
    }
}

// The trail of man i (the carrier; your man). Drifting (a screech every 8
// ticks): a clod off each shoe every tick, thrown far out to each side and
// arcing back down to the turf where it dies, cartoon style (AQUA and
// SURF_LT, which alone vanishes on the light band). Nothing leads him: a
// clod goes on at 1/12 to 1/3 of his speed over the turf (he does sp / 40 in
// 1/16 px), from 4 px behind his shoes, so it falls behind at any speed (at
// 3-6 px a tick on, they outran him at VMAX in a V: the "cone"); charged, or your boost, a rainbow
// puff at a shoe every tick and the clods rainbow every other tick. Running,
// the sizzle at his hip builds with his speed (tiers 1-5: 560, then 400 a step):
// FX_A every other tick, then every tick in gold, then a dot thrown back
// behind him, then rainbow, the dot bigger and longer at VMAX; your boost
// rainbow at any speed.
static void trail(int8_t i) {
    if (i < 0) return;
    const Man &c = play.m[i];
    uint8_t dr = dust(play, (uint8_t)i);
    int x = field::sx(c.x), y = field::sy(c.y) - 6, sp = dist(c.vx, c.vy);
    int ux = c.vx * 16 / (sp + 1), uy = -c.vy * 16 / (sp + 1);              // his run on the screen, x16
    if (field::flip) { ux = -ux; uy = -uy; }
    uint8_t tier = (uint8_t)(sp < 560 ? 0 : sp / 400);                     // 1 from 560, 2 from 800 ... 5 from 2,000
    bool rb = dr > 1 || (i == play.human && play.boost);                    // charged, or your boost
    if (dr) {
        y += 7;
        if (rb) pop::trail(x + (t & 1 ? 6 : -6), y, pop::RAINBOW);
        if (!rb || (t & 1))
            for (int k = 0; k < 2; k++) {
                // Two clods a shoe, a pixel apart: a chunk that stays big while it
                // flies. Each shoe's throw its own (a spray, not a line): on, along
                // his run; w, out to the side (1.25-3.2 px a tick); up, so the arc
                // lands as it dies (gravity 2: back on the turf after life ticks).
                int s = k ? 1 : -1;
                uint32_t r = fx::rnd();
                int on = sp * (1 + (int)(r & 3)) >> 9, w = 20 + (int)(r >> 2 & 31), life = 10 + (int)(r >> 7 & 7);
                int vx = (ux * on + s * uy * w) >> 4, vy = ((uy * on - s * ux * w) >> 4) - (life - 1);
                uint8_t col = rb ? pop::RAINBOW : r & 1024 ? AQUA : SURF_LT;
                for (int o = 0; o < 2; o++) pop::spawn(x + s * 5 - ux / 4 + o, y - uy / 4 + o, vx, vy, (uint8_t)life, col, 4, 2);
            }
        if (!(t & 7)) sfx(Sfx::SCREECH);
    } else if (tier || rb) {
        uint8_t col = rb || tier > 3 ? pop::RAINBOW : tier > 1 && (t & 1) ? GOLD : FX_A;
        if (tier > 1 || rb || (t & 1)) pop::trail(x, y, col);
        if (tier > 2) pop::spawn(x - ux / 2, y - uy / 2 + 3, -ux * 2 + (int)(t & 7) - 4, -uy * 2, (uint8_t)(6 + tier * 2), col, tier > 4 ? 4 : 3);
    }
    // Your drift charged (a ting: Screens' onEvents), rainbow at his feet; fired, a rainbow burst.
    uint8_t n = play.events & V_BOOST ? 10 : play.events & V_CHARGE ? 6 : 0;
    if (n && i == play.human) pop::burst(x, y, n, n * 4, pop::RAINBOW);
}

// ------------------------------------------------------------------ events
static void onEvents() {
    uint32_t e = play.events;
    if (!e) return;
    int x = field::sx(play.b.x), y = field::sy(play.b.y);
    if (e & V_SNAP) sfx(Sfx::HUT);
    if (e & (V_THROW | V_LATERAL)) sfx(Sfx::THROW);
    if (e & V_KICK) { sfx(perfect ? Sfx::KICKP : Sfx::KICK); pop::burst(x, y, 8, 30, WHITE); if (perfect) fx::shake(10, 2); }
    if (e & (V_CATCH | V_HANDOFF)) { sfx(Sfx::CATCH); pop::burst(x, y - 6, 6, 24, AQUA); }
    if (e & V_JUKE) {
        // A juke in the window: a beat's freeze, then 16 ticks of slow motion.
        bool perf = e & V_PERFECT;
        sfx(perf ? Sfx::ANKLES : Sfx::JUKE);
        pop::burst(x, y - 6, 8, 34, AQUA);
        hitstop = 4;
        if (perf) { hitstop = 3; slow = 16; play.qte = 0; }   // B is spent: his window's cues go
    }
    if (e & V_DIVE) sfx(Sfx::DIVE);
    if (e & V_TURBO) {                                      // a B tap: the zoom rises with his speed
        const Man &h = play.m[play.human];
        int sp = dist(h.vx, h.vy);
        sfx(sp > 1400 ? Sfx::ZOOM3 : sp > 900 ? Sfx::ZOOM2 : Sfx::BOOST);
    }
    if (e & V_CHARGE) sfx(Sfx::CHARGE);                     // your drift is charged (trail(): its burst)
    if (e & V_BOOST) sfx(Sfx::LAUNCH);                      // and fired
    if ((e & V_LOCK) && play.qte) sfx(Sfx::LOCK);           // only a lock on your carrier: hear the click, press B
    if (e & V_SWITCH) sfx(Sfx::CURSOR);                     // your dive missed: you have the next man
    if (e & V_SWAT) { sfx(Sfx::SWAT); pop::burst(x, y - 8, 8, 34, AQUA); }
    if (e & (V_LAND | V_PILE)) {
        // A body hits the turf: a thump of dust. On the pile the camera nods; a
        // late one (after the whistle, on you: the only late hits) gets the late hit's buzzer.
        const Man &l = play.m[e & V_PILE ? play.victim : play.lander];
        int lx = field::sx(l.x), ly = field::sy(l.y);
        spray(lx, ly, 3, R_THUMP);
        if (e & V_PILE) {
            nod(e & V_LATE ? 26 : 13);
            sfx(e & V_LATE ? Sfx::LATE : Sfx::PILE);
        } else { sfx(Sfx::LAND); field::decal(l, 4); }       // a body on the turf: a groove where he lands and skids
    }
    if ((e & V_WHIFF) && (play.m[play.lander].fl & F_HUMAN)) sfx(Sfx::WHIFF);   // your dive, on the turf, missed (over its LAND)
    if (e & (V_TACKLE | V_BREAK)) impact(e);
    const char *b = nullptr;
    fx::BannerStyle bs = fx::B_RED;
    if (e & V_SACK) {                                       // yours in gold, against you in red
        bool mine = play.humanSide == 1;
        sfx(mine ? Sfx::SACK : Sfx::SACKED); b = "SACK!";
        if (mine) bs = fx::B_GOLD; else slow = 32;          // sacked: it settles at half speed to S16
    }
    if (e & V_INT) { sfx(Sfx::TURNOVER); b = "PICKED!"; pop::rainbow(x, y, 16); }
    if (b) fx::banner(b, bs, 64, 60);
    if (e & V_WHISTLE) { sfx(Sfx::WHISTLE); blown = 18; }
    if (e & V_WALL) {
        // The scorer into the wall past the end zone at speed: BLAMMO (the
        // sound; no word: TOUCHDOWN! keeps the banner), on top of the touchdown. A beat's freeze on the smash frames (the field
        // inverted, then a silhouette) and a big gold star where he hits; the
        // camera jolts into the wall, the wall strobes, the screen shakes.
        const Man &l = play.m[play.lander];
        int lx = field::sx(l.x), ly = field::sy(l.y);
        field::Impact &m = field::imp;
        m.x = l.x; m.y = l.y; m.spark = 3; m.r = 16; m.c = GOLD; m.smash = 2;
        hitstop = 6;
        sfx(Sfx::BLAMMO); fx::shake(36, 4);
        field::kick(0, l.vy < 0 ? 60 : -60); field::wallHit = 8;   // off the wall: the picture jolts away from it
        spray(lx, ly - 9, 12, R_SPARKS);
        pop::rainbow(lx, ly - 8, 28); pop::fountain(lx, ly, 28);   // (the TD's own fountain is still up at the bottom)
        slam = 60;
    }
}

// The touchdown's scorer (null on any other play).
__attribute__((noinline)) static const Man *scorer() { return play.end == E_TD && play.carrier >= 0 ? &play.m[play.carrier] : nullptr; }

// The camera rides the ball: the carrier, the ball in the air, else our man;
// and the trails. The play and the title's play.
static void camera() {
    const Ball &b = play.b;
    // A kick: the camera rides the ball, between it and its shadow (Field
    // lifts a kick at half scale), an eighth of the way on to where it comes
    // down (the spring trails it); a pass: half way there, lifted a quarter
    // of its height (a bomb stays on the screen). Both lay their trail.
    if (b.state == B_KICK || b.state == B_AIR) field::track(b);
    if (b.state == B_KICK) field::aim((b.x * 7 + b.x1) / 8, (b.y * 7 + b.y1) / 8 + b.z / 4);
    else if (b.state == B_AIR) {
        field::aim((b.x + b.x1) / 2, (b.y + b.y1) / 2 + (field::flip ? -b.z : b.z) * 3 / 4);   // half its 1.5x drawn height
        // Our long pass: the last 10 ticks at half speed, into his hands.
        if (!play.humanSide && b.T >= 30 && b.T - b.t == 10) slow = 24;
    }
    else if (passing(play) && play.sel >= 0) {
        // The read: the camera leans toward the receiver he is looking at.
        const Man &q = play.m[QB], &r = play.m[play.sel];
        field::aim(q.x + (r.x - q.x) / 3, q.y + 3 * YD + (r.y - q.y) / 3);
    } else if (play.carrier >= 0) {
        const Man &c = play.m[play.carrier];
        field::aim(c.x, c.y + 2 * YD); field::lead(c);
    } else if (play.human >= 0 && b.state != B_DEAD) field::aim(play.m[play.human].x, play.m[play.human].y);   // dead: hold where it died
    trail(play.carrier);
    if (play.human != play.carrier) trail(play.human);   // at most two sources: your man and the carrier
}

// The title: a play of the CPU against itself under the title, the NEON on
// offense from their 20-59, round the four that look best: the deep ball
// (PASS v CLOSE), QB RUN v RUSH, HANDOFF v DEEP (the winning calls: big
// plays) and PASS v RUSH (the rush on the passer). A kickoff was tried: five
// seconds of empty grass under the ball.
static uint8_t demoN;
static void demo() {
    static const uint8_t D[4] = {PASS | CLOSE << 4, QBRUN | RUSH << 4, HANDOFF | DEEP << 4, PASS | RUSH << 4};
    uint8_t d = D[demoN++ & 3];
    start(g, 1, 0);
    myCall = d & 15; cpuCall = d >> 4;
    g.next = N_PLAY; g.poss = 0; g.spot = (int32_t)(20 + rnd() % 40) * YD; g.toGain = g.spot + 30 * YD;
    wipe = 14;
    setPlay(); snap(play);
}

static void whistle() {
    uint8_t wasPat = g.next == N_PAT;
    resolve(g, play);
    const char *b = nullptr;
    fx::BannerStyle st = fx::B_GOLD;
    if (g.lastPoints == 6) {
        // The spike waits for him to stop (update(): RESULT).
        sfx(Sfx::TD); b = "TOUCHDOWN!"; st = fx::B_RAINBOW;
        pop::rainbow(64, 64, 28); pop::fountain(64, 120, 30);
        for (uint8_t i = 0; i < N; i++) if (offense(i) != play.turnover && !play.m[i].act) play.m[i].pose = P_CHEER;
    } else if (g.lastPoints == 3) { sfx(Sfx::FIRST); b = "IT'S GOOD!"; pop::fountain(64, 100, 20); }
    else if (g.lastPoints == 2) { sfx(Sfx::TURNOVER); b = "SAFETY!"; st = fx::B_RED; }
    else if (wasPat && g.lastPoints) { sfx(Sfx::FIRST); b = "GOOD!"; }
    else if (wasPat || play.end == E_FG_MISS) { sfx(Sfx::DENY); b = "NO GOOD"; st = fx::B_RED; }
    else if (g.firstDown) { sfx(Sfx::FIRST); b = "1ST DOWN!"; pop::burst(64, 70, 14, 40, GOLD); }
    else if (g.turnover && !play.intercepted && !play.fumbled) { sfx(Sfx::TURNOVER); b = "ON DOWNS"; st = fx::B_RED; }
    // Low, clear of the play: under a pile; under a scorer in the end zone
    // (the camera at its end); the gain's strip is up top.
    if (b) fx::banner(b, st, 106);
    go(RESULT);
}

// ------------------------------------------------------------------ update
void begin() {
    savegame::load();
    audio::begin(SOUNDS, (uint8_t)Sfx::COUNT, s.sound);
    neon::begin(neon::GRASS);
    go(TITLE);
}

static Pad pad() {
    Pad p = {0, 0, 0, 0, 0, 0};
    int s = field::flip ? -1 : 1;                   // the view turned: up is still up the screen
    p.dx = (int8_t)(s * (chgame.pressed(RIGHT_BUTTON) - chgame.pressed(LEFT_BUTTON)));
    p.dy = (int8_t)(s * (chgame.pressed(DOWN_BUTTON) - chgame.pressed(UP_BUTTON)));
    p.aHeld = chgame.pressed(A_BUTTON); p.a = pressed(A_BUTTON);
    p.bHeld = chgame.pressed(B_BUTTON); p.b = pressed(B_BUTTON);
    return p;
}

// A frozen tick (the hitstop) or a skipped one (slow motion: every other):
// true, and its presses wait for the next tick that steps.
static uint8_t latchA, latchB;
static bool frozen(Pad &pd) {
    latchA |= pd.a; latchB |= pd.b;
    if (hitstop) { hitstop--; return true; }
    if (slow && (--slow & 1)) return true;
    pd.a = latchA; pd.b = latchB; latchA = latchB = 0;
    return false;
}

void update() {
    t++;
    // The camera glides only on the ticks the play steps (frozen(): not the
    // hitstop, not slow motion's skipped ticks, not the pause): the turf and
    // the men move together.
    neon::tick(); fx::update(); pop::update(); field::update(scr != PAUSE && !hitstop && !(slow && !(slow & 1)));
    if (wipe) wipe--;
    if (slam) slam--;
    bool a = pressed(A_BUTTON);
    if (pressed(START_BUTTON) && scr >= CALL && scr <= RESULT) { back = (uint8_t)(scr | cursor << 4); go(PAUSE); return; }   // the call's cursor rides along
    Pad pd = pad();
    if (scr == WHISTLE || scr == RESULT) {
        // After the whistle the play settles; a hit's freeze holds it first.
        if (frozen(pd)) return;
        settle(play, pd); onEvents();
        if (blown > 1) blown--;
        // A fumble's twist comes once the hit has landed.
        if (play.after == 1 && play.fumbled) {
            sfx(Sfx::TURNOVER); fx::banner("FUMBLE!", fx::B_RED, 64, 60); fx::shake(8, 1);
        }
        // The camera holds on the rest point while the victim flies, then settles
        // on him; either way he is the one kept steady to the pixel.
        if (play.victim >= 0) {
            const Man &v = play.m[play.victim];
            if (v.act >= A_LIE) field::aim(v.x, v.y + YD);
            field::anchor(v);
        }
        if (const Man *c = scorer()) {
            // The scorer rolls on through the end zone: the camera rides him. Once
            // he stands still on his feet (not after a slam) he spikes it: the
            // ball slammed down bounces at his feet, the ground shakes.
            field::aim(c->x, c->y); field::lead(*c);
            if (scr == RESULT && !c->vx && !c->vy && !c->act && !field::spike) { field::spike = 1; fx::shake(10, 2); }
        }
    }
    switch (scr) {
    case TITLE:
        // A or START: the menu, on PLAY!. Else the play runs on its own, and
        // 90 ticks after its whistle the next one comes in behind the wipe.
        if (a || pressed(START_BUTTON)) { go(MENU); sfx(Sfx::SELECT); break; }
        if (t == 1 || play.after > 90) demo();
        if (frozen(pd)) break;
        if (play.phase == 1) { step(play, pd); camera(); } else settle(play, pd);
        onEvents();
        break;
    case MENU: {
        int8_t ud = (int8_t)(chgame.repeat(DOWN_BUTTON) - chgame.repeat(UP_BUTTON));
        int8_t lr = (int8_t)(chgame.repeat(RIGHT_BUTTON) - chgame.repeat(LEFT_BUTTON));
        if (ud) { cursor = (uint8_t)((cursor + 4 + ud) % 4); sfx(Sfx::CURSOR); }
        if (lr) {
            if (cursor == 0) s.level = (uint8_t)((s.level + 3 + lr) % 3);
            if (cursor == 1) s.qlen = (uint8_t)((s.qlen + 3 + lr) % 4 + 1);
            if (cursor == 2) { s.sound ^= 1; audio::setOn(s.sound); }
            sfx(Sfx::CURSOR);
        }
        // PLAY!: straight to the opening kickoff, in behind the wipe.
        if (a && cursor == 3) { savegame::store(); newGame(); sfx(Sfx::COIN); wipe = 14; beginCall(); }
        else if (a) { cursor = 3; sfx(Sfx::CURSOR); }
        if (pressed(B_BUTTON)) { savegame::store(); go(TITLE); }
        break;
    }
    case CALL: {
        // Three calls across, and on fourth down the kicks below.
        bool kicks = !g.poss && g.down == 4;
        uint8_t n = kicks ? 5 : 3;
        uint8_t c = cursor;
        if (pressed(LEFT_BUTTON) && c && c != 3) c--;
        if (pressed(RIGHT_BUTTON) && c < n - 1 && c != 2) c++;
        if (kicks && pressed(DOWN_BUTTON) && c < 3) c = c < 2 ? 3 : 4;
        else if (kicks && pressed(UP_BUTTON) && c >= 3) c = c == 3 ? 0 : 2;
        if (c != cursor) { cursor = c; sfx(Sfx::CURSOR); }
        if (a) { myCall = cursor; sfx(Sfx::SELECT); reveal(); }
        break;
    }
    case REVEAL:
        if (t > 50 || (a && t > 12)) setPlay();
        break;
    case SET: {
        bool off = g.poss == 0;
        if (meterOn) {
            // The kick meter: a needle sweeping fast; A stops it. The top notch is
            // perfect: a rainbow now, its own sound at the kick (onEvents).
            uint16_t ph = (uint16_t)(t * 9 % 510);
            meter = (uint8_t)(ph > 255 ? 510 - ph : ph);
            if (a || t > 180) {
                if (t > 180) meter = 170;
                perfect = meter > 238;
                play.kickPower = perfect ? 255 : meter;
                if (perfect) pop::rainbow(64, 100, 18);
                meterOn = 0; snap(play); go(LIVE);
            }
            break;
        }
        // HUT, HUT: the human snaps with A (or it goes); the CPU snaps on its count.
        if ((off && a && t > 8) || t > (off ? 90 : 45)) { snap(play); go(LIVE); }
        break;
    }
    case LIVE: {
        if (frozen(pd)) break;
        step(play, pd);
        if (play.call != KICKOFF && g.next != N_PAT) tick(g);
        camera();
        onEvents();
        if (play.phase == 2) {
            // Over the goal line: every painted line glows gold, the lights strobe.
            // Then he glides on at half speed (18 settle ticks) to the spike.
            if (play.end == E_TD) { pal::flash(WHITE, 0xFD2, 30); neon::setCycle(neon::STROBE); nod(-39); slow = 36; }
            play.qte = 0;                                    // the B window shuts with the play
            go(WHISTLE);
        }
        break;
    }
    case WHISTLE:
        // The result's sound waits for the whistle's; A skips from t 24.
        if (blown == 1 && (t > 40 || (a && t >= 24))) whistle();
        break;
    case RESULT: {
        // Held while the scorer still rolls or tumbles, and through a slam's 60 ticks.
        const Man *c = scorer();
        if ((t > 80 || (a && t > 16)) && !(c && (c->vx || c->vy)) && !slam) {
            neon::setCycle(neon::SWEEP);
            if (g.turnover || g.lastPoints || g.next == N_KICKOFF) wipe = 14;
            beginCall();
        }
        break;
    }
    case HALF:
        if (a && t > 30) { secondHalf(g); beginCall(); }
        break;
    case FINAL:
        if (t == 1) {
            bool won = g.score[0] > g.score[1];
            sfx(won ? Sfx::WIN : Sfx::LOSE);
            if (won) pop::fountain(64, 120, 40);
        }
        if (a && t > 60) go(MENU);
        break;
    case PAUSE: {
        int8_t ud = (int8_t)(pressed(DOWN_BUTTON) - pressed(UP_BUTTON));
        if (ud) { cursor ^= 1; sfx(Sfx::CURSOR); }
        if (pressed(B_BUTTON) || pressed(START_BUTTON) || (a && !cursor)) { scr = back & 15; cursor = back >> 4; t = 1; }
        else if (a) go(MENU);
        break;
    }
    }
}

// ------------------------------------------------------------------ drawing

static void hudBar() {
    gfx_fillRect(0, 0, 128, 9, INK);
    char buf[16], *p;
    for (uint8_t side = 0; side < 2; side++) {
        int x = 1 + side * 34;
        uint8_t col = colours[side][0];
        gfx_fillRect(x, 1, 18, 7, col);
        text35(x + 1, 2, side ? "CPU" : "YOU", INK);
        fmtInt(buf, g.score[side]);
        text35(x + 20, 2, buf, g.poss == side ? GOLD : WHITE);
    }
    p = buf; *p++ = g.quarter > 4 ? 'O' : (char)('0' + g.quarter); *p++ = g.quarter > 4 ? 'T' : 'Q'; *p++ = ' ';
    fmtTime(p, (uint16_t)((g.clock + 9) / 10));
    text35(70, 2, buf, WHITE);
    if (g.next == N_PLAY) {
        p = buf; *p++ = (char)('0' + g.down); *p++ = '&';
        if (g.toGain >= 100 * YD) *p++ = 'G'; else p = fmtInt(p, toGo(g));
        *p = 0;
        text35(127 - text35Width(buf), 2, buf, GOLD);
    }
}

static field::Look look() {
    field::Look l;
    uint8_t off = g.poss;
    for (uint8_t k = 0; k < 3; k++) { l.colour[0][k] = colours[off][k]; l.colour[1][k] = colours[off ^ 1][k]; }
    for (uint8_t e = 0; e < 2; e++) {
        l.endColour[e] = l.colour[e][0];
        l.endName[e] = off ^ e ? "BOLTS" : "NEON";
    }
    int32_t los, x, toGain;
    place(g, los, x, toGain);
    bool lines = scr != RESULT && g.next == N_PLAY;
    l.los = lines ? los : 0;
    l.toGain = lines && play.call < PUNT ? toGain : 0;
    return l;
}

static void dim(int y = 9, int h = 119) {
    // The field behind, faint: no ink, so the players are plum smudges, not silhouettes.
    static const uint8_t DIM[16] = {NIGHT, PLUM, NIGHT, NIGHT, PLUM, PLUM, PLUM, NIGHT, PLUM, PLUM, NIGHT, NIGHT, PLUM, NIGHT, PLUM, PLUM};
    gfx_remapRect(0, y, 128, h, DIM);
}

// A call's card: a little scene of the call made of players, and its name.
static void card(int x, int y, int w, int h, uint8_t call, bool defense, bool sel, uint32_t frame) {
    gfx_fillRect(x, y, w, h, sel ? PLUM : NIGHT);
    gfx_rect(x, y, w, h, sel ? ((frame >> 2 & 1) ? FX_A : WHITE) : VIOLET);
    const uint8_t *me = field::remap(colours[0], PEACH);
    int cx = x + w / 2, cy = y + h - 14;
    if (!defense) {
        static const uint8_t F[5] = {fr::THROW, fr::RUN_U, fr::RUN2_R, fr::KICK, fr::KICK};
        field::pose(cx, cy, F[call], me);
        if (call == PASS) for (int k = 0; k < 4; k++) gfx_pixel(cx + 4 + k * 3, cy - 18 - k * 2 + (k * k) / 2, GOLD);
        if (call == HANDOFF) field::pose(cx - 9, cy + 1, fr::STAND_U, me);
        if (call == QBRUN) { gfx_hline(cx + 7, cy - 6, 5, GOLD); gfx_vline(cx + 11, cy - 7, 3, GOLD); }
    } else {
        static const uint8_t F[3] = {fr::LOAD_D, fr::STAND_D, fr::FLY_D};
        field::pose(cx, cy - (call == DEEP ? 10 : 0), F[call], me);
        if (call == DEEP) for (int k = 0; k < 4; k++) gfx_pixel(cx, cy - 2 + k * 3, CHROME);
        if (call == RUSH) { gfx_vline(cx, cy + 3, 6, HOT); gfx_hline(cx - 1, cy + 7, 3, HOT); }
    }
    const char *name = defense ? DEFS[call] : CALLS[call];
    gfx_fillRect(x + 1, y + h - 9, w - 2, 8, sel ? GOLD : INK);
    text35(x + w / 2 - text35Width(name) / 2, y + h - 8, name, sel ? INK : CHROME);
}

static void callScreen(uint32_t frame) {
    dim();
    bool off = g.poss == 0;
    char buf[24], *p = fmtStr(buf, off ? "OFFENSE  " : "DEFENSE  ");
    int8_t yl = yardLine(g);
    p = fmtStr(p, yl < 0 ? "OWN " : yl == 50 ? "MIDFIELD" : "OPP ");
    if (yl != 50) fmtInt(p, yl < 0 ? -yl : yl);
    gfx_fillRect(0, 10, 128, 9, INK);
    text35(3, 12, buf, off ? AQUA : HOT);
    for (uint8_t k = 0; k < 3; k++) card(3 + k * 41, 24, 40, 58, k, !off, cursor == k, frame);
    if (off && g.down == 4) {
        card(3, 86, 60, 30, PUNT, false, cursor == 3, frame);
        card(65, 86, 60, 30, FIELDGOAL, false, cursor == 4, frame);
    } else {
        centre(off ? "PICK YOUR PLAY" : "READ THEIR PLAY", 98, WHITE);
        centre(off ? "CLOSE  DEEP  RUSH ?" : "PASS  HANDOFF  QB RUN ?", 108, VIOLET);
    }
}

static void revealScreen(uint32_t frame) {
    dim();
    bool off = g.poss == 0;
    const char *mine = off ? CALLS[myCall] : DEFS[myCall], *theirs = !off ? CALLS[cpuCall] : myCall < PUNT ? DEFS[cpuCall] : "RETURN";
    int slide = t < 10 ? (10 - t) * 8 : 0;
    gfx_fillRect(0, 34, 128, 60, NIGHT);
    gfx_hline(0, 34, 128, FX_A); gfx_hline(0, 93, 128, FX_A);
    text35x2(6 - slide, 40, mine, colours[0][0]);
    text35x2(122 - text35Width(theirs) * 2 + slide, 66, theirs, colours[1][0]);
    if (t > 8) {
        // VS on a gold plate leaning right, between the calls; two speed lines either side.
        for (int r = 0; r < 12; r++) gfx_hline(48 + (11 - r) / 2, 52 + r, 29, GOLD);
        text35x2(58, 53, "VS", INK);
        for (int k = 0; k < 4; k++) gfx_hline(30 + (k & 1) * 56, 55 + (k >> 1) * 5, 14, HOT);
    }
    int8_t a = off ? matchup(myCall, cpuCall) : -matchup(cpuCall, myCall);
    if (t > 16) centre(a > 0 ? "GOOD CALL!" : a < 0 ? "THEY READ IT!" : "EVEN UP", 100, a > 0 ? AQUA : a < 0 ? HOT : CHROME);
}

static void meterBar() {
    // The kick meter: low is short, high is long, the top notch PERFECT.
    gfx_fillRect(8, 104, 112, 12, INK);
    static const uint8_t PART[4][2] = {{10, PLUM}, {70, ORANGE}, {100, GOLD}, {112, FX_A}};
    for (const uint8_t *q : PART) gfx_fillRect(q[0], 106, 118 - q[0], 8, q[1]);
    int nx = 10 + meter * 107 / 255;
    gfx_fillRect(nx - 1, 102, 3, 16, WHITE);
    centre(play.call == KICKOFF ? "KICKOFF: A!" : play.call == PUNT ? "PUNT: A!" : "KICK: A!", 94, PLATE | WHITE);
}

void render(uint32_t frame) {
    pal::setFx(SURF_DK, 0x153); pal::setFx(SURF, 0x275); pal::setFx(SURF_LT, 0x5A7);
    pal::commit();
    switch (scr) {
    case MENU: {
        gfx_clear(NIGHT);
        hud::logo(LOGO, 4);
        centre("NEON VS BOLTS", 116, CHROME);
        static const char *const LV[3] = {"ROOKIE", "PRO", "ALL-PRO"};
        char q[] = "1 MIN QUARTERS";
        q[0] = (char)('0' + s.qlen);
        const char *items[4] = {LV[s.level], q, s.sound ? "SOUND ON" : "SOUND OFF", "PLAY!"};
        for (uint8_t i = 0; i < 4; i++) {
            if (i == cursor) { gfx_fillRect(16, 40 + i * 18, 96, 12, PLUM); gfx_rect(16, 40 + i * 18, 96, 12, FX_A); }
            centre(items[i], 43 + i * 18, i == cursor ? GOLD : WHITE);
        }
        break;
    }
    case HALF: case FINAL: {
        gfx_clear(NIGHT);
        bool won = g.score[0] > g.score[1], tie = g.score[0] == g.score[1];
        hud::neonTitle(scr == HALF ? "HALFTIME" : won ? "YOU WIN!" : tie ? "TIE GAME" : "REMATCH?", 64, 8, 3);
        char buf[16], *p = fmtInt(buf, g.score[0]); p = fmtStr(p, " - "); fmtInt(p, g.score[1]);
        big(buf, 33, WHITE);
        // Yards and takeaways as mirrored bars: yours left, theirs right.
        for (uint8_t k = 0; k < 2; k++) {
            int y = 60 + k * 20;
            centre(k ? "TAKEAWAYS" : "YARDS", y, CHROME);
            for (uint8_t side = 0; side < 2; side++) {
                int v = k ? g.takeaways[side] * 15 : g.yards[side] / 3;
                if (v > 56) v = 56;
                gfx_fillRect(side ? 66 : 62 - v, y + 7, v, 3, colours[side][0]);
            }
        }
        pop::draw();
        centre("A: CONTINUE", 118, (frame & 16) ? WHITE : CHROME);
        break;
    }
    default: {
        bool live = scr == LIVE || scr == SET || scr == TITLE;
        field::draw(play, look(), frame, live);
        {
            // The pops stay on the turf while the camera moves.
            static int lastX, lastY;
            int ox = field::sx(0), oy = field::sy(0);
            pop::scrollX(ox - lastX); pop::scroll(oy - lastY);
#ifdef CHSIM
            popDX = ox - lastX; popDY = oy - lastY;
#endif
            lastX = ox; lastY = oy;
        }
        pop::draw();
        if (scr == SET && meterOn) meterBar();
        else if (scr == SET && !g.poss) centre("A: HIKE", 12, PLATE | ((frame & 8) ? WHITE : CHROME));
        if (scr == CALL) callScreen(frame);
        if (scr == REVEAL) revealScreen(frame);
        if (scr == RESULT && g.gained && !g.lastPoints && !g.turnover) {
            int w = g.gained * 3 / 16; w = w > 60 ? 60 : w < -60 ? -60 : w;
            int grow = t < 16 ? w * t / 16 : w;
            gfx_fillRect(0, 12, 128, 16, INK);
            gfx_fillRect(grow > 0 ? 64 : 64 + grow, 16, grow > 0 ? grow : -grow, 8, grow > 0 ? AQUA : HOT);
            char buf[12], *p = buf; if (g.gained > 0) *p++ = '+'; p = fmtInt(p, g.gained / 16); fmtStr(p, " YDS");
            text35(grow > 0 ? 61 - text35Width(buf) : 67, 17, buf, WHITE);
        }
        if (scr == TITLE) {
            // The cover's lettering over the live play: the band behind it dimmed, a line under it.
            dim(0, 38); gfx_hline(0, 38, 128, FX_A);
            hud::logo(LOGO, 7);
            hud::pressA(118, frame);
            break;
        }
        if (scr == PAUSE) {
            dim();
            gfx_fillRect(24, 40, 80, 34, NIGHT); gfx_rect(24, 40, 80, 34, AQUA);
            static const char *const P[2] = {"RESUME", "QUIT"};
            for (uint8_t i = 0; i < 2; i++) centre(P[i], 48 + i * 12, i == cursor ? GOLD : WHITE);
        }
        hudBar();
        break;
    }
    }
    if (wipe) {
        int x = (14 - wipe) * 10 - 10, y = scr ? 0 : 39;       // (the title's passes under its lettering)
        gfx_fillRect(x, y, 30, 128, NIGHT);
        gfx_vline(x + 30, y, 128, FX_A);
    }
    // Banners belong to the play: one still up when A skips on is not drawn
    // over the call, the reveal, halftime or the final.
    if ((uint8_t)(scr - SET) <= RESULT - SET) fx::drawBanner();
    fx::applyShake(9, 128, NIGHT);
}

// ------------------------------------------------------------------ debug
#if CHGAME_DEBUG
bool debugCommand(char cmd, const char *args) {
    char buf[240], *p = buf;
    if (cmd == 'H') {          // STATE scr q clock poss down togo spot score0 score1 next phase carrier tick
                               //   tier after layers whistleS act(carrier) sound (the simulator's last sfx)
                               //   charge boost speed (the human's drift, and his man's speed / 8: no tap meter)
                               //   the victim's act z x y gx gy (px, 6.4 a yard; g: his rest point) and the hitter's act;
                               //   your man's x y and the carrier's (px)
        p = fmtStr(p, "STATE ");
        const Man *vm = &play.m[play.victim < 0 ? 0 : play.victim], *hm = &play.m[play.hitter < 0 ? 0 : play.hitter],
                  *um = &play.m[play.human < 0 ? 0 : play.human], *cm = &play.m[play.carrier < 0 ? 0 : play.carrier];
        int32_t v[33] = {scr, g.quarter, g.clock, g.poss, g.down, toGo(g), g.spot / YD, g.score[0], g.score[1],
                         g.next, play.phase, play.carrier, play.tick,
                         play.tier, play.after, play.layers, play.whistleS, play.carrier >= 0 ? play.m[play.carrier].act : -1,
#ifdef CHSIM
                         audio::simLast,       // the simulator: the last sound asked for (Sounds.h)
#else
                         -1,
#endif
                         play.charge, play.boost, dist(um->vx, um->vy) / 8,
                         play.victim < 0 ? -1 : vm->act, vm->z, vm->x / 640, vm->y / 640, vm->gx / 640, vm->gy / 640, play.hitter < 0 ? -1 : hm->act,
                         um->x / 640, um->y / 640, cm->x / 640, cm->y / 640};
        for (uint8_t i = 0; i < 33; i++) { p = fmtInt(p, v[i]); *p++ = ' '; }
        fmtStr(p, "\n");
        dbg::print(buf);
        return true;
    }
#ifdef CHSIM
    if (cmd == 'W') {
        // W (the simulator): the world line for tools/jitter.py. scr shaking
        // popDX popDY sx(0) sy(0) hitstop slow human carrier, then per man act
        // shadow(0/1) wx wu sx sy x y (w: world px, x and -y, floor; x y raw),
        // then the ball: state wx wu sx sy lift x y; then flip (the view turned).
        static char wb[1200];
        char *q = fmtStr(wb, "WORLD ");
        auto put = [&](int32_t v) { q = fmtInt(q, v); *q++ = ' '; };
        auto w = [](int32_t v) { return (int32_t)(((int64_t)v * 1638) >> 20); };
        put(scr); put(fx::shaking()); put(popDX); put(popDY); put(field::sx(0)); put(field::sy(0));
        put(hitstop); put(slow); put(play.human); put(play.carrier);
        for (uint8_t i = 0; i < N; i++) {
            const Man &m = play.m[i];
            put(m.act); put(!(m.z && m.act >= A_LIE)); put(w(m.x)); put(w(-m.y)); put(field::sx(m.x)); put(field::sy(m.y)); put(m.x); put(m.y);
        }
        const Ball &b = play.b;
        put(b.state); put(w(b.x)); put(w(-b.y)); put(field::sx(b.x)); put(field::sy(b.y));
        put((int32_t)((b.z * 1638) >> (b.state == B_KICK ? 21 : 20))); put(b.x); put(b.y);
        put(field::flip);                                // the view turned (jitter.py turns the frame back)
        fmtStr(q, "\n");
        dbg::print(wb);
        return true;
    }
#endif
    if (cmd == 'I') {          // I <tier>: the next contact hits this hard (1-4)
        while (*args == ' ') args++;
        if (*args >= '1' && *args <= '4') forceTier = (uint8_t)(*args - '0');
        return true;
    }
    if (cmd == 'Y') { forceSet(play); return true; }   // Y: the nearest free foe winds up on the carrier now
    if (cmd == 'Z') {                                  // Z: the carrier at 1800 a tick toward his goal (the zoom scripts)
        if (play.carrier >= 0) play.m[play.carrier].vy = offense((uint8_t)play.carrier) ? 1800 : -1800;
        return true;
    }
    if (cmd == 'J') {
        // T title (its play cycle from the first), M menu, K<r> kickoff (r: who
        // receives), O / D first down at the 30 on offense / defense, G first and
        // goal at their 3, H halftime, F final.
        chgame.frameCount = 0; fx::reseed(); seed = 12345; demoN = 0;
        if (args[0] == 'T') { go(TITLE); return true; }
        if (args[0] == 'M') { go(MENU); return true; }
        scr = CALL;                                   // off the title: setPlay() gives the human his side and goes to SET
        newGame();
        start(g, s.qlen, args[1] == '1');
        if (args[0] == 'O' || args[0] == 'D') { g.next = N_PLAY; g.poss = args[0] == 'D'; g.spot = 30 * YD; g.toGain = 60 * YD; }
        if (args[0] == 'G') { g.next = N_PLAY; g.poss = 0; g.spot = 97 * YD; g.toGain = 100 * YD; }   // G: first and goal at the 3
        if (args[0] == 'H' || args[0] == 'F') {
            g.score[0] = 21; g.score[1] = 14; g.yards[0] = 160; g.yards[1] = 120; g.takeaways[0] = 2; g.takeaways[1] = 1;
            go(args[0] == 'H' ? HALF : FINAL);
            return true;
        }
        beginCall();
        return true;
    }
    return false;
}
#else
bool debugCommand(char, const char *) { return false; }
#endif

}  // namespace screens
