# BLMiniGolf: the design pass

The method is in [docs/design-method.md](../../docs/design-method.md). Evidence comes from
the simulator (scripts in `tools/scripts/`, a phase tracer driving the
debug `H` state line), from the host balance study (`chgame test`, then
`tools/tests/build/test_golf.exe stats`) and from captured frames.

## 1. Classification

| | |
|---|---|
| Core verb | aim and stroke: pick a line (often a bank), then time the release of a swinging power meter |
| Moment-to-moment intent | see the line, feel the weight of the putt, then lean in as the ball curls round the course's tricks toward the cup |
| Structure | turn-based, 9 holes, farther ball putts next; 6 strokes max a hole (7 on the card); lowest total wins; ~4-6 min a round |
| Skill vs chance | all skill on the human side (deterministic physics); the rival's wobble is the only randomness |
| Head vs hands | about half and half: reading banks, slopes, water and the moving windmill/bumpers; then aim and power timing |
| Competition | symmetric: the rival plays the same balls on the same course, both balls on the green together |
| Play type | agon, table/sport game, a little alea in the obstacles' timing |
| Key moments | the ball creeping at the cup (slow motion), the drop, the lip-out, the splash, the hole in one (fireworks), the last hole's result |

**Intent sentence:** a crisp, readable putt every few seconds: see where the
line goes, judge the weight, watch it curl and drop; the rival is a
pace-setter whose level you can feel, and the only waits are the ones that
carry tension.

## 2. Lens and stage findings (before the changes)

| Question | Answer | Evidence |
|---|---|---|
| Structure: does simple play lose? Full power at the cup | **no, on one hole** | ace map (`stats`): on DOGLEG every putt of power 205+ aimed within 4 degrees left of the cup was a hole in one (the corner walls round the cup fed it in); policy "full power at the cup" scored 1 on hole 2 (53 over the round) |
| Simple play: the guide line straight at the cup, exact power | yes, it loses | 44 over par 25 (it cannot get round posts, water, the windmill or the plateau) |
| No dead time: the rival's turn | **no** | tracer, a round vs BIRDIE CLUB: THINK 36 ticks then AI_AIM waited 158 (to 204) for a fire time fixed 210 ticks ahead, on every hole, moving obstacles or not: ~3.5 s a rival putt, 26 putts (~84 s a round) |
| No dead time: rolling | partly | ROLL mean 176 ticks, max 477; nothing to skip a slow roll that is clearly going nowhere |
| Slow motion only when it carries tension | partly | `creeping()` started the 1/3-speed cam for any ball heading at the cup within 520 mm, even ones that would die well short |
| Rival ladder EASY / CLUB / PRO is a ladder | **no** | BIRDIE (home skills 150/205/245), 24 rounds: 23.2 / 22.3 / 21.0 (par 25): 2 strokes from EASY to PRO, EASY already 2 under par; skill 130 beat 150, 165 and 185 (not monotonic) |
| Readability: whose ball, whose turn | **no** (vs BIRDIE, the default rival) | BIRDIE's neon is AQUA, the human's colour: both balls' outlines, the HUD's turn pill and the card names were the same aqua (`out/look/next_iso.png`) |
| Accessibility: does a first-timer know how to putt? | partly | hint said "A PUTT": a tap of A putts a feeble 4-12 power putt (a stroke lost) |
| Control: fine aim visible | no | UP/DOWN moved 8 units (0.04 deg): at the 700 mm guide that is 0.04 px a press |
| Goals readable (where does this line go?) | partly | the guide stopped at 700 mm: a bank toward a cup 2-3 m away could not be read before the putt |
| Feedback: strongest feedback on the biggest event | yes | hole in one: banner, strobe, flash, shake, LED party, 160 ticks of fireworks; birdie/eagle banners and jingles; round win fountain |
| Failures readable | yes | SPLASH!, LIP OUT!, PICKED UP banners; the hop is a visible jump |
| Input immediate | yes | putt fires the tick A is released; hitstop is 3 ticks on bumpers only |
| Match shape | yes | gentle first two par-2 holes, obstacles from hole 3, the volcano last (the hardest: AI 3.5-5.2 at every skill) |
| Visible progress | yes | HUD hole/par/strokes; scorecard after every hole with totals |
| Spectation: the rival's turn worth watching | partly | the sweep and the meter are readable, but the 2-3 s still wait before them was not |

## 3. Revision log

