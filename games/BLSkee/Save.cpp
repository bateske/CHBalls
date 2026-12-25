// BLSkee's settings and records (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLSK");
static const uint8_t VERSION = 2;          // 2: the real board (40 cup, 50 hole): old bests do not compare

Settings s = {0, 0, 1, 1, 0, 0, 0, {0}, {0}};

void load() {
#if !BLSK_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.rival > SOLO) s.rival = 0;
    if (s.level > 2) s.level = 0;
    s.sound &= 1;
    s.view3d &= 1;
}

void store() {
#if !BLSK_LEAN
    gfx_wait();                 // save:: borrows the flush's scratch buffer
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
