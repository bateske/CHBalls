// BLDodge - neon dodgeball for the CHGame handheld, a game of CHBalls,
// played as Super Dodge Ball played it.
//
// Three inner players with hit points and three outfielders a side, one
// ball. B throws or catches (facing the ball), A passes or ducks, A+B
// jumps, a double tap runs; a throw released in a run's window (or near
// the top of a running jump) is the player's special. Knock out their
// three inner players to win. A side-on camera follows the ball along the
// court; the ball is the kit's rolling sphere, the players 16 x 24 sprites
// in team colours (tools/art/bodies.py).
//
// The files, by role:
//   rules     Dodge (court, bodies, ball, rules, the team AI; no graphics)
//   screens   Screens (title, menu, versus card, play, pause, result)
//   drawing   Court (the gym and everyone in it), Bodies (sprites), Art (portraits)
//   sound     Noises;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
// Art's poses and Sounds are the arcade sports games' (tools/sports.py).
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLDG " BLDG_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLDG_FPS);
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
