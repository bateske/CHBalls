# BLPong notes

IDs: config prefix `BLPG`, save magic "BLPG", debug id / driver IDENT "BLPG".
Rival field `rivals::ARCADE`, surface `neon::ARENA`.

## Design decisions

- The court is vertical (you at the bottom, y = 0) so the strategy view and
  the arena cam behind your paddle share one orientation: LEFT is left in
  both.
- Physics is game-local (`Pong.cpp`), not the kit's Phys: pong needs paddles
  that move and give angle/curve, not ball-ball collisions. 4 sub-steps per
  tick keep a 62 mm/tick smash from tunnelling through a 50 mm paddle
  (host test `return`).
- REMIX height: every ball has its own gravity, G x (vy / 31 mm/tick)^2, so a
  return traces the same arc at any rally speed. It is launched from the
  height it was hit at, comes down just in front of the far paddle's home
  line (low there: safe), and is high over that paddle's step box (DESIGN.md
  #5). A ball whose bottom is >= 110 mm (`SMASH_Z`) when it meets a paddle is
  smashed (x1.4 speed, skims, hitstop, shake, flash). In practice that means
  stepping in, and the ball's ring turns gold while it is smashable over a
  step box. Edge hits fly up to 39% faster (`ANGLE_BOOST`). Serve 26 mm/tick,
  +5.5% (CLASSIC) / +7% (REMIX) a return, rally top 58, nothing above 62.
- The rival AI predicts the crossing with `pong::predict` (same integrator,
  so it is exact to ~11 mm). It adds an error of ((255 - skill) + 30) x
  (r^2 + r)/2, where r is the rally speed over the serve's speed. It re-reads
  the play every 2 + (255 - skill) / 12 ticks, and low skill loses some ticks
  of input. Style: `nerve` (and skill) lean the contact off-centre to send the
  ball away from you, and nerve > 150 swings for curve, starting 70 mm back.
  `power` > 140 steps in to smash: it picks the shallowest depth where the
  ball will be high that it can reach in time. Ladder numbers are in
  DESIGN.md.
- Slow motion: at match point, when a ball is about to slip past the
  defending paddle (predicted miss), the physics runs at a third and FX_A
  strobes.
- 2 players share the handheld: P1 on the D-pad, P2 on B/A; serves are
  automatic (A is P2's) and stepping in is off for fairness.
- EASY (against a rival): `Game::easy` brings back the old slower rally
  (serve 21, top 50), and `Ai::gentle` feeds the ball toward you with no
  curve, no smash and skill -50 (`GENTLE_CUT`), so a first-timer can win
  (DESIGN.md #9). CLUB and PRO are untouched.
- An A press while the ball settles on your paddle (the first 20 ticks of a
  serve) is kept for the serve; the rival serves after 25-55 ticks.
- Hitstop, flash and the SMASH sound are for smashes only; a fast late-rally
  return gets a small shake.
- Sizzle pass (DESIGN.md): particles are the kit's pops; rainbow for your
  point, a smash, rally 10+ and the win. A fresh save is REMIX v NANA on
  EASY; you serve the first point; the versus card skips with A at once.
  EASY: your paddle reaches 30 mm past its ends (`EASY_REACH`). Coaching
  for this power-on: `< >` until you move, "UP!" while a ball is smashable
  until your first smash, NICE! on your first return, SO CLOSE! on a near
  miss.

- **The title is the game**: REMIX between two AIs (`titleStart`,
  `titleUpdate`) in the game's own `g`, from a low camera that sways +-15
  degrees behind side 0 (it must stay between the rails, whose outer sides
  are not drawn). No sound, no power-ups, the score put back to 0-0 at every
  serve. `Style::grid` is off there (the hall floor's grid and its fade).
- **The deck hides the cabinet's flanks and base** from every 3D camera (above
  the deck, before its front), so `floorAndLines()` draws only its front and
  the lip; SURF fills only what the panels and step boxes leave open.
- **Saving waits for the flush** (`gfx_wait()` in `savegame::store()`): the
  flash write builds its page in the scratch an async flush may be sending.

## Debug commands

`H` state (`STATE scr gstate server s0 s1 hits balls`), `J T|M|P<mode><rival>|V`,
`C [skill]` the AI plays your paddle (`C 0` hands it back), `Z a b` set the
score, `U k` put power-up k (1 multi, 2 wide, 3 fire) mid-court, `Y t cy
pitch dist focal` tune the arena cam. Driver ops: `untilpoint`, `untilover`.
`title.txt` snaps the title at twelve moments.

## Kit proposals

- `Court.cpp shadow()`: a ball's shadow plus a ring and dotted drop line to
  the ball (height cue for any hopping ball, both views; in TOP the shadow
  slides away from the light and the ball grows with height). Could become
  `view::ballShadow`/an option of `view::ball`.
- `Court.cpp hall()`: copied from Pool's Table.cpp with a scrolling grid;
  a shared `view::hall(cam, frame, floorZ)` would serve every 3D game.
- `pong::predict`-style "where does this ball cross line y" with walls is
  generic for paddle games (air hockey, foosball).

## Open items

- No hand playtest on the device: difficulty tuned from AI-vs-AI and policy
  matches (DESIGN.md has the ladder and the playtest questions).
- Higher-resolution rival art not done.
