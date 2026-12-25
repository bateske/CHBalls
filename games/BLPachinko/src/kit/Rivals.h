// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: the rivals - the cast that turns up in every game.
//
// No host, no mascot: six regulars of the neon hall, each with a home game
// they are best at and a style the AI plays in everywhere. A game asks for
// a rival's skill at its own game and reads their name, colour and barks.
//
//   VEX     the pool shark: cool, precise, plays the safe shot
//   BLAZE   the bowler: all power, big hook, big ego
//   CHIP    the golfer: patient, reads every slope
//   LIAM    the arcade kid: fast hands, reckless
//   NANA    the lawn-games grandma: deadly soft touch, never misses short
//   CHAZ    the gym-class jock: throws hard, thinks later
#pragma once
#include <stdint.h>

namespace rivals {

// Stable historical IDs preserve saves and asset filenames; display names
// are read from ROSTER (BIRDIE = Chip, PIXEL = Liam, BRICK = Chaz).
enum Id : uint8_t { VEX, BLAZE, BIRDIE, PIXEL, NANA, BRICK, COUNT };

// What kind of game asks (each rival is best at one).
enum Field : uint8_t { CUE, LANES, GOLF, ARCADE, LAWN, GYM, FIELDS };

struct Rival {
    const char *name;
    uint8_t colour;         // their neon (palette index)
    uint8_t accent;
    uint8_t home;           // Field they are best at
    uint8_t power;          // 0..255: how hard they play
    uint8_t nerve;          // 0..255: how often they go for the risky shot
};

extern const Rival ROSTER[COUNT];

// Skill 0..255 at a field: their home field is their best; `level` 0..2
// (the menu's EASY / CLUB / PRO) shifts the whole cast.
uint8_t skill(uint8_t id, uint8_t field, uint8_t level);

// A short line for a moment (win, lose, foul ...), 12 characters at most.
enum Moment : uint8_t { HELLO, GOOD, MISS, WIN, LOSE, MOMENTS };
const char *bark(uint8_t id, uint8_t moment, uint8_t variant);

}  // namespace rivals
