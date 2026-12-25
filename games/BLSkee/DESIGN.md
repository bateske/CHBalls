# BLSkee: design pass

The review follows `docs/design-method.md`: classify, ask the lenses and
stage checks, change one thing at a time, measure with the same seed or
script. The numbers come from the host probe `test_skee policy` (a built
test binary run with the argument `policy`: fixed shots, a human model, the
AI table and the ladder) and from simulator scripts.

**The human model.** It has a perfect line to the target and knows the
right power. It lets go up to ±N meter ticks off the right moment, at any
phase of the meter's 4-power steps. ±1 is an expert, ±3 an attentive
player, ±6 a first-timer who has found the power. The baseline column used
whole ticks only (an earlier version of the probe).

## Classification

| | |
|---|---|
| Core verb | time a release: catch the power meter at the right moment (the line is set once and kept between balls) |
| Intent | Each ball is a held breath. You call your hole, catch the meter on the beat and watch the ball hop the hump and rattle in. You take the safe 40 when you are ahead, and the 50 or a corner 100 when you need it. |
| Structure | turn-based, ball for ball, 9 balls a side (solo: 9 for a high score); ~70-80 s a game against a rival |
| Skill vs chance | skill: the timing of the release, and lining up once for the corners. Chance: only which way a ball on a lip falls (45% in on a ring, 39% at a hole) |
| Head vs hands | mostly hands (timing). Head: which hole to play, given the score and your own steadiness |
| Competition | symmetric score race. The rival is a pace-setter whose style shows in the holes it picks (LIAM the corners, NANA the 40) |
| Play type | agon with a little alea (the rattles); an arcade sport |
| Key moments | the release; the hop over the hump; a rattle on a lip; a 100 (jackpot); the last ball when a score is needed |

## Findings (lenses and stage checks)

