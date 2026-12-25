// BLMiniGolf's settings and records (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLMG");
static const uint8_t VERSION = 1;

Settings s = {2, 0, 0, 1, 1, {0, 0, 0}, {0}, {0}};

void load() {
#if !BLMG_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.rival > SOLO) s.rival = 2;
    if (s.level > 2) s.level = 1;
    if (s.course > 2) s.course = 0;
}

void store() {
#if !BLMG_LEAN
    gfx_wait();                 // save:: borrows the flush's chunk scratch
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
