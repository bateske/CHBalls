# BLSkee notes

IDs: config prefix `BLSK`, save magic "BLSK" (version 2: the real board), debug id "BLSK". Rival field
`rivals::ARCADE` (LIAM's home), surface `neon::LANE`.

## Design

- World in mm, x across the lane (+-320), y up from the foul line. Release
  at y 200, hump lip at 2400, ring board 2450..3250. The arcade layout: the
  40 cup and the 30, 20 rings round it (centre y 2800, radii 60/130/200),
  the top row at y 3120 with the 50 hole (x 0, r 60) between the 100 holes
  (x +-232, r 26), 10 everywhere else. The 40 is the safe ball (a miss is a
  30), the 50 and 100s the risky ones (a miss is a 10 or 20); see DESIGN.md
  for the measurements behind the sizes.
- The physics world is flat. The kit's phys rolls the ball (friction, side
  walls, english as `curl`); at the hump lip Skee.cpp turns 45% of the
  speed up the lane into `vz` (85% kept forward) and the kit's gravity flies
  it. The drawing tilts the board toward the player (`lane::hv(y)`: 0 on
  the lane, a ramp over the hump, +30% of y on the board), which keeps the
  flight a parabola and lets the rings face the 3D camera.
- Too slow at the lip (< 5600 Q8 mm/tick) turns the ball back; a returning
  ball accelerates down the slope (INCLINE) to the gutter: 0.
- The back net is dead: any flying ball it turns back keeps vy/64, so
  overshooting drops into the 10s (full power scores 10; tested).
- A touchdown within RIM (12 mm) of a lip rattles: the ball pops up
  (vz 1700..2300) and falls in (45%, 40% at a hole) or out, up to 3 times.
  The screens run the physics at one tick in three and drop the camera in
  close while it rattles.
- Landing points are exact: the take-off snaps to the lip, and the
  touchdown is backed up to the moment within the tick that z crossed 0 (the
  kit only notices at the end of the tick). Without both the power curve
  was a sawtooth.
- AI (`skee::plan`): the 40, or the 50 / a 100 as `dare = nerve * skill /
  255` says (100 under dare/3, 50 under dare*3/4), a 100 when behind late;
  release at half the target's x, aim straight at it; a 9-step binary
  search on power over `predict`; noise from skill (power +-miss/6, angle
  +-miss, release +-miss/4, and a +-45 fluff on (miss-70)/2 of 256 balls).
  The skill is `skee::levelSkill(rivals::skill(...), level)`: the cast's
  skill averaged with 100 / 215 / 250, so the levels stay a ladder for
  every rival. On the device the search is ~9 x 80 physics ticks in one
  logic tick, some 50 ms (the rival "lines up" meanwhile).
- Pacing: a ball rolling back runs 4 ticks a frame; A skips the settle after
  12 ticks; the rival thinks 16 ticks and lines up in 40.
- Feedback: a white tick on the power bar at this player's last release;
  "TOO SOFT" / "TOO LONG" over the ball; a banner on each side's last ball
  ("LAST BALL", or "NEED 40+" once the other side is done). Sizzle's floats
  hold 12 letters (Fx.h) so the rivals' barks are not cut.
- Tickets: score/20 + 5 per 100.
- Sizzle pass: particles are the kit's pops (`SIZZLE_NO_PARTICLES`); the
  alley cam labels the 100s and the 50 while aiming (the lined-up hole
  blinks); EASY marks the meter (`sweet()`: the AI's power search for the
  rings and the top row, one prediction a tick over the charge's first 18:
  all in two ticks, it held the meter up for ~100 ms); a tap under 20
  power is a cancel with "HOLD A"; hitstop 6/3/2 ticks on a 100/50/40.
  Fresh saves start on EASY (layout unchanged, no version bump).
- **The title** (`titleStart / titleBall / titleUpdate / titleRender`) is
  the game playing itself: `skee::plan` at full skill and nerve, the real
  physics, the play cameras (hung back and lowered, so the ball and the
  board sit between the lettering and PRESS A). It uses the game state `g`,
  which `newGame` resets; it never saves or sounds.
- **Pause** works from every state. Pausing a charge calls it off (A is let
  go in the menu, which would roll the ball on RESUME).
- 3D quads go through `view::poly`, which clips only the ones that need it.

## Debug commands

`H` state (`STATE scr phase turn ready thrown0 thrown1 score0 score1`),
`J T|M|P<rival 0-7, 6 two players, 7 solo>|V`, `A <x> <heading offset> <power> [english]`
(roll), `C [skill]` the AI rolls the human's ball. Scripts: look, over (a
whole solo game to the result), over2p, moments, rattle, title (the attract mode),
perf, prof (profile slots), gameplay (the GIF). Host probe:
`tools/tests/build/test_skee.exe policy` (after `chgame test`) prints the
fixed-shot table, the human model per hole, the rival ladder's win rates
and the AI table.

## Open

- No hi-res rival art.

## Kit proposals

- `view` circle on a non-flat floor: Lane.cpp's `floorDisc` (16 projected
  points on a height function, filled with `view::fill`, edge as lines).
  `view::disc` only squashes by the camera's pitch, wrong for tilted
  surfaces and off-centre discs.
- `phys`: record the exact touchdown (back the position up within the
  tick, as Skee.cpp does) and per-segment restitution (a dead net).
- `savegame::store()` from `update()` writes `gfx_chunkScratch()` while a
  flush may be using it (the simulator reports a BUG): BLSkee calls
  `gfx_wait()` first.
- Pitfall: a game helper named `disc(cam, ...)` loses to `view::disc` by
  argument-dependent lookup when the arguments are ints. Worth a comment
  in View.h.
