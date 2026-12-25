// BLFootball: the game without graphics. One play on the field, the
// rulebook between plays, and the CPU's calls. Host-tested.
//
// Five a side on a full-size field. The offense calls PASS, HANDOFF or QB
// RUN; the defense calls CLOSE, DEEP or RUSH, and the pair tilts the play
// (rock-paper-scissors): CLOSE smothers the QB run and is beaten deep by
// the pass, DEEP takes the pass away and gives up the handoff, RUSH blows
// up the handoff and is escaped by the QB run. Inside the play the human
// wins it with timing: a receiver's window, the sack clock, a juke in a
// diver's window (his aim locked, B), a dive as the triangle over him flashes.
//
// Coordinates are the play's own: the offense attacks +y. Units are
// 1/4096 yard. The field is 120 x 53 1/3 yards with end zones at both ends.
#pragma once
#include <stdint.h>

namespace fb {

static const int32_t YD = 4096;
static const int32_t FIELD_W = 53 * YD + YD / 3, FIELD_L = 120 * YD;
static const int32_t GOAL_OWN = 10 * YD, GOAL_OPP = 110 * YD, MID_X = FIELD_W / 2;
static const int32_t HASH = 23 * YD + 7 * YD / 12;
static const uint8_t N = 10;              // 0-4 offense, 5-9 defense
enum Role : uint8_t { C, QB, RB, WL, WR, DL, LB, CL, CR, S };
enum Call : uint8_t { PASS, HANDOFF, QBRUN, PUNT, FIELDGOAL, KICKOFF };
enum Defense : uint8_t { CLOSE, DEEP, RUSH };
enum Pose : uint8_t { P_STAND, P_RUN, P_STANCE, P_THROW, P_CATCH, P_DIVE, P_DOWN, P_BLOCK, P_KICK, P_CHEER, P_LOAD, P_HIT, P_TUMBLE, P_STIFF };
enum State : uint8_t { DOWNED = 1, STUN = 2, DIVING = 4, ENGAGED = 8, LUNGE = 16, JUKED = 32, HELD = 64 };
// What a man is doing outside the run of play (Man.act): the dive's beats, a
// break's fall, and after the whistle the hit, the tumble, lying, riding. A
// man running to the pile (F_COSMETIC) is in A_NONE until he loads (A_SET).
enum Act : uint8_t { A_NONE, A_SET, A_AIR, A_SKID, A_GROUND, A_GETUP, A_HIT, A_TUMBLE, A_LIE, A_RIDE };
enum Flag : uint8_t { F_BEATEN = 1, F_HUMAN = 2, F_PERFECT = 4, F_HIT = 8, F_LOCKED = 16, F_LATE = 32, F_COSMETIC = 64, F_STIFF = 128 };
enum BallState : uint8_t { B_HELD, B_AIR, B_KICK, B_DEAD };
enum End : uint8_t { E_NONE, E_TACKLE, E_OUT, E_TD, E_SAFETY, E_INCOMPLETE, E_FG_GOOD, E_FG_MISS, E_TOUCHBACK };
enum Ev : uint32_t {
    V_SNAP = 1, V_HANDOFF = 2, V_THROW = 4, V_CATCH = 8, V_INT = 16, V_TACKLE = 32, V_FUMBLE = 128,
    V_SACK = 256, V_SWAT = 512, V_KICK = 1024, V_JUKE = 2048, V_WHIFF = 4096, V_LATERAL = 8192, V_DIVE = 16384,
    V_WHISTLE = 32768, V_BOOST = 1u << 16, V_TURBO = 131072,
    V_LOCK = 1u << 19, V_PERFECT = 1u << 20, V_CHARGE = 1u << 21, V_BREAK = 1u << 22,
    V_LAND = 1u << 23, V_PILE = 1u << 24, V_LATE = 1u << 25, V_SWITCH = 1u << 26,
    V_WALL = 1u << 27          // settle(): a scorer into the wall past the end zone at WALL_V or more (BLAMMO; lander: him)
};

struct Pad { int8_t dx, dy; uint8_t aHeld, a, bHeld, b; };   // a, b: just pressed

struct Man {
    int32_t x, y, gx, gy;
    int16_t vx, vy;
    uint8_t st, cool, pose, face, t, want;
    int8_t mate;               // engaged with (blocks); in a dive's SET and AIR, his target; on the pile, his slot
    uint8_t act, at;           // Act, and its tick (a tumble rests on 3Q - 1: its last quarter turn);
                               // a CPU carrier in A_NONE: ticks to his planned juke
    int8_t z;                  // lift off the turf, action-view pixels
    uint8_t fl;                // Flag bits
    uint8_t slip;              // out of an act, while his run turns: how fast he slides off the way he
                               // wants to go (units a tick / 4, to 255; all his speed braking against it)
};                             // in a dive's SET and AIR, gx/gy is where it ends
static_assert(sizeof(Man) == 32, "Man stays 32 B");

struct Ball {
    int32_t x, y, z, x0, y0, x1, y1;
    uint16_t t, T;
    int16_t peak;
    int8_t holder, target;
    uint8_t state;
};

// A side as the engine sees it: how fast and how sharp (0-15), from the
// level (the CPU) or the human's steady team.
struct Side { uint8_t speed, power, skill; };

struct Play {
    Man m[N];
    Ball b;
    Side side[2];              // offense, defense
    int32_t los, ballX, toGain;
    uint32_t rng, events;
    uint16_t tick;
    uint8_t call, defense;     // Call, Defense
    int8_t adv;                // the matchup: +1 the offense's call wins it, -1 the defense's
    uint8_t phase, end;        // 0 set, 1 live, 2 over; End
    int32_t endX, endY;
    int8_t carrier, human, sel, lunger;   // man indices, -1 none
    int8_t hitter, victim;     // the tackle's two men (-1 none): settle() and the presentation
    uint8_t after;             // settle() ticks since the play ended (S), saturating at 250
    uint8_t tier;              // the tackle's hit, 1 wrap, 2 big, 3 crush, 4 perfect (the
                               // knock: the victim's velocity in the tick of the hit)
    uint8_t lander, layers;    // the last man to land (V_LAND, V_PILE), or whose dive missed (V_WHIFF); bodies on the pile
    uint8_t pilers;            // men sent onto the pile (their slots)
    uint8_t whistleS;          // the S of V_WHISTLE (0: not yet)
    uint8_t humanSide;         // 0 offense, 1 defense, 2 nobody (the CPU plays both)
    uint8_t sack, sackT;       // ticks of protection left (the sack clock), and at the snap
    uint8_t idle;              // ticks since the human last steered: his man runs his job when idle
    uint8_t qte;               // ticks left in the perfect window of the diver `lunger` (the human's carrier: B);
                               // the cues' only: Screens zeroes it on a perfect juke and at the whistle
    uint16_t nextSet;          // the dive token: no SET before this tick
    uint8_t jukeCD, grace;     // the human's juke cooldown; ticks after a catch with no SET
    uint8_t tapCD;             // ticks to the human's next tap
    uint8_t routes, lane;      // the receivers' route pair, the run's lane
    uint8_t kickPower;         // 0-255 from the meter
    uint8_t thrown, crossed, turnover, kicked, sacked, intercepted, fumbled, selLock;   // bytes, not bits: smaller code
    uint8_t boost;             // ticks left of the human's boost, top x5/4 (a released drift's charge)
    uint8_t charge;            // the human's drift: ticks of his arc (CH_MIN: charged, rainbow), to CH_CAP
    int8_t arc;                // the way it bends (the sign of his slide across his intent)
    uint8_t drift;             // this tick: 0, 1 skidding (green dust), 2 charged (rainbow)
};

void setup(Play &p, uint8_t call, uint8_t defense, int32_t los, int32_t ballX, int32_t toGain,
           const Side &off, const Side &def, uint8_t humanSide, uint32_t seed);
void snap(Play &p);
void step(Play &p, const Pad &pad);
// After the whistle (phase 2), once a tick: the play settles (it never changes the
// result), the tackling side piles on, and V_WHISTLE sounds when it has.
void settle(Play &p, const Pad &pad);
// The scorer keeps his momentum through the end zone (cosmetic: the touchdown
// is scored at the line): friction 1/64 a tick while he is faster than
// ROLL_SLOW, 1/16 under it. The wall 3 yd past each end line: at WALL_V or
// more toward it he slams into it (V_WALL) and bounces off head over heels;
// slower, he stops there.
static const int16_t ROLL_SLOW = 300, WALL_V = 300;
// The dive's window, for the cues: the aim locks LOCK ticks before the launch and
// stays beatable for WIN_AFTER air ticks; his hands are live to air tick HIT_OFF.
static const uint8_t LOCK = 6, WIN_AFTER = 2, HIT_OFF = 17;
// The human's B tap: a kick of TAP_V the way he faces (the pad; let go, his run),
// at most one every TAP_CD ticks, free (no meter: the infinite mushroom). What
// he has he keeps (move()), so taps are how he GOES: VMAX is the only cap.
static const uint8_t TAP_CD = 10;
static const int16_t TAP_V = 256, VMAX = 2048;
// The human's drift: at DRIFT_SP or more a tick, sliding 25-104 degrees off
// the pad's way, an arc charges a tick at a time (to CH_CAP); from CH_MIN it
// is charged, and lining up (under 15 degrees), letting go, a cutback or a B
// tap fires it: a push of CH_V x charge along the pad and charge ticks of
// top x5/4 (V_BOOST). Past 104 degrees the charge is lost. The green dust is
// a skid: only while his run turns (move()); another carrier's from
// DUST_SLIP (Man.slip, 0 unless his run turns) at DRIFT_SP.
static const int16_t DRIFT_SP = 320;
static const uint8_t CH_MIN = 24, CH_CAP = 48, CH_V = 4, DUST_SLIP = 40;
// The dust (and the drift pose) of man i: 2 the human's charged arc, 1 the
// human's or a carrier's skid (his run turning off his intent), else 0.
uint8_t dust(const Play &p, uint8_t i);
extern uint8_t forceTier;          // debug: the next contact's tier (0: as it comes)
void forceSet(Play &p);            // debug: the nearest free foe winds up on the carrier now
// How open receiver r is for a throw now: >24 open, >0 tight, else covered.
int16_t openness(const Play &p, uint8_t r);
int32_t dist(int32_t dx, int32_t dy);
bool offense(uint8_t i);
bool passing(const Play &p);       // a pass call, the passer still behind it with the ball
int8_t matchup(uint8_t call, uint8_t defense);

// ------------------------------------------------------------------ rules
enum Next : uint8_t { N_KICKOFF, N_PLAY, N_PAT, N_HALFTIME, N_FINAL };
struct Game {
    uint8_t score[2], quarter, poss, down, next, kicker, receiver, qlen;
    uint16_t clock;            // tenths of a second left in the quarter
    int32_t spot, ballX, toGain;   // spot: yards from the offense's own goal line
    uint8_t running, lastPoints, firstDown, turnover;
    int16_t gained;            // the last play's yards (x16)
    int16_t yards[2];          // for the final screen (a side can be behind)
    uint8_t takeaways[2];
};
void start(Game &g, uint8_t qlen, uint8_t receiver);
int8_t direction(const Game &g, uint8_t side);   // +1 if `side` attacks the far end
void place(const Game &g, int32_t &los, int32_t &ballX, int32_t &toGain);
void tick(Game &g);                // the live clock, once a tick
void runoff(Game &g);              // between plays when the clock runs
void resolve(Game &g, const Play &p);
uint8_t toGo(const Game &g);
int8_t yardLine(const Game &g);    // -49..50: negative is the offense's own half
void secondHalf(Game &g);

// ------------------------------------------------------------------ the CPU's calls
// What the CPU calls (side 1), reading the human's habits; level 0-2.
uint8_t cpuOffense(const Game &g, uint8_t level, uint32_t seed);
uint8_t cpuDefense(const Game &g, uint8_t level, uint32_t seed);
void learn(const Game &g, uint8_t call, bool offense);   // the human's call this down
uint8_t suggest(const Game &g);    // the human's default on offense (the A path)
void resetHabits();

}  // namespace fb
