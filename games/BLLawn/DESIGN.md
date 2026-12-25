# BLLawn: design pass

The review of the lawn games by the method in
[../../docs/design-method.md](../../docs/design-method.md). Evidence comes
from the simulator (`chgame run`), the host tests (`chgame test`) and a
scratch harness that plays the real rules (`Lawn.cpp`) with simple
policies against the rivals, 20 seeded matches per cell.

The human proxies used for balance:

| proxy | what it does | aim / power noise |
|---|---|---|
| max power | straight down the field (croquet: at the hoop), power 255 | small |
| first-timer | draws straight at the target (jack, ten, button, hoop approach) with the right power | +-150 / +-20 |
| attentive | the AI's own search, no error, then human noise | +-50 / +-9 |
| skilled | as attentive | +-25 / +-5 |

Rivals at lawn games: NANA is at home (EASY 150, CLUB 205, PRO 245); BLAZE
and BIRDIE are near (110 / 165 / 215); VEX, PIXEL and BRICK are far
(80 / 130 / 185).

## 1. Classification

| | |
|---|---|
| Core verb | aim, then time a release so the ball stops where you want (bocce, shuffle, curling); aim and judge a stroke (croquet) |
| Moment-to-moment intent | The quiet pressure of the draw: you line up, let go at the right moment and lean in as the ball creeps toward the jack, the button or the ten, then the rival answers. |
| Structure | turn-based. Bocce: ends to 7 (~45-60 shots). Shuffle: ends of 8 discs, first to 30 or the lead after 8 ends (~40-60 shots). Curling: 4 ends of 8 stones (32 shots). Croquet: a race through 5 hoops and the peg (~12-17 shots). |
| Skill vs chance | all skill: no randomness in the physics; the only chance is the rival's error |
| Head vs hands | about 40 / 60: which shot (draw, hit, guard, loft, curl, the roquet) and the release timing |
| Competition | symmetric, rival as opponent; turn order and the hammer (last throw) matter |
| Play type | agon; table-sport / lawn sport |
| Key moments | the draw that stops on the jack / button / ten (KISS, BUTTON, TEN); the knock-out of the rival's best ball; the last throw of an end and its count; croquet's hoop runs and the peg-out; the match point |

## 2. Lens and stage findings

Structure, then difficulty, then presentation, then cleanup. Answers are
as found **before** the pass; the revision log has what changed.

| Lens / check | Answer | Evidence |
|---|---|---|
| Simple play loses (max power) | **no** in shuffle | max power every shot beat the PRO 20 of 20: the max-power disc hits the rival's ten square on and stops just short of the triangle as a guard; the AI never moved along the line (yoff always 0), its aim offsets (+-120) could not get round, and it only hit discs inside the triangle |
| Simple play loses (max power), croquet | partly | 50% against far EASY, 0-20% at CLUB+: a full-power ball bounced round the soft boundary and ran hoops by luck |
| Simple play loses (straight draw) | yes | the first-timer proxy loses to every CLUB and PRO rival |
| Match has a shape / ends | **no** in shuffle | once 10 OFF could push a score down (and later even without it), two good players knock everything off: PRO v PRO averaged 168 shots, some never finished (600-shot guard); CLUB v CLUB 72 shots, up to 144 |
| Rivals form a ladder | **no** at the bottom | linear error: the first-timer beat far EASY in bocce 25%, curling 40%, croquet 0%; and the default rival on a fresh save is NANA at CLUB (her home game, the second hardest cell) |
| Goals readable | yes | HUD: score, TO 7 / END n / STROKES, balls left; hoops numbered and the next one blinks |
| Shot outcome readable (where will it stop?) | **no** in the default view | the reach ring was drawn only in the strategy view; the isometric view (the default) gave no power feedback but the bar |
| Curl readable | **no** | the aim line and ring are straight; a curl of +-2 moves the stone ~375 mm sideways, learnt only by trial |
| Every failure readable | partly | SHORT, JACK RESET, KNOCKED OUT have banners; a disc or stone of your own off the end or side only had a burst and a sound |
| Feedback honest | **no** in shuffle | the end banner said "YOU +0" after an 8 - 8 end (it showed the difference, but both sides add their own points) |
| Feedback honest (croquet barks) | **no** | after the human's croquet miss the turn had passed to the rival, so the rival barked "MY HIP!" about the human's shot |
| Feedback colour | partly | "KNOCKED OUT!" was red even when the human knocked the rival out |
| No dead time | **no** | per rival shot ~ think 15-100 ticks + aim 45 + charge ~40 + roll 117-255 (shuffle and curling average 250) + settle 30: 6-8 s, nothing to skip; slow motion near the target triples the last ~60 physics ticks on about half the draws |
| Input is immediate | mostly | a sweep press during the 4-tick hitstop was lost (the hitstop returned before the sweep check) |
| Score screen skippable | partly | A skipped the end's count only when the human threw last |
| Modes (view toggle) | **no** | the two views gave different information (ring only in one) |
| Fun / Toy | yes | rolling spheres, lobs, curl and sweeping are pokeable on their own |
| Biggest moment biggest | yes | match win: rainbow banner, fountain, strobe, LED party; hoop: confetti; peg-out and KISS / BUTTON: rainbow |
| Meaningful choices | yes | draw vs hit vs guard; loft; curl side; croquet hoop vs roquet |
| Spectation | yes, but long | the aim wanders while the rival thinks, the portrait and "IS LINING UP" say who; see dead time |
| Accessibility | yes | the bottom line names the controls (A THROW, UD MOVE, B+UD CURL / LOFT, SEL VIEW) |

