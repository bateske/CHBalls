// BLSkee: the alley, the ball and the rules (no graphics, host-tested).
//
// An arcade skee-ball alley, in millimetres: x across the lane (0 = the
// middle), y up the lane from the foul line. The ball rolls up the lane on
// the kit's physics (friction, the side walls, english as curl), meets the
// hump at HUMP_Y and is thrown into the air (the kit's height and gravity);
// where it comes down on the ring board decides the score:
//
//      100   the two small holes in the top corners
//       50   the hole at the top in the middle, between them
//       40   the cup in the middle of the rings, then the rings 30, 20
//       10   everything else on the board (it rolls to the 10 hole); a
//            ball that flies long hits the net and drops into the 10s
//        0   too soft to clear the hump: it rolls back to the gutter
//
// The 40 is the safe ball (a miss is a 30), the 50 and the 100s the
// risky ones (a miss is a 10 or a 20), as on the real machine.
//
// A ball that comes down on a ring's lip (or a 100 hole's rim) rattles: it
// pops up and falls one side or the other, up to three times.
//
// The physics world is flat (z = 0 everywhere); the drawing tilts the board
// toward the player (Lane.cpp) so the rings face the 3D camera.
#pragma once
#include <stdint.h>
#include "src/kit/Phys.h"

namespace skee {

static const int32_t HW = 320;              // half the lane's width
static const int32_t START_Y = 200;         // where the ball is released
static const int32_t HUMP_Y0 = 2300;        // the ramp up to the hump starts
static const int32_t HUMP_Y = 2400;         // the hump's lip: the ball takes off here
static const int32_t BOARD_Y = 2450;        // the ring board starts
static const int32_t BACK_Y = 3250;         // the back net
static const int32_t RING_Y = 2800;         // centre of the rings
static const int16_t R = 36;                // the ball's radius
static const int32_t HOLE_X = 232, HOLE_Y = 3120, HOLE_R = 26;   // the 100 holes (at +-HOLE_X)
static const int32_t FIFTY_R = 60;          // the 50 hole, at (0, HOLE_Y)
static const int32_t RIM = 12;              // half the width of a lip, mm
static const uint8_t NRINGS = 3;
extern const int16_t RINGS[NRINGS];         // radii of the 40 cup and the 30, 20 rings (inner to outer)
static const uint8_t BALLS = 9;             // per player per game
static const uint16_t MAX_DEV = 1400;       // the aim may turn this far either way of straight (65536/turn)
static const uint16_t STRAIGHT = 16384;     // heading straight up the lane
static const int32_t MAX_X = HW - R - 24;   // how far across the ball may be released

// Shot power 0..255 to the ball's speed (Q8 mm per tick).
inline int32_t speedOf(int32_t power) { return 5000 + power * 12000 / 255; }
// The power meter runs this far a tick (up to 255 and back down).
static const int32_t METER_STEP = 4;
// English -3..3 to the kit's curl.
static const int16_t CURL_STEP = 420;

enum State : uint8_t { READY, ROLL, FLY, DONE };

enum Event : uint8_t {
    EV_LAUNCH = 1,      // off the hump
    EV_RIM = 2,         // a lip: the ball pops up
    EV_SCORE = 4,       // dropped in (value in Game::value)
    EV_GUTTER = 8,      // rolled back: 0
    EV_WALL = 16,       // a side wall or the net
    EV_LAND = 32,       // first touchdown on the board (landX, landY)
    EV_BACK = 64,       // too soft: turned back at the hump
};

struct Game {
    phys::Ball ball;
    phys::World world;
    uint8_t players;            // 1 (solo) or 2
    uint8_t turn;               // whose ball
    uint8_t thrown[2];          // balls thrown so far
    uint16_t score[2];
    uint8_t hundreds[2];        // 100s hit (for the tickets)
    uint8_t state;              // State of the ball in play
    uint8_t rattles;
    int16_t value;              // the last ball's score (-1 while in play)
    int16_t landX, landY;       // where it first came down (mm)
    int16_t releaseX;           // the human's release point
    uint16_t ticks;             // ticks since the release
    uint32_t rng;
};

void newGame(Game &g, uint8_t players, uint32_t seed);
// Roll the next ball from (x, START_Y) along `heading` (65536/turn,
// STRAIGHT = up the lane) at `power` 0..255 with english -3..3.
void beginShot(Game &g, int32_t x, uint16_t heading, uint8_t power, int8_t english);
// One 60 Hz tick of the ball in play: returns Event bits.
uint8_t tick(Game &g);
// After DONE: book the score, pass the turn. True when the game is over.
bool finishBall(Game &g);
bool over(const Game &g);
uint8_t ballsLeft(const Game &g, uint8_t p);

// What a point on the board scores, and whether it lies on a lip (*cx,*cy:
// the centre of that lip's circle).
int16_t region(int32_t x, int32_t y);
bool onRim(int32_t x, int32_t y, int32_t *cx, int32_t *cy);

// Where a shot first comes down (or 0 / gutter): true if it reaches the
// board. With `path`, it only runs up the lane instead: path gets up to
// npath points (mm, every 4 ticks) of the way to the hump.
struct Pt { int16_t x, y; };
bool predict(int32_t x, uint16_t heading, uint8_t power, int8_t english, int32_t *lx, int32_t *ly,
             Pt *path = nullptr, uint8_t npath = 0, uint8_t *nout = nullptr);

// The AI's ball: release point, heading and power for the target it picks.
// skill 0..255 shrinks the noise; nerve 0..255 picks the 50 and the 100s
// over the safe 40 more often.
struct Plan { int16_t x; uint16_t heading; uint8_t power; int8_t english; uint8_t target; };
Plan plan(const Game &g, uint8_t skill, uint8_t nerve, uint32_t seed);
// The rival's skill on this alley: the cast's skill (rivals::skill) pulled
// toward the level's, so EASY / CLUB / PRO stay a ladder for every rival.
uint8_t levelSkill(uint8_t castSkill, uint8_t level);

// Tickets the machine prints for a game's score.
uint16_t tickets(uint16_t score, uint8_t hundreds);

}  // namespace skee
