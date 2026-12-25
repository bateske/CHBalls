# BLPachinko notes

IDs: config prefix `BLPC`, save magic "BLPC", debug id "BLPC".

The game is solo: HIGH SCORE and the 120-second TIME ATTACK, with a personal
best per machine and mode. The rivals of the first design are gone; DESIGN.md
still describes them. Their fields stay, unused, in the save and in the pack.

## Design

The design pass (classification, lenses, every change with its evidence) is
in [DESIGN.md](DESIGN.md). In short:

- The board (Pachi.cpp) is 400 x 440 mm, world y up the board, gravity -y.
  Positions Q8 mm like the kit's Phys, but with a game-local solver: the
  kit's `phys::step` tests every pair and every segment over 8 sub-steps,
  which is fine for 16 pool balls and far too slow for 40 balls and 140
  nails. Here: 6 sub-steps, nails sorted by y into 16 mm bands (a ball
  looks at two bands), ball pairs by a sorted sweep, walls, posts and the
  arc only tested near them, stuck balls nudged after half a second.
- Time scale: speeds are 5/2 and gravity 25/4 of the first tuning (which
  took 3-4 s to reach the nails and 7-10 s to reach the start pocket):
  a ball now comes down into the nails ~1 s after the press and reaches
  the start pocket ~3.3 s after it; it lives ~5-6 s.
- The knob is the aim. The top of the board has no nails (`TOP_CLEAR`), so
  where a ball comes down is set by the knob alone: 80 mm (power 0) to
  310 mm (255), `dropX()` (the drop mark on the rim draws it; a host test
  keeps it within 16 mm of the measured mean). No power is a refund.
- Two roads, two zones: the left road (nails 9 mm apart, a rail) carries
  balls to the start pocket; the right road runs the other way, to the
  tulip, which is low on the right (`TUL_X`, `TUL_Y`) under a one-way lid.
  Power up to `LEFT_MAX` 85 feeds the start pocket (1 in 7), from
  `RIGHT_MIN` 115 the tulip (3 in 4 when open). A FEVER is played aiming
  right (the AIM RIGHT prompt); the gate on the far right opens the start
  pocket's wings for 10 s (1 in 3.5 with them), so a skilled player hunts
  the gate and swings back left (UP / DOWN swing the knob fast).
- The odds: a FEVER is one spin in 12 (two rounds; 7-7-7 SUPER FEVER five),
  a REACH one in 4 (a third of them come good). Pays: start 2, side and
  bottom 2, far-left low 6, the open tulip 4 a ball (6 a round).
- Saving is deferred to `render()` (after `gfx_wait()`): `save::store`
  uses the flush's chunk scratch, and calling it from `update()` gave a
  simulator BUG report.

## The title

The machine plays itself (`titleTick` in Screens.cpp) in the game's own `g`:
a ball every 18 ticks at a random aim, and every fourth spin rigged to 7-7-7,
its SUPER FEVER cut to two rounds. The camera leans in on the reels for a
REACH and swings to the tulip for the FEVER. It is silent, and 80 ticks are
played before the first picture, so the board is never empty. `card::builtin()`
loads the first machine from `Builtin.h` (written by `tools/build_sd.py`), so
the title runs without a card. `tools/scripts/title.txt` shows its loop.

## Drawing the machine view

- `face()` (Board.cpp) projects a polygon and fills it in one go, up to 19
  corners, without clipping: nothing on the board is ever behind the camera,
  because `machineCam` holds the look-at point at 300 mm at most. The board's
  surface is one 19-corner polygon.
- `nails()` works out each nail row's height and depth once.
- The floor grid's fade is Board.cpp's own `fadeGrid`, a word at a time; the
  kit's is switched off (`CHBALLS_GRID_FADE 0`).
- By the RV32 emulator's estimate the machine view went from 60 ms a frame to
  23 ms, the front view from 38 to 16, with the same pixels.

## Sizzle pass

