// BLPool - neon pool for the CHGame handheld, the first game of CHBalls.
//
// Two views of one table: the strategy view straight down (aim lines,
// ghost ball, every angle true) and the cue cam, a 3D camera crouched behind
// the cue ball that follows the shot. The balls are real spheres: every
// pixel is lit and textured from its own normal, so the stripes and numbers
// roll as the balls do (the CHBalls kit, src/kit/).
//
// The files, by role:
//   rules     Pool (table, balls, 8-ball / 9-ball, the AI; no graphics)
//   screens   Screens (title, menu, play, pause, results)
//   drawing   Table (the table in both views), Hud
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLPL " BLPL_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLPL_FPS);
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