1. **The rival putts when ready on still holes.**
   Observation: AI_AIM mean 158 ticks waiting. Cause: the AI fixes its fire
   clock 210 ticks ahead so its probes see the windmill and bumpers where
   they will be; on six of nine holes nothing moves. Options: (a) a shorter
   lead everywhere (cuts PRO's thinking on the moving holes), (b) re-time to
   the obstacles' period (bumpers' periods have no small common multiple),
   (c) a `Hole::moving` flag: on still holes fire 48 ticks + the meter after
   the plan is found, on moving holes keep a lead (170, trimmed from 210;
   150 was tried first but cut THINK at 70 ticks while it reaches 91).
   Kept (c). After: AI_AIM mean 63-68, the rival's turn ~110 ticks instead
   of ~210; a round with instant human play 17,262 -> ~13,100 frames.
2. **Hold A to fast-forward a roll.** Physics x3 while A is held during
   ROLL, never during the slow-motion creep. A test putt on DOGLEG: 206 ->
   69 ticks. A "HOLD A: FAST" line shows while a ball rolls (no slow
   motion). Cost 68 B.
3. **Slow motion only for balls that can reach the cup**
   (stopping distance v^2/2a >= distance - cup - 80 mm). Slow-motion
   frames in a traced round 2,370 -> 2,147: a small effect (most putts that
   head at the cup do reach it) but no near miss loses its drama. Kept (8 B).
4. **The ladder.** The wobble grew linearly with miss (255 - skill): 0.8
   deg at PRO, 5.5 deg at EASY, so the search's quality dominated. Tried
   (24 rounds each, EASY/CLUB/PRO): quadratic `40 + miss^2/6`, `30 +
   miss^2/40` -> 26.2 / 22.1 / 20.1 (CLUB too strong); `50 + miss^2/5` ->
   27.7 / 22.1 / 20.5 (same); kept a steeper linear one, angle `clamp(miss*24
   - 200, 60, 4000)`, power `20 + miss*3` per mille -> **27.8 / 23.5 / 20.3**,
   monotonic over all nine skills the rivals use (80: 32.2 ... 245: 20.3).
   `chgame test` now checks two strokes a step.
5. **DOGLEG's cup.** Moved from (4.5, 5.5) to (3.9, 5.6). Tried (4.0, 5.5):
   no hole in one anywhere (the skill shot gone); (4.2, 5.4): the exploit
   remained (power 190+ 1-4 degrees right); (3.9, 5.6): full power at the
   cup no longer aces, a hole in one remains for a putt just clearing the
   corner at the right weight (a few cells of the ace map). Test added.
6. **The rival's colour never matches the human's.** BIRDIE's aqua is
   replaced by her accent (gold) for her ball's glow, turn pill, confetti
   and card name. 8 B.
7. **The aim guide runs to the cup** (at least 700 mm, at most the longest
   putt), banks drawn, so a bank shot can be planned before the meter. 48 B.
   Frames: `out/` aim captures on DOGLEG and WINDMILL show the second leg
   reaching the cup.
8. **Fine aim 8 -> 16 units** and the hint now says **HOLD A PUTT**.

Flash: 50,120 B before, 50,348 B after (84 B spare). Static RAM 17,560 ->
17,564 B. Host tests pass (UBSan, C++17), including the new `testBalance`.
look, gameplay, match, modes and holes scripts run; README GIF re-recorded
(636 KB).

## 4. Unresolved

- **PRO aces DOGLEG every time** in the study (1.0 average): the probe
  search finds the corner-clearing line exactly. A human sees the same line
  on the long guide, but needs the weight. If it feels unfair, raise PRO's
  minimum wobble (60 units) or make that ace narrower.
- **The AI is weak on THE CREEK and VOLCANO at every skill** (3.2-5.2 vs par
  3): its target is "the visible tile nearest the cup" and it does not plan
  round the guarding post or along the dry column. The ladder holds anyway.
- **Pars may be generous**: holes 4, 6 and 8 (par 3) are 2s for every AI
  skill. Whether humans see too many BIRDIE! banners needs a playtest.
- The iso aiming camera looks 420 mm ahead: the far end of a long guide
  (and the power ring) is off screen there; the strategy view shows it.
- The guide does not bank off posts (only fixed walls).
- On moving holes the rival still waits up to ~160 ticks (watching the
  windmill). The AI's cost per tick on the device is still an estimate.

## 5. Questions for a human playtest

- Is BIRDIE EASY (+3 a round in the study) beatable on a first round? Is
  CLUB (-1.5) a fair match for a practised player?
- Does the long guide make flat holes too easy, or just readable?
- Is the power meter's 4 units a tick (about 84 mm of roll a tick) fine
  enough for short putts?
- Is fast-forward on A discoverable from the "HOLD A: FAST" line?

## 6. Kit proposals

- `rivals`: a helper for "this rival's colour against the human's" (the
  human is AQUA in several games and BIRDIE is AQUA); every game against
  BIRDIE has the same clash unless it does what `playerColour()` does here.