## 3. Revision log

Each change: observation, cause, options, change, before / after.

1. **Shuffle AI goes round a guard.** Observation: max power beat the PRO
   20/20. Cause: no delivery offsets, aim offsets too small, hits only on
   discs in the triangle. Options: (a) more aim offsets (more search
   time), (b) delivery offsets instead of aim offsets for the sliding games
   (same cost), (c) let the AI hit a guard. Change: (b) for shuffle and
   curling (centre and either side, aimed exactly) and (c) (the hit target
   is the rival's best-scoring disc, else the one nearest the middle), and
   the eights target moved to (3000, 200 / 500), reachable round a centre
   guard. After: max power wins 0/20 against the PRO (host test
   `testSpoiler`: PRO beats max power 3 of 3). With the final error curve
   (4): 0/20 against NANA CLUB and every PRO, 5/20 against far CLUB, 2/20
   against NANA EASY, 8/20 against far EASY.
2. **Shuffle scoring: tried negative scores, reverted to the floor at 0.**
   With the floor the PRO saw a 10 OFF on a scoreless rival as worth a full
   ten, pushed the guard into it every end and never scored itself (stall,
   0 - 0 forever). Tried: removing the floor (the real rule). Result: both
   sides drifted negative (-50 / -20) and the match never reached 30.
   Reverted to the floor, and changed the AI instead: a 10 OFF counts in
   `evaluate` only down to the rival's 0, and its own points weigh 1.3x
   (they win the match). After: max power v PRO finishes in 16 shots.
3. **Shuffle end limit.** Observation: CLUB v CLUB 72 shots (max 144), PRO
   v PRO 168 (some never ended): good players cancel. Options: a higher
   or lower target (does not stop cancelling), cancellation scoring (not
   the game), an end limit (table shuffleboard plays a set number of
   frames). Change: first to 30 or the lead after 8 ends (a tie plays on);
   the HUD reads "TO 30  END 3/8". After: CLUB v CLUB 54 (max 64), PRO v
   PRO 66 (max 80), EASY v EASY 50.
4. **Rival error grows with the square of (256 - skill).** Observation: the
   first-timer won 25% (bocce), 40% (curling) against the weakest rivals
   and 10% against NANA EASY. Options: steeper error curve; dumber shot
   choice at EASY (fewer candidates); both. Change: `miss = (256 -
   skill)^2 / 53` (equal to the old linear value at CLUB home, 3.3x at
   skill 80, 0.2x at 245). After (first-timer v far EASY / far CLUB / NANA
   EASY): bocce 75 / 50 / 10%, shuffle 100 / 90 / 35%, curling 100 / 90 /
   30%, croquet 25 / 5 / 0%. Skilled v NANA PRO: bocce 40%, shuffle 35%,
   curling 70%, croquet 45%; skilled v far PRO 85-100% (40% croquet).
   The shot choice was left alone.
5. **First run starts at EASY** (NANA, the lawn champion, was at CLUB).
   Save layout unchanged; old saves keep their level.
6. **Croquet: the boundary ends the turn** (as in association croquet).
   Observation: full power bounced round the lawn and ran hoops by luck.
   Change: the striker's ball touching a boundary segment sets `S_OUT`;
   `judge` passes the turn (after scoring a hoop it ran); `evaluate` -2500;
   banner "OUT!". After: max power v CLUB+ 0/20 everywhere (was 1-4/20);
   far EASY still 50% (EASY sprays; accepted). Host test
   `testCroquetOut`.
7. **The charge ring in both views, with the curl.** Observation: the
   default isometric view showed no landing point; curl was guesswork.
   Change: the ring is drawn in both views (one condition removed); for
   curling `reach` also sums the sideways drift (with friction scaling it,
   as `phys::step` does). First try without the friction term predicted
   841 mm against a real 375 (reverted); with it 426 v 375 (host test
   checks within 60 mm). The AI-charge ring still shows only at EASY.
8. **Hold B to fast-forward** the balls running, the settle and the
   rival's turn (physics 4 ticks a frame, no slow motion; waits run 3x),
   with "HOLD B: FAST" on the bottom bar. Rejected: shortening the AI
   aim/settle times (would cut the tension for everyone) and skipping the
   roll entirely (the roll is the payoff). B was unused in these phases.
   After: a 250-tick shuffle slide takes ~63 ticks held.
9. **Honest feedback.** Shuffle's end banner shows both sides' points
   ("18 : 8", left = P1 as in the HUD) instead of the difference; "OUT!"
   for one's own disc / stone / ball leaving play; "KNOCKED OUT!" gold
   when the human (or either side in 2P) does it, red when the rival does;
   the rival's bark keys off who threw, not whose turn is next (croquet).
10. **Small input fixes.** A sweep press during hitstop counts (the
    hitstop check moved after the sweep); A skips the end's count whoever
    threw last (it only worked after the human's throw).

Flash: 49,636 B before, 50,244 B after (limit 50,432; 188 B left). RAM
16,852 -> 16,860 B.

## 4. Unresolved

- **Croquet is a race of breaks.** A good turn runs three hoops in a row
  (each hoop earns a stroke), matches are 12-17 shots and the rival
  ladder there is flatter (attentive player 35-55% against every NANA
  level and far PRO). Changing it (no extra stroke for a hoop, more balls)
  would change the game; left as is.
- **Croquet is the hardest game for a first-timer** (0-25% even against
  far EASY in the proxy): hoops need an approach and a run. The proxy is
  crude here; needs a human.
- **Max power still wins against far EASY**: croquet 50%, bocce and
  shuffle 40%, curling 10%. EASY sprays its shots; accepted, since it
  loses to every CLUB+ rival and to a straight drawer.
- **Shuffle at PRO is still a knock-out battle**, ~8 ends.
- **The rival's style** is only their power lean (NANA never short, the
  big arms long); `nerve` is unused. Making the hit / draw choice follow
  nerve would show style, but costs flash this game does not have.
- **Device timing** is unmeasured: the AI search budget and fast-forward
  (4 physics ticks a frame) are estimates (~0.45 ms a tick).

## 5. Open questions for a human playtest

- Is the reach ring too much help (does it turn the draw into a pure
  timing test)? It is on for everyone in both views now.
- Is NANA EASY right for a first match (proxy 10-35% for a first-timer;
  far EASY rivals 75-100%)? Should the first-run rival be a far one?
- Does "HOLD B: FAST" get found, and is the B-held slide still exciting?
- Does the curl ring read as the curled stop (it sits off the aim line)?
- Croquet: is "OUT!" understood as the end of the turn?

## 6. Kit proposals

- `rivals`: the skill-to-error curve is per game today; a shared
  `rivals::error(skill)` (square law) would give every game the same
  EASY-to-PRO spread.
- `rivals`: use `nerve` for hit vs draw choices (Lawn would use it if
  flash allowed).
- (from NOTES) `phys::Ball::curl` rounding, per-ball friction, a cheap
  single-ball coast step, an isometric camera helper, a landing hook,
  extruded pucks.

## 7. Sizzle pass

The brief: the kit's pops (round dots born 3-4 px, a white flash, shrinking
to a speck) for every particle, rainbow for the major moments, and a game a
first-timer enjoys within seconds. Scripts: `tools/scripts/newbie.txt`
(fresh save, A A A, a tap, held throws), `pops.txt` (bocce: near miss, the
end's count), `pops2.txt` (curling / shuffle great shots).

### Event -> feedback

| event | pops | other |
|---|---|---|
| match won | rainbow fountain (30) | rainbow banner, strobe, LED party, WIN |
| KISS / BUTTON / TEN | rainbow burst + ring at the ball (16 + 8 per streak, 40 max); the human's first great shot and every streak of 2+ add a rainbow fountain and the LED party | rainbow banner ("KISS! x2" on a streak), BIG |
| HOOP | rainbow (16) at the hoop | gold banner, HOOP |
| PEGGED OUT | rainbow (32) at the ball | rainbow banner, shake 12 |
| knocking out the other side's ball | rainbow burst (12) | KNOCK, shake 8, "KNOCKED OUT!" |
| an end won by the human (or either side in 2P) | rainbow fountain (18) | gold banner, END, shake |
| hard hit (> 4500) | gold burst (10) | hitstop 4, flash, shake 10, CLACK pitched by speed |
| hit (> 2200) | white burst (5) | shake 4, CLACK |
| one's own ball out | its colour (12) | "OUT!" red, KNOCK |
| near miss (human, within 330 mm of the target; croquet 150 mm of the hoop, unrun) | aqua burst (6) | cyan "SO CLOSE!", POINT |
| a ball counted | gold (6) / red (4) burst | float "+1", POINT / DENY |
| the release | white puff (2-5 by power), shake on power > 200 | THROW |
| bounce, sweep | 3 dots, surface / white | THUD, SWEEP |

### Newcomer findings

- Time to first action: title A, menu A (cursor starts on PLAY), versus A
  after 20 ticks: 3 presses, ~35 ticks. Unchanged; it was already short.
- **A tap threw a dud.** Before: a 3-tick tap (power 9) threw the jack a
  few centimetres: "JACK RESET", a turn gone, no hint why. After: a release
  inside 6 ticks cancels with a "HOLD A!" banner and the deny sound.
- **The controls line hid the aim and the hold.** "A THROW  UD MOVE" became
  "HOLD A  <> AIM  UD MOVE" (croquet "UD TARGET", the jack "HOLD A: THROW
  THE JACK"). A blinking "HOLD A" sits over the thrower's ball until the
  first throw of the session.
- **The ring was small.** The charge ring (where the ball will stop) is now
  two rings (the ball's size and a halo 90 mm wider), and for the first 4
  throws the charge shows "LET GO: RING ON THE JACK / 10 / HOUSE / HOOP"
  (the jack: "FAR OUT").
- **Forgiving start:** EASY charges the bar at 2 a tick (3 at CLUB / PRO),
  a 50% wider window to let go on the ring. The first-run rival is PIXEL
  (far, EASY) instead of NANA EASY: the design pass measured a first-timer
  at 10-35% against NANA EASY and 75-100% against far EASY. NANA stays the
  champion to climb to. Rules, AI and the ladder tests are untouched.
- Losing: unchanged (rival bark and portrait, "A AGAIN  B MENU").

### Flash

50,244 B before. The pop migration alone was 50,524 (92 over). Paid for by
removing the game's three 64-bit divides (`coast`, `reach`): exact 32-bit
split division instead, as `phys::step` does; `__divdi3` and `__clz_tab`
left the image (-1,232 B), and `chgame test` prints identical numbers
before and after. After all of the above: 50,248 B (184 B left).

### Not done / for a playtest

- Croquet is still the hardest game for a first-timer: the near miss and
  the prompts help read it, but no assist was added (a longer EASY aim line
  was considered; the ring already shows the stop).
- Does "HOLD A" over the ball read on the grass? Is the 6-tick tap cancel
  ever in the way of a deliberate tiny croquet tap (minimum power is now
  14 on EASY, 21 otherwise)?
- Is PIXEL a good first opponent (personality, power lean)?
