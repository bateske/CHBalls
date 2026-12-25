// BLPinball: single-player, SD-driven sprite pinball for CHGame.
// Full-screen vertical tracking, three-ball multiball, per-table art/rules.
// Pin: physics; Board: 2D rendering; Card: SD streaming; Screens: flow/HUD.
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLPB " BLPB_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLPB_FPS);
#if CHGAME_DEBUG
    dbg::hook = screens::debugCommand;
#endif
}

void loop() {
    dbg::poll();
    if (!chgame.nextFrame()) return;
    dbg::markUpdateStart();
    uint8_t ticks = 0;
    do {
        chgame.pollButtons();
        pal::tick();
        screens::update();
    } while (++ticks < 3 && chgame.nextFrame());
    pal::commit();
    gfx_wait();
    dbg::markRenderStart();
    screens::render(chgame.frameCount);
    dbg::markRenderEnd();
    gfx_flushAsync();
}
