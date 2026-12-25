// Real CHGame CRC + two-page save implementation, with only its scratch
// buffer supplied by the test. Covers old Golf records and all SD venues.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <chgame/Save.h>
#include "../../Save.h"

alignas(4) static uint8_t scratch[512];
uint8_t *gfx_chunkScratch() { return scratch; }

struct OldSettings {
    uint8_t course, rival, level, sound, view3d, pad;
    uint16_t wins[6], losses[6];
    int8_t best[3];
};
static_assert(sizeof(OldSettings) == 34, "Version 1 layout");
struct SdSettings {
    uint8_t course, rival, level, sound, view3d, pack;
    uint16_t wins[6], losses[6];
    int8_t best[8][3];
};
static_assert(sizeof(SdSettings) == 54, "Version 2 layout");

static void emptyRecords(const Settings &s) {
    for (int p = 0; p < Settings::VENUES; ++p)
        for (int r = 0; r < 3; ++r) assert(s.best[p][r] == 127);
}

int main() {
    const uint32_t magic = save::magic("BLGF");
    const Settings defaults = savegame::s;
    savegame::load();
    assert(memcmp(&savegame::s, &defaults, sizeof defaults) == 0);
    OldSettings old = {2, 5, 2, 0, 0, 99, {1, 2, 3, 4, 5, 6}, {7, 8, 9, 10, 11, 12}, {-4, -2, -6}};
    assert(save::store(magic, 1, old));
    savegame::load();
    const Settings &s = savegame::s;
    assert(s.course == 2 && s.rival == 5 && s.level == 2 && s.sound == 0 && s.view3d == 0 && s.pack == 0);
    assert(memcmp(s.wins, old.wins, sizeof old.wins) == 0);
    assert(memcmp(s.losses, old.losses, sizeof old.losses) == 0);
    emptyRecords(s);

    SdSettings oldSd = {1, 4, 1, 1, 0, 3, {12, 11, 10, 9, 8, 7}, {6, 5, 4, 3, 2, 1}, {{0}}};
    for (int p = 0; p < 8; ++p)
        for (int r = 0; r < 3; ++r) oldSd.best[p][r] = (int8_t)(p * 3 + r - 12);
    assert(save::store(magic, 2, oldSd));
    savegame::s = defaults;
    savegame::load();
    assert(s.course == 1 && s.rival == 4 && s.level == 1 && s.sound == 1 && s.view3d == 0 && s.pack == 0);
    assert(memcmp(s.wins, oldSd.wins, sizeof oldSd.wins) == 0);
    assert(memcmp(s.losses, oldSd.losses, sizeof oldSd.losses) == 0);
    emptyRecords(s);

    savegame::s.pack = Settings::VENUES - 1;
    for (int p = 0; p < Settings::VENUES; ++p)
        for (int r = 0; r < 3; ++r) savegame::s.best[p][r] = (int8_t)(p * 3 + r - 12);
    const Settings updated = savegame::s;
    savegame::store();
    savegame::s = defaults;             // emulate the next boot's initialized RAM
    savegame::load();
    assert(memcmp(&savegame::s, &updated, sizeof updated) == 0);
    // Invalid but CRC-valid settings never index past venue/round/rival lists.
    savegame::s.pack = savegame::s.course = savegame::s.level = savegame::s.rival = 255;
    savegame::store();
    savegame::load();
    assert(s.pack == 0 && s.course == 0 && s.rival == 2 && s.level == 1);
    puts("PASS Golf save: version 1/2 settings migration, 75 fresh venue records, reload and bounds");
}
