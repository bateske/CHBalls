// BLSkee - neon skee-ball for the CHGame handheld (CHBalls).
//
// Nine balls up a maple lane, over the hump and into the rings: 10 to 50,
// and the 100 holes in the top corners. Two views: the strategy view
// straight down (the whole alley and the ring board blown up beside it,
// with the aim line) and the alley cam, a 3D camera behind the ball that
// chases it up the lane and rises over the tilted ring board. Against a
// rival (ball for ball), a second player, or solo for the high score and
// the tickets.
//
// The files, by role:
//   rules     Skee (the alley, the ball, scoring, the AI; no graphics)
//   screens   Screens (title, menu, versus, play, pause, results)
//   drawing   Lane (the alley in both views), Hud
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLSK " BLSK_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLSK_FPS);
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
