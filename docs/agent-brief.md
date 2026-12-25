# Brief for an agent building one CHBalls game

You are building ONE game of the CHBalls collection for the CHGame handheld
(CH32X035 RISC-V 48 MHz no FPU, 128x128 4bpp framebuffer, piezo, buttons:
D-pad, A, B, START, SELECT). Other agents are building the other games AT
THE SAME TIME in sibling folders. Work only in your own folder.

## Read first
1. `CLAUDE.md` (rules, commands) and `docs/style-guide.md` (the look).
2. `games/BLPool/` — the reference game. Copy its structure: `<Name>.ino`,
   `config.h`, `Screens.cpp/h` (title, menu, versus card, play, pause, over,
   debug hook), `Fx.h/.cpp` (Sizzle), `Sounds.*`, `Save.*`, rules module
   graphics-free and host-tested, drawing module, `tools/chsim/chdrive.py`,
   `tools/scripts/look.txt`, `tools/game.py`, `tools/tests/`, `chgame.json`.
3. The kit headers in `games/<YourGame>/src/kit/` (identical to
   `libraries/CHBalls/src/`): Neon.h, Fix.h, Sphere.h, Phys.h, View.h,
   Rivals.h, RivalArt.h, Hud.h. Read their comments; they are the API.
4. CHGame platform rules: `../CHGame/CLAUDE.md` (Limits,
   Gotchas). The CHGame library API is in
   `../CHGame/platform/board/arduino/CHGame/libraries/CHGame/src/chgame/*.h`.

## Hard rules
- **Only edit files inside `games/<YourGame>/`.** Never edit
  `libraries/CHBalls/`, any other game, `tools/kit.py`, or anything in CHGame.
  Never run `python tools/kit.py sync`. Do not run git.
- If you need something the kit lacks, write it game-local (e.g.
  `games/<YourGame>/MyPhys.cpp`), and list it under "Kit proposals" in your
  final report and in your game's NOTES.md.
- Do not edit `src/kit/*` (generated; it is overwritten).
- Use your assigned config prefix, save magic and debug id (given in your
  task). The debug hello is `dbg::begin("<ID> " <PFX>_VERSION)` and the
  driver's IDENT is the same 4 letters.
- Debug hook replies MUST end in `\n` (`fmtStr(p, "\n")`) or the driver hangs.
- Host tests run under UBSan, C++17: never left-shift a negative value
  (write `x * 16384`, not `x << 14`); no signed overflow.
- Flash: the release image must be <= 50,432 B (`chgame build` prints it).
  RAM <= 18,416 B static. Check size after big changes.
- Integer maths only (no float/double on device).
- Simulator only. NEVER upload to or touch the physical board.
- `chgame build` may collide with another agent's arduino-cli build on a
  shared cache; if it fails with a file-lock/permission error, wait a bit
  and retry.

## Priorities (in order)
1. **Gameplay that is fun and complete**: rules, scoring, win/lose, an AI
   opponent using a rival (`rivals::skill(id, field, level)`) where the game
   has an opponent, 2-player hotseat where it makes sense.
2. **Two cameras**: a strategy view (top-down, `view::Cam::top`) and an
   exciting view (3D `view::Cam::orbit` or isometric), toggled with SELECT
   and saved in settings. Some games are naturally iso-only for the
   exciting view (named in your task).
3. **Sizzle**: banners, particles, shake, hitstop, slow-mo moments, neon
   palette cycling, rolling `sphere::draw` balls everywhere.
4. Screens: title (`hud::logo`, the game playing under it), menu, versus card with
   the rival's portrait (`rivals::portrait`), pause, result with reaction.
5. Optional, if flash allows: higher-resolution rival art for your game
   (e.g. a 32x32 or 48x48 portrait painted with your own game-local script
   in `tools/art/`, modelled on `tools/art/rivals.py`), box art
   (`tools/cart.py`, modelled on BLPool's), README with GIF (`chgame gif`).

## Verify (in the simulator)
- `chgame sim` builds clean; `chgame test` passes; `chgame build` fits.
- `chgame run tools/scripts/look.txt out/look` — then LOOK at the PNGs
  (Read `out/look/sheet.png`) for both views and fix what looks wrong.
- Add debug commands so a script can play a whole game (like Pool's `C`),
  and a script that plays to the result screen.
- Estimate frame time with a `perf.txt` script (`cal`, then `perf LABEL`);
  aim for <= 33 ms estimated in the exciting view, ideally ~16 ms. Clip
  anything projected (use `view::line`/`view::poly`, which clip).

## Final report (your last message)
State: what is playable, both views yes/no, AI yes/no, test results, flash
and RAM numbers, est. frame times per view, what is missing or rough, and
"Kit proposals" (game-local code that could move into the kit).
