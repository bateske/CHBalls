// BLPachinko: the board drawn in both views.
//
//   strategy view   straight at the glass (view::Cam::top): the whole board,
//                   nails as points, the reels in the centre display, the
//                   power's drop point marked on the rail
//   machine view    3D (view::Cam::orbit): looking up the tilted playfield
//                   like a player at a real machine, nails standing out of
//                   the board, the display raised, balls as lit spheres with
//                   their shadows on the board
#pragma once
#include <stdint.h>
#include "Pachi.h"
#include "src/kit/View.h"

namespace board {

// The strategy view: the board fills the height, centred at screen x cx.
void frontCam(view::Cam &c, int16_t cx);
// The machine view, looking up the board; `focus` (mm, 0 = the whole board)
// pulls it toward a point (the tulip in FEVER, the start pocket in slow
// motion), `zoom` 0..256 how far.
void machineCam(view::Cam &c, int32_t fx, int32_t fy, int zoom);

struct Show {
    uint8_t power;          // the knob, 0..255
    uint8_t wings;          // the start pocket's wings, 0 shut .. 8 open (animated)
    uint8_t tulip;          // the tulip's petals, 0 shut .. 8 open
    uint8_t spring;         // the launcher's pull, 0..8
    bool strobe;            // FEVER: the display flashes
    uint32_t frame;
};

void draw(const view::Cam &c, const pachi::Game &g, const Show &s);
// Screen position (px) of a board point, for effects.
bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py);

// A reel symbol in the display's style, centred at (cx, cy), big or small.
void symbol(int cx, int cy, uint8_t sym, bool big, uint8_t colour);

}  // namespace board
