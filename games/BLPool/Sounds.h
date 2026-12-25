// BLPool's sound effects (one piezo: the click of the balls carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    CUE,        // the cue strikes the cue ball
    CLICK,      // ball on ball (pitched by speed)
    CUSHION,    // ball on a cushion
    POT,        // a ball drops
    SCRATCH,    // the cue ball drops
    FOUL,
    AGAIN,      // you keep the table
    WIN, LOSE,
    BREAK,      // a big break
    PLACE,      // ball in hand put down
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
