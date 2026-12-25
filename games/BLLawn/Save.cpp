// BLLawn's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLLW");
static const uint8_t VERSION = 1;

Settings s = {0, 3, 0, 1, 1, 0, {0}, {0}};     // first run: LIAM (far from home) at EASY; NANA is the lawn champion

void load() {
#if !BLLW_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.mode > 3) s.mode = 0;
    if (s.rival > 6) s.rival = 4;
    if (s.level > 2) s.level = 1;
}

void store() {
#if !BLLW_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
