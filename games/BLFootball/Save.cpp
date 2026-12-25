// BLFootball's settings (Save.h).
#pragma GCC optimize("Os", "no-partial-inlining", "no-move-loop-invariants", "no-ipa-sra", "no-caller-saves", "no-tree-loop-im", "no-tree-dominator-opts", "no-jump-tables", "no-tree-forwprop")
#include "Save.h"
#include <CHGame.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLFT");
static const uint8_t VERSION = 3;               // 2: no wide view, no win/loss record; 3: no rival

Settings s = {0, 2, 1};          // a fresh save: ROOKIE, 2-minute quarters, sound on

void load() {
#if !BLFT_LEAN
    Settings t;
    if (save::load(MAGIC, VERSION, t)) s = t;
#endif
    if (s.level > 2) s.level = 0;
    if (s.qlen < 1 || s.qlen > 4) s.qlen = 2;
    s.sound &= 1;
}

void store() {
#if !BLFT_LEAN
    gfx_wait();
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
