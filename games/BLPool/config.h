// BLPool build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLPL_VERSION     "0.1"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLPL_FULL)
#define BLPL_LEAN        1
#else
#define BLPL_LEAN        0
#endif

#define BLPL_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): SOLID, STRIPE, CUE.
#define CHBALLS_TEXTURE_MASK 0x007
#define CHBALLS_BALL_NUMBERS 1
