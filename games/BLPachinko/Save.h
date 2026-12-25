// BLPachinko's settings and per-machine records (two-page atomic save::).
#pragma once
#include <stdint.h>

struct Settings {
    uint8_t mode;           // 0 HIGH SCORE, 1 TIME ATTACK
    uint8_t legacyRival;    // unused; preserve v1/v2 save layout
    uint8_t legacyLevel;    // unused; preserve v1/v2 save layout
    uint8_t board;          // retained for v1 migration; active palette comes from SD
    uint8_t sound;          // 1 on
    uint8_t view3d;         // the 3D view
    uint8_t power;          // the knob, where you left it
    uint8_t pad;
    uint16_t best[2];       // best cash-out per mode
    uint16_t legacyWins[6]; // unused; preserve v1/v2 save layout
    uint16_t legacyLosses[6];
    uint16_t machineId;
    struct Record { uint16_t id, best[2]; } records[32];
};

namespace savegame {
extern Settings s;
void load();
void store();
void select(uint16_t id);
}
