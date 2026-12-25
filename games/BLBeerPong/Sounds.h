// BLBeerPong's sound effects (one piezo: the tock of the ball carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    LOCK,       // a meter stops
    THROW,      // the ball leaves the hand
    BOUNCE,     // ball on the table (pitched by speed)
    RIM,        // ball on a rim: the rattle
    SPLASH,     // in the cup
    MISS,
    BACK,       // balls back
    FIRE,       // ON FIRE
    RERACK,
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
