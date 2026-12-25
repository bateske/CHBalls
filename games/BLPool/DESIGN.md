# BLPool: design review

The design pass of [docs/design-method.md](../../docs/design-method.md)
applied to Pool, the collection's reference game. Evidence comes from the
simulator (scripts in `tools/scripts/`, frames read by eye), the host tests
(`chgame test`) and a scratch harness that plays whole frames between
policies on the game's own `Pool.cpp` (seeded, alternating break, 40 to 200
frames per pairing). Working notes and debug commands are in
[NOTES.md](NOTES.md).

## 1. Classification

| | |
|---|---|
| Core verb | aim and strike (choose a ball and a pocket, set the line, set the pace) |
| Structure | turn-based; one frame (8-ball, 9-ball) against a rival or a second player; the frame ends on the 8 / the 9 |
| Skill vs chance | skill: line, pace, choice of shot and position; chance: the break's spread, kisses in a crowded table |
| Head vs hands | about half and half: which ball and where the cue ball goes; fine aim and pace |
| Competition | symmetric; the rival is a real opponent who leaves you the table when they miss |
| Play type | agon, table game |
| Key moments | the break; a pot (the click and the drop); running several balls; the rival's miss handing you the table; the deciding ball creeping to the pocket |

**Intent.** Line up a shot exactly, hear the click and see the drop, and
run the table before the rival gets back to it; when you lose, it is
because you missed, not because the table rolled dice.

## 2. Lens and stage findings (as found, before the changes)

| Question | Answer | Evidence |
|---|---|---|
| Rivals form a ladder (Fairness, Competition) | **no** | Old AI: PRO (skill 245) beat the weakest (80) in 59 of 100 8-ball frames, 53 of 100 in 9-ball; AI 140 beat PRO 45 % |
| Simple play loses (Balance) | **no** | Max power at the nearest legal ball beat CLUB VEX in 33 % of 8-ball frames, 59 % in 9-ball; 65 % against PRO in 9-ball |
| Is losing the player's own fault (Fairness, Chance) | **no** | 47-50 of 100 frames ended with someone potting the 8 early (35 of them by a kiss off another ball); the AI hit every pot at 3.5 m/s and every safety at 2.6 m/s (15 m of roll) |
| Does the aim line tell the truth (Transparency) | **no** | With a perfect aim only 75 % of the AI's planned pots dropped. Two causes measured: the kit's slowing truncates each velocity component and bends a slow ball's path (a 15-degree cut at 3000 left 3 degrees off: 51 mm over a metre); `fix::atan2` is off by up to 181 units (1 degree), so the AI aimed wrong |
| Is fine aim possible (Control) | **no** | A tap moved the aim 24 units on the first tick and 20 per tick after: a 6-9 tick tap (100-150 ms) turned 124-184 units, while 29 of 200 measured pot windows are under 128 units wide |
| Is coarse aim fast (Control) | yes | 400 units per tick after a second of holding; UP / DOWN snap to the next legal ball |
| Does the power bar cover the shots (Control) | **no** | Linear in speed: the shots that pot and leave position (0.5-2 m of roll) sat in the bottom fifth of the bar; a tick's timing error at 5 per tick was 10 % of a typical pot's speed |
| Failures readable (every failure) | **no** | Banner said FOUL! for no hit and for a wrong ball alike; a frame lost on the 8 said only YOU LOSE |
| Feedback honest (Feedback) | **no** | BANK SHOT! fired on any pot after any ball touched any cushion (4 of 8 shots in `match.txt`), including pocket jaws and the break |
| No dead time (Flow) | partly | Rival's turn: 30 ticks thinking, 65 aiming, 20+ charging before the shot; nothing could hurry it or the roll. 234 ticks of rolling per shot in AI frames |
| First-time player can start (Accessibility) | **no** | The default view (cue cam) shows no hints; a quick press of A does nothing, silently (power under 8 cancels); the strategy view said "A SHOOT" for a hold-and-release |
| The break is the biggest hit (Moments) | yes | hitstop 4, shake, violet flash, its own sound; 1.17 balls potted per break, 20 % dry |
| Strongest feedback on the most important event | yes | frame won: rainbow banner, fountain, strobe, LED party; the deciding ball: slow motion and the pocket cam |
| Interest curve / Visible progress | yes | name plates show each player's balls left; the 8 appears in the plate when you are on it; 9-ball shows NEXT |
| Spectation | partly | the rival's line is shown (ghost only at EASY); too slow (above) |
| Modes | yes | SELECT toggles the view any time but ball in hand; START pauses except while the balls run |
| Skill shows (Skill) | **no** | see the ladder row: aim noise mattered less than luck |
| Meaningful choices (Triangularity) | partly | pot or play safe exists for the human; the AI never played safe, only nudged the nearest ball |
| Rivals distinct (Competition) | **no** | Pool ignored every rival trait except skill |
| A display earns its place (Virtual Interface) | **no** | Practice showed the rival's name plate, which no decision uses |
| Can the evidence be trusted (stage 2) | yes, with limits | seeded host runs; human-limited profile not modelled (the human has the aim line and can do better than AI 230) |
| Look script covers every screen (cleanup) | **no** | `look.txt` predated the versus card: half its snaps showed the card |

