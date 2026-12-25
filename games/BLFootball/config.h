// BLFootball build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLFT_VERSION     "0.2"

#include <chgame/Config.h>

#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLFT_FULL)
#define BLFT_LEAN        1
#else
#define BLFT_LEAN        0
#endif

#define BLFT_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): none (the ball is drawn flat).
#define CHBALLS_TEXTURE_MASK 0x000
#define CHBALLS_BALL_NUMBERS 0
#define CHBALLS_SPHERE_RAM 0
#define CHBALLS_POP_POOL 80          // a drift's clods keep about 70 alive (two a shoe a tick); a crush throws about 35
