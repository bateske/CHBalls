// BLFoos: the table, the rods, the ball and the rules (no graphics, host-tested).
//
// A foosball table of 1100 x 640 mm with an arcade-sized ball (44 mm). The
// world's origin is the playfield's bottom-left corner, x along the table.
// Side 0 defends the goal at x = 0 and attacks +x; side 1 the other way.
//
// Eight rods, as on a real table, from x = 0: side 0's goalie (1 man) and
// defence (2), side 1's attack (3), side 0's midfield (5), side 1's
// midfield (5), side 0's attack (3), side 1's defence (2) and goalie (1).
//
// A rod slides across the table and spins. Spinning is a kick: the kick
// button winds the rod back (the feet rise behind, the ball can roll under
// them), releasing swings it through; the further it was wound, the faster
// the feet come round. While the feet are near the bottom they are circles
// in the kit's physics (phys::Ball with a huge mass, moved every tick), so
// a moving foot hits the ball with its own speed and the contact point
// sets the angle - a little: the feet are flat, so a swing sends the ball
// mostly where the foot is going (forward, angled by the rod's slide).
//
// Three rules keep a side from beating itself: a goalie or defender with
// the ball just behind him rolls over the top and clears it forward (a
// midfield or attack rod back-heels it softly instead); the men in front of
// their own side's hard ball lift their feet and let it through; and a
// follow-through comes back through the bottom slowly.
//
// First to `target` goals wins. After a goal the ball comes back in from a
// side hole at the halfway line; a ball that sits still for four seconds
// is served again (DEAD BALL).
#pragma once
#include <stdint.h>
#include "src/kit/Phys.h"

