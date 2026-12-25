// BLBowl: ten-pin scoring (no graphics, host-tested).
//
// A card is the list of balls rolled (pins knocked by each). Everything
// else - which frame and ball is next, how many pins stand for it, the
// marks on the sheet, the running totals with strike and spare bonuses,
// the last frame's bonus balls - is worked out from that list. `nframes`
// is the game's length: 10, or 5 for a quick game (its last frame plays
// like the 10th).
#pragma once
#include <stdint.h>

namespace score {

static const uint8_t MAX_ROLLS = 21;

struct Card {
    uint8_t rolls[MAX_ROLLS];
    uint8_t n;
};

struct Pos {
    uint8_t frame;      // 0-based
    uint8_t ball;       // 0, 1, 2 (2 only in the last frame)
    bool done;          // the card is complete
};

void reset(Card &c);
Pos pos(const Card &c, uint8_t nframes);
// Pins standing for the next ball: 10 on a fresh rack, else what is left.
uint8_t pinsUp(const Card &c, uint8_t nframes);
// Record a ball. Returns true when it finished the frame (or the card).
bool add(Card &c, uint8_t pins, uint8_t nframes);
// Cumulative score through frame f, or -1 while its bonus balls are to come.
int16_t frameTotal(const Card &c, uint8_t f, uint8_t nframes);
// The last cumulative score that is known (0 before any).
int16_t total(const Card &c, uint8_t nframes);
// The sheet's mark for ball k of frame f: 'X', '/', '-', '1'..'9', or ' '.
// Frames before the last put a strike's X in box 1 (box 0 blank).
char mark(const Card &c, uint8_t f, uint8_t k, uint8_t nframes);
// Index in rolls[] of frame f's first ball, or 0xFF if not reached.
uint8_t firstRoll(const Card &c, uint8_t f, uint8_t nframes);

}  // namespace score
