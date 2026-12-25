// BLDodge's sound effects (one piezo: the smack of the ball carries the game).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    THROW,      // a throw leaves the hand
    POWER,      // a power throw
    HIT,        // a ball smacks a player
    CATCH,      // a clean catch
    BOUNCE,     // the ball on the floor (pitched by speed)
    WALL,       // the ball off a wall
    PICK,       // a ball picked up
    DODGE,      // a sidestep
    WHISTLE,    // round start
    ROUND,      // you take a round
    WIN, LOSE,
    BACK,       // a teammate back in
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
