# BLBeerPong: design pass

The review the collection's method asks for (`docs/design-method.md`): classification, the
lens and stage questions with evidence, what changed and why, and what is still open.

Evidence comes from the simulator (`tools/scripts/*.txt`, frames in `out/`) and from host
measurements in `tools/tests/test_cups.cpp`. The measurements use a **model human**
(`human()`): it snaps the aim to the best cup (exact, as UP/DOWN does) and stops the power
meter within ±k ticks of perfect (uniform), the arc meter near 125 within ±k ticks. k = 2 is
an expert thumb, 3 a regular, 5 a newcomer. Matches are played to the end under the real rules.

## 1. Classification

| | |
|---|---|
| Core verb | time two meters (power, then arc) to drop a ball into a cup |
| Moment-to-moment intent | *Line up a cup, stop the meters with a steady thumb and hold your breath as the ball arcs in; every splash is earned, every hot streak is scary to watch, and the last cup is a fight.* |
| Structure | turn-based, two balls a turn (balls back, ON FIRE extend it); first to empty the other rack, then the rebuttal; 20-50 balls, about 2-3 minutes |
| Skill vs chance | skill: meter timing (hands) and the cup and arc choice (head). Chance: the lob wobble above the sweet spot, the AI's scatter, rim bounces |
| Head vs hands | ~25 / 75: which cup (the dense middle forgives), which arc (flat rattles, high wobbles), whether to try a bounce shot |
| Competition | symmetric; the rival is a true opponent throwing at your rack |
| Play type | agon with a little alea; a bar/table game |
| Key moments | the splash, the rattler (slow-mo rim cam), the bounce shot (two cups), ON FIRE, the last cup and the rebuttal |

## 2. Findings (lenses and stage checks)

Stage order: structure, difficulty, presentation, cleanup. "Before" is the game as found.

| # | Question (lens / check) | Before | Evidence | After |
|---|---|---|---|---|
| 1 | Simple play loses? (*Balance*, simple policies) | **no** | Tap A twice at once (power 0-12) with the arc in the sweet spot, any cup: **30%** of throws sink, *all* bounce shots (two cups each), 0.6 cups a throw for no timing at all (`policy`). The meter starts on the one-bounce band (850-1000 mm, `bmap`). | yes: tap-tap 0%, mash 13%, max power 0%, max arc 20% (checked in `policy`: all <= 25%; a regular aims 53%) |
| 2 | Is each splash earned? (*Skill*, *Challenge*, *Reward*) | **no** | A regular (±3 ticks) sank 80% of throws at a full rack, an expert 89%; at the old 11.8 mm a tick the "any cup" window is 26 units = 13 ticks wide (`window`). Hot streaks and ON FIRE were routine. | regular 53%, expert 79%, newcomer 36% |
| 3 | The rivals form a ladder? | **no** | Independent seeds: a regular beat EASY 100%, CLUB 99%, PRO 68%; a newcomer beat CLUB 80%. EASY and CLUB were the same wall-less opponent; only PRO played. | newcomer v EASY 47%, regular v CLUB 60%, expert v PRO 57%, regular v PRO 11% (checked in `ladder`) |
| 4 | The match has a shape? A decisive end? (*Interest Curve*, *Moments*) | **no** | At PRO v PRO the first thrower won 63% and in 25% of matches the loser threw at most 2 balls (`first`); a 3-hit start + ON FIRE ended the match with the other side watching. The last cup ended it at once: the climax belonged to whoever was ahead. | rebuttal: first thrower 58% (PRO), one-turn blowouts 4%; CLEARED! then LAST CHANCE! is the climax |
| 5 | No dead time? (*Flow*, *Spectation*) | **no** | Power meter at 2 a tick needs 80-101 ticks to reach the rack; arc 50 to the sweet spot top. AI wind-up ~180 ticks (think 30, aim 50, meters 3 and 4 a tick). Settle 40-60 and the turn banner 50 not skippable. | meters 60-74 + 38 ticks; AI ~120; A skips the settle (after 16 ticks) and the turn banner (after 10) |
| 6 | Input acts on the next tick? (*Control*) | yes | A starts/locks a meter in the tick it is pressed (`justPressed`); aim answers at once with held acceleration 4/10/22 units a tick | unchanged |
| 7 | Fine aim and coarse aim? (*Control*) | yes | LEFT/RIGHT 4 units a tick, faster when held; UP/DOWN snap to the next cup | unchanged |
| 8 | Every failure readable? | yes | the marker shows where the throw was headed (short/long); RIM OUT!, COOLED OFF banners; the rim cam on rattles | unchanged |
| 9 | Do the views follow the event? (*Feedback*, *Modes*) | **no** | `resolve` passes the turn at once, so on a turn-ending throw the settle drew the *next* thrower's rack: the splash and banner played over the wrong cups (`out/rebuttal` before the fix: CLEARED! over the other rack). | views and HUD follow `shown` until the settle ends |
| 10 | Strongest feedback on the most important event? | partly | The rack-emptying cup had no moment of its own (the win banner only). | CLEARED!: rainbow banner, fountain, shake 12, hitstop 8; then LAST CHANCE! / OVERTIME! with the fire sting |
| 11 | Accessibility: a first match a newcomer can win? | **no** | PLAY! is preselected; the default was CHAZ CLUB: a newcomer wins ~14-18%. | default CHAZ EASY: ~47% |
| 12 | Visible progress / stakes (*Virtual Interface*) | yes | the name plates carry each rack as a mini map, balls left, the fire colour | + "SINK THEM ALL" hint on your rebuttal |
| 13 | Is the result honest? (*Judgment*) | partly | the result panel's "HIT" column was a percentage | "HIT%" |
| 14 | Meaningful choices? (*Triangularity*) | partly | arc: flat rattles, high wobbles; the dense middle forgives. Bounce shots existed only as the free tap. | the bounce shot is now a timed early stop (risky: ~25-30% at the right moment, for two cups) |
| 15 | AI seeding streaky? | no | the game seeds `plan` with `seed ^ frameCount`; a 2000-throw emulation gives runs of 5+ hits at the independent rate (`seeding`). The streakiness first seen came from the test harness feeding `rnd(seed)` (a shifted sequence). | unchanged; the harness hashes its seeds |
| 16 | After a re-rack, is the aim still useful? | partly | LAST CUP! slides the cup to the middle but the aim stayed where the old cup was | the aim centres with the last cup |

