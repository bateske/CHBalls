// BLGolf's screens: title, menu, versus card, play (with its pause menu),
// the scorecard between holes and the end of the round.
#pragma once
#include <stdint.h>

namespace screens {
void begin();
void update();                          // one 60 Hz tick
void render(uint32_t frame);
bool debugCommand(char cmd, const char *args);
}
