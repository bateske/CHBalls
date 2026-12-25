// BLAirHockey's saved settings and record (one flash page, the library's save::).
#pragma once
#include <stdint.h>

static const uint8_t WATCH = 6;     // Settings::rival: two rivals play, you watch

struct Settings {
    uint8_t rival;          // rivals::Id, or WATCH
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO
    uint8_t view3d;         // start in the rink cam
    uint8_t sound;          // 1 on
    uint16_t wins[6];       // against each rival
    uint16_t losses[6];
    uint16_t streak;        // matches won in a row
};

namespace savegame {
extern Settings s;
void load();
void store();
}
