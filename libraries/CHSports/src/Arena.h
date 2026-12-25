#pragma once
#include "Sports.h"
namespace arena {
void begin(sports::Kind kind, uint32_t magic);
void update();
void render(uint32_t frame);
bool debugCommand(char cmd, const char *args);
}
