// BLPinball's saved settings and high scores (one flash page, the library's save::).
#pragma once
#include <stdint.h>

struct HiScore {
    char name[4];           // three letters and a 0
    uint32_t score;
};

static const uint8_t NHI = 6;
static const uint8_t MAX_STABLE_ID = 128;

// This edition has a fixed, validated directory. All 19 tables keep their
// personal best and initials even after switching between machines.
struct Settings {
    uint8_t machine, level, table, sound;
    HiScore records[19];
};

namespace savegame {
extern Settings s;
void load();
void store();
void select(uint8_t stableId);
uint32_t best(uint8_t stableId);
HiScore *scores();
// Where a score would land on the table (NHI: not on it).
uint8_t rank(uint32_t score);
void insert(uint8_t at, const char *name, uint32_t score);
}
