// BLPinball's solo screens: title, visual table browser, options, play
// (with its pause menu), result and high-score initials.
#pragma once
#include <stdint.h>

namespace screens {
void begin();
void update();                          // one 60 Hz tick
void render(uint32_t frame);
bool debugCommand(char cmd, const char *args);
}