## 3. Revision log

Each change was measured with the same seeds before and after. "Harness"
is the scratch frame player: the "human" is an AI at a skill or a simple
policy, the rival an AI at a skill (80..245, the kit's EASY-far to PRO-home).

1. **The AI paces its shots.** *Observation:* every pot at 3.5 m/s, every
   safety at 2.6 m/s; frames decided by the 8 dropping on a kiss.
   *Cause:* `speed = 4500 + need * 7`. *Options:* scale the old formula;
   physics-based pace; cap AI speed. *Change:* `paceFor()` solves for
   the speed that leaves the object ball 150 + 3 x power mm of roll at the
   pocket after the cut and the cue ball's own roll (power = the rival's
   trait: NANA soft, BRICK hard); pace noise proportional to speed.
   *Before/after (PRO vs PRO, 100 frames):* frames lost on an early 8
   47 -> 7; scratches 133 -> 37 per 1500 shots; PRO vs weakest 59 % -> 72 %.
   Kept.
2. **Safeties that reach.** *Observation:* a safety aimed at the nearest
   ball's centre, blocked or not: 10 % of all shots were fouls.
   *Change:* full or half-ball either side, the first with a clear path;
   a one-rail kick (the rebound flattened by the cushion's restitution, off
   the straight rubber only) when hidden. *Before/after:* fouls 254 -> 108
   per 3900 9-ball shots; kicks that missed everything 280 -> 3. The first
   kick version never fired (its cost was always worse than a blocked hit):
   caught by identical output, fixed. Kept.
3. **Hard cushions soak.** *Observation:* max power at a lone ball's
   centre potted it 49 % of the time (16 % at a soft pace): smashing was a
   lottery with good odds. *Options:* cap the speed; more cloth friction;
   speed-dependent rail restitution. *Change:* above 4000 Q8 mm/tick into
   a rail the ball keeps 1/256 less per 48 more, down to half.
   *Before/after:* lone-ball smash 49 % -> 30 %; 9-ball smash vs PRO
   65 % -> 44 %. Tried 3000/24/100 (smash 21 % but scratches fell too and
   breaks died) and 5000/64/150 (32 %); kept 4000/48/128.
4. **Position play** (skill above 170): the three best pots tried with
   stun, follow and draw; `afterHit()` predicts the cue ball's rest
   (tangent line plus follow, mirrored off rails; 209 of 274 predictions
   within 100 mm); the next pot from there counts (more with skill), a
   rest by a pocket is penalised. The rival now plays follow and draw.
   Alone it moved little: the table was too chaotic to plan in.
   Kept; together with 5-7 it makes the ladder.
5. **Smart safeties** (skill above 170): of the reachable soft hits, the
   one that leaves the other player the worst best shot. *Before/after:*
   "pot if you can, else smash" beat the PRO 56 %, with smart safeties 49 %.
   Kept.
6. **The cloth rounds** (game-side rolling resistance, kit `rollDecel` 0).
   *Observation:* perfect-aim pots dropped 75 %; a slow cut left up to 3
   degrees off. *Cause:* `phys::step` truncates `vx`, `vy` toward zero each
   tick. *Change:* `cloth()` in `Pool.cpp` slows along the path, rounding.
   *After:* the same cut 0.03 degrees off; a slow 3.8-degree roll ends
   46 units off its line (host test `roll-line`; truncating: about 500).
7. **Exact aim** (`pool::aimAt`: two Newton steps on `fix::atan2`).
   *After 6 and 7:* perfect-aim pots 75 % -> 89 %.