| Question | Answer | Evidence |
|---|---|---|
| **Structure.** *Meaningful Choices / Triangularity*: does a ball offer a safe shot and a risky one? | **no** (before) | Old board: the 50 cup sat in the middle of the rings and a missed 50 still scored 40. Aiming at the 50 gave 450 / 450 / 450 / 438 / 428 a game at ±0..5 ticks, so the "safe" shot was also the best, and it was nearly automatic. |
| *Simple play loses* | **no** (before) | The same straight 50 every ball (±3 ticks) made 450. It beat every rival on every level except PRO LIAM (579). The rivals averaged EASY 293-355, CLUB 330-423, PRO 380-579. |
| Max power every ball | yes, loses, but it hid a bug | Old: full power slammed the net and bounced back 150 mm into the **30** (the net check missed balls that rebound inside its band). New: 10 every ball (90 a game); a test covers it. |
| *Challenge / Skill*: can a player see themselves get better? | partly | The power window for the old 50 was ~11 meter ticks. Once found, the game was solved. Now the windows are 40 ~7 ticks, 50 ~4, 100 ~2 plus the line. |
| *The rivals form a ladder* | **no** (before) | Away-from-home rivals got skill 80/130/185 from the kit and averaged 300-340 at every level. EASY LIAM (201) scored below EASY NANA (243) because a bold, shaky hand kept missing the holes. |
| *No dead time*: a soft ball | **no** (before) | Too soft rolled up and back for 240-383 ticks (4-6 s) before the next ball. |
| *No dead time*: between balls | **no** (before) | Every ball was followed by 76 ticks of drop and settle (126 after a 100), with no skip. |
| *No dead time*: the rival's turn | **no** (before) | Before each rival ball: 30 ticks of thinking and a 60-tick aim. |
| *Every failure is readable* | partly | "TOO SOFT" showed as "TOO SOF" (Sizzle's float text holds 7 letters) and off the left edge in the strategy view. A ball off the net had no word at all. The rivals' 8-12-letter barks were cut to 7 letters. |
| *Visible Progress / Interest Curve*: does the end feel like a climax? | **no** (before) | The last ball looked like any other ("BALL 9/9" in the corner). Nothing said what it needed. |
| *Feedback*: the strongest response for the biggest event | yes | 100: banner, strobe, flash, shake 18, fountain, 12 tickets. 50: banner, shake 6. Rings: a float and sparks. A gutter: a red banner. |
| *Transparency*: does the meter say anything about the last ball? | **no** (before) | The bar showed only the current fill. On CLUB and PRO the only memory of the last release was the landing mark. |
| *Control*: fine and coarse aim | yes | Release point 3/7/12 mm a tick (held 0-11/12-39/40+ ticks), heading 12/30/60 units. The full lane is crossed in ~22 ticks; the fine step is far below a 100 hole's tolerance (±130 units). |
| *Input is immediate* | yes | A starts the meter on the next tick; a tap under 6 power cancels (now with the DENY blip, it was silent). |
| *Modes*: SELECT view toggle | yes | It works in every phase and the camera cuts. |
| *Accessibility*: the goal in the alley cam | unknown | In the 3D aim view the ring board is ~30 px wide. The 50 and 100 holes are small ellipses and the board has no numbers. The strategy view is clear. Needs a human. |

## Revision log

1. **The real board: 40 cup in the middle, 50 hole at the top (kept).**
   - Observation: the old centre-50 was both safe and best (see the table).
   - Cause: a missed 50 only fell into the 40 ring, so the cup's size
     barely mattered.
   - Options: (a) a faster meter; (b) a smaller cup; (c) the arcade
     machine's layout: rings 40 / 30 / 20 round a centre cup, the 50 hole
     at the top between the two 100s, 10 everywhere else.
   - Change: (c), with the 40 cup r60, the 30 ring r130, the 20 ring r200
     (centre y 2800); the 50 hole r60 and the 100 holes r26 (were r42) on
     the top row at y 3120. A long miss of the 50 is a 10, a short one a
     10 or a 20. The labels and hole drawing in `Lane.cpp` follow.
   - After (±1 / ±2 / ±3 / ±4 / ±6 ticks):

     | aim | ±1 | ±2 | ±3 | ±4 | ±6 |
     |---|---|---|---|---|---|
     | 40 | 360 | 360 | 348 | 335 | 311 |
     | 50 | 450 | 415 | 334 | 293 | 230 |
     | 100 | 625 | 419 | 349 | 285 | 214 |

     Each hole is now the best play for some steadiness: 100 for an
     expert, the 50 (no lining up) or a 100 at ±2, the 40 from ±3 down.
     The score state moves the choice too.
   - Hole sizes tried, as 100/50 radii (100 hit rate vs 50 hit rate):
     36/42, then 30/48 and 30/56; at all three the 100 beat the 50 at
     every steadiness. 24/56 had the 100 barely better than the 50 at ±2
     (402 vs 396). 26/60 was kept.
   - Ring radii 75/150/225 were tried first; 60/130/200 was kept and
     55/125/200 changed nothing further.
2. **The net is dead for any ball it turns back (kept).** The old check
   needed the ball within 48 mm of the net after the bounce; a hard ball
   rebounded beyond it and carried 150 mm back down the board (full power
   gave a 30, and on the new board it gave a 50). Now any flying ball whose
   `vy` turns negative loses it (/64). Full power: 10. A test covers powers
   215-255.
3. **The rival ladder (kept, three steps).**
   - (a) Angle noise `miss*3` became `miss`: ±43 mm at skill 215 had made
     every corner shot a coin toss.
   - (b) The 50/100 choice is scaled by skill (`dare = nerve*skill/255`): a
     shaky hand plays the 40. A weak hand sometimes fluffs a ball by ±45
     power, 23% of balls at skill 80, none from skill 210 up.
   - (c) `skee::levelSkill`: the cast's skill is averaged with a level
     floor (100 / 215 / 250), so EASY / CLUB / PRO stay a ladder for every
     rival while the home rival stays the strongest.
   - Tried and dropped: power noise `miss/6` alone (EASY 300, too strong),
     then `miss/8 + miss^2/900` (still compressed, CLUB far rivals 270).
   - After: win rates for novice 40 / safe 40 / 50s ±2 / 100s ±1:
     - EASY: the novice beats every rival 83-93% of the time.
     - CLUB: the safe 40 wins 31-83%, against LIAM 31% and VEX 53%.
     - PRO: the safe 40 wins 3-36% and only the 100s ±1 win (72-94%).
       LIAM PRO is the boss.
   - Host test: the averages climb EASY < CLUB < PRO by 30+ for a far and a
     home rival. Far: 260 / 319 / 407; home: 283 / 385 / 461.
4. **Dead time (kept).**
   - A ball rolling back runs 4 physics ticks a frame. A soft ball takes
     ~130 ticks from release to the result, down from 240-383.
   - A skips the settle after 12 ticks (measured: next ball ready on the
     tap, at 95 ticks after release instead of ~145).
   - The rival thinks 16 ticks (was 30) and lines up in 40 (was 60, eased
     over 30).
5. **Readable failures (kept).**
   - Sizzle's float text holds 12 letters and stays on screen
     (`SIZZLE_FLOAT_CHARS 13`, `SIZZLE_FLOAT_CLAMP`), which fixes
     "TOO SOF" and the cut barks.
   - Words over the board are centred and kept below the score bar.
   - "TOO LONG" when the net turns a ball back.
6. **The meter remembers (kept).** A white tick on the power bar marks this
   player's last release. "A hair more than last time" is now something you
   can see.
7. **The last ball (kept).**
   - Each side's ninth ball gets a banner at the top: "LAST BALL", or,
     when the other side is done and it can still be won, "NEED 40+".
   - It is cyan for you and red for the rival, at y 30 so it does not
     cover the lane.
   - Frames: `out/last` (scratch script): "LAST BALL" on your ninth, and
     "NEED 30+" in red on LIAM's.
8. **Reverted: a faster meter (6 power a tick).** It cut the 100s before
   the 50s (±2: 100 442 vs 50 450), the opposite of what was wanted.
9. **Small:**
   - A tap too short to throw now blips (DENY).
   - The unused `hitstop` is gone.
   - The 50's banner reads "FIFTY!" (it was "BULLSEYE!", for the old centre
     cup).
   - The save version is 2: old bests came from the easier board.
   - The README GIF was re-recorded (568 KB).

