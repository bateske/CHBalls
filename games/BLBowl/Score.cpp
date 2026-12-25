// BLBowl: ten-pin scoring (Score.h).
#pragma GCC optimize("Os")
#include "Score.h"

namespace score {

void reset(Card &c) {
    for (uint8_t i = 0; i < MAX_ROLLS; i++) c.rolls[i] = 0;
    c.n = 0;
}

uint8_t firstRoll(const Card &c, uint8_t f, uint8_t nf) {
    uint8_t i = 0;
    for (uint8_t k = 0; k < f; k++) {
        if (i >= c.n) return 0xFF;
        i += (k < nf - 1 && c.rolls[i] == 10) ? 1 : 2;
    }
    return i <= c.n ? i : 0xFF;
}

Pos pos(const Card &c, uint8_t nf) {
    uint8_t i = 0;
    for (uint8_t f = 0; f < nf - 1; f++) {
        if (i >= c.n) return {f, 0, false};
        if (c.rolls[i] == 10) { i++; continue; }
        if (i + 1 >= c.n) return {f, 1, false};
        i += 2;
    }
    uint8_t f = (uint8_t)(nf - 1), k = (uint8_t)(c.n - i);
    if (k == 0) return {f, 0, false};
    if (k == 1) return {f, 1, false};
    if (k == 2) {
        uint8_t a = c.rolls[i], b = c.rolls[i + 1];
        if (a == 10 || a + b == 10) return {f, 2, false};
    }
    return {f, 0, true};
}

uint8_t pinsUp(const Card &c, uint8_t nf) {
    Pos p = pos(c, nf);
    if (p.done) return 0;
    if (p.ball == 0) return 10;
    uint8_t last = c.rolls[c.n - 1];
    if (p.frame < nf - 1) return (uint8_t)(10 - last);
    if (p.ball == 1) return last == 10 ? 10 : (uint8_t)(10 - last);
    // third ball of the last frame
    uint8_t a = c.rolls[c.n - 2];
    if (a == 10) return last == 10 ? 10 : (uint8_t)(10 - last);
    return 10;                              // after a spare
}

bool add(Card &c, uint8_t pins, uint8_t nf) {
    Pos before = pos(c, nf);
    if (before.done || c.n >= MAX_ROLLS) return true;
    uint8_t up = pinsUp(c, nf);
    if (pins > up) pins = up;
    c.rolls[c.n++] = pins;
    Pos after = pos(c, nf);
    return after.done || after.frame != before.frame;
}

int16_t frameTotal(const Card &c, uint8_t f, uint8_t nf) {
    int16_t sum = 0;
    uint8_t i = 0;
    for (uint8_t k = 0; k <= f; k++) {
        if (k < nf - 1) {
            if (i >= c.n) return -1;
            uint8_t a = c.rolls[i];
            if (a == 10) {
                if (i + 2 >= c.n) return -1;
                sum = (int16_t)(sum + 10 + c.rolls[i + 1] + c.rolls[i + 2]);
                i++;
            } else {
                if (i + 1 >= c.n) return -1;
                uint8_t b = c.rolls[i + 1];
                if (a + b == 10) {
                    if (i + 2 >= c.n) return -1;
                    sum = (int16_t)(sum + 10 + c.rolls[i + 2]);
                } else {
                    sum = (int16_t)(sum + a + b);
                }
                i += 2;
            }
        } else {
            if (!pos(c, nf).done) return -1;
            for (; i < c.n; i++) sum = (int16_t)(sum + c.rolls[i]);
        }
    }
    return sum;
}

int16_t total(const Card &c, uint8_t nf) {
    int16_t t = 0;
    for (uint8_t f = 0; f < nf; f++) {
        int16_t v = frameTotal(c, f, nf);
        if (v < 0) break;
        t = v;
    }
    return t;
}

static char digit(uint8_t v) { return v == 0 ? '-' : (char)('0' + v); }

char mark(const Card &c, uint8_t f, uint8_t k, uint8_t nf) {
    uint8_t i = firstRoll(c, f, nf);
    if (i == 0xFF || i >= c.n) return ' ';
    uint8_t a = c.rolls[i];
    if (f < nf - 1) {
        if (a == 10) return k == 1 ? 'X' : ' ';
        if (k == 0) return digit(a);
        if (k > 1 || i + 1 >= c.n) return ' ';
        return a + c.rolls[i + 1] == 10 ? '/' : digit(c.rolls[i + 1]);
    }
    if (i + k >= c.n) return ' ';
    uint8_t v = c.rolls[i + k];
    if (k == 0) return a == 10 ? 'X' : digit(a);
    uint8_t p = c.rolls[i + k - 1];
    // a fresh rack for this ball: after a strike, or after a spare
    bool fresh = p == 10 || (k == 2 && a != 10 && a + p == 10) || (k == 2 && a == 10 && p == 10);
    if (k == 2 && a == 10 && p != 10) fresh = false;
    if (fresh) return v == 10 ? 'X' : digit(v);
    return p + v == 10 ? '/' : digit(v);
}

}  // namespace score
