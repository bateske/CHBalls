# BLMarble (MARBLE RUSH): design

On 2026-10-11 the game was rebuilt as a reconstruction of the classic
isometric marble race (NOTES.md: sources, rules, numbers). The design pass
of 2026-10-10 (docs/design-method.md) reviewed the earlier version, a
rival race over hand-drawn courses; its findings no longer apply and live
in the repository's history.

## Classification

| | |
|---|---|
| Core verb | steer a rolling marble with momentum (push, brake, turbo) |
| Moment-to-moment intent | *Getting a heavy marble down a hostile course faster than the clock runs out, without losing it over an edge.* |
| Structure | six courses on one carried clock; a lost marble costs only time; score and hi-score |
| Skill vs chance | skill; the time star is the only luck (rare, +10 s) |
| Head vs hands | hands (braking before edges, countersteering, timing hazards), some head (lines, when to wait for the floor or a hammer) |
| Competition | solo against the clock and the hi-score |
| Play type | ilinx (speed, falls) + agon against the clock; arcade |
| Key moments | GO; a big drop survived; a smash and the broom; a near miss with a hammer or a coil; knocking INKY off; the goal with seconds left; TIME UP |

## Choices

- **Fidelity first.** The marble's arithmetic is the guide's, down to the
  sign kept at zero and turbo as a second move, because the feel (slow to
  start, heavy to stop, banks that redirect, climbs that need momentum) is
  the game. Course layouts follow the originals; hazards keep their
  distinct outcomes (a knock, a stop dead, dissolving, swallowing, a throw,
  a strike) rather than one kind of damage.
- **Solo.** The collection's rival race was dropped for this game (the
  original's one-player game is a race against the clock, and the flash
  paid for six full courses).
- **Half scale, whole width, or closer.** By default the screen shows a
  course's full width at half the original's scale and scrolls with the
  marble, so hazards are seen coming as in the original (the marble is
  about 7 px). SELECT gives a closer view at the original's own scale
  (about 14 px, the hazards drawn twice the size) for those who would
  rather see the marble than the road ahead.
- **Readable failure.** Each loss has its own sound, banner and duration;
  the broom sweeping up a smashed marble makes the time cost visible.

## Open questions for a human playtest

- Is the D-pad's SCREEN mapping the right default on this pad, or GRID?
- Is CLUB (the original's allocations) fair? Does EASY's +10 a course get
  a first-timer through?
- Are the 7 px marble and the hazards readable on the device's panel, and
  which view do players settle on?
- Do the launch edges placed by hand (SKY WIRES' chutes, LAST ROLL's first
  gap) feel like the original's?
- Frame times on the board (estimates: 17-30 ms average far, 16-26 ms close).
