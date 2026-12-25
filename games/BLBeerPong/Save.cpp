// BLBeerPong's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"
#include "src/kit/Neon.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLBP");
static const uint8_t VERSION = 1;

Settings s = {0, 5, 0, 0, 1, 1, {0}, {0}};   // CHAZ, EASY: a first match a newcomer can win
static bool due;

void load() {
#if !BLBP_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.cups > 1) s.cups = 0;
    if (s.rival > 6) s.rival = 5;
    if (s.level > 2) s.level = 1;
    if (s.table > 3) s.table = 0;
    if (s.sound > 1) s.sound = 1;
    if (s.view3d > 1) s.view3d = 1;
}

void store() { due = true; }

void flush() {
    if (!due) return;
    due = false;
#if !BLBP_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

uint8_t surface() {
    static const uint8_t SURF[4] = {neon::ARENA, neon::LANE, neon::TEAL_FELT, neon::VIOLET_FELT};
    return SURF[s.table & 3];
}

}  // namespace savegame
