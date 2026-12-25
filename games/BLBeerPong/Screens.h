// BLBeerPong's screens: title, menu, versus card, play (with its pause menu)
// and the result.
#pragma once
#include <stdint.h>

namespace screens {
void begin();
void update();                          // one 60 Hz tick
void idle();                            // after gfx_wait(): the save, if one is due
void render(uint32_t frame);
bool debugCommand(char cmd, const char *args);
}
