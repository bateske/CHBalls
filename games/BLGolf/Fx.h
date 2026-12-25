// Sparkle for BLGolf: the CHGame library's Sizzle (particles, banners,
// floating texts) in the Neon colours, compiled in Fx.cpp.
#pragma once
#include <CHGame.h>
#include "src/kit/Neon.h"

#define SIZZLE_CONFIGURED 1
#define SIZZLE_POOL 48
#define SIZZLE_HUES {HOT, GOLD, AQUA, VIOLET, ORANGE}
#define SIZZLE_HUES_EXPORT 0
#define SIZZLE_CONFETTI_COLOURS {HOT, GOLD, AQUA, VIOLET, ORANGE, WHITE}
#define SIZZLE_BANNER_FILL WHITE
#define SIZZLE_COLOUR_INLINE 1
#define SIZZLE_KIND_STAR 0
#define SIZZLE_KIND_SPARK 0
#define SIZZLE_KIND_DUST 0
#define SIZZLE_BURST 0
#define SIZZLE_HOLD_BANNER 0
#define SIZZLE_STYLES (SIZZLE_RAINBOW | SIZZLE_GOLD | SIZZLE_RED | SIZZLE_CYAN)
#define SIZZLE_FLOATS 0               // no floating texts here
#define SIZZLE_NO_PARTICLES 1          // the kit's pops (src/kit/Pop.h) draw the particles
#include <chgame/Sizzle.h>
