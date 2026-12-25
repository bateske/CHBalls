// BLBowl's screens: title, menu, versus, play, pause, the scoresheet and the result.
#pragma once
#include <stdint.h>

namespace screens {
void begin();
void update();                          // one 60 Hz tick
void render(uint32_t frame);
bool debugCommand(char cmd, const char *args);
}
