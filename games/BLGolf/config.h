// BLGolf build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLGF_VERSION     "0.8"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLGF_FULL)
#define BLGF_LEAN        1
#else
#define BLGF_LEAN        0
#endif

#define BLGF_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): PLAIN, GOLF.
#define CHBALLS_TEXTURE_MASK 0x048
#define CHBALLS_BALL_NUMBERS 0
#define CHBALLS_SPHERE_RAM 0       // reserve SRAM for real-course collision data
#define CHBALLS_POP_POOL 26        // one full celebration plus a short ball trail
