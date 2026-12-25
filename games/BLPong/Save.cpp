// BLPong's settings and record (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLPG");
static const uint8_t VERSION = 1;

// a fresh save: REMIX against NANA on EASY, so A, A, A plays a game a first-timer can win
Settings s = {1, 4, 0, 1, 1, 0, {0}, {0}};

void load() {
#if !BLPG_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.mode > 1) s.mode = 1;
    if (s.rival > 6) s.rival = 3;
    if (s.level > 2) s.level = 1;
    s.view3d = s.view3d ? 1 : 0;
}

void store() {
#if !BLPG_LEAN
    gfx_wait();                 // the flash write uses the flush's scratch buffer: let the frame finish
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
