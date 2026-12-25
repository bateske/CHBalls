// BLMiniGolf's sound effects (one piezo: the tock of the putter carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    PUTT,       // the putter strikes
    WALL,       // the ball off a wall
    CUP,        // in the cup
    LIPOUT,     // round the lip and out
    SPLASH,     // into the water
    BUMPER,     // a bumper pops it away
    MILL,       // a windmill blade swats it
    TUNNEL,     // into a tunnel
    BOOST,      // over a speed pad
    ACE,        // hole in one
    BIRDIE,     // under par
    BOGEY,      // over par
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
