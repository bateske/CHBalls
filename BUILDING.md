# Building CHBalls

How to build the games, the cart and the releases from this repository, and
what is where. To just play, take a release: see the
[README](README.md#getting-started).

## Prerequisites

- a [CHGame](https://github.com/bateske/CHGame) checkout beside this one
  (`../CHGame`), or anywhere with `CHGAME_REPO` pointing at it: its simulator
  and its `chgame` tool build, run, test and package everything here;
- that tool installed, with the simulator's compiler (`pip install -e .[sim]`
  in the CHGame checkout; Python 3.10 or newer);
- `arduino-cli` with the CHGame board package 0.4.1 or newer, which has both
  boards.

## One game

Every game is an Arduino sketch in `games/<Name>/`. From its folder:

| What | Command |
|---|---|
| Play it on the PC | `chgame sim` |
| Release build for Rev 1, with its size | `chgame --board rev1 build` |
| The same for Rev 0 | `chgame --board rev0 build` |
| Host tests | `chgame test` |
| Everything that needs no board (tests, every script twice, the build) | `chgame check` |
| A simulator script, its screenshots in a folder | `chgame run tools/scripts/look.txt out/look` |
| The gameplay GIF, `docs/gameplay.gif` | `chgame gif` |
| The cover, `docs/cart.png` | `python tools/cart.py` |
| Upload it over USB | `chgame upload` |

A release image must stay at or under **50,432 B on both boards**: above
that it covers a save page, and saving switches itself off.

## The cart

| What | Command |
|---|---|
| The cart, `out/CHGame-Balls.chgame` | `python tools/card.py` |
| Put it on an SD card | `chgame cart deploy out/CHGame-Balls.chgame --card E:\ --device rev1` |
| A release, in `out/release/<version>/` | `python tools/release.py` |

The cart is one file with every game in it, a Rev 0 and a Rev 1 binary for
each, the SD data of the three games that need it, and the menu's pictures
([the format](https://github.com/bateske/CHGame/blob/main/spec/chgame.md)).
An SD card is for one board, so a release also has a zip per board.

`tools/sdcard/balls.json` is the recipe: the games, their folders, their
order, the pictures and the release's version. `tools/release.py` stops if a
game lacks a board or is too big. It publishes nothing; it prints the
`gh release create` command that would. The README links each
download by name: change the version there too.

## Shared source

| Path | What | After changing it |
|---|---|---|
| `libraries/CHBalls/src/` | the kit: the neon palette, fixed-point maths, rolling spheres, ball physics, cameras, rivals, the HUD | `python tools/kit.py sync` |
| `libraries/CHSports/` | the team sports' arena, athletes, sound and effects | `python tools/sports.py sync` |

Each game carries a generated copy of what it uses (`src/kit`, `src/sports`),
because Arduino compiles only what is inside a sketch. Edit the library, never
the copies; `python tools/kit.py check` finds one that drifted.

## Pictures

All of the art is drawn by code, from recipes that are in the repository.

| What | Command |
|---|---|
| The menu's pictures: the cover, the folders, the lists, its own screens | `python tools/sdcard/covers.py` (`--only NAME` for some, `--sheet out/art.png` to see them together) |
| The title lettering in the games (`Logo.h`) | `python tools/logos.py` |
| Golf's title, a picture on its card | `python games/BLGolf/tools/build_title.py`, then `python games/BLGolf/tools/build_sd.py` |
| Silver Circuit's title, a picture on its card | `python games/BLPinball/tools/title.py` |
| The README's banner | `python tools/banner.py` |
| GitHub's link preview, `docs/social.png` (uploaded by hand: Settings > Social preview) | `python tools/social.py` |
| The README's pictures of the menu | `python tools/menu_shots.py` |
| The sheets of every table and course | `python tools/sheets.py` |

The recipes in `tools/sdcard/art/src/` and each game's `tools/cart.py` share
one kit: `toon.py` (the family's colours, shapes, the line, the lettering),
`light.py` (one lamp: form, tones, dithered seams, cast shadows), `props.py`
(the balls, pins, crowds, trails and faces), `solid.py` and `pieces.py`
(things with corners, traced), `boss.py` (the 8 ball with the gold tooth) and
`letters.py` (the block lettering of ten of the names). `Art.check()` finds
lone pixels and dotted rows. How they should look is in the
[style guide](docs/style-guide.md). Preview the list menu on a picture with
`chgame background tools/sdcard/menu.png --preview out/menu.gif`.

## The games with SD data

| Game | File | Made by |
|---|---|---|
| Silver Circuit | `PNSILVER.DAT` | ships with the sketch |
| Pachinko | `PACHINKO.DAT` | `python games/BLPachinko/tools/build_sd.py`, from `content/machines.json` |
| Golf | `GOLF.DAT` | the tools in `games/BLGolf/tools`, from `content/courses` |

`python tools/tests/machine_cards.py --sim` checks the three together on one
FAT16 and one FAT32 card.

## Checks across the games

After a change to the shared source, from the repository root:

| Command | Checks |
|---|---|
| `python tools/kit.py check`, `python tools/sports.py check` | every game carries the current copy |
| `python tools/tests/fixmath.py` | the fixed-point maths against exact results |
| `python tools/tests/pixels.py` | filled polygons and the title lettering, pixel for pixel |
| `python tools/tests/spheres.py --features` | the balls: outlines, clipping and markings |
| `python tools/tests/strokes.py`, `python tools/tests/sports_camera.py` | lines, and the sports camera |
| `python tools/tests/usb_reset.py [CART]` | every program in the cart, both boards', still resets into the bootloader over USB |

## Project layout

| Path | What |
|---|---|
| [`games/`](games/) | the eighteen sketches: each with its rules, its screens, `config.h`, `README.md` (how to play), `NOTES.md` (how it works), `tools/` (scripts, tests, the cover) and `docs/` |
| [`libraries/`](libraries/) | the shared source |
| [`tools/`](tools/) | the sync, art, cart and release tools |
| [`docs/`](docs/) | the [style guide](docs/style-guide.md) and the README's pictures |
| `out/` | build output (not in git) |

[CLAUDE.md](CLAUDE.md) is the working manual for changing the games.
