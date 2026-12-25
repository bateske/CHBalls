// BLMarble's settings and records (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLMB");
static const uint8_t VERSION = 4;

Settings s = {0, 0, 0, 1, 0, 0, 0, {0}, 0};

void load() {
#if !BLMB_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.mode > 1) s.mode = 0;
    if (s.course > 5) s.course = 0;
    if (s.level > 1) s.level = 1;           // (2 was PRO, the same game as CLUB)
    if (s.pad > 1) s.pad = 0;
    if (s.zoom > 1) s.zoom = 0;
}

void store() {
#if !BLMB_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
