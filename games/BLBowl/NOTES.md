# BLBowl notes

IDs: config prefix `BLBW`, save magic "BLBW", debug id "BLBW". Rival field
`rivals::LANES`, surface `neon::LANE`.

## Design

- World: mm, x across (0 = middle board), y from the foul line, head pin at
  18,288 mm. Lane 1066 mm, gutters 235 mm, kickbacks at |x| = 800 by the
  deck, pit past L + 1000.
- The ball and pins are all `phys::Ball`s in one `phys::World` (ball mass
  64, pin 14, radius 108 / 60 mm): the kit does ball-pin and pin-pin
  collisions. Bowl.cpp adds the pins' life: STAND, WOBBLE (visual tilt,
  decays; a hard enough wobble tips over), TOPPLE (tilts under gravity,
  its middle moves out as it leans, sweeps standing neighbours down along
  its length), flight (hard hits give vz; tumbles, lands flat), DOWN (slides
  with deck friction, spins, sweeps pins it slides into), GONE (pit). Pins
  off the lane before the deck lie in the gutter (GHOST).
- Hook: the kit's `curl`, set every tick from the oil pattern: a tenth of it
  on the front 12 m, ramping to all of it over the next 3 m.
- `bowl::predict` integrates the ball exactly as the kit does without the
  pins (test: within 1 mm); the path shown in both views comes from it
  (EASY: to the pins, CLUB: to the break point, PRO: to the arrows) and
  updates live while the power meter swings.
- The release (design pass, DESIGN.md): after the power press a marker runs
  back along the bar (6 units a tick) to a gold mark; the press's offset in
  ticks turns the line, early right and late left, by `bowl::pull` (4 / 6 / 8
  angle units a tick at EASY / CLUB / PRO); 6 ticks late it rolls by itself.
  On EASY the error saturates at 3 ticks (a mashed press is not ruined).
  Floats PERFECT / GOOD / EARLY / LATE. It exists because a straight ball
  ignores power: a repeated line struck 23/25 and beat every hook.
- The power meter starts at 120 rising, so a mashed press still rolls a
  real ball; a fresh save starts on EASY (sizzle pass, DESIGN.md).
- Speed 20000 + power * 18000 / 255 (Q8 mm/tick): the softest ball reaches
  the pins (it used to stop at 14 m).
- A fresh rack restores the bowler's last first-ball line (stance, aim,
  hook); spares start from it. Aim and stance: a tap is one fine step (3
  angle units, 9 mm), a hold waits 11 ticks then speeds up.
- The rival's turn: think 12, walk 44, power 6 a tick (98 ticks to the
  release); A bowls it at once, A held runs its roll 3x to the impact; a
  gutter ball runs 3x; A skips any result after 25 ticks.
- AI: solve the angle by bisection on `predict` for the target (strike: the
  1-3 pocket with the rival's hook and pace from `power`; spare: the front
  pin leaning toward the rest, crossing the lane), then noise from
  `rivals::skill`. Host rates (60 games): skill 245 ~63% strikes, 205 ~28%,
  130 ~13%.
- The strategy view is the whole lane in a strip at true scale across;
  along it the front 17 m is squeezed so the deck shows at the same scale
  as the width (a break mark on the gutters). It cannot be one
  `view::Cam::top` at a legible scale, so it has its own mapping
  (`lane::topXY`); the ball's matrix still comes from a top camera.
- Floor quads are trimmed to start 300 mm in front of the eye before
  `view::poly`: corners just past the kit's near plane project thousands of
  pixels out and the ±32000 clamp bends the polygon.
- The save is written at render time (`saveDue`): `save::store` uses the
  flush's chunk scratch, which the simulator catches when written during a
  flush.

## Debug commands

`H` state (scr phase bowler ai frame ball standing total0 total1; phase 8 is
the release press), `J T|M|P0|P1|V`, `C [skill]` the AI bowls the human's
ball, `A x angle power hook` roll (exact, no release press), `R mask` stand
only these pins. Driver: `idle`, `game` (plays to the end, prints the
frames), `trace N` (the state line at each change, with the frame: phase
timings). Scripts: `acc.txt` (the release in both views), `timing.txt`
(a human frame and the rival's, traced). Host analysis modes: the test's
header.

## Kit proposals

- Separate ball-pin and pin-pin restitution in `phys::Params`; a Hud swing
  bar (power, mark, returning marker) for golf and skee-ball (DESIGN.md).
- Pin physics (Bowl.cpp: topple/wobble/sweep/flight on top of phys::Ball)
  could become a kit "Pins" module (skittles, duckpins, beer pong cups).
- `lane::lookAt` (a camera from eye and target) belongs in View.
- View::poly could pre-clip at a larger near distance (or clip in camera
  space before the ±32000 clamp) so long floor quads need no trimming.
- `predict` (a ball's path with no collisions, exact) is a kit-worthy
  phys::predict for every game's aim line.
- A non-uniform top mapping (`topXY`) for long fields (skee-ball, shuffleboard).

## Arcade sports pass

The procedural bowler in Screens.cpp uses the existing team colours for
wind-up, follow-through and hopping celebrations. A result cut-in shows
pins knocked and the rival's happy/cross portrait. The pin simulation,
release timing, scoring, saves and hotseat modes remain compatible.

## Release pass (2026-12)

- The title is the game's own lane: `titleUpdate` rolls a fixed strike
  (`release(180, 16284, 210, 2)`), stops the camera short of the deck, lowers
  a fresh rack (the pins' z) and flies back for the next. It uses `g` and
  `cam`, which `newGame` resets. `tools/scripts/title.txt` snaps the loop.
- `lane::strip` draws the gutters, caps, lane and boards (straight edges that
  run off the bottom of the screen) without `view::poly`'s clipping: 4 to 5 ms
  off every lane-cam frame. The deck and the pit are still quads, drawn after
  the boards to cover their ends. Pins are clipped at the marquee's edge.
- START pauses a rolling ball too. The scoresheet opened from the pause
  waits for a button and goes back there; `phaseT` stays the ball's.
- `shown` is the ball the HUD counts, so a result keeps its own frame number.
- Flash: 50,336 B of 50,432 (rev1); static RAM 16,756 B. `playUpdate` is
  `noinline`: folded into `main()` it costs rev1 200 B.

## Remaining items

- Flash is nearly full: no room for a bigger rival portrait.
- The pin cam's slow motion triggers on: a hard wobble, or a mover heading
  at one of the last two standing pins (the ball from half a second out on
  a split spare).
