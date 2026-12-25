// BLPachinko's sound effects (one piezo: the clatter of nails carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    LAUNCH,     // the spring
    PIN,        // a ball on a nail (pitched)
    POCKET,     // a ball into a paying pocket
    START,      // a ball into the start pocket
    STOP,       // a reel stops
    REACH,      // two match: the crawl begins
    FEVER,      // three of a kind
    ROUND,      // the tulip opens
    PAYOUT,     // balls pouring into the tray
    GATE,       // through the gate: the wings open
    MISS,       // the spin comes to nothing
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
