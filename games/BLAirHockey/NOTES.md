# BLAirHockey notes

IDs: config prefix `BLAH`, save magic `"BLAH"`, debug id `BLAH`. Surface
`neon::ICE`, rivals' field `rivals::ARCADE`.

## Design decisions

- **No hotseat.** Air hockey is simultaneous and the handheld has one D-pad,
  so a second human cannot share it sensibly. The rival row of the menu
  has the six rivals plus **WATCH** (VEX v PIXEL, the AI on both sides).
- **Own physics** (`Hockey.cpp`), not the kit's Phys: the mallets are
  kinematic (they push and are never pushed back, except out of a pinch
  against a wall), and a hit reflects the puck's velocity *relative to the
  mallet*, so the mallet's speed carries into the puck. 8 sub-steps per
  tick; the puck is capped at 76 mm/tick, a lunge is 36 mm/tick.
- **Rink**: 1000 x 1700 mm of ice, puck r 50, mallet r 70, slot 340 mm.
  A goal counts when the puck's centre is a radius past the line. The slot
  has posts (circles at the mouth's ends) and side walls.
- **Lunge** (A or B): a 7-tick burst at 36 mm/tick, 34-tick cooldown (the
  pip by the score). It homes on the puck only when the puck is within
  `REACH` (320 mm centre to centre); further off it is a stab where the
  D-pad points (or up the rink) and still spends the cooldown, so mashing
  it costs you the lunge when the puck arrives. The rink shows an aqua ring
  of that reach round your mallet while the lunge is ready and the puck is
  in it. A hit from a lunging mallet over 36 mm/tick is a SMASH (hitstop,
  sparks, flash, counted on the result). A press during hitstop or a
  slow-motion skip tick is kept for the next physics tick.
- **EASY's assists** (`Game::assist`, set in `newMatch()` for a human on
  EASY): reach 400 mm (`REACH_EASY`), the rival's shots capped at 54
  mm/tick (`SHOT_EASY`), and while you drive, a pull toward an incoming
  shot's crossing (`MAGNET`). A fresh save starts BIRDIE on EASY. See
  DESIGN.md, Sizzle pass.
- **First-timer prompts**: `<` `>` by your mallet until you drive it, `A`
  while the reach ring shows until you first lunge (per power-on).
- **Possession clock**: the puck may stay in one half for `HOLD` (300)
  ticks; the last three seconds count 3, 2, 1 over the puck (with a tick),
  then TOO SLOW! and the other side serves (`tick()` returns `TIME0` /
  `TIME1`). Without it a player who never touches the puck stalls the match.
- **AI** (`hockey::think`): works in its own frame (its goal at y = 0).
  It sees the puck `delay = 2 + (255 - skill) / 12` ticks late (a ring of
  the last 16 positions in the Brain), as a player reacts; it looks every
  `2 + (255 - skill) / 26` ticks. Defends a line in front of the slot,
  predicting where an incoming puck crosses it (walls folded in) with a
  misread rolled once per shot (each touch or bank). The misread is of the
  *angle* (the puck's sideways speed is off by up to `err / 96`) plus a
  small offset growing with speed: a straight shot reads true, a slanted
  one or a bank lands off the guess. Attacks a puck in its half by lining
  up behind it on a line to a target: a bank (nerve), the side of the mouth
  the other mallet leaves open (chance = skill / 255), or the middle; then
  charges and lunges (power and skill). Its stick is capped by skill; the
  mallet itself is as fast as yours. Rivals' kit skills (80..245) are
  squeezed by `brainSkill()` (50 + 5/8 of it) so EASY stays beatable and
  PRO is beatable by a good player.
- **The title is the game**: two computer mallets (`titleStart`, skill 150,
  so a goal falls every seven seconds or so) on the real rink, seen from a
  camera that sways +-28 degrees behind one end. It stays on that side: the
  goal bridge is drawn before the table, which is right only from there. No
  sound, scores and settings untouched. `Scene::grid` is off there: the hall
  floor's neon grid barely shows round the rink and costs 5 ms with its fade.
- **Cameras**: the strategy view is `Cam::top` (0.0697 px/mm), the rink
  between two HUD columns. The rink cam orbits a point ahead of your
  mallet (pitch 4300, 960 mm, focal 108) and follows it smoothly; after a
  goal it swings to the slot that was scored in (`view::blend`) and back.
- **Saving is deferred to render()** (`saveSoon`): `save::store` builds the
  page in CHGfx's chunk scratch, which an async flush may still be using
  during `update()` (the simulator reports a BUG line otherwise).

## Debug commands

`H` state (`STATE scr phase you them x y`), `J T|M|P<rival 0-6>|V` (`J T` also brings the first-timer prompts back),
`C 1|0` the AI plays your mallet, `G 0|1` put the puck in a slot,
`R a b` set the score, `X x y vx vy` place the puck (velocities + 1000).
Driver ops: `idle` (to the result), `goal` (to the next goal).

Scripts: `look.txt` (every screen), `match.txt` (a whole match to the
result), `moments.txt` (goal cam, slow motion), `cam.txt` (rink cam
tuning), `perf.txt`, `title.txt` (the title at twelve
moments), `gameplay.txt` (the GIF), `clock.txt` (the possession
clock: 3, 2, 1, TOO SLOW!), `feel.txt` (the reach ring, a lunge, A cutting
a goal short in both views), `first.txt` (a fresh power-on: A, A, A, the
prompts, FIRST GOAL!, DOUBLE!, a conceded goal, both views).

A or B during a goal's celebration (after 30 ticks) cuts it short: the
serve comes at once in the strategy view; the rink cam swoops back first.

Host tests (`chgame test`): physics, the clock, AI matches finish, and
`ladder` (simple policies lose to CLUB; a modelled good player with 12
ticks' reaction wins most against EASY and CLUB and some against PRO).
`tools/tests/build/test_hockey.exe policy` prints the full table: each
simple policy and the two human models against every rival at every level
(see DESIGN.md).

## Kit proposals

- A kinematic body for Phys (a paddle/mallet/flipper that collides with
  balls, transfers its velocity and is not moved by them): `hitMallet()`.
- `predictX()`: where a ball crosses a line, side walls folded in (pong,
  foosball, any keeper AI).
- See DESIGN.md for the design pass's kit proposals (a reaction-delay
  helper for rivals, a skill squeeze per game).
- An `arc()`/circle polyline on the surface for markings (`Rink.cpp`).

## Open

- No higher-resolution rival portraits.
