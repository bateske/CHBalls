// BLFoos - neon foosball for the CHGame handheld, a game of CHBalls.
//
// Eight rods, twenty-two little men, one rolling ball. Slide the rod you
// hold with the d-pad (the one nearest the ball is picked for you; B, LEFT
// and RIGHT choose another), tap A to kick, hold A to wind the rod back for
// a harder shot - the men spin round and strike with the speed of their
// feet. Your other rods follow the ball on their own, more slowly.
// Two views of one table: the strategy view straight down and the
// broadcast view, a 3D camera on the long side that follows the play.
//
// The files, by role:
//   rules     Foos (table, rods, kicks, goals, the AI; no graphics)
//   screens   Screens (title, menu, versus card, play, pause, result)
//   drawing   Field (the table in both views)
//   sound     Sounds;  saving  Save;  effects  Fx (the library's Sizzle)
//   src/kit   the CHBalls kit (generated copy: tools/kit.py)
#include <CHGame.h>
#include "config.h"
#include "Screens.h"

void setup() {
    chgame.boot();
    dbg::begin("BLFB " BLFB_VERSION);
    gfx_begin(GFX_DIV2, GFX_12BPP);
    screens::begin();
    chgame.setFrameRate(BLFB_FPS);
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
