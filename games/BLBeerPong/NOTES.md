# BLBeerPong notes

IDs: config prefix `BLBP`, save magic "BLBP", debug id "BLBP". Rival field `rivals::GYM`
(CHAZ's home). Tables: ARENA (default), MAPLE (`neon::LANE`), TEAL, VIOLET.

## Design decisions

- **The thrower's frame.** Each rack keeps its cups in the attacking thrower's frame: the thrower
  always stands at y < 0 and throws toward +y. Both views are always drawn from whoever is
  throwing, the rival included. The HUD's name plates show each side's own rack as a tiny map.
- **The meters.** Power maps linearly to the distance at which the ball's centre crosses the rim
  plane (DMIN..DMAX = 725..2300 mm) and runs 3 units a tick (`PSPEED`, 18.5 mm a tick at the
  marker); arc runs 4 a tick (`ASPEED`). The meter starts short of the one-bounce band
  (850..1000 mm), so a bounce shot must be timed (a tap-tap throw at 725..800 mm sinks nothing);
  the front cups come up after ~60 ticks, the back row after ~74. See DESIGN.md for why.
  Arc maps to the launch elevation (12..66 degrees). `cups::velocity` solves
  for the speed that reaches that distance, so the landing marker is exact. Rim physics then gives
  arc its meaning: a flat ball hits front rims, a steep ball drops in cleanly. Above arc 150 a
  random release wobble (`wobbleOf`) is added, up to 64 mm.
- **Flight.** The flight is a game-local integrator, not `phys::World`, because the kit has no
  3D ring/rim collision. It runs four substeps a tick with exact parabola steps (G divisible by
  32). The rim is a ring (torus with a 2 mm lip), the outside wall is a flared cylinder, and the
  ball sinks once it is below the rim inside the opening. Table bounces use e = 0.83; the ball
  rolls once the hop is tiny.
- **House rules:** a bounce shot takes the nearest second cup. There is no swatting. ON FIRE (3 in
  a row) refunds the ball after each hit until a miss. **Rebuttal:** emptying a rack does not end
  the match; the rack's owner throws back until they miss (CLEARED!, then LAST CHANCE!). If the
  rebuttal empties the other rack too, OVERTIME: three cups each, the first finisher throws first,
  and the same rule applies again. No ON FIRE during a rebuttal. `Outcome.winner` names the winner.
- **The view follows the throw, not the turn.** `resolve` passes the turn at once; Screens keeps
  `shown` (whose throw the views and the HUD show) until the settle ends, so the splash and its
  banner play over the rack it happened on. Re-racks are
  automatic at the start of a ball (6 and 3 into triangles, 1 to the centre; skipped if a bounce
  shot jumps past 6).
- **AI** (`cups::plan`): it picks the standing cup with the most neighbours (so a near miss still
  finds a cup) plus skill-scaled noise. A rival's `power` trait lowers the arc (CHAZ fires
  flatter, NANA lobs). Its scatter is triangular, ±(44 + (255 - skill) * 5/8) mm along the line and
  3/4 of that across, plus the arc's wobble. Host-measured hit rates: skill 80: 40%, 150: 44%,
  205: 53%, 245: 79%. Against the test's model human (`human()`, stops the meter within ±k ticks):
  a newcomer (±5) beats CHAZ EASY 47%, a regular (±3) beats CLUB 60%, an expert (±2) beats PRO 57%
  (`chgame test` checks these bands). The AI's wind-up is ~1.9 s (think 18, aim 32 ticks, meters
  filling 5 and 6 a tick); A skips the settle after a throw and the turn banner.
- **Coaching:** until the human sinks a cup (or for 10 balls) the hints blink large; misses say
  SO CLOSE!/SHORT!/LONG!/WIDE!; the power fill turns gold over the cups on the aim line (EASY: a
  tick per cup); a power press in its first 5 ticks is ignored; an aim line that misses every cup
  snaps to the best cup at the start of a ball. Particles are the kit's pops (DESIGN.md section 7).
- **Defaults:** a fresh save starts on CHAZ, EASY (a newcomer's first match is winnable).
- **Saving** happens in `screens::idle()`, after `gfx_wait()`, as `save::store` requires:
  `savegame::store()` only marks it due. Settings and the view last used are stored on PLAY!, at
  the end of a match, on QUIT and on leaving the menu.
- **The title** (`titleRack / titleStart / titleUpdate / titleRender`) is the game's own flight,
  rules and renderer: the AI's plans at full skill, thrown by the real `cups::launch`/`tick`, run
  three ticks a frame up the table and slowed to one and a half at the rack; a fresh rack slides
  in when fewer than four cups stand. It uses the match state `g`, which `newMatch` resets, and
  never saves or sounds.
- **START pauses a ball in flight** too: the flight only runs in PLAY.

## Debug commands

`H` prints the state line `STATE scr phase turn cups0 cups1 balls fire humanAim rebuttal`. `J T|M|P0|P1|V`
jumps to the title, the menu, a 10-cup or 6-cup match, or toggles the view. `X aim power arc`
throws the human's ball with no wobble. `C [skill]` has the AI throw the human's ball.
`R n0 n1` keeps the first n cups of each rack. `T` and `K` are taken by the library's debug
protocol (`T` is the profiler under CHGAME_PROFILE, `K` injects keys).

Scripts: `look.txt` (every screen), `match.txt` (a whole match to the result), `moments.txt`
(a rattler, balls back, a splash), `title.txt` (the attract mode), `rebuttal.txt` (CLEARED!, LAST CHANCE!, the result), `perf.txt`,
`prof.txt` (profile slots), `gameplay.txt` (the GIF), `sizzle.txt` (prompts, SHORT!, FIRST CUP!, the pops).

Host measurements (print only, run by name): `tools/tests/build/test_cups.exe window|first|bounce|
bmap|seeding|find` (power windows per cup, AI v AI first-thrower odds, bounce bands, the game's
AI seeding, rattlers for scripts).

## Open items

- The rim-rattle slow motion usually lasts only a few ticks before the ball sinks. The rattle cam
  is held through the settle so the moment reads, but you rarely see a long, slow rattle.
- There is no hand or arm drawn in the thrower's cam. The ball appears as it rises into view.

## Kit proposals

- `fix::hypot` overflows (signed) when both arguments are near its 46340 limit, because
  x*x + y*y exceeds int32. Cups.cpp has a safe local `hyp()` (it scales below 32768 and sums as
  uint32). The kit's version should do the same.
- A 3D projectile with ring (rim) and flared-cylinder collisions (`Cups.cpp` `cupHit`, `tick`)
  could become `phys` helpers for cups, hoops and holes (skee-ball, basketball-style games).
- `scene::cup` (a projected frustum: base ellipse, trapezoid body with shading, a lip squashed per
  object by the true view slant) could become a `view::cylinder`. `view::disc` squashes by the
  camera pitch only.
- `fillConvex` takes 1/16 px. A comment in View.h near `poly` would have saved a bug.
