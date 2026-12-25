// BLMiniGolf's saved settings and records (one flash page, the library's save::).
#pragma once
#include <stdint.h>

enum : uint8_t { TWO_PLAYERS = 6, SOLO = 7 };   // Settings::rival past the six rivals

struct Settings {
    uint8_t rival;          // rivals::Id, TWO_PLAYERS or SOLO
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO
    uint8_t course;         // 0 front nine, 1 back nine, 2 all eighteen (when the course has them)
    uint8_t sound;          // 1 on
    uint8_t view3d;         // the isometric view
    uint8_t best[3];        // best solo round per course (0 = none yet)
    uint16_t wins[6];       // against each rival
    uint16_t losses[6];
};

namespace savegame {
extern Settings s;
void load();
void store();
}
