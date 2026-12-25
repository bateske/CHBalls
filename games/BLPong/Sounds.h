// BLPong's sound effects (one piezo: the blip of the paddle carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    PADDLE,     // a return (pitched by speed)
    WALL,       // off a side rail
    BOUNCE,     // REMIX: the ball hops on the floor
    SMASH,      // a smash / a blistering return
    SERVE,
    POINT,      // you (or P1/P2) score
    LOST,       // the rival scores
    POWER,      // a power-up collected
    SPAWN,      // a power-up appears
    MATCHPT,
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
