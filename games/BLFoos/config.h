// BLFoos build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLFB_VERSION     "0.1"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLFB_FULL)
#define BLFB_LEAN        1
#else
#define BLFB_LEAN        0
#endif

#define BLFB_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): SOCCER.
#define CHBALLS_TEXTURE_MASK 0x020
#define CHBALLS_BALL_NUMBERS 0

// Thin the distant/edge floor grid into quiet stipple.
#define CHBALLS_GRID_FADE 1
