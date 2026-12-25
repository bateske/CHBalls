// Simulator-only craft checks and native-size sphere material study.
#include <CHGame.h>
#include "src/kit/Neon.h"
#include "src/kit/Sphere.h"
#include "src/kit/BallFeatures.h"
#include <assert.h>
#ifndef SPHERE_QA_NUMBERS
#define SPHERE_QA_NUMBERS 1
#endif

static uint8_t pixel(int x, int y) {
    return (gfx_fb[y * GFX_FB_STRIDE + x / 2] >> ((x & 1) * 4)) & 15;
}

static void silhouetteChecks() {
    fix::M3 m; m.identity();
    sphere::Look look = {sphere::PLAIN, GOLD, HOT, 0};
    // Every eighth-pixel radius through 40px diameter, at each subpixel
    // position. Lighting may be asymmetric; the occupied disk must not be.
    for (int r = 8; r <= 320; r += 8) for (int phase = 0; phase < 16; phase++) {
        gfx_clear(SURF);
        int cx = 64 * 16 + phase, cy = 64 * 16 + (15 - phase);
        sphere::draw(cx, cy, r, m, look);
        int x0 = (cx - r + 8) >> 4, y0 = (cy - r + 8) >> 4;
        int diameter = r / 8;
        for (int y = y0; y < y0 + diameter; y++) for (int x = x0; x < x0 + diameter; x++) {
            bool on = pixel(x, y) != SURF;
            assert(on == (pixel(2 * x0 + diameter - 1 - x, y) != SURF));
            assert(on == (pixel(x, 2 * y0 + diameter - 1 - y) != SURF));
        }
    }
    // No direct framebuffer write may escape the active clip rectangle.
    gfx_clear(SURF);
    gfx_setClip(30, 35, 20, 15);
    sphere::draw(30 * 16, 35 * 16, 20 * 16, m, look);
    gfx_resetClip();
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++)
        if (x < 30 || x >= 50 || y < 35 || y >= 50) assert(pixel(x, y) == SURF);
}

void setup() {
    chgame.boot(); dbg::begin("SPQA 1");
    gfx_begin(GFX_DIV2, GFX_12BPP); neon::begin();
    silhouetteChecks(); chgame.setFrameRate(30);
}

void loop() {
    dbg::poll();
    if (!chgame.nextFrame()) return;
    gfx_wait(); pal::commit(); gfx_clear(SURF_DK);
    fix::M3 m = fix::yawPitch(6000, 11000);
    static const uint8_t cols[10] = {GOLD, HOT, HOT, INK, VIOLET, INK, WHITE, AQUA, HOT, ORANGE};
    for (uint8_t kind = 0; kind < 10; kind++) {
        int x = 17 + kind % 4 * 31, y = 18 + kind / 4 * 34;
        sphere::Look look = {kind, cols[kind], GOLD, SPHERE_QA_NUMBERS ? 7 : 0};
        sphere::shadow(x + 2, y + 12, 12, 4, INK);
        sphere::draw(x * 16, y * 16, 13 * 16, m, look);
    }
    for (int r = 1; r <= 7; r++) {
        sphere::Look look = {sphere::PLAIN, WHITE, 0, 0};
        sphere::draw((8 + r * 15) * 16, 116 * 16, r * 16, m, look);
    }
    gfx_flushAsync();
}
