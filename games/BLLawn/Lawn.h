// BLLawn: four lawn games on one physics model (no graphics, host-tested).
//
// Every field runs along world x from the thrower (x ~ 300) to the far end
// (x = L); y runs across it. Arcade-scale: the balls are a little big for
// their fields so the strategy view can show them.
//
//   BOCCE     grass with boards. The end's starter throws the jack
//             (pallino), then his first ball; after that the side that is
//             NOT closest throws until it is or runs out. Each side's
//             balls closer than the other's best score one; first to 7.
//   SHUFFLE   a waxed lane. Slide four discs each into the triangle at the
//             far end (10 / 8 / 7, 10 OFF behind it); discs that stop short
//             of the dead line, run off the end or off a side are gone.
//             Knock the other's discs off. A score never drops below 0.
//             First to 30, or the lead after eight ends.
//   CURLING   ice. Four stones each per end, with curl (B + UP/DOWN) and
//             sweeping (mash A while it runs: less friction, less curl).
//             Stones short of the hog line or past the back line are out.
//             Stones in the house closer to the button than the other
//             side's best score; the hammer (last stone) goes to the side
//             that did not score. Four ends, an extra end on a tie.
//   CROQUET   a lawn with five hoops and a peg. One ball each: run the
//             hoops in order (right way through) and hit the peg. A hoop
//             earns one more stroke, a roquet (hitting the other ball, once
//             between hoops) two more.
#pragma once
#include <stdint.h>
#include "src/kit/Phys.h"

