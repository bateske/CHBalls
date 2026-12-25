// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: titles and HUD pieces (Hud.h).
#pragma GCC optimize("Os")
#include "Hud.h"
#include "Neon.h"

namespace hud {

// Bits spread a pixel to each side along a row of four 32-bit words. Bit 0 is
// the left pixel here and in the packed art, so a word is 32 pixels in order.
static void widen(uint32_t *v) {
    uint32_t left = 0;
    for (uint8_t n = 4; n; n--, v++) {
        uint32_t c = *v;
        *v = c | c << 1 | c >> 1 | left >> 31 | (n > 1 ? v[1] << 31 : 0);
        left = c;
    }
}

// Eight bits, one to each of eight framebuffer pixels (4 bpp, the left one
// lowest): times a colour, those pixels in it.
static uint32_t spread(uint32_t bits) {
    bits &= 255;
    bits = (bits | bits << 12) & 0x000F000F;
    bits = (bits | bits << 6) & 0x03030303;
    return (bits | bits << 3) & 0x11111111;
}

// In one pass down the screen: a row's shapes are laid over each other as bits,
// a word of them to 32 pixels, then painted eight pixels at a time.
void logo(const uint8_t *art, int y) {
    // the last row in; the tube of the row above; five rows, the middle one being painted
    struct { uint32_t last[4], drop[4], rows[20]; } m = {};
    int h = *art++, foot = *art++;
    y -= 2;
    for (int in = 0; in < h + 5; in++, y++) {
        if (in >= h) m.last[0] = m.last[1] = m.last[2] = m.last[3] = 0;
        else {
            uint32_t map = art[0] | art[1] << 8;
            art += 2;
            for (uint8_t *b = (uint8_t *)m.last; map; b++, map >>= 1) if (map & 1) *b = *art++;
        }
        uint32_t ink[4], tube[4], carry = 0;
        for (uint8_t i = 0; i < 4; i++) {
            uint32_t *r = m.rows + i;
            r[0] = r[4]; r[4] = r[8]; r[8] = r[12]; r[12] = r[16];
            r[16] = m.last[i];
            ink[i] = r[4] | r[8] | r[12];
            tube[i] = ink[i] | r[0] | r[16];
        }
        widen(ink); widen(tube); widen(tube);
        // the fill, as on the covers: white, aqua, violet (a nibble each, the
        // first at 4), and between two of them a quarter more of the next one
        // every step, in dots (low letters: half)
        int j = in - 2, step = j * 11 / foot + 3;
        if (foot < 16) step = (step + 1) & ~1;
        uint32_t two = 0xAAAAAD11 >> (step & ~3);
        uint32_t dots = (0xEA10 >> (step & 3) * 4 & 15) * 0x111 >> ((j & 1) << (step & 1));
        int colour = two & 15, diff = (int)(two >> 4 & 15) - colour;
        if ((unsigned)y > 127) continue;
        uint32_t *q = (uint32_t *)(gfx_fb + y * 64);
        for (uint8_t i = 0; i < 4; i++) {
            uint32_t f = m.rows[8 + i], t = tube[i], s = t | m.drop[i] << 1 | carry;
            carry = m.drop[i] >> 31;
            m.drop[i] = t;
            t &= ~ink[i];
            // the ink and the shadow are INK, 0: clearing the shape paints them
            for (uint8_t n = 4; n; n--, q++, f >>= 8, t >>= 8, s >>= 8)
                *q = (*q & ~(spread(s) * 15)) | spread(t) * FX_A | spread(f) * colour + spread(f & dots) * diff;
        }
    }
}

// The font has five rows, each a step of the fade: white, white and aqua in a
// checker, aqua, aqua and violet, violet.
void neonTitle(const char *text, int cx, int y, uint8_t scale) {
    int w = text35Width(text) * scale, h = 5 * scale;
    cx -= w / 2;
    fillRound(cx - 2, y - 2, w + 6, h + 6, 2, INK);                     // the shadow
    panel(cx - 3, y - 3, w + 6, h + 6, 2, INK, FX_A);
    for (int i = 0; i < w; i++) {
        const uint8_t *g = glyph35(text[i / scale >> 2]);
        int col = i / scale & 3;
        if (g && col < 3)
            for (int j = 0; j < h; j++) {
                int row = j / scale;
                if (g[col] >> row & 1) gfx_pixel(cx + i, y + j, (uint8_t)(0xAD1 >> (row + ((i + j) & 1)) / 2 * 4 & 15));
            }
    }
}

void pressA(int y, uint32_t frame) {
    if (!((frame >> 4) & 3)) return;
    for (uint8_t i = 0; i < 17; i++)            // its ink edge and shadow, then the letters
        text35(i < 16 ? 50 + (i & 3) : 51, i < 16 ? y - 1 + (i >> 2) : y, "PRESS A", i < 16 ? INK : (frame >> 5) & 1 ? GOLD : WHITE);
}

}  // namespace hud
