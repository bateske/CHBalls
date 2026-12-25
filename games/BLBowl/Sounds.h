// BLBowl's sound effects (one piezo: the rumble and the crash carry the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    RELEASE,    // the ball hits the lane
    RUMBLE,     // the roll (a tick every few frames)
    CRASH,      // the ball into the pins
    CLACK,      // pin on pin
    GUTTER,     // into the gutter
    STRIKE, SPARE,
    MISS,       // a split, an open frame
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