namespace lawn {

static const int32_t L = 3600;              // every field's length, mm
static const uint8_t MAXB = 9;              // balls in play at most (bocce: 8 + the jack)
static const uint8_t NOBODY = 2;            // the owner of the jack
static const uint8_t NHOOPS = 5;            // croquet: hoops before the peg

enum Mode : uint8_t { BOCCE, SHUFFLE, CURLING, CROQUET, MODES };

struct Spec {
    int16_t w;              // field width, mm
    int16_t r;              // ball / disc / stone radius
    uint8_t mass;
    uint8_t perSide;        // balls each side throws per end (croquet: 1 ball)
    int16_t startX;         // delivery line
    int16_t maxS;           // speed at full power, Q8 mm/tick
    int8_t spinMax;         // B + UP/DOWN range (bocce: loft; curling: curl)
    uint8_t target;         // points to win (curling: ends; croquet: unused)
    phys::Params p;
};
extern const Spec SPECS[MODES];

// Curling's house and lines; shuffleboard's triangle; bocce's jack line.
static const int32_t TEE_X = 3000, HOUSE_R = 520, HOG_X = 2150, BACK_X = 3520;
static const int32_t TRI_X0 = 2500, TRI_X1 = 3320, OFF_X1 = 3520, DEAD_X = 2350;
static const int32_t JACK_MIN_X = 1800;
static const uint8_t SHUFFLE_ENDS = 8;        // shuffleboard: first to 30, or the lead after this many ends
static const int16_t JACK_R = 35;

struct Hoop { int16_t x, y; uint8_t dir; };    // dir: 0 +x, 1 +y, 2 -x, 3 -y (the way through)
extern const Hoop HOOPS[NHOOPS];
static const int16_t PEG_X = 1800, PEG_Y = 1100, HOOP_HALF = 115;

enum Result : uint8_t { R_NONE, R_NEXT, R_END, R_OVER };

// What happened during a shot (for the show): bits.
enum : uint16_t {
    S_HOOP = 1, S_ROQUET = 2, S_KNOCKOUT = 4, S_KISS = 8, S_OUT = 16, S_PEG = 32, S_JACKRESET = 64,
    S_SHORT = 128, S_BUTTON = 256, S_TEN = 512,
};

struct Game {
    phys::Ball balls[MAXB];
    phys::World world;
    uint8_t mode;
    uint8_t turn;           // whose shot it is: 0 / 1
    uint8_t starter;        // who throws first this end (bocce: the jack; curling: the side without the hammer)
    uint8_t nb;             // balls thrown so far this end (bocce: the jack counts)
    uint8_t cur;            // the ball being played
    uint8_t owner[MAXB];    // 0 / 1 / NOBODY
    uint8_t left[2];        // still to throw this end
    int16_t score[2];
    uint8_t end;            // ends finished
    uint8_t endWho;         // the last end: who scored (NOBODY: blank)
    uint8_t endPts;
    uint16_t counted;       // bit per ball that scored the last end
    uint16_t shot;          // S_* this shot
    uint16_t outMask;       // balls removed this shot
    // curling
    int16_t curlA;          // the thrown stone's curl: lateral accel, 1/4096 Q8 mm/tick^2 (+ = left)
    int32_t curlX, curlY;   // its remainders
    uint8_t sweep;          // 0..255, decays
    // bocce
    uint8_t airborne;       // bit per ball
    uint8_t land;           // speed lost on landing, /256 (by loft)
    // croquet
    uint8_t hoop[2];        // next hoop per player (NHOOPS: the peg)
    uint8_t strokes;        // strokes left in this turn
    uint8_t roqueted;       // has roqueted since the last hoop
    int16_t prevS[2];       // each ball's distance along its next hoop's way through (the crossing test)
};

struct Shot { uint16_t angle; uint8_t power; int8_t spin; int16_t yoff; };

void newMatch(Game &g, uint8_t mode, uint8_t starter);
void startEnd(Game &g);
// Set up the next shot: picks the shooter (g.turn) and the ball (g.cur),
// puts it on the delivery line. False when the end is over.
bool prepare(Game &g);
// Move the ball waiting on the delivery line across the field (mm from the centre).
void setDelivery(Game &g, int16_t yoff);
int16_t deliveryMax(const Game &g);
void throwBall(Game &g, const Shot &s);
int32_t speedOf(uint8_t mode, uint8_t power);
// One 60 Hz tick of a shot in progress (physics + the game's own rules).
void tick(Game &g);
bool rolling(const Game &g);
// After the balls stop: apply the rules. R_END: the end is scored (endWho,
// endPts, counted); R_OVER: the match is over (winner()).
Result judge(Game &g);
uint8_t winner(const Game &g);
bool isJack(const Game &g, uint8_t b);
bool inPlay(const Game &g, uint8_t b);

// The end as it stands: who would score and how many (NOBODY, 0: nobody).
// Shuffleboard: points for each side in pts[2].
void standing(const Game &g, uint8_t &who, uint8_t &pts, uint16_t *mask = nullptr, int16_t *pts2 = nullptr);
// Shuffleboard: the zone value under a disc (0: none; -10: 10 OFF).
int8_t zone(int32_t xmm, int32_t ymm);
// Where the ball the shot is aimed at would stop on a straight run (mm along the aim), for the aim marker.
int32_t reach(const Game &g, uint8_t power, int8_t spin);
extern int32_t reachSide;                       // ... and how far the curl carries it sideways (mm, + = left)
// The point the game is played toward this shot (the jack, the button, the next hoop ...), mm.
void focus(const Game &g, int32_t &x, int32_t &y);

// The AI: a search over shots, each played out on a scratch copy of the
// game. plan() starts a search; planStep() carries it on for `budget` work
// units (a full physics tick costs 10, a tick of the thrown ball coasting
// alone 1: call it once per frame) and says when it is done; best() is the
// best shot with the skill's error added.
struct Planner {
    uint8_t i, n;
    uint8_t running;        // a candidate is being played out on the scratch game
    uint16_t t;             // its ticks
    uint32_t work;          // work done (a coasting tick 1, a full physics tick 10)
    Shot shot;              // the candidate being played out
    int32_t bestScore;
    Shot bestShot;
    uint32_t seed;
    uint8_t skill;
    uint8_t power;          // the rival's power (0..255): leans the error long or short
};
void plan(Planner &p, const Game &g, uint8_t skill, uint8_t power, uint32_t seed);
bool planStep(Planner &p, const Game &g, uint16_t budget);
Shot best(const Planner &p, const Game &g);
int32_t evaluate(const Game &g, uint8_t me);    // how good the field looks for `me`

}  // namespace lawn
