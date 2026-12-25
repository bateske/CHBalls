# BLGolf: design pass

This records the original fictional-course design review. Its score averages
and old size figures are historical; the current engine and real-course
content are documented in NOTES.md and docs/real-courses-validation.md.
The v0.8 camera, meter, putting and acknowledgement redesign supersedes
the historical control/pacing decisions below; see
[gameplay flow validation](docs/gameplay-flow-validation.md).

The review follows `docs/design-method.md`: classify, an intent sentence,
lens and stage questions with evidence, then one change at a time.

Evidence tools added for this pass (all inside the game folder):

- `test_golf.exe human` (built by `chgame test`): a model of a human on the
  swing meter. The hand presses on the intended tick, off by gaussian noise
  with an sd of 1 tick (skilled) or 2 ticks (casual). It plays two
  policies: *simple* (the default club and aim at full power, putts at the
  gold tick) and *attentive* (the planner's club, aim and power, which is
  about what reading the preview gives; putts on CLUB/PRO aim at the cup at
  the gold tick, on EASY they follow the preview). It also prints the
  rivals' scores at each level, flight times and PERFECT reachability.
  Each policy plays 4 rounds of 18.
- `tools/scripts/phases.txt` plus the driver's `phases N` op: plays a front
  nine (the human's shots by `C`, no skipping) and prints the frames spent
  in each phase.

## 1. Classification

| | |
|---|---|
| Core verb | time a three-press swing (start, power, accuracy) after choosing club and aim |
| Intent | *Read the hole, the wind and the lie, pick the shot, then nail the three presses: a clean strike that lands where the preview promised, and a putt that dies in the cup.* |
| Structure | turn-based stroke play, farthest from the cup plays; 9 or 18 holes; lowest total wins |
| Skill vs chance | skill: club, aim and power choice (head), and meter timing (hands). Chance: only the wind (per round) and the rival's scatter |
| Head vs hands | about 40/60: preview reading and club choice, then frame-level timing |
| Competition | symmetric stroke play against a rival (a pace-setter more than an opponent: there is no interaction), hotseat, or solo against par |
| Play type | agon; a physical-sport sim |
| Key moments | the drive (MONSTER DRIVE), the approach coming down by the flag (green cam), the short putt crawling to the cup, holing out under par, the last hole's totals |

## 2. Lens and stage findings

Stage: structure, difficulty, presentation, cleanup. Y = yes (good), N = no (a problem), ? = unknown.

| Question | Answer | Evidence |
|---|---|---|
| *Goals*: is each shot's goal readable? | Y | HUD: hole, par, distance to the pin, the flag beacon in 3D, the gold tick for the flag's distance |
| *Transparency*: does the preview show the shot the player will hit? | **N** (fixed) | The arc and landing ring were for full power, the gold tick for the flag: on an approach with a longer club the ring sat past the green (`out/p2a/atop3i.png`, 3I at 152 Y) while the player would swing at the tick |
| *Fairness*: can a frame-perfect hand always get PERFECT? | **N** (fixed) | The window was 0.4 return-ticks on PRO and 0.9 on CLUB; PERFECT was reachable from only 60% (PRO) and 91% (CLUB) of the powers the meter can stop on: a perfect press could still come out "not perfect" |
| *Control*: is distance control on short putts possible? | **N** (fixed) | The putter's bar covers 38 m, so one tick of the meter = 7 dm of roll at CLUB and 9 dm at PRO, and a 1 m putt was pressed 2 ticks after the start. Human model, CLUB, 2-tick hand: 38.5 putts per 18 |
| *Simple play loses* (full power, default club and aim) | Y | Human model: simple policy +49 to +60 per 18 at every level, against rivals at +18 (EASY) / +5 (CLUB) / -2 (PRO) |
| *Ladder*: EASY beatable by a first-timer, PRO by a skilled player | Y | Attentive model, after the changes: EASY +1 (2-tick hand) vs BIRDIE +18; CLUB -2 (1 tick) / +9 (2 ticks) vs +5; PRO -0.5 (1 tick) vs -2. Away rivals are softer (+33 / +20 / +10) |
| *Each rival's style visible* | N (unresolved) | Rivals differ only by skill and `nerve` (how much they guard their own misses): not visible in play |
| *Dead time*: waits that carry no decision | **N** (partly fixed) | Front nine, no skipping: 50.3 s a hole; flight 58% of it, the rival's think + swing 16%, holed 10%, lie 14% |
| *Input immediate* | Y | A starts the meter on the next tick; presses during hitstop are not used by anything |
| *Fine and coarse aim* | Y | First tick 40 (0.2 deg), 30/tick, then 110 and 380/tick (a full turn in ~3 s); putts 20 then 12/tick |
| *Accessibility*: are hidden controls discoverable? | **N** (fixed) | Hold-A fast forward was only in the README |
| *Failures readable* | Y | SPLASH! / OUT OF BOUNDS + "+1 STROKE" and the drop, TIMBER!, SLICE / HOOK float text, the lie banner (ROUGH, SAND in red) |
| *Biggest feedback to the biggest event* | partly | Holing under par: rainbow banner, fountain, strobe, flash, shake; but an eagle or an ace got exactly a birdie's shake (fixed: it now grows with the score) |
| *Visible progress*: the match standing during a hole | N (unresolved) | The HUD shows the current player's own score against par; the rival's only on their turn or on the scorecard |
| *Interest curve* | Y | Flyover hook per hole, rising stakes through the card, result screen with a bark and the record |
| *Modes*: SELECT view toggle, B hole map | Y | Both state their mode on screen ("HOLE MAP") |
| *Spectation*: the rival's turn worth watching, short enough | partly (fixed) | Aim swings to the plan, the meter runs, the portrait shows; but ~2 s before every rival shot with nothing to skip |

## 3. Revision log

1. **The preview is the gold tick's shot.** Observation: the landing ring and
   arc were computed at full power while the meter's gold tick asked for
   less; on approaches the ring sat beyond the green. Options: (a) draw
   the preview at the tick's power, (b) a second ring at the tick, (c)
   leave it and document it. (a) costs nothing and was a code removal (the
   putter already did this). Change: `estimate()` uses
   `FULL * d / reach` (capped at full) for every club. After: the 3I ring
   sits at the flag, short by the wind (`out/p2b/atop3i.png`); -32 B.
   Kept.
2. **PERFECT is reachable from every power.** Observation: windows of 10
   (CLUB) and 6 (PRO) meter units against return steps of 23 and 30
   left no tick inside the window from 9% / 40% of power values.
   Options: widen windows to cover a return step, or slow the PRO meter.
   Change: the meter table moved to `golf::METER_SPEED` and
   `golf::PERFECT_WIN`, windows EASY 20, CLUB 11, PRO 12 (in ticks of the
   return 1.1 / 0.5 / 0.4 of a step: PRO stays the narrowest). After: 100%
   reachable at every level (host test `testMeter`); model PRO 1-tick
   hand +2.2 -> +1.2 per 18, PERFECT rate 35% -> 59%. A first try with
   EASY 16 measured the same; EASY 20 was kept so EASY is clearly the
   forgiving one (-3.0 -> -3.2, 2-tick hand +7.2 -> +6.0).
3. **The rival's turn is shorter and can be skipped.** Observation: ~65
   ticks of thinking and ~60-100 ticks of meter before every rival shot,
   none skippable. Options: hold A to speed both (+40 B, over budget), a
   fixed brisk meter for the rival, shorter thinking. Change: the rival's
   meter runs at 32 units a tick at every level (it is cosmetic; the shot
   is decided by `scatter`), thinking 60 -> 44 ticks (the aim swing 50 ->
   36), and held A triples the thinking clock. After (phases, no
   skipping): rival think + swing 4414 -> 3242 frames a nine; holding A,
   thinking 48 -> 16 frames. Size: the fixed speed saved more than the
   held-A check cost.
4. **Holed-out wait 150 -> 100 ticks** (still skippable after 40): the
   banner and bark still play out. Phases: holed 2716 -> 1814 frames a nine.
   Front nine with no skipping: 50.3 -> 46.5 s a hole.
5. **The putter's meter rescales.** Observation: 7-9 dm of roll per meter
   tick on every putt (see the findings). Options: (a) a slower meter for
   putts (halves the step, still 3.6 dm), (b) speed proportional to power
   (quadratic distance: 4 dm a tick at 3 m), (c) the bar's scale shrinks to
   the putter's reach /2, /4, /8 that still covers the putt + 25% (Mario
   Golf style tiers). (c) is finest where it matters and leaves the physics
   and the AI untouched (the meter's power is the swing's `<< putShift`).
   Change: `golf::putShift`, applied to the human's swing, the gold tick
   and the rival's displayed meter. After: a 4 ft putt's tick sits at a
   quarter of the bar, 0.9 dm a tick (`out/p4`); model putts per 18,
   CLUB 2-tick hand 38.5 -> 35.0, EASY 34.0 -> 29.2, PRO 39.2 -> 35.5;
   scores 2-4 strokes better for casual hands, under 1.5 for skilled. A
   first version computing `meterReach` in dm cost +188 B; the shift
   version +72 B, paid by the cuts below.
