// BLAirHockey - neon air hockey for the CHGame handheld, a CHBalls game.
//
// First to seven against a rival: a puck that floats on air, mallets with
// momentum and a lunge, goal slots at both ends. Two views of one rink: the
// strategy view straight down (the whole rink, 60 fps) and the rink cam, a
// 3D camera low behind your mallet looking down the ice.
//
// The files, by role:
//   rules     Hockey (rink, puck, mallets, the AI; no graphics)
//   screens   Screens (title, menu, versus card, play, pause, result)
//   drawing   Rink (the rink in both views)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLAH " BLAH_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLAH_FPS);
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