namespace foos {

static const int32_t W = 1100, H = 640;     // playfield, mm
static const int16_t R = 22;                // ball radius, mm
static const int16_t FOOT_R = 13;           // a man's foot as a circle
static const int32_t GOAL_W = 210;          // the mouth
static const int32_t GOAL_Y0 = (H - GOAL_W) / 2, GOAL_Y1 = (H + GOAL_W) / 2;
static const int32_t GOAL_D = 70;           // depth of the goal box
static const int32_t LEG = 70;              // rod axis to the centre of the foot
static const int32_t ROD_Z = LEG + FOOT_R;  // rod height above the surface
static const uint8_t NRODS = 8;
static const uint8_t SLOTS = 10;            // men near the ball in the physics at once
static const int32_t STRIKE = 6400;         // |angle| below this: the feet are down (35 degrees)
static const int32_t WIND_MAX = 15000;      // full wind-up (82 degrees back)
static const int32_t SWING_END = 15000;     // follow-through

enum Role : uint8_t { GOALIE, DEFENSE, MIDFIELD, ATTACK };
struct RodDef { int16_t x; uint8_t side, role, men; int16_t spacing, travel; int16_t speed; };
extern const RodDef RODS[NRODS];
extern const uint8_t SIDE_RODS[2][4];       // each side's rods, goalie first

// K_ROLL: a goalie or defender with the ball just behind him rolls the rod
// forward over the top, so the foot comes down behind the ball moving
// forward and clears it (the swing takes over once it has wrapped round).
enum KickState : uint8_t { K_IDLE, K_WIND, K_SWING, K_RETURN, K_ROLL };
static const int32_t ROLL = 2600;           // spin per tick of the roll

struct Rod {
    int32_t y;              // Q8 mm: the middle of the rod's men (H/2 when centred)
    int32_t vy;             // Q8 mm this tick
    int32_t a;              // spin, 65536 per turn, + = feet forward (toward the side's attack)
    int32_t w;              // spin speed while swinging
    uint8_t state;          // KickState
    uint8_t wind;           // ticks wound up
    int8_t kdir;            // this kick's way round: +1 forward, -1 a back heel
};

// What a rod is told to do this tick (by the player, the assist or the AI).
struct RodCmd {
    bool track;             // slide toward `target`, else by `dir`
    int8_t dir;             // -1 / 0 / +1 (toward -y / stop / +y)
    uint8_t speed;          // tracking speed, % of the rod's full speed
    bool kick;              // the kick button is held
    bool soft;              // (the gentle rival) every kick a soft one
    int32_t target;         // Q8 mm, the rod's middle
};

enum Phase : uint8_t { P_SERVE, P_PLAY, P_GOAL, P_OVER };

enum : uint16_t {
    EV_KICK = 1,            // a man touched the ball (kickSpeed, kickRod)
    EV_WALL = 2,            // the ball hit a wall (wallSpeed)
    EV_POST = 4,            // ... a goal post
    EV_GOAL = 8,            // scorer: g.scorer
    EV_DEAD = 16,           // dead ball, served again
    EV_SERVE = 32,          // the ball comes in
    EV_SAVE = 64,           // a man stopped a ball heading into his goal (kickRod)
    EV_SHOT = 128,          // a man sent the ball at the other goal (kickRod)
};

struct Game {
    phys::Ball balls[1 + SLOTS];    // 0: the ball; then the men near it
    phys::World world;
    uint8_t slotRod[SLOTS], slotMan[SLOTS];
    Rod rods[NRODS];
    RodCmd cmd[NRODS];
    uint8_t score[2];
    uint8_t target;                 // first to
    uint8_t phase;                  // Phase
    uint16_t phaseT;
    uint8_t scorer;                 // the side that scored last
    uint8_t lastRod;                // last rod to touch the ball (0xFF: none)
    uint8_t serveSide;              // the side the next serve favours
    uint16_t slowT;                 // ticks the ball has been nearly still
    uint16_t touchT;                // ticks since a man last touched it
    uint32_t seed;
    // this tick, for the show
    uint16_t ev;
    uint16_t kickSpeed, wallSpeed;  // Q8 mm/tick
    uint8_t kickRod;
    int16_t evX, evY;               // where the last contact was, mm
    // the match, for the result
    uint8_t shots[2], saves[2];     // shots on goal from the midfield and attack; the goalie's saves
    uint16_t topShot[2];            // fastest shot, Q8 mm/tick
};

void newMatch(Game &g, uint8_t target, uint32_t seed);
void tick(Game &g);                 // one 60 Hz tick; fill g.cmd first

// Geometry.
int32_t manY(const Game &g, uint8_t rod, uint8_t k);           // mm
int32_t footX(const Game &g, uint8_t rod);                     // mm, from the spin
int32_t footZ(const Game &g, uint8_t rod);                     // mm above the surface (the foot's centre)
inline int8_t dirOf(uint8_t side) { return side ? -1 : 1; }
inline bool feetDown(const Rod &r) { return r.a > -STRIKE && r.a < STRIKE; }
bool ballLive(const Game &g);
// Where would the ball cross side `side`'s goal line (y, mm) if it rolls
// on? False if it is not heading there.
bool heading(const Game &g, uint8_t side, int32_t &yAt);
bool inMouth(int32_t y);
// A shot that side `side`'s men cannot reach in time: the ball is heading
// into the mouth, hard, from within `range` mm, and no man of a rod between
// it and the goal can slide onto its line before it gets there.
bool threat(const Game &g, uint8_t side, int32_t range);

// Control helpers. The side's rods are indexed 0..3 (goalie .. attack).
// The rod a player should hold: the one nearest the ball, ahead of it
// preferred; sticks with `cur` unless another is clearly better.
uint8_t autoRod(const Game &g, uint8_t side, uint8_t cur);
// A human side: rod `active` slides by dir and kicks on `kick`; the other
// rods follow the ball on their own at `assist` % speed.
void human(Game &g, uint8_t side, uint8_t active, int8_t dir, bool kick, uint8_t assist);

// The rival: skill 0..255 (reactions, speed, aim), power 0..255 (how long
// it winds up). Deterministic for a given game.
// gentle: the EASY rival (set it after aiReset). Slow and sloppy, but it
// never dozes: it always plays the ball forward, so standing still loses.
struct Ai { uint8_t think, doze; uint8_t windGoal[4]; int32_t want[4]; int16_t aimErr; uint8_t gentle; };
void aiReset(Ai &a);
void ai(Game &g, uint8_t side, uint8_t skill, uint8_t power, Ai &st);

}  // namespace foos
