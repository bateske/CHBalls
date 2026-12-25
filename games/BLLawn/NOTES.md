# BLLawn notes

IDs: config prefix `BLLW`, save magic "BLLW", debug id "BLLW". Rival field
`rivals::LAWN` (NANA's home). Surfaces: GRASS (bocce, croquet), ICE
(curling), LANE (shuffleboard).

## Design

- One rules module (`Lawn.*`, graphics-free, host-tested) holds the four
  games as data (`SPECS`: field width, ball size and mass, physics params,
  full-power speed, spin range, target) plus a little code per game in
  `prepare` (who throws), `tick` (removals, hoops, roquets, curl, landing),
  `judge` / `standing` (scoring).
- Every field runs along world x (3600 mm) from the thrower; the strategy
  view lays it across the screen at 0.0335 px/mm. The isometric view is
  `view::Cam::orbit` from far away (7 m, yaw ~40 degrees, pitch ~35 degrees),
  so it is near-orthographic; zoom is the focal length (px per metre * 7).
- Power maps to speed by a square root, so distance is roughly linear in
  power. `lawn::reach` replays the friction model in 1D for the aim marker
  and for the AI's power search; for curling it also sums the curl's
  sideways drift (`lawn::reachSide`, ~50 mm wide of the real stone at
  +-2), so the charge ring shows where a curled stone stops. The ring is
  drawn in both views (it was strategy-view only: DESIGN.md).
- Shuffleboard: a score never drops below 0 (a 10 OFF costs only what you
  have); first to 30, or the lead after `SHUFFLE_ENDS` (8) ends. The end's
  banner shows both sides' points ("18 : 8"), since both score.
- Croquet: the striker's ball touching the boundary (`S_OUT`) ends the turn.
- Hold B during ROLL / SETTLE / the rival's turn: fast-forward (physics 4
  ticks a frame, no slow motion; the waits run 3x).
- First run: LIAM (a far rival) at EASY (was NANA at EASY, and before that
  NANA at CLUB). Save layout unchanged; old saves keep their choice.
- A tap of A (released within 6 ticks) does not throw: "HOLD A!". The bar
  charges 2 a tick on EASY (3 otherwise). First-time prompts and the
  event -> pop table: DESIGN.md, sizzle pass.
- Physics in 32 bits: `coast()` and `reach()` scale by `a / s * n + (a % s)
  * n / s` (exact, as `phys::step`), not an int64 divide; that dropped
  libgcc's `__divdi3` (~1.2 KB of flash). Host test output is byte-identical.
- Design decisions and their evidence:
  DESIGN.md.
- Bocce lofts: the ball leaves with vz (gravity 300 for a slow arc), the
  kit's airborne code skips collisions and friction, and the game takes
  away a share of the speed when it lands (`LAND`).
- Curling curl is game-local (`pre()` in Lawn.cpp): the kit's `curl`
  truncates (`(lx * curl) >> 14`), so small curls are asymmetric (+2 pushes
  1 Q8 unit, -2 pushes 2). The game keeps remainders in 1/4096 Q8 and is
  exactly symmetric (tested). Sweeping lowers `rollDecel` (up to 39%) and
  halves the curl at full sweep; it decays 3/tick, each A press adds 45.
- Croquet hoops are pairs of point segments (posts) and a crossing test on
  the ball's distance along the hoop's way through; the peg is a point
  segment whose HIT_WALL event pegs out a ball that has run all hoops.

- The title is an end of bocce in the isometric view: `titleStart` plays the
  jack and the first ball at once, then `titleThrow` rolls the fixed throws in
  `THROWS`, and the scoring balls glow at the end (`lawn::standing`). It
  uses `g`, `cam`, `col` and `glow`, which `newMatch` resets; the menu sets
  the palette of the chosen game again. `title.txt` snaps the loop.
- START pauses a running shot too (menu QUIT resets the neon cycle, which a
  slow-motion shot leaves strobing).

## The AI

A search: targets per game (jack / an opponent's ball; the ten, the outer
eights (3000, 200 / 500: reachable around a centre guard) / an opponent's
disc, the best-scoring or else the one guarding the middle; the button, a
guard spot / an opponent's stone; the hoop's approach point, through the
hoop, the other ball, the peg) x three aim offsets (shuffle and curling:
three delivery offsets instead, centre and either side, so the AI can go
round a guard) x three powers (from `reach` inverted, or fixed hit powers)
x spins (bocce: roll or lob; curling: curl either way, aimed off by
`CURL_AIM`). Each candidate is played out on a scratch copy of the game and
scored by `evaluate` (the end as it stands, closeness, hoops / progress;
shuffle: own points weigh 1.3x and a 10 OFF counts only down to 0;
croquet: going out -2500). The rival's skill (`rivals::skill(id, LAWN,
level)`) adds aim and power error growing with the square of (256 - skill)
/ 53: EASY sprays, PRO barely misses (measured ladder: DESIGN.md); NANA
(power < 100) is never short, the big arms (> 200) run long.

Cost: the search is resumable (`planStep(budget)`), run 250 work units per
tick. A full physics tick costs 10 units; while the thrown ball runs alone
with nothing within reach, it coasts (`clear()` + `coast()`: the same sums
as `phys::step` for one ball, no pair loops) at 1 unit. Host test: average
plans 4k (croquet) to 28k (curling) units, so 0.3-2.5 s of thinking at the
estimated ~0.45 ms per full tick on the device. **Not measured on the
board**: if it is slow, lower `AI_BUDGET` (longer thinking, smoother
frames) or the candidate counts in `plan()`.

## Debug commands

`H` state (`STATE scr phase turn rolling s0 s1 end mode`), `J T|M|P<game>|V`,
`A <angle> <power> [spin+2]`, `C [skill]` the AI plays the human's shot,
`X` autoplay (the AI plays both sides: `match.txt` plays four whole matches
to the result screen). Driver ops: `idle`, `over`, `phase P`.

## Open items

- Frame times are estimates (`perf.txt`): 5-14 ms average, max ~20 ms, in
  both views. The AI's search cost per tick is not in those numbers.
- Flash is tight (50,328 B of 50,432 on rev1): new features need trimming first.
- Croquet is simplified: no croquet stroke placement (a roquet just gives
  two strokes), one ball each, the boundary is a soft wall that ends the
  striker's turn.
- Saving is deferred to `render()` (after `gfx_wait()`): `save::store`
  borrows CHGfx's chunk buffer, and storing from `update()` trips the
  simulator's "chunkScratch written during a flush" check (Pool stores
  from update too).
- The title, LAWN over GAMES, is the collection's own block lettering
  (`tools/art/title.txt` and `title2.txt`), on the cover, the title screen
  and the menu.

## Kit proposals

- `phys::Ball::curl`: round instead of truncating (or keep a remainder):
  see Curling above. Game-local fix in `Lawn.cpp` `pre()`.
- A per-ball friction scale (sweeping, rough patches) instead of changing
  `World::p.rollDecel` for every ball.
- A cheap single-ball "coast" step for AI search (`clear()` / `coast()` in
  Lawn.cpp), or a `phys::step` that skips pair loops when only one ball is
  moving and nothing is near.
- An isometric camera helper (`view::Cam::iso(target, yaw, pitch, pxPerMm)`)
  wrapping a far orbit (Field.cpp `isoCam`).
- A landing hook for airborne balls (speed kept on landing), now done
  game-side by watching z/vz.
- Extruded pucks (`view::puck`: stacked `view::disc` + top ring), Field.cpp
  `puck()`.