8. **Cloth friction 16 -> 24.** Rolling ticks per shot 234 -> 137 (with
   the softer AI); frames take as long in time but twice the shots.
   Tried 32: dead time down again but breaks dry 40 %+; kept 24.
9. **AI aim noise unchanged (x2)**, after trying x4: x4 made a steep
   8-ball ladder (230 beat 80 in 92 %) but made the weak rivals worse than
   a blind smash in 9-ball (smash beat skill 80 in 70 %). Reverted.
10. **9-ball: no slop on the 9.** A 9 that drops other than as the last
   ball or off the lowest ball (a combination) is spotted, the turn passes,
   banner "9 SPOTTED". Removed the smasher's slop wins (17 of 46 against
   PRO). Kept. *Tried and reverted:* only the ball on keeps the table (no
   measurable change); no combinations at all (8 points off the smash,
   but it removes the game's most celebrated shot).
11. **The break.** Changes 3 and 8 cut breaks to 0.45 pots, 60 % dry.
   *Change:* the break is exempt from the soak and struck a quarter harder
   (31,000). *After:* 1.20 pots per break, 27 % dry (was 1.17, 20 %).
12. **Fine aim.** A press is exactly one 8-unit step however long the tap
   (up to 13 ticks); held, it creeps 8 per tick to 40 ticks, then 60, then
   400. `play2` script: 6- and 9-tick taps each moved one step; a 40-tick
   hold creeps, an 80-tick hold sweeps.
13. **Power on a square.** `speed = 1800 + 23000 (p/255)^2`, charging 4 per
   tick (64 ticks to full). Half the bar is now 1.8 m/s (the old bar's
   fifth); a quarter rolls 1.2 m. The rival's power is converted back with
   `powerFor`.
14. **Feedback that is honest.** BANK SHOT! only when a potted ball hit a
   rail (not a jaw) after the first contact; no bank or combo banner on
   the break (BIG BREAK! for two or more); fouls named (SCRATCH!, NO HIT!,
   WRONG BALL); a frame lost on the 8 says who and how ("YOU: THE 8 WENT
   DOWN EARLY", "SCRATCHED ON THE 8", "FOUL ON THE 8") on the result.
15. **Dead time.** A held during the roll runs the balls three times as
   fast (never through the slow-motion pocket cam) and hurries the
   rival's think and aim; the rival thinks 20 ticks (was 30) and aims in
   40 (was 50, plus 15 idle).
16. **First shot.** The cue cam shows "HOLD A, LET GO TO SHOOT" until the
   player's first shot of the frame; the strategy view says "HOLD A
   SHOOT"; a tap of A too short to shoot answers with the DENY sound.
17. **Ball in hand** moves 4 mm per tick for a tap, 10 then 24 held (was 7,
   then 14 for every press after 20 ticks in the phase, which made fine
   placement coarse). Practice no longer shows the rival's plate.
18. **Cleanup.** `look.txt` skips the versus card and adds the result of a
   frame lost on the 8 (`J L`); `H` reports frames and shots; the driver
   has `state`.

**Result (harness, 8-ball, 100 frames, before -> after):** PRO vs the
weakest 59 % -> 91 %; AI 230 vs CLUB VEX 43 % -> 64 %; max power at the
nearest ball vs CLUB VEX 33 % -> 5 %; frames ending on an early 8 50 -> 7;
fouls 14 % -> 5 % of shots. **9-ball:** PRO vs the weakest 53 % -> 83 %;
smash vs CLUB VEX 59 % -> 29 %.

Full table after (8-ball, % of 40 frames won by the row against an AI at
the column's skill):

| row \ rival skill | 80 | 110 | 130 | 150 | 165 | 185 | 205 | 215 | 245 |
|---|---|---|---|---|---|---|---|---|---|
| AI 230 | 87 | 87 | 87 | 75 | 70 | 52 | 60 | 60 | 40 |
| AI 170 | 67 | 72 | 62 | 57 | 47 | 32 | 32 | 32 | 25 |
| AI 140 | 45 | 55 | 50 | 47 | 45 | 27 | 17 | 12 | 10 |
| max power, nearest ball | 2 | 10 | 20 | 10 | 12 | 7 | 7 | 2 | 5 |
| half power, nearest ball | 5 | 25 | 5 | 12 | 2 | 7 | 10 | 7 | 2 |
| AI aim, max power | 67 | 55 | 45 | 52 | 50 | 42 | 20 | 22 | 32 |

The host test `ladder` holds the key figures (24 frames: PRO beats the
weakest 23, smashing beats CLUB VEX 2 and EASY VEX 3).

## 4. Unresolved

- **9-ball still rewards smashing against the weakest rivals.** Max power
  at the lowest ball wins 42-67 % against skills 80-150 (EASY for every
  rival but VEX, CLUB for BLAZE, BIRDIE, NANA, BRICK), 30-35 % against
  CLUB PIXEL and VEX, 10 % against PRO VEX. Three attempts logged above
  (no slop kept; ball-on-only and no-combos reverted; friction did not
  move it). Candidates: rivals that play 9-ball combinations and run-outs;
  a push-out after the break; calling the pocket for the 9.
- **Throw at power.** The kit resolves ball contacts after a sub-step of
  overlap, so hard cuts go fuller than the aim line: 1 degree at 12000
  and a 15-degree cut, 4.7 degrees at full power and 45 degrees. Soft and
  medium shots are true. It is consistent (always fuller), so it reads as
  throw, and it is one more cost of smashing, but the line does not show it.
- **The rival's think on the board is unmeasured.** Host: `plan` 29 us mean,
  376 us worst; `placeBest` 342 us mean, 757 us worst. On the CH32 that
  may be a 0.3-1 s pause on the first tick of a rival's turn with ball in
  hand (the screen holds "IS LINING UP"). Profile it on the device.
- **Frames are long:** about 29 shots per 8-ball frame between two AIs
  (100 s of play with instant decisions, `frame` script: 26 shots, 6017
  ticks); 3-4 minutes with a human aiming.
- Rivals' `nerve` is still unused; their styles differ in pace and skill.
- The rival's ball in hand appears without being carried (no AI_PLACE).
- Practice still opens with the versus card.

## 5. Open questions for a human playtest

- Is the fine step (8 units) and the 14-tick wait before creeping right
  on the real D-pad? Is the sweep fast enough?
- Does the square power curve and 64-tick charge feel like touch at the
  bottom and power at the top?
- Is EASY beatable on a first try and PRO a real test? (The harness has no
  human-limited player; a person with the aim line likely aims better
  than AI 230 and paces worse.)
- Is "9 SPOTTED" understood without the README?
- Do hard banks feel dead with the cushion soak?
- Is hold-A fast-forward found without being told?

## 6. Kit proposals (libraries/CHBalls/src)

1. `Phys.cpp`, `step`: round the rolling slow-down to nearest
   (`(vx % s) * ns` plus half of `s` with its sign, then `/ s`); truncation
   bends slow balls toward the axes by up to 3 degrees. Pool works around
   it with `rollDecel = 0` and its own `cloth()`.
2. `Fix.cpp`, `atan2`: up to 181 units (1 degree) off; two Newton steps on
   `cos16`/`sin16` (as `pool::aimAt`) make it exact. Every game that aims
   an AI with it inherits the error.
3. `Phys.cpp`, `collideBalls`: back the pair out to the moment of contact
   (along the relative velocity) before taking the normal, so a fast cut
   goes where the aim line says.
4. `Phys::Params`: a speed-dependent rail restitution (Pool's soak) is
   general: any game where a smash should not tour the table.

## 7. Sizzle pass

The collection's "sizzle and punch" pass: the signature particle, and a
first-time player who has read nothing. Evidence: `tools/scripts/sizzle.txt`
(the break, the win), `tools/scripts/easy.txt` (EASY's assist to the first
aimed pot), `look.txt` (the prompts), the host test `easy`.

### Event -> feedback

| Event | Pops | Other |
|---|---|---|
| Frame won | **rainbow fountain** (36) up over the score card | rainbow banner, FX_A strobe, WIN, LED party |
| Break, struck hard (power > 200) | **rainbow** burst + ring at the first contact | hitstop 4, shake 14/3, violet flash, BREAK |
| Break, soft | **rainbow** burst + ring | the click |
| The player's pot | **rainbow** (14 + 4 per shot of the streak) + 8 in the ball's colour at the pocket | POT pitched up 2 semitones per shot of the streak, shake 4/1 |
| First aimed pot since power-on | as a pot | "FIRST POT!" rainbow banner (a pot off the break does not count) |
| Streak | | NICE! (gold), GREAT! (gold, 2nd shot), ON FIRE! (rainbow, 3rd+); COMBO!, BANK SHOT! as before |
| The rival's pot | 8 in the ball's colour (the 8 pops white) | POT; no rainbow: the rainbow is the player's |
| Scratch | 8 white | SCRATCH, SCRATCH! banner |
| Hard shot's first contact (power > 160) | 6 white | hitstop 2, shake 6/2 |
| Any other contact over 9000 | 3 small white | CLICK pitched by speed (as before) |
| Near miss: the ball the player hit stops in a pocket's mouth (within its radius + 64 mm) | | "SO CLOSE!" cyan banner (40 frames, weaker than NICE!), DENY |
| The cue strikes | | CUE pitched up by power (pw / 32 semitones); a shake 4/1 over 170, 4/2 over 230 |
| Ball in hand put down | 6 aqua | PLACE |
| A tap of A too short to shoot | | DENY; the "HOLD A" prompt comes back |

### Newcomer findings

- **Time to the first action**: unchanged and already short. Power-on to the
  first shot is 5 presses (A title, A PLAY! (the cursor starts there), A the
  versus card after 20 ticks, A ball in hand, hold A); about 50 ticks plus
  the hold for a fast presser.
- **Time to the first pot** was the problem. A fresh save started on CLUB
  and every turn started aimed at the nearest ball's centre. Host test
  `easy` (120 positions from real frames, the player's first press at a
  soft, medium or firm hold): the old start pots **12 %**; EASY's lined-up
  cue **55 %**; let go at the bar's mark **60 %**. In the simulator
  (`easy.txt`) the first shot after the break, untouched and let go at the
  mark, drops into the corner: FIRST POT!.
- **Changes**: a fresh save starts on EASY (layout unchanged, no version
  bump: old saves keep their level). On EASY a player's turn starts with the
  cue on the easiest pot (`pool::plan` at 255, no position play; not the
  break, not when nothing is on) and the power bar shows a white mark at
  the power that sends it while the aim is untouched. CLUB and PRO start at
  the nearest ball as before, no mark; the rival is untouched (ladder test
  unchanged: 23 / 2 / 3).
- **Prompts** (cue cam, until done once per power-on): "<> AIM" until the
  first LEFT/RIGHT, "HOLD A, LET GO TO SHOOT" until the first shot (was:
  every frame), "LET GO TO SHOOT" while charging (both views), so a player
  holding A through the bar's bounce knows to let go. A tap too short to
  shoot brings the shoot prompt back. Strategy view: "<> AIM  HOLD A SHOOT".
- **Losing**: unchanged (named reason for a lost 8, the rival's face and
  bark, A to play again after 40 ticks).
- **Pace**: A held hurries the rival through AI_CHARGE too (was: think and
  aim only), so the fast-forward is the same A everywhere in the rival's turn.

### Kept, changed, reverted

- Kept the coordinator's migration (Fx.h `SIZZLE_NO_PARTICLES`, `pop::`
  calls) and refined it: the break's white contact sparks drowned the
  rainbow (6 white dots for every contact over 9000, dozens in a break:
  frame `brk14`); now the break's other contacts are silent to the eye and
  ordinary clicks get 3 small sparks. The rival's pots lost the rainbow.
  The win's fountain rose from behind the banner and the score card and was
  hidden (`win24`: 8 dots visible); it now rises from the foot of the screen
  and is drawn over the card.
- Tried a "HOLD A!" float by the cue ball on a short tap: replaced by
  bringing the prompt back (the float was redundant before the first shot
  and cost flash). Tried a gold pop at a near miss: dropped for flash
  (the banner carries it; a near miss should be weaker than a pot anyway).
- Flash: 49,880 B with the migration, 50,424 B after (limit 50,432). Paid
  for by: one banner call instead of six, `toggleView()` shared by SELECT,
  the pause menu and `J V` (the pause menu's VIEW now saves the choice, as
  SELECT did), constant x for fixed texts, the spin ball drawn with
  `miniBall`, the AI phases' A-hurry in one place, dead `AI_PLACE` tests,
  `fmtStr` for the result's lines.

### Playtest questions

- Is EASY's lined-up cue too much (does a newcomer ever learn to aim), or
  just right for a first frame? Does the bar's mark read as "let go here"?
- Does "SO CLOSE!" fire on balls that were never close (a ball already in
  a pocket's mouth that was hit away and came back)?
- Is the hard-shot hitstop (2 frames) felt, or lost in the roll?

