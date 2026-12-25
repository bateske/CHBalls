// Sparkle for BLFootball: the CHGame library's Sizzle (banners and the
// shake; no particles, no floating texts) in the Neon colours, compiled in Fx.cpp.
#pragma once
#include <CHGame.h>
#include "src/kit/Neon.h"

#define SIZZLE_CONFIGURED 1
#define SIZZLE_POOL 56
#define SIZZLE_HUES {HOT, GOLD, AQUA, VIOLET, ORANGE}
#define SIZZLE_HUES_EXPORT 0
#define SIZZLE_CONFETTI_COLOURS {HOT, GOLD, AQUA, VIOLET, ORANGE, WHITE}
#define SIZZLE_BANNER_FILL WHITE
#define SIZZLE_COLOUR_INLINE 1
#define SIZZLE_FLOATS 0                // no floating words: the events have their own sounds
#define SIZZLE_NO_PARTICLES 1          // the kit's pops (src/kit/Pop.h) draw the particles
#define SIZZLE_STYLES (SIZZLE_RAINBOW | SIZZLE_GOLD | SIZZLE_RED)   // the banners used: B_RAINBOW, B_GOLD, B_RED
#define SIZZLE_HOLD_BANNER 0           // no holdBanner()
#define SIZZLE_BANNER_WRAP 0           // the banners are gone long before their dance phase wraps
#include <chgame/Sizzle.h>
