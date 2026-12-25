# BLBowl: the design pass

The review this game went through, following
[docs/design-method.md](../../docs/design-method.md). Evidence comes from the
simulator (`tools/scripts/*.txt`, the driver's `trace` and `game`) and the
host test's analysis modes (`tools/tests/test_bowl.cpp`, header). Times are
in 60 Hz ticks.

## Classification

| | |
|---|---|
| Core verb | line up and release: stance, aim, hook, then power and the release press |
| Moment-to-moment intent | see your line bend into the pocket, hit the mark, and feel the rack explode |
| Structure | turn-based, alternate frames; 10 frames (or 5); the higher total wins |
| Skill vs chance | skill: choosing a line, timing two presses; chance: none in the rules, the pin action is deterministic but chaotic |
| Head vs hands | head: line, hook and pace for the strike, a new line for each spare; hands: power timing, release press |
| Competition | symmetric; the rival is a pace-setter you can watch and a score to beat |
| Play type | agon, physical sport sim |
| Key moments | the hook biting at the break point; impact; STRIKE (and doubles, turkeys); the split picked up; the tenth frame |

**Intent:** every ball is a plan (where to stand, how much hook) and a
timing test (power, then the release on the mark), and a well-executed hook
into the pocket is the most reliable way to make the rack explode.

## Findings

Lens and stage questions, answered from the game as it played at the start
(before) and where a change moved the answer (after).

| Question | Answer | Evidence |
|---|---|---|
| Simple play loses (max power, aim straight, repeat a line)? | **no** (before) / yes (after) | A straight ball (hook 0) ignores power, and the stance and aim persist, so one found line repeats exactly: x 100, through the 1-2 pocket, struck **23 of 25** over power 167-215 (`leaves 100 0 -60 191`). Best straight cell 92% vs the hook's 46-69% (`carries`). After: the release press at CLUB, +-2 ticks: the same line 7/25, a hook through the 1-3 pocket 16/25 (test). |
| Is the hook (the game's signature) worth using? | **no** / yes | Before: straight 92% best, hooks 46-69% (power +-24). Fixed power: the hook's pocket is ~3x wider (`pocket`: 7-9 strike crossings in 5 mm steps vs 2-3), but its line moves ~2 mm per power unit. After (`acc`, best line, power +-8, release +-2 ticks): CLUB straight 68%, hook 2 84%; PRO 60% vs hook 3 80%; EASY 96% vs 76% (straight stays the beginner's friend). |
| Does the press act on the next tick? | yes | Every phase change on `justPressed`; the release rolls the same tick. |
| Fine aim possible, coarse aim fast? | **no** / yes | Aim moved 4 units a tick from the first held tick: a 3-6 tick tap moved 12-24 units, 21-42 mm at the pins, wider than the straight pocket. After: a tap is one step (aim 3 units = 5 mm at the pins, stance 9 mm), a hold waits 11 ticks, then runs 3, 10, 24 units a tick (full sweep ~1.2 s). |
| Every failure readable? | partly / yes | GUTTER!, SPLIT!, MISS!, N PINS were shown; a slow ball (power < 32) **died on the lane** at ~14 m (v^2/2a with speed 17000, decel 40) after 7 s and said MISS!. After: every power reaches the pins (speed floor 20000); a pulled or pushed ball says EARLY / LATE / GOOD / PERFECT at the release. |
| No dead time? | **no** / better | Rival's ball before release: 149 ticks (think 26, walk 67, power 56), RESULT 91 not skippable on the rival's turn (`trace`, timing.txt). After: 98 ticks, A bowls it at once (next tick), holding A runs the rival's roll 3x up to the impact (180 -> ~95 ticks), a gutter ball runs 3x, A skips any RESULT after 25. A whole game vs BLAZE with the human's balls bowled at once: 12,640 ticks (3.5 min) without skipping. |
| Spares need a new line, strikes the old one? | friction / yes | The line stayed where the spare left it, so every frame began by walking back to the strike line by eye. After: each bowler's last first-ball line comes back on a fresh rack; spares start from it. |
| Rivals form a ladder? | yes | Mean ten-frame games, 40 each (`policies`): BLAZE EASY 121, CLUB 146, PRO 203; far-from-home rivals 94 / 111 / 137. Modelled humans (`humans`): a novice (pocket +-60 mm, power +-24, release +-3) ~155 beats every EASY rival; decent (+-30, +-12, +-2) ~195-205 meets PRO BLAZE; skilled (+-12, +-8, +-1) ~245. Unchanged. |
| Rivals distinct? | yes | Hook 1 + power/90, pace 140 + power*100/255: NANA rolls slow with one board of hook, BLAZE and PIXEL fast with hook 3. |
| Goal of the shot readable? | yes | Path to the pins (EASY), the break point (CLUB), the arrows (PRO); pin diagram; FRAME / BALL. |
| Rules the screen never shows? | one / no | The release press: shown by the gold mark, the moving marker and "A ON THE GOLD MARK". |
| Modes clear? | **no** / yes | A did nothing on the rival's turn, and after the change does something: the panel now says "A GO". |
| Strongest feedback on the most important event? | yes | Strike: rainbow banner, fountain, strobe, jingle, LED; streak names grow (DOUBLE, TURKEY, HAMBONE, N-BAGGER). Impact: hitstop 3-5, shake, flash, crash. |
| Interest curve: hook, rising stakes, climax? | partly | The versus card hooks; the tenth frame has its bonus balls but no special stakes display (open). |
| Spectation: rival's turn worth watching and short? | yes (after) | The rival walks to its line and its path is shown; 98 ticks before release, skippable. |
| Is the toy fun? | yes | Pins wobble, fly, sweep neighbours; the pin cam's slow motion on close calls. |

## Revision log

1. **The release press (kept).**
   *Observation:* a straight ball repeated on one found line struck 23/25
   regardless of power timing; straight balls beat hooks (92% vs <= 69%).
   *Cause:* the human's line is perfectly repeatable (stance and aim
   persist, no release error) and power changes only the hook, so a
   straight ball has no execution test at all, and the narrow straight
   pocket is hit every time. The rivals already carry release noise.
   *Options:* (a) re-tune the pin physics so angle carries better (tried,
   below, no lever found); (b) curl in proportion to speed so the hook is
   as repeatable (tried: hooks +5-10 points, straight unchanged, and it
   flattens the EASY "release when the path hits the pocket" moment);
   (c) a release press after the power press, the classic three-press
   swing, whose error turns the line (chosen: one existing bar, one button,
   an execution test for every style, and the hook's wider pocket then pays).
   *Change:* after power, a white marker runs back along the power bar at
   6 units a tick to a gold mark; A on the mark rolls the line as aimed,
   each tick early pushes it right and late pulls it left by 4 / 6 / 8 angle
   units (EASY / CLUB / PRO, `bowl::pull`), 6 ticks past the mark it rolls
   by itself. Floats PERFECT / GOOD / EARLY / LATE. *Evidence:* above
   (test `testRelease`, `acc`). Flash +520 B.
2. **Speed floor (kept).** Power < 32 died on the lane after 7 s. `speedOf`
   is now 20000 + p * 18000 / 255 (was 17000 + p * 21000 / 255): the
   softest ball reaches the pins. AI rates unchanged within noise (skill
   245: 34/60 strikes vs 36/60; host tests pass).
3. **Dead time on the rival's turn (kept).** Think 26 -> 12, walk 50 -> 36
   ticks of easing (ends at 44), power fill 4 -> 6 a tick: 149 -> 98 ticks.
   A bowls the rival's ball at once; holding A runs its roll 3x until the
   impact; gutter balls run 3x for everyone; RESULT skippable on either
   turn. "A GO" on the rival's panel.
4. **Fine aim (kept).** Tap = one step (aim 3, stance 9 mm), hold waits 11
   ticks then 3/10/24 (aim) or 9/9/18 (stance) per tick.
5. **Strike line memory (kept).** A fresh rack restores the bowler's last
   first-ball line (stance, aim, hook).
6. **Hint contrast (kept).** The 3D view's POWER / release / rival hints
   draw with an ink shadow over the dithered band.

Reverted (tried in a scratch copy of Bowl.cpp, measured with `carries`:
best and mean strike % over stance x tx at power 200 +-24; none reached the
game):

| Attempt | Straight best | Hook 2 / 3 best | Verdict |
|---|---|---|---|
| baseline | 92 | 46 / 53 | |
| ball mass 48 / 90 | 76-92 / 92 | 46 / 38-46 | no lever |
| restitution 130 / 200 | 84 / 100 | 53 / 38-46 | no lever |
| sweep reach +5 / +40, topple 500 / 1000, fly 3000 / 20000 | 84-100 | 46-53 | no lever |
| deck curl x0 .. x4 (the hook's "drive" through the pins) | 92 | 46-53 | no lever |
| extra ball deflection, whole / lateral, x1.5-x3 | 92 (or all collapse) | 15-46 | worse |
| deflection by revs (straight deflects more) | 92 | 38-46 | no lever |
| pin-pin damping 0.5-0.9 | 53-92 | 30-46 | everything carries less |
| curl in proportion to speed | 100 (T 0) / 76 (T 2) | 76-80 (T 2) | helps the hook a little; kept the simpler (c) |

The straight ball's strong spots are robust chains (the ball takes 1 and 2
itself, the head pin takes 3, 5 and 8): only execution error closes them.

## Unresolved

- The tenth frame has no special stakes display ("needs 2 strikes to win");
  the totals only count known bonuses. Not added: a new display for one
  moment, flash is tight (1,072 B left).
- A slow ball (power < ~60) crawls 4-7 s to the pins; it is the player's
  choice and readable, but slow. Fast-forwarding it would hide the hook.
- The scoresheet after every round holds 150 ticks unless A; it is the
  visible progress, kept.

## Open questions for a human playtest

- The release window: 6 meter units a tick, error 4 / 6 / 8 angle units a
  tick (EASY / CLUB / PRO). Is +-1 tick (GOOD) achievable for a
  first-timer, and does LATE / EARLY read as the cause of a miss?
- Is the third press welcome on EASY, or should EASY forgive more (K 2)?
- Does restoring the strike line on a fresh rack ever surprise anyone who
  wanted to keep the spare line?
- Is "A GO" discoverable enough for skipping the rival's turn; is holding A
  to speed the rival's roll found at all?

## Kit proposals

- `phys::Params` with separate ball-pin and pin-pin restitution: the one
  knob that would let a game tune carry without touching the ball's bounce.
- A Hud "swing bar" (power fill, a mark, a returning marker, the press's
  offset in ticks): golf, skee-ball and shuffleboard could share the
  three-press swing.
- The earlier proposals in NOTES.md stand (Pins module, `phys::predict`,
  `lookAt`, the non-uniform top mapping).

## Sizzle pass

Particles moved to the kit's pops (`SIZZLE_NO_PARTICLES 1` in Fx.h; Sizzle
keeps the banners, floats and shake). Evidence: `out/cap2` (impact and
strike frames), `out/perf*` (release floats), `out/mash` (a masher's first
ball), all from scratch scripts in `out/`.

| Event | Pops | Other feedback |
|---|---|---|
| STRIKE (and its streak names) | **rainbow**: `pop::rainbow` + `pop::fountain(28)` on the pin deck | rainbow banner, strobe, jingle, LED party |
| Win / new best | **rainbow** `pop::fountain(30)` | rainbow banner, strobe, win jingle |
| Spare / split picked | **rainbow**, small (`pop::rainbow` 12) on the pin deck | cyan banner, spare sound |
| Impact | white 8-14 + hot 4-8, speed 28-40 by impact speed | hitstop 3/5, shake 8/14, flash, crash pitched lower for the hard hit |
| PERFECT / GOOD release | gold 8 / aqua 4 at the float | float text |
| Pin hits the deck | aqua 2 | clack |
| 9 on the first ball | none | gold banner "SO CLOSE!" (weaker than a spare) |

Newcomer findings (A mashed from the menu, sim):

- Path to the first roll: title A, menu A (cursor starts on PLAY!), versus
  A, then A stance, A aim, A power, A release: 7 presses. Versus skippable
  after 10 ticks (was 20).
- **The masher's first ball crawled.** The power meter started at 0, so A
  mashed 3 ticks in rolled power ~12, then an early release at accT ~15 pulled
  the line ~60 angle units: the ball was still rolling at 6 mph 4 s later
  (`out/mash`, before). After: the meter starts at 120 rising (a soft ball is
  still on the downswing), and on EASY the release error saturates at 3
  ticks (`bowl::pull`): the same mash rolls 14 mph, reaches the pins in ~2 s
  and took 7 pins.
- A fresh save starts on **EASY** (was CLUB): the path is drawn all the way
  to the pins, and the release pulls least. No save layout change.
- Prompts: every phase already had its keys at the eye (STANCE `<> STANCE /
  A OK`, AIM, `A POWER`, `A ON THE GOLD MARK`, `A GO` on the rival's turn);
  kept as they are (flash).

Kept: all of the above. Host tests pass unchanged (the EASY clamp only
touches presses beyond +-3 ticks; `testRelease` and `acc` use +-2 at CLUB).
`gameplay.txt` retimed (power press at 46, release 30 ticks later) for the
new meter start; it still strikes. Flash 49,976 -> 50,200 B.
