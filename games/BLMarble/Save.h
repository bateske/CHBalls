// BLMarble's saved settings and records (one flash page, the library's save::).
#pragma once
#include <stdint.h>

struct Settings {
    uint8_t mode;           // 0 RACE (every course), 1 PRACTICE (one course)
    uint8_t course;         // the practice course
    uint8_t level;          // 0 EASY (ten seconds more a course), 1 CLUB
    uint8_t sound;          // 1 on
    uint8_t pad;            // 0 SCREEN (the D-pad pushes along the screen), 1 GRID (along the course's axes)
    uint8_t reached;        // unused (it keeps the saved layout)
    uint8_t zoom;           // 0 the original's framing, 1 closer (SELECT)
    uint16_t best[6];       // each course's best time, 1/10 s (0: none)
    uint32_t hiscore;
};

namespace savegame {
extern Settings s;
void load();
void store();
}
