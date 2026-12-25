// BLLawn's sound effects (one piezo).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    THROW,      // a ball / disc / stone leaves the hand
    CLACK,      // ball on ball (pitched by speed)
    THUD,       // a board, a landing, a hoop post
    SWEEP,      // the brooms
    POINT,      // one scoring ball counted
    KNOCK,      // knocked out
    HOOP,       // through the hoop
    BIG,        // the button, a kiss, a ten, a roquet
    END,        // the end is scored
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
