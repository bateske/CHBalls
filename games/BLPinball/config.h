// BLPinball build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLPB_VERSION     "0.12"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLPB_FULL)
#define BLPB_LEAN        1
#else
#define BLPB_LEAN        0
#endif

#define BLPB_FPS         60

// No sphere shaders: all gameplay rendering is 2D.
#define CHBALLS_TEXTURE_MASK 0
#define CHBALLS_BALL_NUMBERS 0

// SD art uses the graphics scratch buffer, with no full playfield RAM cache.
#define CHBALLS_SPHERE_RAM 0
