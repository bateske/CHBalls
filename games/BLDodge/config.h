// BLDodge build switches.
//
// Built like the casino games: board package 0.3.0+, Optimize "Smallest +
// LTO", Peripherals "Game"; release builds add USB "Upload only".
#pragma once

#define BLDG_VERSION     "0.1"

#include <chgame/Config.h>

// Device debug builds carry the debug protocol (~2 KB): they may drop
// saving to fit. Release builds and the simulator keep everything.
#if CHGAME_DEBUG && !defined(CHSIM) && !defined(BLDG_FULL)
#define BLDG_LEAN        1
#else
#define BLDG_LEAN        0
#endif

#define BLDG_FPS         60

// Ball shaders used by this sketch (sphere::Kind bits): SOCCER.
#define CHBALLS_TEXTURE_MASK 0x020
#define CHBALLS_BALL_NUMBERS 0

// The action camera is perspective; never quantize its projected slopes.
#define CHBALLS_PIXEL_ISO 0

// The court camera (an experiment, 2026-10-13): 1 pushes in ~21% so the
// play area, the top outfielders' heads to the bottom ones' feet, fills the
// screen under the HUD, with no bleachers; 0 is the first side-on framing.
#ifndef BLDG_CLOSE_CAM
#define BLDG_CLOSE_CAM 1
#endif

// The HUD (2026-10-14): 0 draws the names and hit-point bars straight over
// the play; 1 puts them back on a black bar across the top.
#ifndef BLDG_HUD_BAR
#define BLDG_HUD_BAR 0
#endif
