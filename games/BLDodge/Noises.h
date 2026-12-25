// BLDodge's sound effects (one piezo: the smack of the ball carries the game).
// Sounds.* is the arcade sports games' table (tools/sports.py copies it);
// this one is the dodgeball's own.
#pragma once
#include <CHGame.h>

enum class Snd : uint8_t {
    CURSOR, SELECT, DENY,
    THROW,      // a throw leaves the hand
    POWER,      // a special shot
    HIT,        // the ball smacks a body
    SMASH,      // ... and sends it flying
    CATCH,      // a catch: the ball turns round
    BOUNCE,     // the ball on the floor (pitched by speed)
    WALL,       // the ball off a wall
    PICK,       // a loose ball picked up
    PASS,       // a pass
    THUD,       // a body hits the floor
    KO,         // knocked out
    READY,      // your run (or jump) is in its power window: throw now
    WHISTLE,    // the start
    WIN, LOSE,
    COUNT
};

extern const audio::Effect NOISES[(int)Snd::COUNT];
