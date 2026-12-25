// BLDodge's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLDG");
static const uint8_t VERSION = 1;

Settings s = {5, 0, 0, 1, 1, 0, {0}, {0}};

void load() {
#if !BLDG_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.rival > 5) s.rival = 5;
    if (s.level > 2) s.level = 1;
    if (s.balls > 1) s.balls = 0;
}

void store() {
#if !BLDG_LEAN
    gfx_wait();                     // save:: pages through the flush's chunk scratch
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
