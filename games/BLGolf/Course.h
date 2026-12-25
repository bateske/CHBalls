// Real course geometry. One complete active-hole neighborhood stays in RAM.
// Coordinates are decimetres in a per-hole transform of the common course
// frame. The SD manifest retains that transform and source provenance.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "src/kit/Fix.h"

namespace course {

enum Terrain : uint8_t { TEE, FAIRWAY, ROUGH, SAND, WATER, WOODS, GREEN, OUTSIDE, TERRAINS };
// SD-only decoration types share the vertex cache; never returned as a lie.
static const uint8_t MOWING=17, TUFTS=18;
extern const char *const TERRAIN_NAME[TERRAINS];

static const uint8_t HOLES = 18;
extern uint8_t selected;                   // asset-pack course index
extern uint8_t pars[HOLES];                // selected course's directory record
static const uint8_t MAX_PATH = 8, MAX_RINGS = 64, MAX_TREES = 32;
static const uint16_t MAX_VERTICES = 512;
static const int16_t TEE_W = 45, TEE_H = 35;  // tee box half sizes, dm
static const int16_t COLLAR = 28;           // fringe round the green (plays as fairway)

struct Tree { int16_t x, y; uint8_t h, r; };   // dm: canopy height and radius
struct Vertex { uint8_t x, y; };
// Outer ring then zero or more interior rings (bit7). A feature's rings
// use even-odd containment; features paint in file order, last wins.
// Material 17 is a mowing polygon; 18 is an exterior-only grass point cloud.
// Both carry bit4 and are ignored by collision. Bit7 still means interior.
struct Ring { uint16_t first; uint8_t count, material, minX, minY, maxX, maxY; };

struct Hole {
    uint8_t index, par, np, nt;
    uint8_t nr, heightStep, flags, reserved;
    uint16_t nv;
    int16_t x0, y0, stepX, stepY;
    int16_t px[MAX_PATH], py[MAX_PATH], seg[MAX_PATH-1];
    int16_t len, gr;        // route length; radius of green's bounding circle
    int16_t cupX, cupY;
    int8_t slopeX, slopeY;  // the green's tilt: roll acceleration downhill (golf::step scales it)
    uint16_t windDir;       // 65536 per turn, where the wind blows to
    uint8_t windMph, pad;
    int16_t heightBase;
    uint8_t elevations[81], align;
    Tree trees[MAX_TREES];
    Ring rings[MAX_RINGS];
    Vertex vertices[MAX_VERTICES];
};

// Four-sector records, with an explicit little-endian 1890-byte payload.
static_assert(sizeof(Hole)==1890 && offsetof(Hole,px)==18 && offsetof(Hole,len)==64, "SD Hole path ABI");
static_assert(offsetof(Hole,elevations)==80 && offsetof(Hole,trees)==162 &&
              offsetof(Hole,rings)==354 && offsetof(Hole,vertices)==866, "SD Hole geometry ABI");

// Load hole `index` (0..17); `windSeed` varies the wind from round to round.
// Card errors are retained by the loader and handled by the screen state.
void make(Hole &h, uint8_t index, uint32_t windSeed);
uint8_t terrain(const Hole &h, int32_t x, int32_t y);      // dm
int32_t height(const Hole &h, int32_t x, int32_t y);       // dm above course datum
fix::V3 vertex(const Hole &h, uint16_t i);
// Distance from the centreline (dm); *along: how far along it (dm).
int32_t pathDist(const Hole &h, int32_t x, int32_t y, int32_t *along);
// The point `s` dm along the centreline, `lat` dm to its right; *dir its heading.
void pathPoint(const Hole &h, int32_t s, int32_t lat, int32_t &x, int32_t &y, uint16_t *dir = nullptr);
// |(x, y)| for any int32 pair (the kit's fix::hypot overflows when both
// parts are 32768 or more: see NOTES.md, kit proposals).
int32_t hyp(int32_t x, int32_t y);
// The angle of (x, y), 65536 per turn, 0 = +x (to ~0.2 degrees: smaller
// than fix::atan2, and it needs no 64-bit division).
uint16_t ang(int32_t y, int32_t x);
inline int32_t yards(int32_t dm) { return (dm * 1094 + 5000) / 10000; }
int16_t totalPar(uint8_t first, uint8_t count);

}  // namespace course
