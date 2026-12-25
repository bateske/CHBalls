# BLPool notes

Working notes for whoever changes Pool next. The design review and its
evidence are in [DESIGN.md](DESIGN.md).

## Debug commands (simulator and debug builds)

| | |
|---|---|
| `H` | state line: `STATE screen phase turn rolling down frames shots` (frames since the last `J`, shots this frame) |
| `J T` / `J M` / `J P<0-2>` / `J V` | title, menu, a fresh frame (8-ball, 9-ball, practice; seed 12345), toggle the view |
| `J L` | the end of a frame lost on the 8 (for the result screen's look) |
| `J W` | the end of a frame the player won (the fountain's look) |
| `A <angle> <power>` | aim (65536 per turn) and shoot at power 0..255 |
| `C [skill]` | the computer plays the human's shot (ball in hand placed too), default skill 230 |

Driver ops (`tools/chsim/chdrive.py`): `idle [W]` runs until the human's
turn (or the end of the frame); `state [LABEL]` prints the `H` line, for
timing a frame (`frames`) and counting shots.

Scripts: `look.txt` (every screen), `match.txt` (a whole frame), `easy.txt`
(EASY's lined-up cue), `hurry.txt` (A held through the rival's turn),
`sizzle.txt` (the pops), `cast.txt` (rivals on the menu and versus card),
`perf.txt`, `prof.txt` (the render's profile slots), `gameplay.txt` (the GIF).

## Decisions that are easy to undo by accident

- **The rival plans on AI_THINK's first tick** (`phaseT == 1`), so holding A
  hurries it only after that tick: before, it shot with its last plan.
- **START pauses everywhere, a charge and a running shot too.** A charge is
  put down (back to AIM, or it would fire on the way back); `newFrame()` and
  QUIT clear what a running shot leaves (hitstop, `punch`, `slowPocket`, the
  neon's STROBE).
- **A pocket off the side of the screen is not drawn** (`pockets()` in
  Table.cpp): beside the camera its discs project to hundreds of rows and
  were the cue cam's dearest item.
- **The title** (`titleRack`, `titleUpdate`) is a practice rack in the game's
  own `g`: PLAY! starts from `newFrame()`, which sets everything afresh.
- **The cloth is the game's, not the kit's.** `PARAMS.rollDecel` is 0 and
  `Pool.cpp`'s `cloth()` slows every rolling ball by `ROLL_DECEL` (24),
  rounding to nearest. The kit's own slowing truncates each component
  toward zero and bends a slow ball's path by up to 3 degrees.
- **Hard cushion hits soak** (`HARD_CUSHION`, `CUSHION_SOAK`): above 4000
  Q8 mm/tick into a rail a ball keeps less, so a smashed ball dies in a few
  rails. The break is exempt, and is struck a quarter harder than the
  cue's maximum.
- **The AI aims with `pool::aimAt`**, not `fix::atan2` (off by up to a
  degree), and paces every shot (`paceFor`): the object ball reaches the
  pocket with 150 + 3 x the rival's power mm of roll to spare.
- **Position play and safeties** (skill above 170): the three best pots are
  tried with stun, follow and draw, and the cue ball's resting place
  (`afterHit`: tangent line, mirrored off the rails) is scored by the next
  pot from there. With nothing on, the soft hit that leaves the other
  player the least; a hidden ball is kicked off one rail.
- **Power is on a square** (`speedOf`, `powerFor` in Screens.cpp) and
  charges 4 per tick; a tap of LEFT/RIGHT is one 8-unit step.
- **9-ball has no slop on the 9** (`R_SPOT`): it wins as the last ball or
  off the lowest ball; any other 9 is spotted and the turn passes.
- **Bank shot** means a potted ball hit a rail (CUSHIONS[1, 4, 7, ...]) after
  the first contact, not a jaw.
- **EASY lines the cue up** (`aimAtNearest` in Screens.cpp): on EASY the
  player's turn starts on `pool::plan(g, 255, seed, 128, false)`'s pot and
  the power bar marks its power (`easyAim`, `easyPower`) until the aim
  moves. Host test `easy` measures it. A fresh save starts on EASY.
- **Prompts stop once learnt** (`learnt`, per power-on): <> AIM until the
  first LEFT/RIGHT, the shoot prompt until the first shot (a tap too short
  to shoot brings it back), FIRST POT! once (not off the break).
- **Pops** (`pop::`, the kit's): rainbow for the player's pots, the break
  and the win; one colour for the rest. `punch` marks the shot's first fast
  contact: a hard break (1: hitstop 4, flash), a soft break (4), a hard shot
  (3: hitstop 2); after the break's hit (2) the rack's contacts show no
  sparks. `run` is the streak (banner and the POT pitch climb with it).

