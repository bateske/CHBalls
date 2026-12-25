// BLPachinko - neon pachinko for the CHGame handheld, a game of CHBalls.
//
// A standing board of nails: hold A and the spring fires a stream of silver
// balls up the rail, the power knob decides where they drop. Pockets pay
// balls; the start pocket spins the reels, three of a kind is FEVER and the
// big tulip opens. Two views of one board: the strategy view straight at the
// glass, and a 3D view looking up the tilted playfield like a real machine.
//
// The files, by role:
//   rules     Pachi (board, nails, ball solver, reels, FEVER; no graphics)
//   screens   Screens (title, menu, play, pause, results)
//   drawing   Board (the board in both views)
//   machines  Card (PACHINKO.DAT on the SD card);  Builtin.h (the title's, without one)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLPC " BLPC_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLPC_FPS);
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
