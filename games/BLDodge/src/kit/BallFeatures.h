// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// Embedded sketch configuration; standalone library users keep every texture.
#pragma once
#if __has_include("../../config.h")
#include "../../config.h"
#endif

// One bit per sphere::Kind. Excluding unused shaders saves flash without
// changing the pixels of any texture the game actually draws.
#ifndef CHBALLS_TEXTURE_MASK
#define CHBALLS_TEXTURE_MASK 0x3FF
#endif
#ifndef CHBALLS_BALL_NUMBERS
#define CHBALLS_BALL_NUMBERS 1
#endif
// Most games favour sphere throughput. A sketch with only a small ball can
// reclaim the drawer's RAM by executing this same code from flash instead.
#ifndef CHBALLS_SPHERE_RAM
#define CHBALLS_SPHERE_RAM 1
#endif
#ifndef CHBALLS_POP_POOL
#define CHBALLS_POP_POOL 40
#endif
#ifndef CHBALLS_PIXEL_ISO
#define CHBALLS_PIXEL_ISO 0
#endif
#ifndef CHBALLS_GRID_FADE
#define CHBALLS_GRID_FADE 0
#endif
