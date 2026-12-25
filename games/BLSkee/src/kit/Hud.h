// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: the shared look of titles and HUD pieces.
#pragma once
#include <stdint.h>

namespace hud {

// Neon lettering: the face white fading to aqua to violet in even steps of
// dots, on ink, the animated FX_A tube round it. y is the top of the letters.

// A headline (VS, YOU WIN!, SCORES) as a small signboard, centred on cx: the
// 3x5 font at `scale` on an ink plate in a neon frame, 3 px more all round.
void neonTitle(const char *text, int cx, int y, uint8_t scale);

// A cover's own lettering on the title screen, the tube following the letters,
// 2 px more all round. `art` is a game's Logo.h (tools/logos.py packs it from
// tools/art/title.txt), already in the middle of the screen: height, the
// letters' height without a tail, then for each row a 16-bit map of the bytes
// that differ from the row above (low bit first) and those bytes, their left
// pixel in bit 0.
void logo(const uint8_t *art, int y);
// The blinking PRESS A under it, legible over any scene (y: the text's top).
void pressA(int y, uint32_t frame);

}  // namespace hud
