// BLBowl build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLBW_VERSION     "0.1"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLBW_FULL)
#define BLBW_LEAN        1
#else
#define BLBW_LEAN        0
#endif

#define BLBW_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): BOWLING.
#define CHBALLS_TEXTURE_MASK 0x010
#define CHBALLS_BALL_NUMBERS 0