Particles are the kit's pops (DESIGN.md section 8). The first spin of a game
always comes good (beginner's luck, `g.rig` in `newGame`). Holding B cashes
out at any time in HIGH SCORE.
First-time prompts (HOLD A TO FIRE, <> AIM THE BALLS) are per power-on
(`firedT`, `knobTouched`). `tools/scripts/sizzle.txt` shows them.

## Tuning aids

Host test modes (`tools/tests/build/test_pachi.exe` after `chgame test`):

- `map [n]`: per power, the start pocket (shut, wings open), the gate, the
  open tulip, side and low pockets, where the balls come down (mean, sd),
  flight time to the start pocket, time to the nails, ball life.
- `left n lo hi step`: the start pocket rate and base return per power.
- `econ L R S G [n]`: whole sessions with a hand on the knob (20-tick
  reaction, 3 a tick): aim L, R in a FEVER, S = 1 hold fire while the
  tulip is shut, G = gate-hunting power (0 = none).
- `dump P` then `python tools/plot.py` (heat map of ball paths to
  out/plot.png), `sh tools/plotsweep.sh P ...`, `sweep`.

## Debug commands

`H` state (`STATE scr stash live pending feverRounds secsLeft score won
power starts launched fevers slowmos`),
`J T|M|P<m>|G<m>|V` (title, menu, a game in mode m, the same, view),
`C [power]` the computer fires at a power, aiming RIGHT in a FEVER
(toggle without a number),
`X` cash out, `F [sym]` rig the next spin to win and queue one, `D n` set
the tray, `T s` the TIME ATTACK clock, `W n` the knob. Driver op `untilover [W]`.

## Open items

- The physics is not a RAMFUNC (it would cost ~3 KB of RAM); only its nail
  scan, `nextNail`, runs from SRAM. The emulator puts a tick in play at about
  2 ms. Not measured on the device.
- See DESIGN.md's unresolved findings (the cash-out decision is trivial).

## Kit proposals

- A "standing board" solver (gravity in the plane, many balls, fixed
  circle colliders found by band) as `phys::Board` or similar: Pachinko's
  `physics()` in Pachi.cpp. Pinball, skee-ball or a plinko-style game
  could share it.
- `view` helpers used here: a polygon of many corners filled without clipping
  (`face()` in Board.cpp) and the projected screen box of a world rectangle
  (the reel display).
- `stage::fadeGrid` a word at a time, as in Board.cpp.
- Deferred saving (store in render after gfx_wait): Pool calls
  `savegame::store()` from `update()`, which may hit the same chunk
  scratch BUG.

## SD machine framework (0.2)

The original NEON HALL lives in `content/machines.json`; `tools/build_sd.py`
produces required `sdcard/PACHINKO.DAT`. The MACHINE menu selects up to 32
records. See [authoring, format and limits](docs/sd-machines.md).

`Pachi::Machine` is a 214 B active cache; the existing 800 B nail arrays are
reused. Nail bands rebuild once per selection. Cabinet/launch/reel shell stays
fixed, seven pockets may move, and up to 12 extra collision walls are rendered
and tested independently of the fixed shell broadphase. Closed tulip lid and
FEVER camera follow its SD position. Palette, payouts, fever tuning and aim
zones come from the record. No card access in physics/render.

Records use 32 stable-ID entries, two modes each, with least-recently-used
eviction only after encountering more than 32 different IDs. V1 records migrate
to ID 1. Both save pages remain free. Cold rules use Os; the physics tick keeps
O2. Image 44,684 B (rev0) and 44,668 B (rev1), static RAM 17,288 B, stack
separate.

`card::error()`: 1 no card or it cannot be read, 2 the file is damaged, 3 the
card has no PACHINKO.DAT. Each has its own message.

Debug `U` replies `SD ready error count index stableID nails startPay`; `M n`
selects a catalog index for tests. `Z 1/0` ejects/reinserts only in the simulator.
The platform reserves `Q` for timing calibration. `tools/sd_test.py` tests the
actual FAT reader and makes its second-machine fixture only under `out/`.
