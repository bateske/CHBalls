// BLPool: the table, the balls and the rules (no graphics, host-tested).
//
// A 7 ft bar table (1981 x 991 mm of cloth) with arcade-sized balls (80 mm:
// a third bigger than real ones, so the strategy view can show them). The
// world's origin is the cloth's bottom-left corner, x along the table.
//
//   8-BALL    solids (1-7) or stripes (9-15), decided by the first legal pot;
//             clear yours, then the 8. Potting the 8 early, or scratching on
//             it, loses. A foul gives the other player ball in hand.
//   9-BALL    hit the lowest ball first; pot anything legally and shoot
//             again; the 9 wins when it is the last ball, or off the lowest
//             ball in a combination. A 9 that drops any other way (a slop)
//             is spotted and the turn passes.
//   PRACTICE  no rules: a fresh rack whenever you like.
#pragma once
#include <stdint.h>
#include "src/kit/Phys.h"

namespace pool {

static const int32_t W = 1981, H = 991;     // cloth, mm
static const int16_t R = 40;                // ball radius, mm
static const uint8_t NBALLS = 16;           // 0 = cue ball, 1..15
static const uint8_t NPOCKETS = 6;

enum Mode : uint8_t { EIGHT, NINE, PRACTICE };
enum Group : uint8_t { OPEN, SOLIDS, STRIPES };
enum Result : uint8_t {
    R_NONE,         // shot not over yet
    R_AGAIN,        // same player shoots again
    R_TURN,         // the other player's turn
    R_FOUL,         // the other player, with ball in hand
    R_WIN,          // the shooter wins the frame
    R_LOSE,         // the shooter loses the frame
    R_SPOT,         // 9-ball: the 9 dropped on a slop: spotted, the other player's turn
};

struct Pocket { int16_t x, y, r; };
extern const Pocket POCKETS[NPOCKETS];
extern const phys::Seg CUSHIONS[];
extern const uint8_t NCUSHIONS;

// What happened during one shot, for the rules and the show.
struct ShotLog {
    uint8_t firstHit;           // first object ball the cue ball touched (0 = none)
    uint16_t potted;            // bit n: ball n went down this shot
    uint8_t pottedOrder[NBALLS];
    uint8_t npotted;
    uint8_t cushions;           // cushion hits after the first contact (for banks)
    uint8_t cueCushions;        // cue ball cushion hits before first contact (kick shots)
    uint16_t banked;            // bit n: ball n hit a rail (not a pocket's jaw) after the first contact
    uint8_t nineBy;             // the first ball to touch the 9 (0xFF: none), for 9-ball's combinations
    bool scratch;
};

struct Game {
    phys::Ball balls[NBALLS];
    phys::World world;
    uint8_t mode;
    uint8_t turn;               // 0 / 1
    uint8_t group[2];           // Group per player (8-ball)
    uint16_t down;              // bit n: ball n is off the table
    bool ballInHand;
    bool breakShot;
    ShotLog log;
    uint8_t lastPocket[NBALLS]; // which pocket each ball went into (for the show)
    uint8_t lost;               // after R_LOSE: LOST_EARLY / LOST_SCRATCH / LOST_FOUL
};
enum : uint8_t { LOST_EARLY = 1, LOST_SCRATCH, LOST_FOUL };

void newRack(Game &g, uint8_t mode, uint32_t seed);
// Strike the cue ball (speed Q8 mm/tick; the break gets a quarter more).
void beginShot(Game &g, uint16_t angle, int32_t speed, int16_t follow);
// One 60 Hz tick of a shot in progress: physics, pockets, the log. Returns
// a bitmask of the balls potted this tick (the show plays them).
uint16_t tick(Game &g);
bool rolling(const Game &g);
Result judge(Game &g);          // after the balls stop: apply the rules, switch turns

// The ball the shooter must hit first (9-ball: lowest; 8-ball: 0 = any of
// the group / the 8); for the aim snap and the AI.
bool legalTarget(const Game &g, uint8_t ball);
uint8_t lowestOnTable(const Game &g);
// The direction of (dx, dy) (65536 per turn), exact to a unit (fix::atan2 is not).
uint16_t aimAt(int32_t dx, int32_t dy);
bool onTable(const Game &g, uint8_t ball);
// Ball in hand: may the cue ball go here (mm)?
bool canPlace(const Game &g, int32_t x, int32_t y);
void placeCue(Game &g, int32_t x, int32_t y);
// Balls left for player p (8-ball: their group; for the HUD).
uint8_t remaining(const Game &g, uint8_t p);

// The AI's shot for the current player: angle, speed (Q8 mm/tick) and
// follow. skill 0..255 (aim noise shrinks as it grows); pace 0..255 (how
// much roll past the pocket it plays for: the rival's power). From skill 170
// up it also plays position (the next shot counts, more with skill; follow
// or draw to get there). Deterministic for a given seed.
struct Plan { uint16_t angle; int32_t speed; int16_t follow; uint8_t target, pocket; int16_t score; };
Plan plan(const Game &g, uint8_t skill, uint32_t seed, uint8_t pace = 128, bool position = true);
// Ball in hand for the AI: put the cue ball where the best shot is (a coarse
// grid; behind the head string for a break).
void placeBest(Game &g, uint32_t seed);

}  // namespace pool
