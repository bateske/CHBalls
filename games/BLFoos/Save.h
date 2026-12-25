// BLFoos's saved settings and record (one flash page, the library's save::).
#pragma once
#include <stdint.h>

struct Settings {
    uint8_t rival;          // rivals::Id, or rivals::COUNT for two players
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO
    uint8_t target;         // 0: first to 5, 1: first to 10
    uint8_t table;          // 0 turf, 1 felt, 2 arena
    uint8_t sound;          // 1 on
    uint8_t view3d;         // play in the broadcast view
    uint16_t wins[6];       // against each rival
    uint16_t losses[6];
};

namespace savegame {
extern Settings s;
void load();
void store();
}
