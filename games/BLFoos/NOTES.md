# BLFoos notes

Config prefix `BLFB`, save magic "BLFB", debug id "BLFB". Rival field
`rivals::GYM` (CHAZ's home game).

## Design decisions

- **The men are phys::Balls.** Each tick the men whose feet are down
  (|spin| < 35 degrees) near the ball are loaded into ten spare slots of the
  kit's World as circles of mass 255, placed where their feet were at the
  start of the tick with the tick's foot motion as velocity. The kit's
  sub-stepped ball-ball collision then does the kick: a moving foot hits
  with its own speed, a still man blocks, the contact point sets the angle.
  Raised feet are left out, so a wound-up rod lets the ball under.
- **Flat feet.** After a contact with a swinging foot the ball's direction
  is blended 160/256 toward the foot's own velocity (forward plus the rod's
  slide), so a still kick goes nearly straight (+-21 degrees across the
  whole foot instead of +-59) and sliding while kicking angles it (~20
  degrees). Blocks and deflections stay pure physics. See DESIGN.md.
- **The kick.** WIND (button held: the rod turns back, up to 82 degrees),
  SWING (released: spin speed 1700 + wind * 2700 / 15000 per tick), RETURN.
  A tap kicks at ~17 mm/tick, a full wind-up ~45 mm/tick (the cap is 50).
  The rod spins either way: a ball just behind a midfield or attack rod
  gets a back heel, a soft one (spin speed 1100 whatever the wind-up: a pass
  back, never a shot at your own goal). Without it a ball between two rods
  that face away from each other was unreachable and dead balls ate a third
  of every match. The goalie and the defence roll instead (K_ROLL): the rod
  turns forward over the top at 2600 per tick and the feet come down behind
  the ball moving forward, clearing it. The follow-through comes back
  through the strike zone at 300 per tick (1100 above it), so it never
  swats a ball backward.
- **The lift.** A rod whose own side touched the ball last, with the ball
  moving forward faster than 1500 (Q8 mm/tick) between 60 mm past it and
  400 mm behind it, raises its feet forward (4000 per tick, up to 66
  degrees) unless its kick button is held: your own shot goes under your
  men instead of off them. Without it own blocks and own goals were a third
  to a half of all goals.
- **One hand, four rods.** The player holds one rod (auto-picked, B / LEFT
  / RIGHT override for 2.5 s, never switched mid-kick or mid-roll); the
  others follow the ball at 45 % speed (the assist), so a goalie still
  blocks. An assist rod with the ball just behind it (under 60 mm) steps
  aside instead of sliding a man into it. A kick tapped during hitstop or
  slow motion is latched until the next physics tick.
- **Edges slope**: a slow ball within 24 mm of a wall drifts off it, and a
  ball still for 4 s (2 s between the midfields) is a dead ball, served
  again toward the side whose rod was not nearest it.
- **AI** (`foos::ai`): re-thinks every 21 - skill/15 ticks (PRO 5, CLUB
  8, EASY 11-16), predicts where the ball crosses each rod (blended by
  skill), lines a foot up behind the ball toward the goal (above skill 150:
  the corner away from the keeper), winds up on slow balls (power * skill),
  dozes through chances at low skill; its goalie and defence roll a ball
  behind them out, its midfield and attack back-heel only a slow ball.
  While a foot swings, the rival slides the rod away from the first
  opponent man in the way (or to its aim side): with flat feet that is how
  it aims. **EASY is the gentle rival** (`Ai::gentle`, any rival): skill
  90, re-thinks every 18 ticks, rods at 20 %, soft kicks (RodCmd::soft:
  spin 1200), never dozes, and won't kick a ball pinned against your man
  within 90 mm (it slides it off the line).
  Host tests: PRO beats EASY 30-8 over six matches; a reflex bot playing
  through the human controls wins 24/24, 12/24, 8/24 against skill 150 /
  205 / 245, and a slow (8-tick lag) bot about half against EASY; standing
  still, mashing A and holding A lose every match to CLUB and PRO and most
  to EASY (see DESIGN.md for the tables).
- **Slow motion** (`foos::threat`): only a hard shot (>= 3000) heading into
  the mouth from within 400 mm that no man of a rod in front of the goal
  can reach in time at full speed. About 10 a match, 4 of them goals (it
  was 41 a match, 2 goals, before). The verdict banner (SAVE! / POST! / SO
  CLOSE!) and the rival's face wait 24 ticks, so a ball off the post that
  goes in gets GOAL! alone.
- **Result stats**: shots on goal from the midfield and attack, and the
  goalie's saves (they counted every touch toward a goal: 50 shots and 82
  saves a match). MATCH POINT is bannered at the serve when a side is one
  goal from winning.
- **Broadcast view**: perspective from the long side (yaw 90 degrees,
  pitch ~42 degrees), following the ball. Men are five projected points up
  their axis, filled as 2D bands (cheaper than view::poly per part).
  The hall draws only what shows above the table's far edge while the table
  spans the screen, and a panel wholly past one edge is not filled at all.
- **The title** (`titleStart / titleUpdate / titleRender`) is the game
  playing itself: `foos::ai` on both sides, one much the better so goals
  come, real `foos::tick`, and a lower, closer camera that sways and follows
  the ball. It uses the match state `g`, which `newMatch` resets; it never
  saves or sounds.
- **An A held from a menu** (RESUME, VIEW, the versus card) does not wind
  the rod: `aStale` drops it until the button is let go.
- **Saving happens in render()** (after gfx_wait): save::store borrows
  CHGfx's chunk scratch, which the flush in flight is using during
  update(). The simulator reports it ("gfx_chunkScratch() was written while
  a flush was using it").

## Numbers

Image 47,672 B on rev0, 47,816 B on rev1 (of 50,432).
Estimated device render on a quiet PC (`tools/scripts/perf.txt`): the title
~27-30 ms, the broadcast view ~12-24 ms (in close on a goal the most), the
strategy view ~4-8 ms. In the broadcast view the men cost ~8-10 ms, the
table ~4-7, the hall ~3-5 (`tools/scripts/prof.txt`). The estimates swing
with whatever else the PC is doing: take the best of several runs.

## Debug commands

`H` state line (screen phase score0 score1 live x y active view slow), `J
T|M|P<rival 0-6>|V` jump to title / menu / a match (6 = two players) /
toggle the view, `C [skill]` the AI plays your side too, `W n` first to n,
`B x y vx vy` place the ball (velocities Q8, offset by 20000), `R q y` put
your rod q (0 goalie .. 3 attack) with its middle at y mm. Scripts:
`look`, `gameplay` (the GIF), `kick`, `roll` (the roll and the lift),
`feel` (slow motion, match point, the result), `match`, `twoplayer`,
`sizzle` (the pops, the first-time prompts), `title` (the attract mode),
`perf`, `prof`.

## Open items

- No high-resolution rival art.
- The near men can hide the ball in the broadcast view when it hugs the
  near wall.

## Kit proposals

- `phys`: kinematic bodies. A flag (say KINEMATIC) for a ball that moves by
  its velocity, pushes others as infinite mass and is never moved, slowed
  or stopped by the sim, would replace the mass-255 trick and the per-tick
  reloading (paddles, flippers, men, bats).
- `view`: a "billboard band" helper (a 2D quad between two projected points
  with widths in mm), as in Field.cpp's limb(); BLPool's cue does the same.
- `phys`: `headingV` (where a ball crosses a line, folded off parallel
  walls) is generic for goal games (Foos.cpp).
