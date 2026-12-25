// BLMarble's sound effects (one piezo).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    TURBO,      // A pressed: the turbo engages
    LAND,       // a hop down (pitched by the fall)
    WALL,       // off a wall
    KNOCK,      // marble on marble
    SHATTER,    // glass breaks
    FALL,       // over the edge into the void
    STUN,       // a coil stops the marble dead
    SUCK,       // a vacuum swallows it
    EATEN,      // goo dissolves it
    HAMMER,     // a hammer strikes
    PECK,       // a bird takes it
    PIPE,       // into a pipe / out of it
    POP,        // a piston or the catapult throws it
    STAR,       // the time star
    COUNT3,     // 3, 2, 1
    GO,
    TICK,       // the last ten seconds
    GOAL,
    BONUS,
    RESPAWN,
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
