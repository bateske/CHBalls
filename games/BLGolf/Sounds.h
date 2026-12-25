// BLGolf's sound effects (one piezo: the tock of the club carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    METER,      // the swing meter starts / power set
    STRIKE,     // the club meets the ball (pitched by power)
    PUTT,       // the putter's soft tap
    BOUNCE,     // the ball lands
    TREE,       // the ball clatters through a tree
    SPLASH,     // into the water
    SAND,       // plugs in a bunker
    CUP,        // drops in the hole
    BIRDIE,     // under par fanfare
    BOGEY,      // over par
    PERFECT,    // the accuracy press right on the mark
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
