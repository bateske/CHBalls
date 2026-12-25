// BLFoos's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLFB");
static const uint8_t VERSION = 1;

Settings s = {5, 0, 0, 0, 1, 1, {0}, {0}};    // a fresh save starts on EASY

void load() {
#if !BLFB_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.rival > 6) s.rival = 5;
    if (s.level > 2) s.level = 1;
    if (s.target > 1) s.target = 0;
    if (s.table > 2) s.table = 0;
    if (s.view3d > 1) s.view3d = 1;
}

void store() {
#if !BLFB_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
