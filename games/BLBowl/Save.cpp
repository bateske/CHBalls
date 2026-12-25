// BLBowl's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLBW");
static const uint8_t VERSION = 1;

Settings s = {0, 1, 0, 1, 1, 0, 0, {0}, {0}};

void load() {
#if !BLBW_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.length > 1) s.length = 0;
    if (s.rival > 7) s.rival = 1;
    if (s.level > 2) s.level = 1;
}

void store() {
#if !BLBW_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
