// BLSkee's saved settings and records (one flash page, the library's save::).
#pragma once
#include <stdint.h>

struct Settings {
    uint8_t rival;          // rivals::Id, PLAYERS2 (6) for two players, SOLO (7)
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO
    uint8_t sound;          // 1 on
    uint8_t view3d;         // play in the alley cam
    uint16_t best;          // best game score
    uint16_t jackpots;      // 100s hit, ever
    uint32_t tickets;       // tickets won, ever
    uint16_t wins[6];       // against each rival
    uint16_t losses[6];
};

namespace savegame {
static const uint8_t PLAYERS2 = 6, SOLO = 7;
extern Settings s;
void load();
void store();
}
