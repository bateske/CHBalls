// BLPool's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLPL");
static const uint8_t VERSION = 1;

Settings s = {0, 0, 0, 0, 1, 1, {0}, {0}};       // a fresh save starts on EASY

void load() {
#if !BLPL_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.mode > 2) s.mode = 0;
    if (s.rival > 6) s.rival = 0;
    if (s.level > 2) s.level = 1;
    if (s.table > 1) s.table = 0;
}

void store() {
#if !BLPL_LEAN
    gfx_wait();                 // the flash write uses the flush's scratch buffer: let the frame finish
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
