// BLGolf - SD World Tour for the CHGame handheld (CHBalls).
//
// Two views of one course: overhead target selection with a loose
// dispersion ring, and the 3D view behind the
// ball looking down the fairway, which follows the ball through the air.
// The required GOLF.DAT supplies finished holes, rivals and artwork.
//
// The files, by role:
//   rules     Course (the holes, the terrain), Golf (clubs, swing, ball
//             flight, roll, the AI; no graphics, host-tested)
//   screens   Screens (title, menu, versus, play, scorecard, pause, results)
//   drawing   Links (the course in both views)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLGF " BLGF_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLGF_FPS);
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
