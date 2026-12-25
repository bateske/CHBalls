// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: the Neon palette.
//
// The sixteen slots keep the CHGame library's roles (INK, WHITE, the three
// surface steps, FX_A/FX_B ...) so the library's own code - Sizzle's coins
// and banners, Draw's bevels - still lands on sensible colours, but every
// slot is re-dyed for the neon look. Use the aliases below in CHBalls code:
//
//   slot  library   CHBalls   RGB444   role
//    0    INK       INK       000      outlines, text, the 8 ball
//    1    WHITE     WHITE     FFF      highlights, the cue ball
//    2    FELT_DK   SURF_DK   theme    the playing surface, dark step
//    3    FELT      SURF      theme    the playing surface
//    4    FELT_LT   SURF_LT   theme    the playing surface, light step
//    5    SILVER    CHROME    BBE      metal, cool highlights
//    6    RED       HOT       F37      hot pink-red
//    7    WINE      PLUM      625      deep magenta, shadows of HOT/VIOLET
//    8    GOLD      GOLD      FD2      gold
//    9    WOOD      ORANGE    F81      orange
//   10    BLUE      VIOLET    95F      neon violet
//   11    NAVY      NIGHT     213      night purple: backgrounds, shadows
//   12    SKIN      PEACH     FB8      skin, warm light
//   13    CYAN      AQUA      3FC      aqua-mint neon
//   14/15 FX_A/FX_B           cycle    animated (neon::tick)
//
// Every colour is at or near full value: the panel loses a lot in the dark
// end, so depth comes from hue shifts (HOT -> PLUM -> NIGHT) rather than
// from dimming one hue.
#pragma once
#include <stdint.h>
#ifndef CHTEST
#include <CHGame.h>
#endif

enum : uint8_t {
    SURF_DK = 2, SURF = 3, SURF_LT = 4, CHROME = 5, HOT = 6, PLUM = 7,
    ORANGE = 9, VIOLET = 10, NIGHT = 11, PEACH = 12, AQUA = 13,
};

namespace neon {

extern const uint16_t BASE[16];

// The surfaces (slots 2-4, dark to light), picked with pal::setTheme().
enum Surface : uint8_t {
    TEAL_FELT,      // pool
    VIOLET_FELT,    // pool, second table
    LANE,           // bowling, shuffleboard, skee-ball: maple gone neon
    GRASS,          // golf, croquet, bocce
    ICE,            // curling, air hockey
    ARENA,          // pong, dodgeball: a dark court
    SURFACE_COUNT
};
extern const uint16_t SURFACES[SURFACE_COUNT][3];

// The animated slots' looks (pal::setCycling(false) is set by begin()).
enum Cycle : uint8_t {
    SWEEP,          // FX_A runs purple -> teal -> orange -> purple, FX_B glows gold
    STROBE,         // FX_A white/aqua flicker, FX_B hot/violet (big moments)
    STILL           // FX_A = AQUA, FX_B = GOLD
};

void begin(uint8_t surface = TEAL_FELT);    // pal::init with the Neon table
void setCycle(uint8_t cycle);
void tick();                                // once per logic tick, after pal::tick()

// A 3-step ramp (dark, mid, light) for a colour: the hue shift the palette
// uses for shading. Light is the step a highlight dithers into.
struct Ramp { uint8_t dk, md, lt; };
Ramp ramp(uint8_t colour);

}  // namespace neon
