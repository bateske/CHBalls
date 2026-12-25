// BLFootball's settings (the shared flash save).
#pragma once
#include <stdint.h>

namespace savegame {
struct Settings {
    uint8_t level;              // 0 rookie, 1 pro, 2 all-pro
    uint8_t qlen;               // minutes per quarter: 1-4
    uint8_t sound;
};
extern Settings s;
void load();
void store();
}
