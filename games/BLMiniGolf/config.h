// BLMiniGolf build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLMG_VERSION     "0.1"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLMG_FULL)
#define BLMG_LEAN        1
#else
#define BLMG_LEAN        0
#endif

#define BLMG_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): PLAIN, GOLF.
#define CHBALLS_TEXTURE_MASK 0x048
#define CHBALLS_BALL_NUMBERS 0

// Fixed architecture uses the shared 2:1 pixel-art camera.
#define CHBALLS_PIXEL_ISO 1

// Thin the distant/edge floor grid into quiet stipple.
#define CHBALLS_GRID_FADE 1
