// BLAirHockey's sound effects (one piezo: the clack of the puck carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    HIT,        // mallet on puck (pitched by speed)
    SMASH,      // a hard hit (hitstop)
    WALL,       // puck on a wall
    POST,       // puck on a goal post
    LUNGE,      // the mallet's burst
    GOAL,       // you score
    CONCEDE,    // they score
    SERVE,      // the puck is live
    WIN, LOSE,
    VERSUS,     // the versus card's sting
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
