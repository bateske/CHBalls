// BLBasket's screens, controls and presentation (the rules are in Jam.h).
#pragma once
#include <stdint.h>
namespace arena {
void begin(uint32_t magic);
void update();
void render(uint32_t frame);
bool debugCommand(char cmd, const char *args);
}
