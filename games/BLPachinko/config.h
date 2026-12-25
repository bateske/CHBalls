// BLPachinko build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLPC_VERSION     "0.2"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLPC_FULL)
#define BLPC_LEAN        1
#else
#define BLPC_LEAN        0
#endif

#define BLPC_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): PLAIN, MARBLE.
#define CHBALLS_TEXTURE_MASK 0x088
#define CHBALLS_BALL_NUMBERS 0

// The distant/edge floor grid thins into quiet stipple: Board.cpp has its own
// faster copy of the kit's fade, so the kit's is left out.
#define CHBALLS_GRID_FADE 0