Flash: 45,132 B image before; 45,720 B after (RAM 16,024 to 16,064 B).
`chgame test` passes.

## Sizzle pass

Particles moved to the kit's pops (round dots born 3-4 px, a white flash,
shrinking; `SIZZLE_NO_PARTICLES 1`). Rainbow is kept for the big moments.

| Event | Pops | Other feedback |
|---|---|---|
| 100 (jackpot) | rainbow 28 + ring at the hole, rainbow fountain | JACKPOT banner, strobe, flash, shake 18, **hitstop 6**, 12 tickets |
| 50 | rainbow 12 at the hole | FIFTY banner, shake 7, hitstop 3, 5 tickets |
| win / new best (result) | rainbow fountain 30 + rainbow 20 at the banner | rainbow banner, strobe, LED party |
| 3+ balls of 40+ in a row (human) | rainbow 10 | gold "3 IN A ROW!" banner (red for the rival, no pops); 2 in a row is a float; the score note rises with the streak |
| 40 | hot burst 10 | hitstop 2, shake 3 |
| 30 / 20 / 10 | gold 7 / aqua 5 / aqua 2, slower | "+n" float, score note pitched by value |
| first score of the session (20+) | gold burst 10 | "NICE ROLL!" banner |
| near miss (landed by a top hole, scored less) | none | dim "SO CLOSE!" in place of "+n" |
| off the hump | gold 3 | launch note and shake scaled by the ball's speed |
| rim rattle | white 3 | RIM click, slow motion (unchanged) |
| net (too long) | violet 3 | "TOO LONG" |
| gutter | none | red banner; on the first two balls "HOLD A LONGER" |

**Newcomer findings.**
- Time to first action: A, A, A from the title reaches the lane in ~27
  ticks (unchanged; the menu cursor already starts on PLAY). Before, a
  fresh save started on CLUB; now on EASY.
- Before, a masher's taps of A at the lane did nothing but a DENY blip (or
  rolled a 2-tick ball into the gutter), and the 3D view had no prompt at
  all ("BALL 1/9" only; the strategy view said "A ROLL" though A is
  hold-and-release). Now the first two balls show "<> AIM  HOLD A" (then
  "HOLD A, LET GO") and, while charging, "LET GO ON A NUMBER" (EASY) or
  "LET GO!". A release under 20 power (5 ticks) is a cancel with a "HOLD A"
  float; such a ball could only roll back. Frames: `out/newbie` (scratch
  script: mash A from the title, tap, hold).
- The alley cam's goal (unresolved in the design pass): "100" now sits
  outside each side wall level with its hole and "50" over the 50 hole,
  shadowed, while aiming (both sides' aims). The hole the line points at
  blinks white. Labels on the back wall over each hole were tried first:
  the board is ~20 px wide there and "100 50 100" ran together (reverted).
- EASY assist: the power bar is marked with the score the line gives at
  the rings and at the top row (the AI's power search on the current line,
  two ticks on entering the charge; a mark is dropped if it scores 10 or
  repeats). The ghost landing ring stays. CLUB/PRO are unchanged; the
  host tests and ladder (far 260/319/407, home 283/385/461) are unchanged.
- Losing: A replays straight from the result (already), the rival's
  portrait and bark react (already).

Flash: 45,720 B before, 47,548 B after. `chgame test` passes. GIF
re-recorded (610 KB). Perf: aim3d est. 9.3 ms avg, aimtop 11.9 ms.

## Unresolved

- **The alley cam's goal** is now labelled (Sizzle pass); the holes are
  still specks. A closer aim camera is still worth a human look.
- **CLUB can be won by playing safe.** A steady player who plays the 40
  every ball (±3) beats most CLUB rivals 53-83%; only LIAM (31%) pushes
  them to the holes. PRO cannot be won that way. This seems right for a
  middle level, but it is a judgment call.
- **The human model is idealised.** Real players start without knowing the
  power and do not hold the same error every ball. EASY's margin (83-93%
  for a ±6 novice) should survive that, but the first two balls of a game
  are untested.

## Questions for a human playtest

- Does the meter's speed (4 power a tick, ~1.07 s each way) feel right with
  the 100 window at ~2 ticks, or does it want an ease near the top?
- Is the 50's banner ("FIFTY!") too close to the 100's for how often it
  comes now?
- Is the "NEED 40+" banner on the rival's last ball read as the rival's
  need, given the red style?
- Is skipping the settle with A ever pressed by accident by a player who
  wants to watch the rattle land?

## Kit proposals

- `rivals::skill` gives the cast a fixed skill per field. On a forgiving
  board like this one, far-from-home rivals then score the same at every
  level. A kit-level `skill(id, field, level)` that widens the level gap,
  as `levelSkill` does here, may help other games.
- Sizzle's `SIZZLE_FLOAT_CHARS` default (7 letters) is shorter than the
  rivals' barks (12): every CHBalls game that floats a bark cuts it. A kit
  `Fx.h` default of 13 would fix them all.
- (Carried from NOTES) `phys`: an exact touchdown and per-segment
  restitution. The net here and the dead-net fix above are game code
  because the kit has neither.
