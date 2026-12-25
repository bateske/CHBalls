// BLSkee's sound effects (one piezo: the rumble up the lane, the clack of the rings).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    ROLL,       // the ball leaves the hand
    LAUNCH,     // off the hump
    RIM,        // a lip: rattle
    SCORE,      // into a ring (pitched up by the value)
    JACKPOT,    // a 100
    GUTTER,     // rolled back
    TICKET,     // the ticket printer
    WALL,       // a side wall or the net
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
