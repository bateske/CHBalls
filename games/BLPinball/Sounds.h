// BLPinball's sound effects (one piezo: the coils and the bells carry the table).
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY,
    FLIP,       // a flipper coil
    BUMPER,     // a pop bumper fires
    SLING,      // a slingshot kicks
    TARGET,     // a drop target falls
    LANE,       // a rollover
    SPIN,       // the spinner ticks
    RAMP,       // up the ramp
    SCOOP,      // into the scoop
    KICK,       // out of the scoop
    LAUNCH,     // the plunger
    DRAIN,      // the ball is lost
    SAVE,       // ball saved
    JACKPOT,
    MULTIBALL,
    MODE,       // a shot challenge starts
    WIN, LOSE,
    TILT, WARN,
    BONUS,      // the bonus counts up
    COUNT
};

extern audio::Effect SOUNDS[(int)Sfx::COUNT];

extern uint8_t soundData[252];
bool loadSounds();
