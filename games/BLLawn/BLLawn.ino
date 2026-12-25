// BLLawn - lawn games for the CHGame handheld (CHBalls): bocce,
// shuffleboard, curling and croquet on one physics model.
//
// Two views of every field: the strategy view straight down (aim line,
// where the throw will stop) and an isometric view in the action that
// follows the ball, drops close and slows down when it creeps to the target.
//
// The files, by role:
//   rules     Lawn (the four games, the physics set-ups, the AI; no graphics)
//   screens   Screens (title, menu, versus, play, pause, result)
//   drawing   Field (the fields and everything on them, both views)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLLW " BLLW_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLLW_FPS);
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
