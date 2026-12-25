# CHBalls: guide for agents

CHBalls is the second game collection for the CHGame handheld (CH32X035,
128x128 ST7735, piezo): ball games with real rolling spheres, a strategy
view and a 3D view each, the neon palette and a cast of rivals. It builds
against the CHGame repository (`../CHGame`, or `$CHGAME_REPO`): its board
package, its CHGame/CHGfx/CHSd libraries, its simulator and its `chgame`
tool. Read CHGame's `CLAUDE.md` for the platform's rules, limits and
commands; this file covers what is different here.

- [docs/style-guide.md](docs/style-guide.md): the shared look and feel. Read it first.
- [README.md](README.md): the public page: every game, with its GIF.
- [BUILDING.md](BUILDING.md): every command, the cart, a release. [CREDITS.md](CREDITS.md): third-party terms.

## Layout

| | |
|---|---|
| `libraries/CHBalls/src/` | the kit: Neon palette, Fix maths, Sphere (rolling spheres), Phys (ball physics), View (cameras), Rivals (+ generated RivalArt), Hud |
| `games/<Name>/` | one sketch per game (BLPool ...), laid out like a casino game |
| `games/<Name>/src/kit/` | GENERATED copy of the kit (`python tools/kit.py sync`); never edit it |
| `tools/kit.py` | sync / check the kit copies |
| `tools/art/rivals.py` | the rivals' portraits -> `libraries/CHBalls/src/RivalArt.cpp` |
| `tools/logos.py` | a cover's lettering (`tools/art/title.txt`) -> the game's `Logo.h`, drawn by `hud::logo` on its title; `draw()` paints it into the two titles that are SD pictures (`games/BLGolf/tools/build_title.py`, `games/BLPinball/tools/title.py`) |
| `tools/sdcard/balls.json`, `tools/card.py` | the collection's cart: `out/CHGame-Balls.chgame` |
| `tools/sdcard/covers.py`, `art/src/` | the game menu's theme: the cover, folder covers and lists, its own screens; how every cover is drawn: `toon.py` (shapes, the line, the lettering), `light.py` (one lamp: form, ramps, dithered seams), `props.py` (balls, trails, faces), `solid.py` and `pieces.py` (traced solids); every game's `tools/cart.py` uses them |
| `tools/release.py` | the cart and an SD card zip per board, checked, in `out/release/` |
| `tools/banner.py`, `tools/menu_shots.py`, `tools/sheets.py` | the README's pictures; `sheets.py`: every pinball table, golf course and marble course; `social.py`: GitHub's link preview |
| `tools/tests/` | checks across games: `fixmath.py`, `pixels.py`, `spheres.py`, `strokes.py`, `sports_camera.py`, `machine_cards.py`, `usb_reset.py` (every program on the cart still resets into the bootloader over USB) |

## Rules

1. **The kit lives once.** Edit `libraries/CHBalls/src`, then
   `python tools/kit.py sync`. CHGame's tools pass only the board
   package's libraries, so each game carries the copy Arduino compiles.
2. **Simulator first; pixels are the test** (as in CHGame). Each game has
   `tools/scripts/look.txt` (every screen once) and `gameplay.txt` (the
   README GIF).
3. **Measure size after every change, on both boards**
   (`chgame --board rev0 build`, `--board rev1`): stay at or under 50,432 B.
   Rev 1 images run 30-150 B larger.
4. **Host tests run under UBSan with C++17**: no left shift of a negative
   number (write `x * 16384`, not `x << 14`), no signed overflow.
5. **Debug hook replies end in `\n`** (`fmtStr(p, "\n")`), or the driver's
   query hangs and the run dies with "simulator exited".
6. **Every game needs its own config prefix, save magic and debug id**,
   distinct from each other and from all twenty casino games (BLPL is Pool).

## Commands (from a game's folder)

| | |
|---|---|
| simulator build / script | `chgame sim`, `chgame run tools/scripts/look.txt out/look` |
| estimated device frame times | a script with `cal` then `perf LABEL` (`tools/scripts/perf.txt`) |
| profile slots | `chgame run -D CHGAME_PROFILE=1 tools/scripts/prof.txt out/prof` |
| host tests | `chgame test` |
| release build + size | `chgame build` |
| box art | `python tools/cart.py` (writes `docs/cart.png`) |
| README GIF | `chgame gif` (then `python tools/menu_shots.py` if a cover changed) |
| the cart (from the repository root) | `python tools/card.py` |

The simulator's build lands in CHGame's `tools/chsim/build/<Name>/`.
Game drivers (`tools/chsim/chdrive.py`) find CHGame's `chdrivelib.py`
beside this repository or at `$CHGAME_REPO`.

## Debug commands (Pool; copy the pattern)

`H` state line, `J T|M|P<mode>|V` jump to title / menu / a frame / toggle
the view, `A <angle> <power>` shoot, `C [skill]` the computer plays the
human's shot (scripts can play whole frames).
