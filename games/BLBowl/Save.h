// BLBowl's saved settings and record (one flash page, the library's save::).
#pragma once
#include <stdint.h>

struct Settings {
    uint8_t length;         // 0: ten frames, 1: a quick five
    uint8_t rival;          // rivals::Id; COUNT: two players; COUNT + 1: solo
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO
    uint8_t sound;          // 1 on
    uint8_t view3d;         // the lane cam
    uint8_t pad;
    uint16_t best;          // the best ten-frame game
    uint16_t wins[6];       // against each rival
    uint16_t losses[6];
};

namespace savegame {
extern Settings s;
void load();
void store();
}
