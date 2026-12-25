// BLGolf's saved settings and records (alternating flash pages, save::).
#pragma once
#include <stdint.h>

struct Settings {
    static const uint8_t VENUES = 25;
    uint8_t course;         // 0 FRONT 9, 1 BACK 9, 2 ALL 18
    uint8_t rival;          // rivals::Id; rivals::COUNT two players; COUNT + 1 solo
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO
    uint8_t sound;          // 1 on
    uint8_t view3d;         // start shots in the 3D view
    uint8_t pack;           // selected real-course venue, 0..24
    uint16_t wins[6];       // against each rival
    uint16_t losses[6];
    int8_t best[VENUES][3]; // venue, round type; best against par (127 = none)
};

namespace savegame {
extern Settings s;
void load();
void store();
}
