// BLBeerPong - neon beer pong for the CHGame handheld (CHBalls).
//
// Two racks of ten cups of neon soda at the ends of a table. Aim, stop the
// power meter, stop the arc meter: the ball flies in 3D, bounces on the
// table, rattles round rims and drops in. Two views: the strategy view
// straight down on the rack you attack (the landing marker, a side view of
// the arc) and the thrower's cam behind your hand, down the table.
//
// The files, by role:
//   rules     Cups (racks, flight, rim physics, turns, the AI; no graphics)
//   screens   Screens (title, menu, versus card, play, pause, result)
//   drawing   Scene (the table, the cups and the ball in both views)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLBP " BLBP_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLBP_FPS);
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
    screens::idle();
    dbg::markRenderStart();
    screens::render(chgame.frameCount);
    dbg::markRenderEnd();
    gfx_flushAsync();
}
