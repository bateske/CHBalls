// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: the Neon palette (Neon.h).
#pragma GCC optimize("Os")
#include "Neon.h"

namespace neon {

const uint16_t BASE[16] = {
    0x000, 0xFFF, 0x034, 0x077, 0x3CB, 0xBBE, 0xF37, 0x625,
    0xFD2, 0xF81, 0x95F, 0x213, 0xFB8, 0x3FC, 0x95F, 0xFD2,
};

const uint16_t SURFACES[SURFACE_COUNT][3] = {
    {0x034, 0x077, 0x3CB},      // TEAL_FELT
    {0x214, 0x53A, 0x96E},      // VIOLET_FELT
    {0x831, 0xE83, 0xFC7},      // LANE
    {0x162, 0x3B3, 0x9E4},      // GRASS
    {0x58B, 0x9CE, 0xDFF},      // ICE
    {0x102, 0x325, 0x649},      // ARENA
};

// FX_A's sweep: purple -> teal -> orange and back round, 24 steps.
static const uint16_t SWEEP_A[24] = {
    0x95F, 0x87F, 0x69F, 0x4BF, 0x2DF, 0x1FE, 0x2FC, 0x3FA, 0x6F8, 0x9F6, 0xCE4, 0xFD3,
    0xFB2, 0xF92, 0xF73, 0xF55, 0xF38, 0xF2B, 0xE2D, 0xD2F, 0xC3F, 0xB4F, 0xA4F, 0x95F,
};

static uint8_t cycleMode = SWEEP;
static uint16_t ticks = 0;

void begin(uint8_t surface) {
    pal::setThemes(SURFACES, SURFACE_COUNT);
    pal::init(BASE);
    pal::setTheme(surface);
    pal::setCycling(false);
    ticks = 0;
    tick();
}

void setCycle(uint8_t c) { cycleMode = c; }

// Triangle wave 0..15..0 over 32 ticks.
static uint8_t tri(uint16_t t) { t &= 31; return (uint8_t)(t > 15 ? 31 - t : t); }

void tick() {
    audio::update();                        // the status LED, once per logic tick too
    ticks++;
    uint16_t a, b;
    if (cycleMode == STROBE) {
        a = (ticks & 4) ? 0xFFF : 0x3FC;
        b = (ticks & 8) ? 0xF37 : 0x95F;
    } else if (cycleMode == STILL) {
        a = 0x3FC; b = 0xFD2;
    } else {
        a = SWEEP_A[(ticks >> 2) % 24];
        // FX_B glows between gold and a warm white.
        uint8_t t = tri(ticks);
        b = (uint16_t)(0xF00 | ((13 + (t * 2) / 15) << 4) | (2 + (t * 12) / 15));
    }
    pal::setFx(FX_A, a);
    pal::setFx(FX_B, b);
}

Ramp ramp(uint8_t c) {
    switch (c) {
    case INK:     return {INK, NIGHT, PLUM};
    case WHITE:   return {VIOLET, CHROME, WHITE};
    case CHROME:  return {VIOLET, CHROME, WHITE};
    case HOT:     return {PLUM, HOT, PEACH};
    case PLUM:    return {NIGHT, PLUM, VIOLET};
    case GOLD:    return {ORANGE, GOLD, WHITE};
    case ORANGE:  return {HOT, ORANGE, GOLD};
    case VIOLET:  return {PLUM, VIOLET, CHROME};
    case NIGHT:   return {INK, NIGHT, PLUM};
    case PEACH:   return {ORANGE, PEACH, WHITE};
    case AQUA:    return {VIOLET, AQUA, WHITE};
    case SURF_DK: return {INK, SURF_DK, SURF};
    case SURF:    return {SURF_DK, SURF, SURF_LT};
    case SURF_LT: return {SURF, SURF_LT, WHITE};
    default:      return {c, c, WHITE};
    }
}

}  // namespace neon
