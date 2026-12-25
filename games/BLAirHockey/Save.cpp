// BLAirHockey's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLAH");
static const uint8_t VERSION = 1;

// a fresh save: BIRDIE on EASY (with its assists), so A, A, A is a winnable first match
Settings s = {2, 0, 0, 1, {0}, {0}, 0};

void load() {
#if !BLAH_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.rival > WATCH) s.rival = 2;
    if (s.level > 2) s.level = 0;
    if (s.view3d > 1) s.view3d = 0;
}

void store() {
#if !BLAH_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