- (Carried from NOTES.md) moving segments and kinematic balls in `phys`, a
  per-ball external acceleration hook, `phys::cast` returning the segment
  index, an ortho tilted camera helper in `view`.

## 7. Sizzle pass

Frames: `tools/scripts/sizzle.txt` (`chgame run tools/scripts/sizzle.txt
out/sizzle`): a fresh power-on into play, the prompts, a tap that does not
putt, the charge prompt, the putt's pop, a wall knock, and the hole in one's
rainbow. EASY's pull: `tools/tests/build/test_golf.exe assist`.

### Event -> feedback

| Event | Particles (kit `pop`) | Other |
|---|---|---|
| hole in one | **rainbow** 28 + ring at the cup, then a **rainbow** firework (12) every 12 ticks for 160 ticks | banner, strobe, white flash, shake 16, hitstop 5, LED party, ACE jingle |
| eagle / birdie / par in the cup | **rainbow** 26 / 22 / 18 + ring | banner (rainbow / gold / cyan), jingle, hitstop 5 |
| bogey or worse in the cup | the ball's colour, 10 | red banner, BOGEY |
| round won | **rainbow** fountain (30) | rainbow banner, strobe, LED, WIN |
| round lost | none | "LOST BY n" (red), LOSE, the rival's face and word |
| bumper | hot 8 | shake 5, flash, hitstop 3 |
| windmill swat | gold 6 | shake 4 |
| wall knock | white, 2-4 dots by speed | WALL pitched up by impact speed; shake on a hard one |
| putt | white, 2-5 dots by power | PUTT pitched up by power; a shake over power 200 |
| splash | aqua 12 | banner, shake 8 |
| lip-out / hop | white 6 / 4 | banner + shake (lip-out) |
| stopped within 300 mm of the cup | none | "SO CLOSE!" (cyan, short, no sound: weaker than a drop) |
| sand, pad, tunnel in/out | peach 3, pink 4, violet 6, aqua 6 | sounds as before |

### Newcomer findings

- **Time to fun**: A on the title, A on the menu (the cursor starts on
  PLAY!), A on the versus card (after 21 ticks), A on the hole card (after
  11): four presses, ~35 ticks at the quickest, unchanged; nothing to cut
  that would not drop a screen. A fresh save now starts on **EASY** (was CLUB).
- **The first tap**: before, a tap of A putted at power 4 (a dribble, a
  stroke lost); the hint said HOLD A but nothing answered the tap. Now, until
  the human's first real putt, a release within 8 ticks is not a stroke: a
  DENY blip and the hint flashes.
- **Prompts**: AIM shows `<> AIM   HOLD A TO PUTT` in gold for the first two
  putts (then the full line in grey); CHARGE shows `LET GO OF A TO PUTT` above
  the meter for the first three putts. Frames: `out/sizzle/s05`, `s07`.
- **EASY assist** (human ball only, `golf::assist = 16`; never on CLUB/PRO,
  never for the AI or two players): the cup's pull reaches 64 mm further and
  pulls 34 instead of 18; the meter swings at 3 a tick instead of 4.
  Sloppy putts sunk (BUMPER ALLEY, 300-800 mm, up to 16 deg off, 45% short to
  15% long): **640 -> 857 of 1014**. Full power at the cup still loses
  (56 vs 59 strokes, par 25) and still does not ace DOGLEG; `testAssist`
  checks both. Tried 24: 911 sunk, kept 16 so a missed line still misses.
- **Punch**: hitstop on the drop; pitched putt and wall sounds; wall pops;
  near-miss banner.
- **Losing**: the banner now says by how much ("LOST BY 3"); A plays again.

### Flash

50,348 B before. Migration to pops: +28 B. Savings: the AI's swing used
`fx::ease` (a cubic table): a quadratic ease-out, -92 B; `golf::scaleV` and
`golf::nearest` divided in 64 bits, which pulled in libgcc's `__divdi3`:
rewritten in exact 32-bit maths (same results: `test_golf.exe stats` output
identical before and after), **about -1,370 B**. After everything: **49,532 B**
(900 B spare). Static RAM 17,580 B.

### Kept / reverted

- Kept all of the above. Tried and dropped while flash was tight: removing
  the pause menu's VIEW row (24 B) and a shorter charge prompt; not needed
  after the `__divdi3` saving.
- The long slow-motion creep at the cup (2-3 s on DOGLEG's ace) is unchanged:
  the same with and without the pull (105 vs 129 slow frames).

### Playtest

- Is the EASY pull noticeable but not cheap? Does a first-timer read `LET GO
  OF A TO PUTT` in time?
- Do the rainbow fireworks over the hole in one read as the high point, and
  the birdie's smaller rainbow as a step below it?
