// BLFoos's sound effects (one piezo: the clack of the men carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    KICK,       // a foot meets the ball (pitched by speed)
    SMASH,      // a full-power shot
    BLOCK,      // the ball off a still man
    WALL,       // off the side of the table
    POST,       // off a post
    GOAL,
    CONCEDE,    // the rival scores
    SERVE,      // the ball rolls in
    WIND,       // the rod winds back
    SAVE,
    WIN, LOSE,
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