6. **A "HOLD A: FAST" hint in flight** (the bottom line was empty in
   flight), and holding A now also runs through the putt's slow-motion
   crawl at normal speed instead of being ignored there (the hint
   promised it; the frames in `out/p7` showed it doing nothing).
7. **Eagles and aces shake harder**: `shake(10 - 8d, 1 - d)`: a birdie
   18 frames at 2 px, an eagle or an ace 26 at 3, an albatross 34 at 4.

Flash cuts that paid for 5-7 (no visible change): the scorecard-style
stripes in the menu written as one loop (identical pixels), an empty
`if`, an unused `aiStage`, the HUD's player and lie names drawn directly
instead of copied, and `Scene::slope` (always true) removed.

Considered and not done:

- **Faster flight physics.** A drive is 238 ticks in the air, a wedge 306
  (4-5 s). Raising gravity with retuned speeds would also cut the time the
  wind and curl act, so it changes the balance, and every hole's tuning;
  stepping 1.5x per frame judders. Holding A (3x) with the new hint was
  the cheaper answer.
- **The match standing in the HUD** (the other player's score against par
  beside the current one): ~40 B, no flash left.

## 4. Unresolved

- Rivals' styles are invisible (only skill and nerve differ). A kit-level
  idea: a per-rival bias the planner already has knobs for (nerve could
  pick the longer club or the flag over the fat of the green).
