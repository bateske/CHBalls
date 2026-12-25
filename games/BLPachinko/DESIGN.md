> Current gameplay is solo: HIGH SCORE and 120-second TIME ATTACK, with personal bests per machine. Rival selection, difficulty, versus screens and opponent scores have been removed. Rival references below describe the historical design.

# BLPachinko: the design pass

Method: [docs/design-method.md](../../docs/design-method.md) (Schell's lenses,
abagames' refinement loop and simple-policy balance). All numbers below come
from the host tests (`chgame test` modes `map`, `left`, `econ`, `ladder`, see
NOTES.md) or the simulator (`tools/scripts/*.txt`, `say H`).

## 1. Classification

| | |
|---|---|
| Core verb | set the knob (aim) and hold fire; swing the knob when the board changes (FEVER, open wings) |
| Moment-to-moment intent | see below |
| Structure | real time, solo against a rival's score. HIGH SCORE: from 100 balls, cash out above the rival's target or go bust (2-6 min). TIME RACE: 120 s, most balls wins against a rival's simulated run |
| Skill vs chance | chance: the reels (FEVER 1 in 12 spins), nail scatter. Skill: the aim (which pocket a ball can reach), swinging right for a FEVER, hunting the gate and swinging back left for the wings |
| Head vs hands | head 60 % (which zone now: spins, gate, tulip), hands 40 % (fast swings at the right moment) |
| Competition | asymmetric: the rival is a score to beat (HIGH SCORE) or a pace-setter ticking beside you (RACE) |
| Play type | alea first, agon second; table/arcade game |
| Key moments | the ball wobbling into the start pocket; REACH (the last reel crawls); FEVER and the swing right; the tulip swallowing balls; crossing the goal / the last seconds of the race |

**Intent sentence.** *Steer a stream of silver balls down the left road into
the start pocket and feel the hope rise as the reels crawl to a REACH; when
FEVER hits, swing the knob right and pour balls into the open tulip.*

## 2. Lens and stage findings

Before = the game as found (commit 307cd08); after = this pass.

| Lens / check | Before | After | Evidence |
|---|---|---|---|
| Skill vs Chance: does the knob (the only control) matter? | **No.** Start pocket 1.4-9 % at every power (noise); open tulip 50-66 % at every power; `econ`: never touching the knob (power 60, the default) was the *best* policy (reach 250: 40 %) | **Yes.** Left zone 13-15 %, right zone 0.2-2 %; tulip 0-3 % left, 74-86 % right | `map` before/after; `ladder`: never touching the knob wins 0 % of high-score games |
| Control / Transparency: does the knob do what it says? | **No.** Power 0-40 all refunded ("FOUL"), refund pockets at 120 and 160; balls came down between x 70 and 210 only, scrambled by the top nails (sd 70-80 mm right of 140); the drop mark claimed 18-136 degrees, i.e. the far right | **Yes.** Every power plays; drop point 80-311 mm, monotonic, sd 12-44; the mark is drawn from the measured `dropX` (host test: within 16 mm) | `map` entryX/sd; `testClear`, `testAim` |
| Flow / Feedback: how long from a knob change to its result? | 3-4 s to reach the nails, 7-10 s to reach the start pocket, balls lived 12-15 s (most of it crawling along the roads) | ~1 s to the nails, ~3.3 s to the start pocket, life 5-6 s | `map` entryT / flight / life; road heat map: 57 % of ball time on the roads before |
| Meaningful Choices / Triangularity | none (one setting is as good as any) | safe: aim left for spins; risky: aim far right for the gate, then swing left into the open wings (higher variance, higher win rate); forced: swing right in FEVER | `ladder`: gate hunting 65-77 % vs 43-61 % aiming left only; race q75 160 vs 126 |
| Simple play loses | **No** (default power won most) | never touching the knob: 0 % high score, 10-34 % races; holding it right: 0-1 % / 5-11 % | `ladder` |
| Rivals form a ladder | targets 225-348 but reach rates flat; race ticker 72-123 regardless of the board | race: a player aiming well wins 65 % vs EASY, 42-54 % vs CLUB, 39-47 % vs PRO; first-timer 63 / 39-52 / 33-41 %; high score slopes less (see unresolved) | `ladder 300` |
| Expected Value / Chance: hope or frustration? | FEVER 1 in 16 spins, a REACH 1 in 3.4 but only 1 in 5 came good; one FEVER every ~250 balls decided a session | FEVER 1 in 12 spins, two short rounds (SUPER five): a REACH comes good 1 in 3, ~2 FEVERs a race; more, smaller swings so the aim decides more | `testReels`, `ladder` |
| Goals / Rules readable from the screen | the knob's meaning unreadable; no prompt that FEVER wants a different aim (it did not) | gauge zones (gold = start pocket, red = tulip) in both HUDs; drop mark coloured by zone; AIM RIGHT >> in FEVER, << AIM LEFT when the wings are open; GOAL! HOLD B when over the target | look.txt frames `aimright`, `playtop`, `tuliptop` |
| Judgment: does the result say how well you played? | score, peak, fevers | + START 1/N (balls per start: your aim) | look.txt `over` |
| Moments: is each key moment as big as it can be? | the REACH banner covered the crawling reel for its first 70 ticks | REACH banner under the reels; the crawl stays visible | frames before/after (p4 `f120`) |
| Dead time | slow motion at the start pocket fired whenever a ball wobbled there (every ~7 s at the new start rate) | only when no spin is turning or held (the ball is the hope): ~4 a minute | `say H` slowmos over 3 min of `C 40` play |
| Input is immediate | yes (A fires on the next free tick; the knob reads held buttons every tick, hitstop included) | + UP/DOWN swing 9 a tick (40 -> 210 in ~20 ticks) | p5 `swing` |
| Strongest feedback on the most important event | FEVER: hitstop, shake, flash, rainbow banner, fountain, LED: yes | unchanged; crossing the goal now gets a banner and a chime | |
| Every failure readable | bust and time-up banners: yes; refunds ("FOUL") were unexplained | no refunds any more | |
| Spectation | rival is a ticker with a FEVER float | unchanged | |
| Modes | pause, view toggle: clear | unchanged | |
| Accessibility | press A and hold: yes | yes; the default knob (60) is in the start pocket zone | |

## 3. Revision log

Each change was measured with the same seeds (`map` seeds by power,
`econ`/`ladder` seeds by session).

1. **The top of the board cleared (`TOP_CLEAR`).** *Observation:* the drop
   point did not follow the knob (entry x 79-109 for power 40-140, then
   156-207 with sd 70-90). *Cause:* the lattice's top rows sat right under
   the rail, scattering every ball where it left the arc. *Options:* fewer
   top nails; a smoother rail; remove nails above y 372. *Change:* no nails
   above 372 mm. *After:* entry 74 -> 283 mm monotonic, sd 8-41.
2. **Time scale x2.5.** *Observation:* 3-4 s to reach the nails, 7-10 s to
   the start pocket. *Options:* x1.5 (tried: life 13 -> 9.5 s, entry 2-2.8 s;
   not enough, superseded), x2 with sub-steps 6 (first try scaled the rail
   drag per sub-step wrongly, ARC_DRAG 28: 267 refunds at power 60; fixed to
   19), then x2.5 (kept: G 75, VMAX 7500, launch 4250 + p * 2875 / 255,
   thresholds scaled). *After:* entry ~1 s.
3. **Launch range remapped.** Power 0 now clears the rail (the refund zone
   was 18 % of the knob) and 255 reaches the gate side. `testWeak` became
   `testClear` (no refunds at power 0).
4. **Roads made rails (`ROAD_DX` 9 instead of 12).** *Observation:* life
   still 7-9 s; 57 % of ball time on the roads (dump histogram). *Cause:*
   nails 12 mm apart let a ball sink and climb out of every gap. *Change:*
   9 mm apart. *After:* life 5-6 s, flight to the start pocket ~3.3 s, the
   start pocket 1 in 7 (was 1 in 11-20). The pin-spacing test now allows
   9-10 mm pairs (the rails).
5. **The tulip moved to the right, the right road reversed.** *Observation:*
   the open tulip caught 50-66 % at every power and the start pocket was fed
   from both roads: no zone meant anything in FEVER. *Options:* keep the
   tulip and accept no FEVER skill; make the right road feed the tulip at
   the centre; move the tulip to the right (the real machine's right-shot).
   *Change:* tulip at (362, 140) under a right road that runs outward; the
   bottom-centre pocket takes the old tulip's place (pays 2). *After:*
   tulip 0-3 % aiming left, 74-86 % aiming right. *Reverted inside this
   step:* a V-shaped lid trapped balls against the wall (2 stuck balls at
   every power in `testBoard`); the lid is now one slope, high at the wall.
6. **Wings: wider and longer.** Start pocket wings 7 -> 11 mm, 4 -> 10 s. The
   wings were invisible in play (+6 % at best); now 30 % vs 14 % (twice).
   *Reverted:* widening the gate (6 -> 12 mm) cut gate passes (its posts
   pushed nails away). *Tried:* moving the gate to (278 or 300, 296) to give
   it its own aim; at 278 it was fed from power 60-190, overlapping both
   zones; kept the original far-right spot (passes 60-90 per 100 balls at
   power 230-250, rare elsewhere). (That measurement first had a counting
   bug: only the first pass while the wings were open counted; `map` now
   holds the wings shut.)
7. **Economy.** Steps, each measured with `econ` (300 sessions):
   bottom pocket pays 6 -> 3 -> 2, side pockets 3 -> 2, start pocket 3 -> 2,
   tulip 5 -> 4 a ball, FEVER bonus 30 -> 20 -> 0, FEVER odds 1/16 -> 1/24
   (with REACH 1 in 4) -> **1/12 with 2 rounds (SUPER 5)**. Rationale for the
   last step: in a 120 s race one FEVER (Poisson mean ~1) decided the result
   (race win % of a careful player vs a careless one: 49 vs 47 against EASY);
   more, smaller FEVERs let the aim show (65 vs 63, and 0-34 % for a player
   who never turns the knob). Final: a careful player returns ~0.95-1.0 a
   ball, a first-timer ~0.85, never turning the knob ~0.62.
8. **The rival ticker rewritten** on the measured odds (start pocket by
   skill 1 in 16 .. 1 in 9, other pockets 2, FEVER 1 in 12 spins, tulip
   catch 56-79 % by skill, 6 balls a round). *Reverted:* the first
   calibration (start 400 + 4 * skill, other pockets 1 in 6) made EASY-far
   rivals bust (median 7) so a player who never turned the knob beat them
   57 % of the time. Targets: 120 + 3/4 skill + nerve/16 (182-317).
9. **The screen tells the aim.** Drop mark from `dropX`, coloured by zone;
   gauge zone stripes; AIM RIGHT / AIM LEFT prompts; GOAL! HOLD B banner;
   REACH banner moved under the reels; START 1/N on the result; machine
   view's FEVER camera pulled onto the tulip's new spot.
10. **Controls.** UP/DOWN swing the knob 9 a tick (fine aim stays on
    LEFT/RIGHT: 1, then 1 every other tick, then 3).
11. **Slow motion only when it matters** (no spin turning or held).
12. **The computer (`C`) aims RIGHT in a FEVER**, so scripts play FEVERs
    properly; match.txt plays at 40 (the start pocket) instead of 60/230.

Flash: 46,732 B -> 47,436 B image (sections 46,368 -> 47,070), RAM
17,292 -> 17,300 B. Estimated render: 10-16 ms avg in both views (perf.txt).

## 4. The ladder now (`ladder 300`)

Win % high score / race. EASY far = NANA (skill 80), home = PIXEL.

| | EASY far | EASY home | CLUB far | CLUB home | PRO far | PRO home |
|---|---|---|---|---|---|---|
| never turns the knob | 0 / 34 | 0 / 20 | 0 / 21 | 0 / 14 | 0 / 15 | 0 / 10 |
| holds it right | 1 / 11 | 0 / 7 | 0 / 9 | 0 / 5 | 0 / 6 | 0 / 5 |
| first-timer (default knob, right in FEVER) | 56 / 63 | 48 / 47 | 52 / 52 | 43 / 39 | 47 / 41 | 38 / 33 |
| aims the start pocket | 61 / 65 | 53 / 51 | 57 / 54 | 48 / 42 | 52 / 47 | 43 / 39 |
| ... and hunts the gate | 77 / 70 | 74 / 59 | 76 / 62 | 70 / 49 | 73 / 53 | 65 / 40 |

(The policies react after 20 ticks and turn the knob 3 a tick.)

## 5. Unresolved findings

- **The cash-out decision is trivial** in HIGH SCORE (cash out as soon as
  you are over the target), and because a good player's return is near 1,
  reaching a target is bimodal: the high-score ladder slopes only ~15
  points from EASY to PRO. Options for a later pass: score the margin
  (a win over target + N earns a star), or a fixed ball budget. Not
  changed: it is a rule change worth a human playtest first.
- **Fine aim inside the left zone matters little** (start pocket 13-15 %
  from power 20 to 60; 12 % at 70-80). The zone matters a lot. A narrower
  sweet spot (a gap in the left road) was considered and not tried.
- **Gate hunting may be too strong** for a perfect hand (65-77 % vs 43-61 %).
  A human swinging back takes longer; playtest.
- **Device physics time** with 6 sub-steps is estimated (~1.5-3 ms a tick,
  fewer balls live than before), not measured on a board.
- The machine view (the saved default) shows 3-px balls; the aim reads
  better in the strategy view.

## 6. For a human playtest

- Is the AIM RIGHT prompt noticed in time, and is UP to swing discovered?
- Does the game feel too fast now (balls ~5 s) or still floaty?
- Is 1 FEVER in ~12 spins (two rounds) still "big", and SUPER FEVER bigger?
- Does gate hunting feel like a skill or a chore?
- Should the strategy view be the default for a first game?

## 7. Kit proposals

- A "standing board" solver (gravity in the plane, many balls, fixed circle
  colliders found by band, a sub-step count, rails as close nail rows) as
  `phys::Board`: Pachinko's `physics()`; pinball, skee-ball or plinko could
  share it.
- A host-test harness for simple and skilled policies with a reaction delay
  and a slew-limited control (`econ`/`ladder` in test_pachi.cpp): every game
  could measure "simple play loses" and its rival ladder the same way.
- `view` helpers used here: an arc / tombstone fill through `view::poly`
  and the projected screen box of a world rectangle (the reel display).
- Deferred saving (store in render after gfx_wait): Pool calls
  `savegame::store()` from `update()`, which may hit the same chunk scratch
  BUG.

## 8. Sizzle pass

The collection's signature particle (the kit's `pop`: round dots born 3-4 px
with a white flash, shrinking to a speck) replaces Sizzle's particles
(`SIZZLE_NO_PARTICLES` in Fx.h). Rainbow is kept for the jackpot side of the
machine: FEVER, the tulip paying, crossing the goal, the win.

### Event -> feedback

| Event | Pops | Other |
|---|---|---|
| FEVER (3 alike) | **rainbow** 20 + ring from the reels, rainbow fountain 8 (SUPER: rainbow 28) drawn over the banner | hitstop 6, shake 16, flash, rainbow banner (`FEVER xN!` for the 2nd+ of a game), LED party |
| Tulip catch in FEVER | **rainbow** burst 8; the round's 6th ball a full **rainbow** 16 | shake 3 (8 on the 6th), +4 float |
| Tulip opens (ROUND n) | **rainbow** burst 12 at the tulip | gold banner, chime |
| FEVER ends | **rainbow** fountain 24 | +N BALLS banner, win jingle |
| Over the goal (HIGH SCORE) | **rainbow** 16 at the goal readout | GOAL! HOLD B banner, LED party |
| Win | **rainbow** 14 + fountain 14 | rainbow banner, strobe, LED |
| Start pocket | gold burst, 6 + 3 per spin already held (escalates) | shake 4; in slow motion IN! banner + shake 6 |
| Other pockets | aqua burst, 3 + payout dots | +N float |
| Gate | magenta burst 8 | WINGS! float |
| REACH | aqua burst 8 at the reels | banner under the reels, strobe |
| REACH that misses | none | SO CLOSE! float (much weaker than a win) |
| Hard nail hit | one white 2 px speck (at most one every 3 ticks, with the pitched tick) | |
| Payout pouring | white/chrome 3 px dots falling from the tray | tick |
| Rival FEVER (race) | rival-colour burst at the ticker | FEVER! float |
| Loss within a fifth of the mark | violet burst 8 | SO CLOSE! banner instead of YOU LOSE |

The pool holds 40 dots (a rainbow of n is n + 12), so the FEVER, win and
SUPER bursts are sized to fit it.

### Newcomer findings (simulator, `tools/scripts/sizzle.txt`)

- Time to first action: 3 presses (title A, menu cursor already on PLAY!,
  versus A) before and after; the versus card now takes A after 10 ticks
  (was 20). Power-on to the first ball: ~60 ticks (was ~70). Fresh saves
  start on EASY (was CLUB; default only, layout unchanged so no version bump).
- First spin: ~4 s of fire; first FEVER: before, 1 spin in 12 (median about
  50 s of play); after, on EASY the first spin of every game is rigged to
  come good (**beginner's luck**), so a newcomer sees REACH -> FEVER -> AIM
  RIGHT about 8-9 s after the first press (`say H`: FEVER at ~500 ticks).
- Prompts: "HOLD A TO FIRE" until 1.5 s of fire (per power-on), then
  "<> AIM THE BALLS" until the knob is touched or 10 s of fire; they share
  the AIM RIGHT / AIM LEFT slot, which takes priority.
- Every press answers: the knob clicks on the press and chimes (pitched by
  zone) crossing into the gold or red zone.
- Forgiving: holding B no longer cashes out below the goal (a sure loss
  for a button-masher); the pause menu still has CASH OUT; the strategy
  view's CASH lamp blinks gold only once over the goal.
- Losing: SO CLOSE! when within a fifth of the target / rival; A again
  straight from the result (unchanged).

Beginner's luck on the ladder (`ladder 300 1`, EASY columns only; CLUB and
PRO are unchanged because the rig is EASY-only): first-timer 56/63 -> 74/78
(far), 48/47 -> 62/65 (home); never turns the knob 0/34 -> 0/44 and
0/20 -> 0/26 (still loses both modes). The host tests still pass unchanged.

Removed: the "FOUL" refund float (no power refunds since the design pass).

Flash 47,436 -> 48,312 B image.

Playtest: is beginner's luck noticed as luck or as rigging after a few
EASY games? Is the "HOLD A" prompt read before people mash? Is the FEVER
rainbow big enough on the device, or should the kit pool grow?
