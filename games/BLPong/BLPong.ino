// BLPong - neon pong for the CHGame handheld, a game of CHBalls.
//
// Two ways to play: CLASSIC (pure pong) and REMIX (the ball hops on the
// floor over its shadow, paddle swing curls it, step in to smash, power-ups).
// Two views of one court: the strategy view straight down and the arena cam,
// a tilted 3D camera behind your paddle. SELECT toggles.
//
// The files, by role:
//   rules     Pong (court, balls, paddles, scoring, the AI; no graphics)
//   screens   Screens (title, menu, versus, play, pause, results)
//   drawing   Court (the court in both views)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLPG " BLPG_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLPG_FPS);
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
