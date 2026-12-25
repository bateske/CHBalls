// BLMiniGolf: the course, the ball on it and the rules (no graphics, host-tested).
//
// A hole is a grid of 256 mm tiles (Holes.cpp, drawn as text in
// tools/holes.py): flat green, sand, water, raised plateaus and the ramps up
// to them, and 45 degree corner cuts. The walls come from the grid: wherever
// two tiles do not join, a kit segment. On top of the kit's physics this
// module adds what a mini golf course has and the kit does not: the slope
// of a ramp pulling the ball down, sand dragging it, the windmill's turning
// blades (segments that move and swat), bumpers that slide to and fro and
// pop the ball away, tunnels, speed pads, water, and the cup, which takes a
// slow ball, spits out a quicker one round its lip and lets a fast one hop
// over.
//
// Units: mm and the kit's Q8 mm per tick. World x east, y north, origin the
// grid's south-west corner.
//
// Play: up to two players with their balls on the course together; the
// one farther from the cup (by the path round the walls) putts next, so the
// turns alternate as in real golf. Six strokes at most (then 7 goes on the
// card), a stroke's penalty and the last spot again for water.
#pragma once
#include <stdint.h>
#include "src/kit/Phys.h"
#include "Holes.h"

namespace golf {

static const int32_t T = 256;               // tile, mm
static const uint8_t GW = 14, GH = 11;      // the largest hole
static const int16_t R = 56;                // the ball, mm
static const int16_t CUP_R = 100;
static const int32_t RISE = 56;             // a plateau's height, mm
static const int32_t WALL_Z = 80;           // walls stand this far above the green
static const int16_t BUMP_R = 72;           // a bumper's radius
static const uint8_t MAXSEG = 56, MAXOBS = 6, MAXBUMP = 3, NB = 2 + MAXBUMP;
static const uint8_t MAXSTROKES = 6;
static const int32_t VMAX = 7400;           // the hardest putt, Q8 mm/tick
static const int32_t DECEL = 20;            // rolling friction, Q8 mm/tick^2
static const int32_t DMAX = VMAX * VMAX / (2 * DECEL) / 256;   // how far it rolls on the flat, mm
static const uint8_t MAXHOLES = 18;

enum Tile : uint8_t { VOID, FLAT, SAND, WATER, MESA, RAMP_E, RAMP_N, RAMP_W, RAMP_S, CUT_NE, CUT_NW, CUT_SW, CUT_SE };
enum ObType : uint8_t { OB_NONE, OB_WALL, OB_MILL, OB_BUMPER, OB_TUNNEL, OB_BOOST };

struct Ob { uint8_t type, a, b, c, d, e; };     // as packed (coordinates in eighths of a tile)
inline int32_t e8(uint8_t v) { return (int32_t)v * 32; }   // eighths of a tile -> mm

extern const uint8_t COURSE[];
static const uint8_t NHOLES = BLMG_NHOLES;
extern const char *const NAMES[];

// The hole being played, decoded (shared by the game and the AI's probes).
struct Hole {
    uint8_t index, w, h, par, nobs, nbump;
    bool moving;                            // a windmill or a sliding bumper (the AI times its putt)
    int16_t teeX, teeY, cupX, cupY;         // mm
    uint8_t tiles[GH][GW];
    uint8_t field[GH][GW];                  // tiles to the cup round the walls (255: cut off)
    phys::Seg segs[MAXSEG];
    uint8_t nstatic, nsegs;                 // walls, then the windmill's blades
    Ob obs[MAXOBS];
};
extern Hole hole;

// EASY's help for the human (ball 0): the cup's pull reaches 4 mm further and
// pulls 1 harder per unit (0 = none; the AI and the host tests play without it).
extern uint8_t assist;

// What happened, a bit each (tick()'s return, Game::shotEv for the shot).
enum : uint16_t {
    EV_WALL = 1, EV_HOLED = 2, EV_LIPOUT = 4, EV_SPLASH = 8, EV_TUNNEL_IN = 16, EV_TUNNEL_OUT = 32,
    EV_BUMPER = 64, EV_MILL = 128, EV_SAND = 256, EV_HOP = 512, EV_BOOST = 1024, EV_BALL = 2048,
};

struct Player {
    uint8_t strokes;        // this hole
    bool holed, teed, splash;
    uint8_t slow;           // ticks crawling (a ball pinned on a slope is stopped by force)
    uint8_t tunnel;         // ticks left inside a tunnel (hidden)
    uint8_t tunnelOb;
    bool lipped;            // went round the lip on this pass over the cup
    int32_t tunnelSpeed;
    int32_t lastX, lastY;   // where the last putt was played from (water sends it back)
    uint8_t card[MAXHOLES];
};

struct Game {
    phys::Ball balls[NB];   // 0, 1: the players' balls; 2..: bumpers
    phys::World world;
    Player pl[2];
    uint8_t np;             // players (1 or 2)
    uint8_t turn;
    uint8_t first;          // course hole index of the round's first hole
    uint8_t holeNo;         // 0.. within the round
    uint8_t nholes;
    uint16_t clock;         // ticks on this hole (the windmill and bumpers run on it)
    uint16_t shotEv;
    int16_t evX, evY;       // where the last splash / lip-out / pop happened, mm
};

// The course.
uint8_t tileAt(int32_t x, int32_t y);
int32_t floorZ(int32_t x, int32_t y);       // the green's height, mm
int32_t pathDist(int32_t x, int32_t y);     // mm-ish distance to the cup round the walls
void loadHole(uint8_t index);
const uint8_t *holeData(uint8_t index);
uint8_t parOf(uint8_t index);

// Obstacles at the game's clock.
void millBlade(uint8_t ob, uint8_t blade, uint16_t clock, int32_t &x0, int32_t &y0, int32_t &x1, int32_t &y1);
void animate(Game &g);                      // clock++ and the moving parts placed (no physics)

// A round of `holes` holes starting at course hole `first`.
void newRound(Game &g, uint8_t np, uint8_t first, uint8_t holes);
void startHole(Game &g);                    // the round's holeNo
void prepareTurn(Game &g);                  // put the player's ball on the tee if it is not in play
int32_t speedOf(uint8_t power);             // 0..255 -> Q8 mm/tick (distance grows with power)
void putt(Game &g, uint16_t angle, uint8_t power);
uint16_t tick(Game &g);                     // one 60 Hz tick of a putt in progress: EV_ bits
bool rolling(const Game &g);
enum Outcome : uint8_t { O_NONE, O_HOLED, O_SPLASH, O_PICKUP };
Outcome endShot(Game &g);                   // after it stops: water, pick-ups, the next player
bool holeOver(const Game &g);
void ballPos(const Game &g, uint8_t p, int32_t &x, int32_t &y);   // in play or on the tee

// The AI: a few putts simulated in full (slopes, sand, blades and all),
// spread over frames. It aims at the cup when it can see it, else at the
// tile nearest the cup along the path that it can, then tries harder,
// softer and a little either side and keeps the best.
struct Plan { uint16_t angle; uint8_t power; };
struct Search {
    Game probe;
    uint8_t player, skill, stage, k, ncand;
    uint16_t fireClock, ticks;
    bool running, done;
    uint16_t baseAngle, curAngle, bestAngle;
    uint8_t basePower, curPower, bestPower;
    int32_t bestScore;
    uint32_t seed;
};
void aiBegin(Search &s, const Game &g, uint8_t skill, uint16_t fireClock, uint32_t seed);
bool aiStep(Search &s, const Game &g, uint16_t budget);    // true when it has its plan
Plan aiResult(const Search &s);

}  // namespace golf
