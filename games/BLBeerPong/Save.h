// BLBeerPong's saved settings and record (one flash page, the library's save::).
#pragma once
#include <stdint.h>

struct Settings {
    uint8_t cups;           // 0: ten cups, 1: six cups
    uint8_t rival;          // rivals::Id, or rivals::COUNT for two players
    uint8_t level;          // 0 EASY, 1 CLUB, 2 PRO
    uint8_t table;          // 0 arena, 1 maple, 2 teal, 3 violet
    uint8_t sound;          // 1 on
    uint8_t view3d;         // throw from the thrower's cam
    uint16_t wins[6];       // against each rival
    uint16_t losses[6];
};

namespace savegame {
extern Settings s;
void load();
void store();               // asks for a save: it happens in flush()
void flush();               // after gfx_wait(): writes the page if one was asked for
uint8_t surface();          // the neon::Surface of the chosen table
}
