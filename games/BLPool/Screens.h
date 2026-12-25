// BLPool's screens: title, menu, play (with its pause menu) and the end of a frame.
#pragma once
#include <stdint.h>

namespace screens {
void begin();
void update();                          // one 60 Hz tick
void render(uint32_t frame);
bool debugCommand(char cmd, const char *args);
}