## 3. Revision log

**R1. The meters: faster, and starting short of the bounce band** (findings 1, 2, 5)
- Observation: tap-tap sinks 30% as two-cup bounce shots; a regular sinks 80%; the meter
  crawls for 1.3-1.7 s before anything matters.
- Cause: power 0 = 900 mm, in the middle of the one-bounce band (850-1000 mm); 11.8 mm a tick
  makes a 13-tick "any cup" window; 0..255 spans 900-2400 mm while the rack needs 160-202.
- Options: (a) meter speed 3 only (tighter, faster, the tap still free); (b) bounce shots worth
  one cup (kills a key moment); (c) remap the meter so it starts in the dead zone below the
  band (725-800 mm sinks almost nothing) and run it at 3 a tick; arc at 4.
- Change: (c). `DMIN 725, DMAX 2300, PSPEED 3, ASPEED 4` (18.5 mm a tick).
- Before/after: tap-tap 30% -> 0%; regular full-rack 80% -> 53%, expert 89% -> 79%,
  newcomer 56% -> 36%; time to the back row 101 -> 74 ticks, arc to its sweet-spot top 50 -> 38.
  Bounce shots remain: stopping the meter ~7-15 ticks in lands in the band.

**R2. The AI's scatter** (finding 3)
- Observation: after R1 a regular beat CLUB 84% and PRO 17%: the ladder was EASY = CLUB, then a wall.
- Options: (a) `30 + (255-skill)*3/4` mm; (b) `44 + (255-skill)*5/8` mm.
- (a) tried and **reverted**: PRO hit 92%, an expert won only 28% and a regular 1%.
- (b) kept: AI hit rates 80: 40%, 150: 44%, 205: 53%, 245: 79%. Ladder: newcomer v EASY 47%,
  regular v CLUB 60%, expert v PRO 57%, regular v PRO 11%.

**R3. Rebuttal and overtime** (findings 4, 10)
- Observation: first thrower 63% at PRO, 25% one-turn blowouts; the end came the instant the
  leader sank the last cup.
- Options: (a) alternate the first thrower between matches (fixes the odds, not the end);
  (b) the bar rule: the emptied rack's owner throws until they miss; clear the other rack too
  and it is overtime with three cups each.
- Change: (b) in `cups::resolve` (`Game.rebut`, `Outcome.rebuttal/overtime/winner`); Screens
  shows CLEARED! (the biggest splash before the end), then LAST CHANCE! or OVERTIME!.
- Before/after (AI v AI, equal skill): first thrower 51/49/53/63% -> 51/51/50/58% (skills
  80/150/205/245); loser threw <= 2 balls at PRO 25% -> 4%; overtime in 7-26% of matches below PRO.
  Host test `rebuttal` covers it.

**R4. Dead time** (finding 5)
- AI: think 30 -> 18, aim 50 -> 32 (ease over 26), meter fill 3/4 -> 5/6 a tick: ~180 -> ~120 ticks.
- A skips the settle once the outcome has shown (16 ticks) and the turn banner (after 10; it
  was 50, now 40). The win's settle is never skipped.

**R5. The view follows the throw** (finding 9): `shown` keeps the thrower's view and HUD
highlight through the settle; overtime's fresh racks stay hidden until the swap.

**R6. Small ones**: default level EASY (finding 11; the save layout is unchanged, so no
version bump); "HIT%" on the result; the "SINK THEM ALL" hint on your rebuttal; the aim
centres with the LAST CUP! re-rack.

Flash: 44,144 B before, 44,620 B after (image; limit 50,432). RAM 15,744 B, unchanged.

## 4. Unresolved

- The arc meter is still a light test: the sweet spot (100-150) is ~12 ticks wide at 4 a tick.
  It earns its place through rattles and bounce shots, but a player can treat it as "stop in
  the aqua". Making it tighter would add a second hard timing test to every throw; left alone.