- The HUD shows only the player-on-turn's score; the decisive last-hole
  situation ("this putt to tie") has to be remembered from the card.
- Flight is 58% of match time; hold A is the only remedy.
- Flash: 0 B left (50,432 of 50,432). Every further feature needs a cut.

## 5. Open questions for a human playtest

- Is the CLUB PERFECT window (11 units, about one frame) right for a
  first-time player who picked CLUB? EASY is 20.
- Does the rescaled putter bar read clearly? The gold tick moves along the
  bar with the putt's length but nothing names the scale.
- The putt's slow-motion crawl (1/3 speed within 3 m heading at the cup)
  makes a 4 ft putt take ~2 s: tension or drag?
- The meter's fill turns gold from 60% power, the same colour as the flag
  tick above it.
- The swing meter covers the bottom of the club name during a swing.

## 6. Kit proposals

- `fx` / Sizzle: a "level up" variant of the hole-out celebration for
  rarer results (eagle, ace) that costs no game code.
- `rivals`: a small per-rival style byte the games' planners can read
  (risk appetite, favourite shot), so rivals play differently, not just
  better or worse.
- (From NOTES.md, still open) `fix::hypot` overflow, a 64-bit-free
  `fix::atan2`, `view::line` at -Os.

## 7. Sizzle pass

Particles moved to the kit's pops (`SIZZLE_NO_PARTICLES 1` in `Fx.h`, with
Sizzle's particle kinds and `burst` switched off); Sizzle keeps the
banners, floats and shake. Frames: `tools/scripts/sizzle.txt`
(`out/sz`: the prompts, a PERFECT drive's rainbow, the strike puff, a
birdie at the cup).

| Event | Pops | Also |
|---|---|---|
| Holed under par (birdie, eagle, ace) | **rainbow** burst + ring at the cup, rainbow fountain | rainbow banner, strobe, flash, shake growing with the score (as before) |
| Round won / level par | **rainbow** fountain | rainbow banner, WIN, LED party |
| PERFECT full swing (or a newcomer's first PERFECTs) | **rainbow** (16) at the ball | hitstop 4, flash, PERFECT! banner; PERFECT's chime climbs 3 semitones a swing in a streak |
| MONSTER DRIVE (265+ yd) | **rainbow** (16) mid-screen | rainbow banner |
| Holed for par | gold burst (12) at the cup | gold banner |
| Strike | white puff (8), peach from sand | STRIKE pitched by power; a full swing (>90%) shakes 6 frames |
| Splash | aqua burst (14) | SPLASH! banner (the second white burst dropped) |
| Tree, sand, landing | green (10), peach (10), green (5) | TIMBER! banner + shake / SAND / BOUNCE pitched by bounce |
| Putt stops within 1 m / approach within 3 m | none | "SO CLOSE!" / "NICE!" float in gold (weaker than holing) |

Newcomer findings (simulator, `out/sz`, `out/look`):

- Time to first swing from the title: 5 A presses, ~40 ticks (title, menu
  on PLAY!, versus after 20, flyover after 15, A swings). Kept; AIM now
  ignores A for its first 8 ticks so an A mashed through the flyover does
  not start the meter (~49 ticks). A fresh save starts on **EASY** (was
  CLUB); old saves keep their level (layout unchanged, no version bump).
- Knowing what to do: the swing had no words. For the human's first 3
  swings of a session the HUD says `<>AIM A SWING` while aiming,
  `A AT GOLD MARK` on the way up and `A AT WHITE LINE` on the way back
  (in place of the lie name), then the prompts stop. The gold mark now
  always shows: at full power when the flag is out of reach (before, a
  drive had no mark at all), and is 4 px tall instead of 3.
- First success: a newcomer's PERFECT gets the big banner, hitstop and
  rainbow even short of full power.
- Balance: no rule or physics change; `chgame test` passes unchanged.

Flash: 50,432 -> 50,400 B. Paid for by (no visible change unless noted):
a local smoothstep instead of fx::ease/bounce and their tables (-164; the
title ball now hops on a parabola), stars placed by golden angle instead
of a table (-68; different star positions), hills packed two to a byte
(-4), one `toggleView()` for SELECT and the pause menu (-16), a
`centred()` text helper and literal x for constant strings (-148).
The pop migration cost +80, the prompts/streak/assists +180, the near-miss
floats +88, the monster-drive rainbow +12.

Not done (no flash): a streak counter on screen, magnetism at the cup on
EASY (it lives in the shared physics and would also help the rival).
Playtest: are 3 prompted swings enough; is the 8-tick AIM guard felt as lag.
