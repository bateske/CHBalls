// BLBowl - neon ten-pin bowling for the CHGame handheld, a game of CHBalls.
//
// Two views of one lane: the strategy view straight down (the whole lane
// squeezed into a strip, the ball's hook path, the pins as dots) and the
// lane cam, a 3D camera behind the bowler that chases the ball down the
// lane and cuts to a pin cam at impact. The ball is a real rolling sphere;
// the pins are kit balls that topple, fly and scatter (Bowl.cpp).
//
// The files, by role:
//   rules     Bowl (lane, ball, pin physics, the AI), Score (ten-pin
//             scoring); no graphics, host-tested
//   screens   Screens (title, menu, versus, play, pause, scoresheet, result)
//   drawing   Lane (the lane in both views, the pins)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLBW " BLBW_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLBW_FPS);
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