- Bounce shots depend on the aim and arc in a way the screen does not predict (the side strip
  draws the flight only to the rim plane). They read as a gamble rather than a planned shot.
- With PRO hitting 79%, PRO v PRO goes to overtime often; for a human at PRO it is rarer, but
  the rebuttal can drag a lost-looking match on. Watch it in playtests.
- `match.txt` keeps snapping after the result (40 fixed snaps); harmless.

## 5. Needs a human playtest

- The model human's timing spread (±2/±3/±5 ticks for expert/regular/newcomer) is an estimate.
  The ladder numbers move a lot with it: check that a first-timer really wins about half their
  games against CHAZ EASY, and that 3 units a tick does not feel twitchy in the 3D view, where
  the marker moves fewer pixels a tick near the rack than in the strategy view.
- Whether LAST CHANCE! reads as "throw until you miss" without the README.
- Whether skipping with A ever eats a press meant for the next throw (it should not: a skip
  lands in SWAP or AIM, and a new press is needed to start the meter).

## 6. Kit proposals

- None new from this pass beyond NOTES.md's (`fix::hypot` overflow, a 3D rim/ring collider,
  `view::cylinder`). A shared "model human" (meter timing spread) for host ladder tests could
  live in the kit so every game measures its rivals the same way.

## 7. Sizzle pass

Particles moved to the kit's pops (`SIZZLE_NO_PARTICLES 1` in Fx.h; `pop::update/draw/clear`
beside Sizzle's). `pop::draw()` runs after the meters and the name plates, so the meter's lock
pop is not painted over. Evidence: `tools/scripts/sizzle.txt` (`out/sizzle`), `moments.txt`.

| Event | Particles | Hitstop / shake / sound |
|---|---|---|
| a cup sunk (either thrower) | **rainbow** at the cup, 8 + 4 per streak step (12..24 dots) + 6 soda droplets thrown up | hitstop 4 + streak (to 8), shake 6 + 2 a step (to 14), SPLASH raised 3 semitones a step |
| bounce shot's second cup | rainbow 8 at that cup | (with the above) |
| FIRST CUP! (the human's first since power-on) | **rainbow fountain** 16, rainbow banner | BACK fanfare |
| BOUNCE SHOT!, ON FIRE!, CLEARED! | **rainbow fountain** 14 / 16 / 20 | as before (ON FIRE and CLEARED shake 12) |
| YOU WIN! | **rainbow fountain** 30 + rainbow burst | WIN, party LED |
| rim / cup-side contact | 4 white dots | RIM; the rattle cam as before |
| table bounce | 3 tiny (2 px) table-colour dots | BOUNCE pitched by speed |
| ON FIRE ball | one flame-coloured 3 px trail dot a tick | |
| a meter stopped | 5 gold (power) / aqua (arc) dots at the needle | LOCK |

**Newcomer findings.** Title to the first aim: A, A (the menu opens on PLAY!), A after the
versus card's 20 ticks: 3 presses, ~23 ticks (unchanged; already short). The problem was what
comes next: a masher taps the power meter at once and throws 725-870 mm, far short, with no
word on why; the hints were small grey text; nothing on the meter said where the cups are.
- **Prompts** (until the player sinks a cup, or for their first 10 balls): blinking white/gold
  on a dark strip: `<> AIM  A POWER`, `A: STOP ON GOLD`, `A: STOP IN AQUA`; then the old grey
  `A POWER / A LOCK / A THROW`.
- **The power meter shows the cups**: its fill turns gold over the powers that reach the cups on
  the aim line (else the old 50-80% gold), with a gold bracket beside it. On EASY a white tick
  marks each cup on the line. The marker was already exact, so CLUB/PRO lose no skill.
- **Miss feedback** (the human's misses, before resolve): `SO CLOSE!` (within a rim + 34 mm of a
  cup, no rim touch; RIM OUT! keeps rim touches), else `SHORT!` / `LONG!` / `WIDE!`, white, 40
  ticks: weaker than any make.
- **Forgiving**: a power press in the meter's first 5 ticks (a double tap of the start press)
  is ignored (bounce shots need 7-15 ticks, untouched); if the aim line misses every cup at the
  start of a ball, the aim snaps to the best cup (the model human in the tests always aims at a
  cup, so the ladder numbers still describe the game).
- No mechanics changed by level: the ladder (newcomer v EASY 47%, regular v CLUB 60%, expert
  v PRO 57%, regular v PRO 11%) and the policy checks are unchanged; `chgame test` passes.

Kept: everything above. Reverted: the lock pop first drew under the meters (invisible in
`out/sizzle/s_lock`); fixed by drawing pops after the HUD. Considered and not done: a slower
EASY power meter (would move the tuned EASY ladder and add dead time).

Flash: 44,620 B before, 45,976 B after (image). RAM 15,744 -> 15,684 B.

Playtest: does "STOP ON GOLD" read with the gold-filling meter; does FIRST CUP! replacing a first
RATTLER! feel right; is the rival's splash (rainbow too) too festive for a cup *you* lost.
