// BLGolf's settings and records (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <chgame/Save.h>
#include <stddef.h>
#include <string.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLGF");
static const uint8_t VERSION = 3;

Settings s = {0, 2, 0, 1, 1, 0, {0}, {0},
              {{127, 127, 127}, {127, 127, 127}, {127, 127, 127}, {127, 127, 127},
               {127, 127, 127}, {127, 127, 127}, {127, 127, 127}, {127, 127, 127},
               {127, 127, 127}, {127, 127, 127}, {127, 127, 127}, {127, 127, 127},
               {127, 127, 127}, {127, 127, 127}, {127, 127, 127}, {127, 127, 127},
               {127, 127, 127}, {127, 127, 127}, {127, 127, 127}, {127, 127, 127},
               {127, 127, 127}, {127, 127, 127}, {127, 127, 127}, {127, 127, 127},
               {127, 127, 127}}};

// Versions 1 and 2 share the settings/win/loss prefix. Their scores belong
// to fictional courses, so never attach those records to real-world venues.
static_assert(offsetof(Settings, best) == 30 && sizeof(Settings) == 106, "Golf save layout changed");

void load() {
#if !BLGF_LEAN
    if (!save::load(MAGIC, VERSION, s)) {
        const void *old = save::read(MAGIC, 2, 54);
        if (!old) old = save::read(MAGIC, 1, 34);
        if (old) {
            memset(s.best, 127, sizeof s.best);
            memcpy(&s, old, offsetof(Settings, best));
            s.pack = 0;
        }
    }
#endif
    if (s.course > 2) s.course = 0;
    if (s.rival > 7) s.rival = 2;
    if (s.level > 2) s.level = 1;
    if (s.pack >= Settings::VENUES) s.pack = 0;
}

void store() {
#if !BLGF_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
