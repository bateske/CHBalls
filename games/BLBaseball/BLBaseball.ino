// Baseball: CHBalls arcade team sports.
#include <CHGame.h>
#include "config.h"
#include "src/sports/Arena.h"
void setup() {
    chgame.boot(); dbg::begin("BLBB " BLBB_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    arena::begin(sports::BASEBALL, save::magic("BLBB"));
    chgame.setFrameRate(BLBB_FPS);
#if CHGAME_DEBUG
    dbg::hook = arena::debugCommand;
#endif
}
void loop() {
    dbg::poll(); if (!chgame.nextFrame()) return;
    dbg::markUpdateStart();
    uint8_t ticks = 0;
    do {
        chgame.pollButtons(); pal::tick(); arena::update();
    } while (++ticks < 3 && chgame.nextFrame());
    pal::commit();
    gfx_wait(); dbg::markRenderStart(); arena::render(chgame.frameCount);
    dbg::markRenderEnd(); gfx_flushAsync();
}
