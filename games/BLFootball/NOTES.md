# GRIDIRON (BLFootball): notes

## Identity

The title is GRIDIRON (step a: the title screen, the menu, chgame.json,
the box art, the READMEs); the folder stays games/BLFootball. The shelved
parts bin games/BLGridiron (ID BLGR, not on the cart) is a different
sketch: the shipped game titled GRIDIRON is this one (BLFT).

Config prefix `BLFT_`, save magic `save::magic("BLFT")`, debug hello
`BLFT`. (The old game used `BLFB`, which belongs to BLFoos.)

BLFootball left the shared CHSports library on 2026-10-13:
- `tools/sports.py`, `tools/sports_sprites.py` and
  `tools/tests/sports_camera.py` no longer list it.
- The old source is in git (commit aaf2a89).

The title screen (the release polish): the cover's lettering (`Logo.h`, made
by `tools/logos.py`; `hud::logo`, also the menu's header) over the live
CPU-v-CPU play. The band behind it is dimmed to row 38, the camera sits
5 yd further downfield than in play so the passer is on screen at the
snap, and the wipe between plays passes under the lettering.

## Verifying

- `chgame test` (`test_game`):
  - the rulebook on hand-made results;
  - the matchup table: every call against every defense, 200 plays each,
    the CPU on both sides;
  - whole games: CPU against CPU, a button-masher, and scripted humans
    (`timer`: taps every 8 ticks, stops at a SET on him, B on the lock;
    `sprint`: B every 10, never stops (its points a game print as
    `zoomBot`); `drifter`: zigzags off the nearest foe);
  - `snapTest` (you keep the featured man through the snap), `tapTest`
    (free taps, TAP_CD, never over VMAX, the speeds by tick), `heavyTest`
    (90 % of top not before tick 45; at 1,500 the turf turns him, it does
    not brake him), `zoomTest` (the end-zone roll and the wall at both
    ends: no slam at 566 or 1,106, one BLAMMO at 1,248, the result and the
    score identical, settle twice the same hash), `faceTest`, `mashJuke`,
    the perfect juke, `straightTest`, `driftTest`, `kickCatch`,
    `flightTest`, the token's stagger, `determinism()` and
    `settleChecks()` (twice: CPU only, then a steering, tapping, drifting
    human), `tierShares()`.
- `chgame run tools/scripts/look.txt out/look`: every screen once (the
  pause menu is RESUME / QUIT; SELECT does nothing). Debug jumps:
  - `J K<r>` a kickoff (r: 1 means the human kicks);
  - `J O` / `J D` first and thirty at the 30, on offense / defense;
  - `J G` first and goal at their 3, on offense;
  - `J H` halftime; `J F` final; `J T` / `J M` the title (it restarts the CPU's
    play) / the menu.
  - `Y`: the nearest free foe winds up on the carrier now; `I <1-4>`: the
    next contact hits this hard; `Z`: the carrier's vy to 1,800 toward his
    goal (a tapped breakaway's speed, for zoom.txt and td.txt).
  - `H`: the state line. Its fields, in order: scr quarter clock poss down
    togo spot score0 score1 next phase carrier tick tier after(S) layers
    whistleS act(carrier) sound (the simulator's last sound: 5 THROW, 6
    CATCH, 7 BREAK, 11 PERFECT, 14 PILE, 15 DIVE, 16 LOCK, 17 ANKLES, 18
    LAND, 19 JUKE, 21 KICK, 23 TD, 28 BOOST (a tap under 900), 29 CHARGE,
    30 ZOOM2 (a tap to 1,400), 31 ZOOM3 (above), 32 SCREECH (the drift), 33
    BLAMMO (the wall), 34 BOUNCED, 35 LATE, 36 WHIFF, 37 SWAT, 38 KICKP (the
    perfect kick), 39 LAUNCH (the drift fired); the list under "The
    sounds"), then (appended, so the older indices
    hold) charge boost and your man's speed / 8 (field 20 from 0: the
    tap meter's old slot), the victim's act z x y gx gy (px; g his rest
    point), the hitter's act, your man's x y and the carrier's x y.
- `tools/scripts/pass.txt`: a human pass play, frame by frame: the read
  (the gold outline and white strobe, the lock-on corners, the arrow, the
  aim arc and its marching step, the others in CHROME), RIGHT switching
  all of it (a longer throw, a taller arc), the throw (THROW, no word),
  the ball growing and shrinking with its arced trail and its shadow, the
  half-speed catch; a throw across the field to the left receiver
  (cross_*: the arc bows up the screen); then a kickoff's big ball.
- `tools/scripts/ball.txt`: the ball. A kick return tapping every 10 (the
  zoom rising, the sizzle from none to rainbow, about 2,000 into the
  coverage); one tap, then B on the click: ANKLES; a press early in the
  wind-up: only a tap, no ANKLES; your linebacker tapping in.
- `tools/scripts/zoom.txt`: a QB run, UP and B every 10: the sizzle's
  tiers 1-5 (Z for VMAX), his feet about row 100 at VMAX; `perf zoom`.
- `tools/scripts/drift.txt`: the drift. A kick return's cutback (green, the
  ting at charge 24, rainbow, the boost and its trail), a rolled U-turn, a
  CPU returner's green on a cut, a QB's plant.
- `tools/scripts/hits.txt`: the dive duel (wind-up, lock, air, miss), a
  perfect juke, your perfect dive at the gold triangle (CLOSE, B every 8
  to close: the heavy linebacker never reaches the band on his job alone;
  26 px, the hop, the pile on the rest point), a head-on crush (`I 3`,
  your dive: CRUSH), a late hit (LATE at S38, 13 ticks after the
  whistle), a wrap from behind (`I 1`, the rider glued: the hitter's act
  9), a sack (straight back), a crush at the sideline (over the line, at
  rest on the track), frame by frame. Step w re-cut sections 4, 5, 6 and 8
  (the plays had drifted: a CPU teammate made the crush, no late man came,
  the wrap was head on, the sideline hit came 3 yards inside the line);
  each section's comment says what changed. A change to the engine moves
  them again: find the contact with `state` every tick (the tier field
  turns non-zero) before re-cutting.
- `tools/scripts/td.txt`: two touchdowns from the 3 (`J G`): a soft one
  (the glide at half speed, the roll about 5 yd deep, the spike where he
  stops, the banner low) and a slam (`Z` after the snap: the roll into the
  wall, BLAMMO, the tumble, RESULT held, the try with no BLAMMO! left);
  `perf blammo`.
- `tools/scripts/perf.txt` (`cal` + `perf`): estimated device frame times
  of the title (and its play's pile), the call, live play, the meter, the
  hit (contact, hitstop and tumble, the pile), the drift (green, charged),
  the flight and the pass (the read, the ball in the air); `perf zoom` and
  `perf blammo` live in zoom.txt and td.txt.
- `tools/scripts/gameplay.txt` (`chgame gif`): the README GIF, 900 KB of
  the 1 MB (239 frames, 15.7 s), every clip recorded every 3rd frame. Step
  w (the GRIDIRON pass) re-cut it as five clips of real plays from the
  jumps, no `I`/`Y`/`Z`: 01 the title's live play under GRIDIRON (the
  CPU's pass on the arced trail), the menu, the opening kickoff you
  receive (turned); 02 the pass, one play from `J O`: PASS, the read on the
  back, LEFT to the left receiver (the aim arc marching to him, its shadow
  on the turf), the throw (THROW), the big ball on its arced trail, the
  catch (CATCH), UP with B every 10 (BOOST), a broken tackle (DIVE, BREAK);
  03 the same play: the boosted run (ZOOM2, ZOOM3, the sizzle to rainbow;
  no green on the straight taps), the weave at about 1,400 (SCREECH twice,
  the green skid out to the sides and behind), straight again; 04 the same
  play: VMAX into the BOLTS' end zone (the huge checkered name, its O and L
  filling the view; the goalpost with its post and shading), the glide,
  TOUCHDOWN (TD), the wall at about 1,200: BLAMMO, the tumble, LAND, RESULT
  held; 05 defense from the bottom: `J D`, CLOSE against the CPU's QB run,
  the view turned, B every 8 to close, A in the band: DIVE, PERFECT (tier
  4), about 26 px, the hop, the pile (PILE). Sounds checked with `state`
  every tick of the recorded plays: 5 6 28 15 7 in 02, 30 31 32 32 31 in
  03, 23 33 18 in 04, 15 11 14 in 05. The juke clip (a QB run, B on the
  click: ANKLES) was dropped for the list above; hits.txt and ball.txt
  still show it, and it fits again (about 130 KB) if wanted. The frame
  numbers in the script are where those plays happen; a change to the
  engine or the CPU's calls moves them, so re-find each clip's frames with
  `state` (the sound field above) before re-recording. Over 1 MB: shorten
  a clip rather than drop the frame rate further.
- `tools/scripts/hit.txt`: one handoff into the defense, every frame.
- `tools/scripts/jitter.txt` then `python tools/jitter.py out/jitter`
  (`--detail` lists every mismatch): does the picture move as one? Eight
  tracks (a tapped QB run, your kickoff, a pass with its slow motion, a big
  hit with the camera's kick, a crush with the shake, a drift's clods, a run
  along the sideline, and (step c) a defensive play, turned: the tool
  reads the W line's flip and checks that frame turned back); `track NAME N` (tools/chsim/chdrive.py) keeps every
  frame's raw framebuffer and the simulator-only `W` line (world and screen
  px of every man and the ball, the pops' last scroll, hitstop, slow). The
  tool takes the field's motion from the turf flecks (the shift that lines up
  the most) and tracks on their own the five-yard lines, the hashes, the
  numbers and the sidelines: a static thing that steps unlike the flecks is a
  mismatch. Men and the ball (the hook's places, checked against their
  shadows in the pixels wherever a man stands clear: 0 off) must move by the
  field's step plus their own world motion in whole world pixels (`exact`),
  and never a whole pixel off their real motion (`visible`); the "you"
  underline with your man; the pops' scroll with the flecks. `still`: frames
  the picture scrolled while every man stood still (now only the kick's thud
  in a hitstop); `rocks`: a step on the screen undone within two frames while
  his run did not turn back (the carrier / everyone else). Must read 0 in
  every layer column, men and ball. Step w (the GRIDIRON pass's last step;
  602 frames, the hit, crush, drift and defense tracks turned): lines
  0/1820, hashes 0/13701, numbers 0/68, sidelines 0/85, pops 0/594, men 0
  exact and 0 visible of 3683, ball 0/0 of 122, still 12 (the defense
  track's 3 a hitstop's kick thud), rocks 1/22 (one CPU back's own +1/-1),
  cue 1/35: one false find, the "you" underline lying on a yard line's
  white row (the detector takes any 13 white px). The hook's places
  against the shadows: 0 off in every track.
- `python tools/trace.py CALL DEFENSE [seed]` (`--gif`): one play from the
  engine. `python tools/sprites.py` regenerates `Sprites.h` and
  `docs/sprites.png`; `python tools/mapsize.py` the flash by symbol.

## The matchup table (CPU against CPU, average yards)

Now (after s3 of the zoom pass: GRIP_CPU 12, the CLOSE safety at 7 yd,
the coverage step 2 %; `chgame test`, 200 plays a cell):

|  | CLOSE | DEEP | RUSH |
|---|---|---|---|
| PASS | 29.8 | 2.8 | 10.8 |
| HANDOFF | 1.3 | 4.0 | 0.8 |
| QB RUN | 0.0 | 3.5 | 12.4 |

After c2 (to the zoom pass's s2):

|  | CLOSE | DEEP | RUSH |
|---|---|---|---|
| PASS | 33.1 | 2.5 | 12.4 |
| HANDOFF | 1.6 | 4.6 | 0.6 |
| QB RUN | 0.0 | 3.4 | 11.4 |

Before the pass (the hit-and-dive pass's clamp, 200 a cell):

|  | CLOSE | DEEP | RUSH |
|---|---|---|---|
| PASS | 23.8 | 2.7 | 9.8 |
| HANDOFF | 1.4 | 5.5 | 0.7 |
| QB RUN | 0.2 | 3.3 | 14.2 |

- Every row keeps its best and worst call (test_game checks it).
- CPU against CPU scores 10.7 points a team in 2-minute quarters (40 games;
  5.92 yards a play). Before the release polish 9.9 and 5.72 (9.2-10.4 over
  test_game seeds 7, 11, 12345, 99991): the plays are the same, but a
  fumbled kick return now changes hands, so the games go another way. Your side, by the bots
  (yards a play): the masher 1.61, the sprinter 7.52 (13.3 points a game:
  `zoomBot`), the drifter 33.73, the frame-perfect timer 47.83 (it beats
  every diver: the perfect juke always did this). Before s3 (the tap meter):
  2.40, 3.90, 10.94, 53.50. Free taps are the point (breakaways get silly),
  so the drifter's bound is now the sprinter's yards to 45 (was under 12).
- The levers of the calls are in `Game.cpp`: `react` (the defense's read),
  the CLOSE safety's depth (7 yd, `think()`), the coverage step in
  `topSpeed` (2 %), the sack clock in `setup`, `brk` (broken
  tackles) in `hit()`, and the CPU passer's read time (40 ticks in
  `quarterback()`; 30 before c2: with ball starts his receivers are not
  downfield yet at 30, and PASS v CLOSE fell to 2-4 yd. Still for the user
  to sign off).

## Tuning levers

All in `Game.cpp` unless `Game.h` is named (the presentation reads those).
`sk` is the diving side's skill: the human's team 10, the CPU's (the
BOLTS) `5 + level x 4` (5 Rookie, 9 Pro, 13 All-Pro; no rivals since the
zoom pass, so no nerve; their speed `7 + level x 2`, power 6).

**The ball** (`move()`):

| Lever | Now | What it does |
|---|---|---|
| `GRIP` | 20 | your man takes 1/GRIP of the gap to the velocity he wants a tick (heavy: 90 % of top at tick 50; 12 before s3) |
| `GRIP_CPU` | 12 | the same for the CPU's men (heavier too; 10 before s3) |
| CAP (`acc`) | yours 12 + speed + \|v\|/40; the CPU's 20 + speed | the most he changes velocity in a tick: the friction circle that keeps momentum (yours grows with speed, so a 2,000 run still turns) |
| the keep, `DRAG`, `VMAX` | 96; 2,048 | your man keeps what he has, the pad's way, less 1/DRAG a tick, to VMAX (not DOWNED, STUN, ENGAGED, HELD); with the pad within 90 degrees of his run the turn keeps his speed (the turf turns him, it does not brake him); against it he brakes at CAP |
| the burst | k = 1: CAP x (1 + (full - cur) / full) | the CPU's men from a standstill (up to x2, none at top speed; the old clamp's was k = 2) |
| `ARRIVE` | 1.5 yd | he eases off inside it (the overshoot of a goal; rounds the receivers' breaks) |
| JUKED | 12 ticks: GRIP 4, CAP x3, top x5/4 | a juke's cut digs in |

**B** (`human()`; `Game.h`):

| Lever | Now | What it does |
|---|---|---|
| `TAP_V` | 256 | a tap's kick, the way he faces (45 % of top), clamped at VMAX; free (no meter since s3: the infinite mushroom) |
| `TAP_CD` | 10 ticks | taps stay taps (6 a second at most) |
| `JUKE_V` | 560 | the juke's cut (lever: 640) |
| `jukeCD` | 10 / 20 / 30 | the next juke after a perfect / late / early one; an early press cuts nothing |

**The drift** (`move()`, `release()`; `Game.h`):

| Lever | Now | What it does |
|---|---|---|
| `DRIFT_SP` | 320 a tick | under it nothing charges and no dust |
| the band | 25-104 degrees charges, under 15 fires, past 104 skids | `ac*15 >= al*7`, `ac*15 <= al*4`, `al*4 < -ac` |
| `CH_MIN`, `CH_CAP` | 24, 48 ticks | charged (the ting, rainbow); the most |
| `CH_V` | 4 | the release's push, x the charge (96-192) |
| the boost | `charge` ticks of top x5/4 | after the release |
| `DUST_SLIP` | 40 (160 a tick across) | green dust for a CPU carrier on a hard cut |
| the skid, `SKID_DV` | his run pushed across by sp / 32 or 12 a tick, the less (`move()`) | the green dust (Man.slip, Play.drift) only on a tick his run itself turns: never for speeding up or braking along his line, or for a tap's kick (step a, a-fix0; drawn, never played) |

**The dive** (`LOCK`, `WIN_AFTER`, `HIT_OFF` in `Game.h`). Retune in this
order: `setT`, `HIT_R`, `reach`, `gap`, the CPU's juke chance.

| Lever | Now | What it does |
|---|---|---|
| `setT(sk)` | `22 - sk x 2/3` (20..13) | the wind-up: the runner's warning |
| `LOCK`, `WIN_AFTER` | 6, 2 | the aim locks 6 ticks before the launch; the perfect window runs into 2 air ticks |
| `AIR_T`, `HIT_ON`..`HIT_OFF`, `AIRZ` | 20, 2..17 | the dive's length in the air, when his hands are live, the lift (px) |
| `HIT_R`, `HIT_R_HUMAN` | 1.25 yd, 1 yd | the hands' radius, a step ahead of the diver |
| `reach(sk)` | `3 yd + sk / 8 yd` | the longest dive; who is eligible for a SET |
| `gap(sk)` | `24 - sk`, at least 10 | ticks between SETs of one side |
| `maxThreats` (in `contact`) | 1 below sk 8, else 2, +1 in the red zone | divers coming at once |
| `groundT(sk)`, `SKID_T`, `GETUP_T` | `46 - sk`, 10, 10 | what a miss costs |
| `POINT_BLANK`, `ARM_R` | 0.8 yd, 0.7 yd | point blank (no window); an arm tackle |
| `sense()` | `16 + skill x 6 + adv x 24` /256 | a CPU carrier's chance to plan a juke on a SET |
| sharks (in `pursue`) | 3.5 yd in, 2.5 yd off, flank only | the men waiting for the token |
| `grace` | 6 ticks | no SET after a catch, handoff or pick |
| your dive's carry | half your run along the aim | a sprinting dive into a man running at you hits hardest (lever: a quarter) |
| the perfect band | 1 to 2.2 yd, he is not mid-juke | the white triangle and its "A" |

**The hit and the flight** (`hit()`, `settle()`):

| Lever | Now | What it does |
|---|---|---|
| `HIT_BIG`, `HIT_CRUSH` | 875, 996 | the tiers' closing speeds (below) |
| `FLY` | 9 (/16) | the knock = closing x FLY / 16 |
| `KN_MIN` | 0 / 420 / 560 / 720 (tiers 1-4) | a big hit, a crush and the perfect hit always fly |
| `KN_MAX` | 880 (1.4 px a tick) | the most; 35 px |
| air, lift | `kn / 48 + 6` ticks (at most 20), `kn / 80` px | the arc |
| `TUMBLE_KN` | 256 | head over heels above it (a quarter every 3 ticks); under it the tackler rides him, glued |
| the hop | at 9+ air ticks: 6 ticks, v / 2, lift / 4, two quarter turns | then A_LIE at 13/16 to the rest point |
| the sideline clamp | 3 yd past the line | a flown man stops on the track |
| `FUMBLE` | 0 8 16 16 /256 (tiers 1-4) | fumbles by tier |
| `brk` | `28 + power diff x 4` (+64 an arm tackle) /256 | a broken wrap or big hit |
| `PILE`, `SLOT` | 1 2 3 3 (tiers 1-4; 3 a sack) | men on the pile |
| the pile's reach | 6 / 4.5 / 3 yd from the rest point | who can land by the whistle |
| the whistle | S18 at the earliest, S56 at the latest; waits while the victim flies | |
| `TIER[][]` (Screens.cpp) | | the hit's show by tier: hitstop, flashes, spark, kick, pops, pulses, shake |

**The end zone** (`settle()`; `Game.h`): cosmetic, after the score.

| Lever | Now | What it does |
|---|---|---|
| `ROLL_SLOW` | 300 | the scorer keeps 63/64 a tick above it, 15/16 under (566 at the line: about 5 yd deep, at rest S65) |
| the wall | 3 yd past each end line | `slide()`'s clamp, drawn as the padded HOT wall |
| `WALL_V` | 300 | into the wall at this or more: V_WALL, BLAMMO (about 1,150 at the goal line; the soft window, stopping on the wall, about 1,090-1,160) |
| the bounce | vy / 4 + 320 back, the hit's flight (14 ticks, 10 px) | always over TUMBLE_KN: every slam tumbles, the hop, A_LIE |
| `slam` (Screens) | 60 ticks | the BLAMMO! banner; RESULT holds while it is over 30 or he moves |

**The picture** (`Field.cpp`; drawn only, the play never reads them):

| Lever | Now | What it does |
|---|---|---|
| the aim arc | 15 dots, 6.4 px of lift a whole 5 yd of the throw (at least one: the engine's peak); 3 px white near the top, 2 px gold, 1 px orange at the ends; a NIGHT pixel under each | the QB's line to the pick is the throw's parabola (step b); the shadow pixels are about 40 B of the arc's cost |
| the trail | the ball's last 16 lifted places; 3 / 2 / 1 px by the place's height in the flight (from b.t, b.T), two shades dimmer a step down, fading to plum down the tail (`TC[k / 4 + 6 - 2n]`); a NIGHT dot a place under it | a pass's and a kick's flight read as an arc with depth (step b); its shadow about 40 B |
| `flip` (Field.h) | humanSide 1 at setPlay | the view turned 180 degrees about the camera when you defend or receive a kick, so you are always at the bottom (step c): the framebuffer turned once a frame (under 1 ms), sx()/sy() mirrored, poses through face ^ 2, the pad negated |
| the end-zone name | `names()`: the 3x5 font, each pixel a block 330 / width px wide (17 for BOLTS, 22 for NEON) and 10 tall, a 50 % checker of NIGHT, phase pxL + pxU | the team's name once, huge, quiet, riding the turf; drawn after the turn so it reads upright (step d) |
| the goalpost | the post from the end line to the crossbar 7 px out, the uprights 16 px on, leaning away; an INK shadow 2 px down-right, ORANGE 1 px, GOLD | the post you were missing, embossed (step d) |

**Kicks**: kickoffs and punts hang `clamp(dist / 512, 70 + q/4, 999)` ticks
(the floor: the returner's run to the spot); field goals as before.

## Tier calibration

- The tiers are CPU-against-CPU shares, checked by `tierShares()` (6000
  tackles): 65-75 / 20-28 / 4-9 % (wrap, big hit, crush), fumbles 1.1 +-
  0.4 %; the human's perfect dive is tier 4.
- Now (s3, GRIP_CPU 12): `HIT_BIG` 926, `HIT_CRUSH` 996 give 69.0 / 24.6 /
  6.4 %, no tier 4, fumbles 1.08 %, 817 broken tackles (12.0 % of contacts).
  The spikes moved with the heavier CPU: 869 (665 dives of 6357), 907
  (156), 925 / 927 / 929 (188 / 222 / 201), 952 (585), 966 (492), 1001
  (31), 1059 (180). 926 splits the 925-929 cluster (915, in the empty
  stretch 908-924, gives 65.8 / 27.8 %, on the edges; 940 gives 75.9 /
  17.8 %); 996 still sits in the empty 970-1000.
- Before s3: `HIT_BIG` 875 gave 70.3 / 24.1 / 5.6 %.
- Closing speeds bunch at a few values (spikes at 850, 905 and 955 with
  ball starts before s3; 875 and 996 sat between them), so the shares move in steps
  of 3-8 % as a threshold crosses one. Move one threshold at a time, by
  10-20, and re-run `chgame test`; recalibrate after any change to the dive
  or to top speeds.
- Sacks: at least tier 2, tier 3 from the blind side. Arm tackles are
  always tier 1. The flight (FLY, KN_MIN ...) never moves a tier or the
  spot.

## The perspective (step p; removed in step a)

Step p drew the turf as a plane seen by a camera tilted up the field (the
rows bunched toward the top, the lengthwise lines converging on a sliding
vanishing point; SELECT toggled it): 912 B. The user liked it but judged
it not worth a kilobyte against gameplay, so step a took it out whole: the
mapping (row(), sc(), mxs(), hrow(), the row-at-a-time turf), the SELECT
toggle, the `V` hook, the W line's view fields, tools/persp.py,
tools/scripts/persp.txt and docs/perspective_on_off.png. Field.cpp,
Field.h, Screens.cpp, tools/jitter.py and look.txt are step p's starting
files again (that step touched nothing else); the step j fix (one
whole-pixel camera a frame, the follow camera frozen with the play)
stays. -864 B.

## Frame times (estimated, `cal` + `perf`)

Step w (the GRIDIRON pass's last step: the arcs, the turned defense, the
end zones; the perspective gone), one round each of `perf.txt`,
`zoom.txt` and `td.txt` on a quiet host (calibration 667). Averages and
maxima in ms; a max seen once is host noise:

| View | avg | max |
|---|---|---|
| title (the live play; its first 10 frames) | 12.2 | 26.8 |
| title, its play's pile | 8.4 | 10.2 |
| call | 9.2 | 11.3 |
| live / later in the play | 6.9 / 5.5 | 8.0 / 6.2 |
| the meter (kicks) | 4.9 | 5.4 |
| before contact (the dive duel; turned, you defend) | 6.6 | 12.5 |
| the hit's contact frame (smash, turned) | 6.5 | |
| hitstop and tumble | 6.6 | 7.9 |
| the pile | 6.2 | 14.4 |
| the drift, green / charged | 4.6 / 4.9 | 6.3 / 5.5 |
| the perfect hit's flight at half speed | 6.3 | 11.1 |
| the flight / its landing | 6.1 / 6.0 | 7.6 / 14.2 |
| the pass: the read (the aim arc) / the ball in the air (the trail) | 7.9 / 6.1 | 10.9 / 7.4 |
| zoom (VMAX, the rainbow sizzle) | 6.3 | 9.9 |
| the touchdown's approach (the end zone, its name) | 7.3 | |
| blammo (the slam's first 30 frames) | 11.8 | 18.3 |

Every view averages under 16.7 ms. The earlier rounds (the tweaks pass's
step w on a busy host, the perspective on) read title 12.3-14.9, call
10.4-15.9 and blammo 14.5-18.8; the host's load moves these by several
ms, so compare within one run. The slam is still the heaviest view: if the
board drops frames there, trim the sparks' spray or the rainbow pop first
(review3). Nothing is measured on the board yet.

## Cut features, with what they saved

So nobody re-adds them blind. Measured by removal with `chgame build`
(LTO noise about +-50 B each):

| Cut | Saved | Why |
|---|---|---|
| A while carrying: the carrier's own dive and the lateral (+ `catchBall`'s dead V_LATERAL test) | 404 B | a masher tackled himself 30-37 times a game (-0.74 yd a play; +3.07 without); sideways + A fought the drift; laterals were never thrown |
| The human's swat | 92 B | with the snap fixed it became an exploit at the release |
| The CPU QB's hot read | 48 B | it never fired in a human game once the snap was fixed |
| The wide view (SELECT, the pause menu's VIEW, `Save.wide`, Field's wide paths) | 188 B | a hidden toggle; the new effects are drawn for the close view |
| Wins and losses per rival (`Save.wins/losses`, FINAL's store) | 180 B, RAM 32 | counted, never shown |
| Dead events and the dodge (V_DODGE, `p.dodges`, `Man.near` updates, V_BIGHIT, V_SET) | 132 B | never read (`near` became the drift's `slip`) |
| `E_KICK_DEAD` | 68 B | unreachable |
| `Game.plays/tds` | 32 B, RAM 8 | never shown |
| Hold-B turbo | (replaced) | the taps took its place (the tap block 76 B) |
| The stands' fans and `field::crowd()` (fallback F1) | 156 B | to fit the drift; the plum track stays |

Cut in the GRIDIRON pass (steps a-w):

| Cut | Saved | Why |
|---|---|---|
| The faux perspective (step p: the mapping, the row-at-a-time turf, SELECT's toggle, the `V` hook, tools/persp.py) | 864 B, RAM 8 | the user: barely perceptible (the point), and a kilobyte is worth more to gameplay now |
| The end zones' three repeated names with their ink shadow, and the PLUM diagonal stripes | (inside step d's +224) | replaced by the one huge dithered name; the stripes were invisible on the BOLTS' PLUM |
| gfx_dither for the name (tried, not kept) | 724 B, RAM 296 | the library's span routine runs from RAM; the name writes its checker into the framebuffer itself |
| The front poses THROW_D / KICK_D for the turned view (not built) | | sprites.py's pose table is at its 255-byte cap: turned, THROW draws as CATCH and KICK as RUN_D |

Cut in the zoom pass (s1, measured one after another; RAM in brackets):

| Cut | Saved | Why |
|---|---|---|
| The spinning title ball (TitleBall.inc, its call) | 636 B | 45-60 ms a frame; the live title (+196, then about +80 with its cycle and fixes) replaced it |
| The rivals: portraits, barks (the trash talk), ROSTER, the menu's rival item, `rival()`, team colours from the rival, `Save.rival` | 2,720 B (RAM 280) | the user's call, to pay for cinematic passes; the CPU is the BOLTS, its strength the level |
| The VERSUS screen | 188 B | a portrait and a hint; PLAY! goes to the kickoff behind the wipe (Scr slot 2 kept empty so the H line's numbers hold) |
| The title's leather palette | 36 B | the title ball's only |
| The tap meter (`Play.turbo`, Field's bar under your man) | in s3's +448 (not measured alone) | taps are free: the infinite mushroom |

Cut earlier (the hit-and-dive pass, p1e): remap shadows (+250), the
per-pose width (56), the second shadow pass (70), the danger lane (136),
ghosts (84), letterbox (68), speed lines (116), launch and skid dust (152),
the DODGED!/DOGPILE floats (70), squash (48), the human's pile-on (36).

## The sounds

No words float over the play (step t): every event that had a callout has
its own sound instead (Sounds.cpp; the H line's id; priority). The banners
that tell the game's state stay (TOUCHDOWN!, SACK!, FUMBLE!, PICKED!, 1ST
DOWN!, IT'S GOOD!, NO GOOD, GOOD!, SAFETY!, ON DOWNS) and so do the prompts.

| event (the old callout) | sound | id | what it sounds like |
|---|---|---|---|
| a pass or a lateral (TOSS!) | THROW | 5 | a spiral whirring up: three rising sweeps, 900 Hz to 3.2 kHz |
| you break a tackle (BROKE!) | BREAK | 7 | a crack, then a boing that springs back up: 500-1.5k, down, then 900 Hz-3 kHz |
| a break off your hitter (BOUNCED) | BOUNCED | 34 | a bonk and a boing sagging down: 1.3k, 900, 600 Hz, each falling |
| a big hit (BOOM!) | BIGHIT | 9 | a crack, a thud, a lower thud (unchanged) |
| a crush (CRUSH!) | CRUSH | 10 | a three-crack crackle (3.4k, 2.4k, 3.4k), a boom, a deeper boom |
| the perfect hit (PERFECT!) | PERFECT | 11 | the crush, then a chime climbing C-E-G-C over its slow motion |
| a late hit on you (LATE HIT!) | LATE | 35 | a thud, then a two-note referee's buzzer, low (233 then 196 Hz) |
| your dive missed (MISS) | WHIFF | 36 | a slide whistle falling 3.2 kHz to 900 Hz, and a plop |
| a pass swatted (SWAT!) | SWAT | 37 | a thwack and a two-note tink |
| a juke (JUKE!) | JUKE | 19 | one zip, up and back (1.8k-3.6k, then down to 2.2k) |
| the perfect juke (ANKLES!) | ANKLES | 17 | two quick zips, then a ta-DING (E7, B7) |
| the wall slam (BLAMMO!) | BLAMMO | 33 | a crackle, three falling booms (about 0.7 s), a whoosh up, a six-note fanfare to a long top C: about 1.6 s, priority 5 |
| the perfect kick (the meter's PERFECT!) | KICKP | 38 | a thoomp, a zing up to 3.6 kHz, three rising dings |
| your drift fired (it was JUKE's) | LAUNCH | 39 | a revving whoosh, 500 Hz to 3.8 kHz |

JUKE now plays at priority 3 (it was 1), so a diver's DIVE (2) on the same
tick does not cut it; WHIFF (2) beats the LAND (1) under it; LATE is 4.

## Not yet done

- The post collision (the GRIDIRON pass's last wish, low priority): a
  scorer rolling through the end zone into the goalpost's base is knocked
  down (cosmetic, after the TD), the post blinks rainbow, a sound of its
  own. Not built: it needs about 120-160 B (a test in settle(), an event,
  a sound, the blink) and the pass ended 10 B under its 50,182 gate (260
  under the 50,432 limit).
- The pass target's auto-pick flickers before you choose: in gameplay.txt's
  read the pick goes back -> left -> back -> left over about 9 ticks
  (frames 9-13 of 02_pass) until LEFT holds it. Real behaviour (the best
  open man, re-picked each tick); a hysteresis would steady it.
- Season mode: 260 B spare after step w (1,164 after step a; the arcs,
  the turned view and the end zones spent 904).
  The old fallbacks F2-F7 are the candidates: F2 the HALF/FINAL stat bars
  (232), F3 halftime (132), F4 the pad nudge, the block mash and A at the
  mesh (132), F5 the edge arrows (120), F6 the reveal's VS plate (140), F7
  the yard numbers (252). (F8-F10, the VERSUS portrait, the title ball and
  the barks, went in the zoom pass.)
- The zoom pass's extras (its spec, section 7), not taken: the letterbox
  on a long pass (about +70), speed lines at VMAX (+116), ghosts from tier
  4 (+84), a trail off the flying body (+64), ZOOM! and SCREE! floats
  (+40; the floats would go against step t: no words). They fitted the
  zoom pass's 868 B spare; in the 300 B left now only one or two would.
- Playtest the zoom pass's feel on the board: the turning radius at
  silly speed (CAP's |v| / 40; / 32 turns tighter), and the human
  defender at VMAX (every one of his hits arrives as a crush).
- The spec's extras (a trail off the flying body +64, a heavier landing
  thump on crushes +8, a narrower shadow under a high flight +20) need more
  than 450 B spare: not taken.
- The CPU passer's read time (30 -> 40 ticks, c2) is for the user to sign
  off.
- The rest of the hit-and-dive spec's P2 from P2-4 and its P3: no room.
- Nothing has run on the board yet; the frame times and the codegen
  flags' cost there are not measured. Nor have the step-t sounds been
  heard on the piezo: tune them by ear there. JUKE (a late B), BOUNCED,
  WHIFF (your own dive missing) and SWAT are still reached by no script;
  LATE and your CRUSH are now (hits.txt, step w).
## Size log

Release builds (`chgame build`), after each step of the hit-and-dive pass.
The pass's own limit was 49,832 B (600 B spare under 50,432 B); the review
after it spent 76 B past that, which leaves 524 B spare.

- baseline: image 45080 B, RAM 14436 B
- p1a: image 44012 B, RAM 14328 B
  (P1-1 bug fixes and P1-2 parts/poses; `dead()` is NOINLINE: inlined into its
  14 call sites once it lost the whistle, it cost 224 B)
- p1a-fix0: image 44052 B, RAM 14328 B
  (the tumble's RECOIL_RV/FLY_RV turned 180 degrees, H and V, about their box;
  WHISTLE waits for the whistle's 270 ms before the result's sound, A skips
  from t 24: +40 B)
- p1b: image 45212 B, RAM 14396 B
  (P1-3 hit tiers, knock, breaks, hitter/victim; P1-4 `settle()`; host tests
  for determinism, the settle invariants and the tier shares: +1160 B, about
  350 B of it the act scaffolding P1-7 needs: `slide`, `actTick`, `faceTo`,
  the act guards. `HIT_BIG` 680 / `HIT_CRUSH` 860 for today's dive give
  68.5 / 25.6 / 5.8 %, fumbles 1.2 %; P1-7 recalibrates. With the JUKED
  immunity gone, CPU jukes are sidesteps only, and the matchup table dipped:
  PASS 16.5 / 6.4 / 7.8, HANDOFF 5.4 / 8.5 / 0.0, QB RUN 1.3 / 3.0 / 8.6,
  every row's best and worst call unchanged, CPU against CPU 6.1 points)
- p1c: image 47708 B, RAM 14632 B
  (P1-5 the hit's look: tier table, hitstop, flashes, shiver, spark, smash
  frame, camera kick, pulses, `spray()` pops anchored to the turf, callouts,
  the TD crossing, the WHISTLE camera; P1-6 the new sounds; the hook's `Y`.
  +2496 B against the spec's +920: measured by removal, the impact dispatch
  930, `spray` 340, the spark 290, the land/pile/late block 210, the flash
  and shiver 150, the kick spring 130, pop anchoring 120, fumble at S1 80.
  PILE plays unpitched: `sfx(PILE, 3 * layer)` links the semitone player,
  +140 B, left for P1-9)
- p1d: image 49624 B, RAM 14636 B
  (P1-7 the dive loop: acts SET/AIR/SKID/GROUND/GETUP, the token scheduler,
  sharks, arm tackles, grace, hold-B turbo, press-B juke with its windows,
  CPU carrier jukes, the QB's hot read, the human's dive (aim, pad nudge,
  perfect band, auto-switch); host tests 4 (perfect juke), 5 (the token's
  stagger, every tick), 6 (rows keep their best and worst call, CPU 6-11
  points) and 7 (setPlay() clears the hitstop, a source check). +1916 B
  against the spec's +1320 (nm): `actMove` 654, `juke` 400, `contact`'s
  scheduler 180 (with `hit()` now out of line), the human's dive, turbo and
  `step` 190, `launch` 124, `follow` 92 (-68 in `give()`), sharks 90,
  `sense` 84, the hot read 36, Screens' MISS float and switch sound 36.
  Tuning, in the spec's lever order: `HIT_R` 1.25 yd (the human's stays 1);
  the CPU's juke chance 16 + skill x 6 + adv x 24 (/256, offense; the spec's
  24 + skill x 10 gave 21 points a team); `setT`, `reach` and `gap` kept
  (shorter `setT` cuts the all-pro's 13-tick tell; `reach` and `gap` barely
  moved the table). Sharks only flank: a man behind the carrier runs him
  down (PASS v CLOSE 31 -> 21 yd). A point-blank launch before the lock has
  no window, so two windows never overlap. Tiers recalibrated:
  `HIT_BIG` 875 / `HIT_CRUSH` 996 give 72.5 / 22.3 / 5.2 %, fumbles 1.0 %
  (closing speeds bunch at a few values: the dives' speed profile is fixed,
  so the shares move in steps of 3-8 %). CPU against CPU (1000 plays a cell,
  400 games): PASS 20.6 / 2.9 / 9.3, HANDOFF 2.0 / 6.2 / 0.7, QB RUN
  0.1 / 3.9 / 10.8, 7.8 points a team; the masher's yards a play -0.75
  (-0.73 before). Defenders in front tackle more than the old lunge did
  (runs and PASS v DEEP fell), a beaten pursuit tackles less)
- p1e: image 49816 B, RAM 14660 B
  (P1-8..P1-10, cut to the limit. In: lifted bodies sorted by y - z, the
  "!" over a wind-up on your carrier (white at the lock), the lock strobe,
  the B button with its closing ring, the beaten center's DOWN/LOAD poses;
  the dogpile in `settle()` (PILE 1/1/2/3/3, 3 on a sack; run in via
  `move()`, 4 ticks loaded, a double-speed dive to its slot, a layer each;
  the whistle waits, S48 at the latest; a landing after it is V_LATE; the
  deliberate late one when you are tackled: the rng's low bit, not the
  power roll); slow motion with the input latch (a perfect juke 3 + 16
  ticks, T4 48, sacked 32). Room made: Play/Pad bitfields to bytes -156,
  the title ball on Sizzle's sine (drops the kit's sine table) -224,
  Sizzle's unused banner styles, hold and wrap -68, `goal`, `sideOf`,
  `react`, `rival`, `aim`, `solid` out of line -328, Game.cpp's
  no-inline-functions-called-once -60, the quarters string and one
  PERFECT! -60. Cut, with
  their measured cost: remap shadows (a general `gfx_remapRect` +250, a
  RAM function) and the per-pose width (56), the second shadow pass (70),
  the danger lane (136), ghosts (84), letterbox (68), speed lines (116),
  launch and skid dust (152), DODGED!/DOGPILE floats (70), squash (48),
  the human's pile-on (36), the halved second ANKLES (16), the all-pro B
  gate (20). `tools/scripts/hits.txt` snaps the beats: a-k, without the cut
  ones. Piles: 416 of 500 test tackles, 115 of 540 bodies land after the
  whistle (most at the S48 cap: a piler 7 yd out needs about 45 ticks))
- p1e-fix0: image 49820 B, RAM 14660 B
  (the review of P1-8..P1-10. The B window's cues shut with the play and on
  a perfect juke: Screens zeroes `qte` at the whistle and on V_PERFECT (no
  strobe through WHISTLE and RESULT, no B button over ANKLES!), the "!" skips
  a beaten diver. Pilers must be able to land by the S48 whistle: 5.5 / 4.5
  / 3.5 yd for slots 0 / 1 / 2 (the old landings at avg speed: slot 0 from
  5 yd by S43, from 5.25-5.5 yd 1 in 11 late; slot 1 from 4.75 yd by S48;
  slot 2 from 2.75 yd at S44, from 3.75 yd late), and a HELD man stays out
  (his `cool` never runs down after the whistle: he ran at a third of his
  speed).
  V_LATE comes from F_LATE only, so the deliberate late one on you is the
  only late hit: 6000 probe plays (Side 8 8 8), plays with a late hit on a
  CPU's man 497 -> 0, bodies after the whistle that are not the late one
  564 of 4909 -> 6 of 3918 (a plain PILE thump), whistles at S48 746 -> 74;
  piles 4176 -> 3611, piles of two or more 670 -> 300, deliberate late hits
  534 -> 484.
  "LATE HIT!" is always HOT (GOLD was for the cut pile-on by the human).
  Shadows: under everyone at z 0 and under a lifted man, except one lying
  on the pile or riding (`z && act >= A_LIE`; -4 B). test_game: the late-hit
  checks can fail now (V_LATE no longer follows the whistle): late hits only
  after the whistle and only on the human, at most 2 % stragglers (11 %
  before), some piles of 2+. hits.txt: (h) h_after, the pile done by the
  whistle; (i) a deliberate late hit on a wrapped-up QB run, i_late_air and
  i_late)
- p1f: image 49696 B, RAM 14660 B
  (P1-11 the field and the ball. Turf flecks: 1x2 blades on a 4 px grid
  anchored to the turf, the spec's hash, a quarter of the cells, drawn in
  each band right after its fill as band + 1 (lighter) or SURF_DK / NIGHT
  (darker): direct colours, not `gfx_remapRect`, whose small-rect path
  links +224 B of RAM function (only full-screen remaps are linked today).
  Paint bleed: SURF_LT under every yard line. The ball: poses of their own
  in Sprites.h (BALL_H2/BALL_H the pass's spiral every 3 ticks, BALL_V a
  pass flying end on (|dy| > |dx|), BALL_H/D/V/DH the kick's tumble every
  4 ticks), at y - lift over a NIGHT shadow 5 wide, 3 above 12 px (NIGHT
  like the men's: the remap shadow needs the same RAM function). The
  carried ball: `fr::HANDS[pose]`, a ball pose per body pose drawn after
  the body through its remap and flip (U, R, D by facing; out ahead on
  FLY_R/U/D, so a man lying down reaches for the line; overhead in the
  catch and the cheer; turned with the tumble's RV frames; none in the
  throw and the kick). THROW lost its own ball: it is the follow-through
  (set at the release), and it showed a second ball for 14 ticks; the
  PASS card's QB throws empty-handed under its dotted arc.
  Measured: flecks 248 B, the flight ball 80, bleed 16, the hands -4 of
  code and about 60 of tables. Room made: the yard lines, hashes and
  numbers in one loop -92, the goalposts in the end-zone loop -48; and
  codegen: `no-jump-tables` and `no-tree-forwprop` in Field, Screens and
  Game's optimize pragmas -340 (the sim's clang ignores them; its frames
  are unchanged). More of that kind, measured on top (not taken):
  `no-caller-saves`, `no-tree-dominator-opts`, `no-tree-loop-im` about
  -180. Frame times (cal + perf, est.): live 8.2 avg / 10.6-12.5 max
  (6.3 / 9.3 before), live_late 5.8 (3.4), the pile 10.6 / 14.1 (8.5 /
  11.8), the smash frame 7.2: the flecks cost about 2 ms on this estimate,
  under 16.7, so full density stays)
- p2: image 49812 B, RAM 14788 B
  (P2-1..P2-3 in; P2-4 (stadium, est. +200) does not fit the 20 B left, so
  the rest of P2 stops there. Measured: P2-1 +152, P2-2 +220 (RAM +128),
  P2-3 +124; room made -380 by codegen flags, measured greedily one at a
  time on the release build: Game.cpp no-tree-dominator-opts,
  no-tree-loop-im, no-tree-tail-merge, no-ipa-sra, no-shrink-wrap,
  no-move-loop-invariants, no-tree-loop-optimize (-212); Screens.cpp and
  Field.cpp the same set (they must match, or field::draw stops inlining
  into render and grows): no-tree-dominator-opts, no-tree-loop-im,
  no-caller-saves, no-ipa-sra, no-move-loop-invariants, no-partial-inlining
  (-168). The simulator's clang ignores them, so `cal` + `perf` cannot see
  their cost: loop invariants are recomputed in the flecks loop (about 1000
  passes a frame, a multiply each), estimated well under 0.5 ms; check on
  the board.
  P2-1: prompts on plates (`centre(str, y, PLATE | c)`: an INK bar, an FX_A
  underline). KICKOFF/PUNT/KICK: A! sits right over the meter (y 94);
  A: HIKE and HUT... HUT... hang under the HUD (y 12), not the spec's y 106:
  at the snap the line of scrimmage is at row 104, so y 106 covered the
  center and the QB (the top rows hold at most a deep safety). The reveal's
  VS: a gold plate leaning right (12 rows, half a pixel a row), INK x2
  "VS", two HOT speed lines either side; no INK outline (the plate sits on
  NIGHT), my call up 2 px to clear it.
  P2-2: the field's scuffs, a ring of 8 {x, y, ex, ey} (world), cleared in
  setPlay: on a tackle along the victim's knock (6 ticks of it behind him
  to 4 ahead, so they show past the body), on a landing (V_LAND) 16 behind
  (a diver's skid is tiny: 1-2 px). Two `gfx_line` strokes offset (3, 3),
  SURF_DK on a light band and NIGHT on a dark one, drawn after the lines.
  Direct colours, not the SHADOW remap (its small-rect path links a 224 B
  RAM function). They show once the bodies are gone (a whiff's diver gets
  up) or past them; a pile hides the tackle's.
  P2-3: the glide is the slow motion's half speed (36 ticks, 18 settle
  ticks), not every 3rd tick. The spike is staged in `whistle()` with the
  jingle and the banner (not an engine V_SPIKE at S18): WHISTLE can be
  skipped from t 24, and the TD fanfare must not be lost; at its default
  t 41 that is about S19. The scorer (on his feet: not one tackled over
  the line) FLEXes and the ball (BALL_V) bounces beside his feet
  {0,3,5,6,5,3,0,2,3,2,0} px, 2 ticks a step (`field::spike`), with
  `shake(10, 2)`; the rainbow stays at the screen's centre. The result
  banners moved from y 64 (over the pile, over a scorer in the end zone)
  to y 106, and the gain's strip from y 98 up to y 12 under the HUD)
- wrap: image 49812 B, RAM 14788 B
  (docs only: DESIGN.md (the dive duel, hold turbo and the juke's windows,
  the hit's tiers and beats, the dogpile and the late hit), README.md (hold
  B for turbo, press B to juke), NOTES.md (the levers, the tier
  calibration, the frame times, the matchup table now); docs/sprites.png
  regenerated (unchanged since p1f); perf.txt measures the hit's contact
  frame and the pile; gameplay.txt re-recorded: 935 KB, a pass, two
  perfect jukes, a perfect dive and its pile, a sack)
- review: image 49908 B, RAM 14788 B
  (+96, frames checked by hand. The kick's camera rides the ball, between
  it and its shadow, an eighth of the way on to its landing (the spring
  trails it), and Field draws a kick's height at half scale. Before, it aimed
  half way to the landing, so the ball and everyone were off screen for
  most of the flight and only the edge marker showed. On the tick the ball
  dies with no carrier (a touchback, an incompletion) the camera holds
  where it died: it used to fall through to your man, panning three
  screens to your coverage after a touchback. The dim behind the call and
  the reveal has no ink (INK and NIGHT to NIGHT), so the field's players
  are plum smudges, not silhouettes over "GOOD CALL!". Banners draw only
  from SET to RESULT, so a FUMBLE! or 1ST DOWN! still up when A skips on
  no longer covers the call, the reveal or halftime)
- a: image 48780 B, RAM 14748 B
  (step a of the trims-and-the-ball spec: the cuts and the two fixes, -1128 B,
  RAM -40. Measured one group at a time from 49908, in this order: A while
  carrying (the carrier's own dive in `human`, `move`, `step` and `settle`, the
  lateral search, `catchBall`'s dead V_LATERAL test) -404; the human's swat
  -92; the CPU QB's hot read -48; the wide view (SELECT, the pause menu's
  VIEW: it is RESUME / QUIT, `Save.wide`, `Look.wide`, Field's wide paths,
  `ppy` a constant) -188; wins and losses per rival and FINAL's `store()`
  -180 (RAM -32); dead events and the dodge (V_DODGE, `p.dodges`, the
  `Man.near` updates, V_BIGHIT, V_SET; the pile's slot is `Man.mate`, so
  `near` is free) -132; E_KICK_DEAD -68; `Game.plays/tds` -32 (RAM -8); then
  +16 for the fixes. The snap no longer goes through `give()`, which handed a
  defending human the lineman in the center's block: you are the linebacker
  on CLOSE and RUSH, the safety on DEEP. The rival's kick power is clamped at
  255 (All-Pro wrapped to 0-3, a 40-yard kickoff, on about 8 % of kicks).
  Save VERSION 2; `static_assert(sizeof(Man) == 32)`.
  Kick pace (the lead's call): kickoffs and punts hang T = 70 + q/4 ticks, was
  100 + q/3 (field goals unchanged). A probe of 4000 CPU v CPU kicks each, power
  150-249: the hang 166 -> 120 ticks (2.77 -> 1.99 s); kickoff returns
  19.3 -> 22.2 yd, the receivers start at their 23.8 -> 26.0, touchbacks 21.7 %
  both, return TDs 0.57 -> 0.62 %; punt returns (punts from the 20 to the 60)
  11.4 -> 13.4 yd, return TDs 1.1 -> 1.2 %; the kicks' live time 77 -> 70 s a
  game. CPU v CPU over 400 games: 8.1 points a team before step a, 8.1 with
  the cuts and the old hang, 8.3 with the new.
  `chgame test`: the matchup table moved only in PASS v RUSH, 9.8 -> 10.3 (the
  hot read's cut); every row keeps its best and worst call. CPU 7.5 points a
  team (its 40 games; 9.2 before, noise: 400 games above). The masher's side
  +3.07 yd a play (was -0.74), now checked >= 0. Tiers 70.8 / 23.3 / 5.9 %,
  fumbles 1.17 %. New `snapTest`: every call against every defense, both
  sides, 8 seeds: the human keeps his man through the snap and 30 ticks, or
  until the handoff moves him with the ball (`give()`; all 48 handoffs come
  before tick 30); against the old engine it fails all 72 defensive plays.
  test_game counts plays itself; the settle line lost "own dives" (tier 0,
  checked 0). Scripts: look.txt gains live_snap (the "you" underline on the
  linebacker just after the snap), live_select (SELECT does nothing), pause
  and pause_quit (two items); live_pass is live_run (the call there is a QB
  run, and A no longer dives). hits.txt needed no re-cut (no snap used the
  carrier's dive); its section 3 dive is the linebacker's now. Frame times
  unchanged (cal + perf: live 7.7, hitstop and tumble 6.8, pile 5.7 ms avg).
  Gate: 48780 + the upper estimates of b-e (+1080) = 49860, under 50182: no
  fallback taken. Left for step f: README and DESIGN still describe the cut
  controls, and the GIF (gameplay.txt) is not re-recorded, though its defense
  clip moves with the snap fix)
- a-fix0: image 48828 B, RAM 14748 B
  (the review of step a, +48 B. Kick pace stays the lead's answer to the
  spec's open question 3 (T = 70 + q/4 for kickoffs and punts), with a floor:
  the hang is at least the returner's run to the spot, a tick per 512 units
  (his pace under a kick is 537-556 at speed 6-11), `clamp(dist / 512,
  70 + q/4, 999)`. The catch puts S on the ball, and with the short hang he
  could not reach a weak kick: the human's meter sweeps evenly, and a third
  of his kicks warped the returner (a 3-yd jump in the simulator at q 50).
  Probe, 400 kicks at each q from 0 to 255 step 15, speed 6-11, kickoff /
  punt: before step a (100 + q/3) hang 137 / 142 ticks, the returner's jump
  at the catch 0.88 / 1.22 yd on average, at most 7.8 / 10.0, over 1 yd on
  20.5 / 22.8 % of kicks; step a (70 + q/4) 98 / 101 ticks, 2.08 / 2.58 yd,
  at most 11.5 / 13.7, 32.5 / 35.9 %; now 116 / 124 ticks, 0.03 / 0.03 yd,
  at most 0.13 / 0.14 (under a pixel), none over 1 yd. The floor binds below
  about q 90 (a shank hangs: q 0 158 / 174 ticks), so the CPU's kicks (power
  150-255) and every host-test number are unchanged. Returns on weak kicks
  (q 0-90, 4000 each): kickoffs 16.0 yd before step a, 19.0 step a, 16.0
  now; punts 9.8, 10.9, 9.0 (the coverage gets there on a shank); q 91-255
  as step a (21.7, 14.0). The floor cost 36 B (with the returner's own
  `topSpeed()` it was 68 B, with `/ 540 + 10` and no `clamp()` 48 B).
  The snap on the punt and the field goal against a defending human:
  `catchBall()` sets the holder directly (as `snap()`), not `give()`, which
  ran `follow()` and handed you our nearest man to the punter (the
  linebacker) or the holder (the left corner) until the ball came down:
  +28 B. `snapTest` covers both (16 kicks; the old engine fails all 16).
  Dead tier-0 entries out of `KNOCK`, `FUMBLE` and `PILE` (indexed
  `tier - 1`; `QTURN[0]` stays: `settle()` reads it with no tackle; `LIFT`,
  `QTURN` and `KNOCK` go in step e) and Screens' `!play.tier` camera test
  (a victim always has a tier now): -16 B. `hit()` still clears DIVING on the
  carrier: a diving defender can pick a pass off and be hit in the air.
  `chgame test` unchanged (PASS v RUSH 10.3, every row keeps its best and
  worst call, CPU 7.5 points, the masher +3.07 yd a play, tiers 70.8 / 23.3
  / 5.9 %). look, hits, pass and td frames byte-identical to step a; a weak
  kickoff in the simulator: the returner waits under it, no jump. perf: live
  7.6, hitstop and tumble 6.0, pile 5.7 ms avg. Gate: 48828 + 1080 = 49908,
  under 50182: no fallback)
- b: image 48860 B, RAM 14748 B
  (step b, the blinking lines and the triangles: +32 B, as the look design
  measured; RAM 0. The line of scrimmage blinks WHITE / AQUA and the line to
  gain WHITE / GOLD, in phase, 12 ticks each way (`live && frame % 24 < 12`:
  SET and LIVE only; steady under the dim of the call and the reveal, steady
  after the whistle, hidden on RESULT as before). A new sprite part `o:mark`
  (7x5, ink outline, GOLD fill through the `T` role, tip down) and the pose
  `MARK` (the part at -3, -4: the anchor is the tip), drawn with no remap, or
  solid WHITE for the strobe; `fr::POSE` 244 of 255 bytes. It replaces the
  lock-on box on defense (tip 16 px over the carrier's feet, less his z:
  1-2 px over the helmet; gold within 5 yd; in the perfect band, 1 to 2.2 yd
  and not mid-juke, solid white on `frame & 2` with the gold "A" 11 rows up)
  and the white rect round the picked receiver in the pass read (tip 2 px
  over his openness box; the box, its key and the strip stay). New:
  `p.carrier != p.human`, so a returner (or a man running back a pick) no
  longer gets a box round himself. The sprite preview fills the empty cells
  with the band and draws the flight poses unremapped, as the game does.
  `chgame test` unchanged. Frames: a J O pass read (the gold triangle over
  V BACK's box, the LOS white then aqua 12 ticks on), a long catch to the
  line to gain (gold, white, white, gold at 6-tick steps; white on the 40
  it reads as a heavier yard line for 0.2 s, the known weakness), a J D play
  (SET white then aqua; the gold triangle over the QB from about 4 yd; the
  white strobe and the "A" in the band; it sits on your own linebacker's
  helmet as he closes from above, legible by its outline), a J K0 return (no
  triangle over the returner), RESULT with no lines, the call 12 ticks
  apart identical outside its blinking card. perf, interleaved with the
  pre-step build, 3 runs each: live 7.4-8.5 ms against 6.9-8.8, live_late
  5.6-5.9 against 5.2-5.9; the calibration alone moves between runs by
  +-8 %, and per unit of it the two builds are the same: unchanged.
  Gate: 48860 + 1040 (c, d, e upper) = 49900, under 50182: no fallback)
- c1: image 49168 B, RAM 14748 B
  (step c1 of the trims-and-the-ball spec, +308 B (the spec's +250, range
  +200 to +320); RAM 0 (`Play.tapCD` fills padding). The human's man is a
  ball (`move()`, `i == p.human`): 1/GRIP (12) of the gap to the velocity he
  wants a tick, the last of it under GRIP at once, at most CAP (20 + speed)
  a tick, eased inside ARRIVE (2 yd); a juke's cut digs in (GRIP 4, CAP x3,
  top x5/4 for 12 ticks). The CPU keeps its clamp byte for byte (ARRIVE 1 yd,
  the burst). Facing by intent for everyone: `faceTo(2T - v)` while he wants
  more than 60 a tick, else along his run; the axis he faces must be beaten
  by an eighth (`faceTo()` now takes the man and is used by the SET and the
  settle too; presentation only). Hold-B turbo is gone: B is a tap, a kick
  of TAP_V 128 the way he faces (the pad, his goal 6 yd out; let go, his
  run) for TAP_COST 40 of the meter (+1 a tick), at most one every TAP_CD 8
  ticks (`Play.tapCD`), V_TURBO and `Sfx::BOOST` (700-1700 Hz, 35 ms,
  priority 1 soft, appended after COIN so the H line's sound numbers hold:
  28). `shove()` kicks for the taps and the jukes. `juke()` returns whether
  it cut and sets `jukeCD` first: your press before the lock cuts nothing
  (only a tap; the juke waits 30); in the window ANKLES as before; steering,
  the cut goes along your pad (your goal), else today's square cut. Your
  dive carries half your run along its aim (`F_HUMAN` divers only, so the
  CPU's launch is unchanged). `p.boost` is the boost timer (counts down in
  `step()`; 0 until step d). Measured by removal: the law 48, facing 44 (the
  hysteresis 20, 2T - v 24), the dive's carry 40, the tap block 76, the
  BOOST sound 12; the rest (the juke rule and direction, `shove`, the
  counters) about 88. The juke reading its direction from the goal instead
  of two arguments, and the carry by `F_HUMAN`, saved 32.
  `chgame test`: the matchup table, the CPU's points (7.5) and the tier
  shares (70.8 / 23.3 / 5.9 %, fumbles 1.17 %) identical to step a
  (`tierShares` now starts from step a's seed there, 2510833392: the human
  sections before it draw a different number of seeds). The masher 3.07 ->
  2.04 yd a play (he does not steer: his idle man runs his job on the ball's
  slower start). New: `tapTest` (+117 along the pad for 40; nothing inside
  TAP_CD or under TAP_COST; B every 8 ticks 127 % of top over a second, the
  meter short at tick 56), `faceTest` (RIGHT while running up: face 1 for all
  40 ticks of the slide; UP+RIGHT faces 1; the CPU's men change face 1.59
  times a second against 1.13 by velocity on step b's build, under 1.5x),
  `mashJuke` (B every 4 from 24 ticks before the lock: tackled 50 of 50, 0
  ANKLES), `straightTest` (20 yd from a standstill tapping every 8: straight
  134 ticks, the best zigzag, weave or S-curve 146), scripted humans in
  `games()`: timer 46.2 yd a play (the CPU's carrier 5.24), sprinter 3.30
  (the masher 2.04), drifter 8.91 (under 12); `determinism()` and
  `settleChecks()` again with a human steering and tapping in half the plays
  (whistle by S48, 0 stragglers). The timing bot is frame-perfect (B on the
  tick after every lock): it beats every diver, 87 points a game; step b's
  engine gives the same bot 53.5 yd a play, so the perfect juke always did
  this and c1 does not change it (a probe, scratchpad c1work/bot).
  Scripts: new `ball.txt` (a QB run: the back pose, RIGHT: the side pose for
  16 ticks while he slides on up, UP again, B taps and the meter, 2 px a tap;
  a forced SET: the "!", the lock, B on the click: ANKLES (17); J D: the
  linebacker tapping in (BOOST, 28), the gold triangle over the QB).
  `hits.txt` section 3: contact comes 8 ticks after the third A (the QB cuts
  first, JUKE!), was 4. look, pass, td unchanged in kind. perf: live 7.7 ms
  avg (9.4 max), live_late 5.5, pile 6.6. Gate: 49168 + d (420) + e (300)
  upper = 49888, under 50182: no fallback)
- c1-fix0: image 49240 B, RAM 14756 B (+72 B, +8 B: the review's fixes to
  c1. A B tap needs a way to kick him (the pad, or his run): standing still a
  press costs nothing (no meter, no tapCD, no BOOST; a host check). A hit word
  within 50 frames of a JUKE!/ANKLES! float near it stacks 10 px above it
  (Screens.cpp, ~60 B) instead of on it. `hits.txt` section 4 re-cut: the
  ball-law QB held UP from 10 ticks after the snap ran into the spy (+0, no
  piler, no late hit); he now waits 16 (as in ball.txt): +9 yd, the late diver
  in the air at S35, LATE HIT! at S41 (was S33 / S39, +10). hits.txt and
  ball.txt back to LF. Host numbers unchanged; look, pass, ball pixel-identical
  to c1. perf: live 7.5 ms avg (12.0 max), pile 5.8. Gate: 49240 + 420 + 300
  = 49960, under 50182: no fallback)
- c2: image 49300 B, RAM 14756 B
  (step c2 of the trims-and-the-ball spec, +60 B on c1-fix0; RAM 0. Every
  man is a ball: the CPU's clamp is gone, `move()` has one law. The CPU uses
  the human's CAP (20 + speed) with GRIP_CPU 10 (the human 12) and a burst
  of k = 1 (the cap up to x2 from a standstill, none at top speed: today's
  was k = 2); ARRIVE 1.5 yd for everyone (the human's was 2). The pile's
  reach is a yard shorter (5 / 4 / 3 yd): the pilers run in as balls and
  straggled (40 of 480 bodies after the whistle at 5.5 yd). HIT_BIG /
  HIT_CRUSH, `react` and the coverage step unchanged. **Deviation**: the CPU
  passer reads from tick 40 (was 30), a lever outside the spec's list. With
  ball starts his receivers are 2.2 yd downfield at tick 31 (3.5 under the
  clamp) and the back, still in the backfield, is the most open man, so he
  dumped it off: PASS v CLOSE fell from 23.8 to 2-4 yd in every setting of
  the spec's levers (a grid of ARRIVE 1.5-3 yd, GRIP_CPU 8-12, k 0-2,
  CAP_CPU 20-36, the coverage step 4-16 %, react 18-34 / adv 6-20: no row
  passed), so without it the CPU would have kept the c1 law. Chosen from
  sweeps (scratchpad c2work) for: every row's best and worst call under 4
  seeds of test_game, CPU points 9.8-10.4 over those seeds, the tier
  thresholds in empty stretches of the closing-speed histogram (spikes at
  850, 905 and 955; 875 and 996 sit between them), and momentum at least
  the clamp's: a CPU man at top speed carries on 2.16 yd through a 90-degree
  cut (the clamp 1.83) and 1.19 yd turning back (1.08). The settings that
  centred the CPU's points better (CAP_CPU 36, GRIP_CPU 8) turned sharper
  than the clamp (1.44 / 0.74 yd) and were dropped.
  `chgame test`: PASS 33.1 / 2.5 / 12.4, HANDOFF 1.6 / 4.6 / 0.6, QB RUN
  0.0 / 3.4 / 11.4 (each row's best and worst kept); CPU 9.8 points a team
  (5.60 yd a play); masher 2.40, timer 53.50, sprinter 3.90, drifter 10.94
  yd a play; tiers 70.3 / 24.1 / 5.6 %, fumbles 1.08 %; piles 359 of 500
  (29 of 2+, the check needs 25), 1 straggler (steering pass 460, 119, 1);
  whistle by S48; the CPU's men change face 1.51 times a second (the cap
  1.70); mash 46 of 50 tackled, 0 ANKLES; tap, straight, perfect juke as c1.
  Review fixes: the human's man off the screen (the deep safety at the
  snap, the QB under a long pass) gets an FX_A edge arrow (`Field.cpp`, 20
  B); mashing A on the back's pickup shortens that block (`p.m[RB].t`), not
  the center's (`sackT`) (16 B); PAUSE keeps the CALL screen's cursor
  (`back` carries it in its high nibble, 20 B); new `kickCatch` host test:
  kickoffs and punts at powers 0-255 and returners of speed 6-11 (2904
  fielded), the safety at most 0.36 yd off the landing spot on the catch
  tick (a 700 pace instead of 512 fails it: 1007 over a yard), so the 512
  pace stands. The law itself about +4 B. Scripts: `hits.txt` section 4
  re-cut (the late man lands at S45, was S41: in the air at S39); look,
  pass, td, ball re-run (ball's QB run now meets a diver during the taps;
  ANKLES in section 2 as before). perf: live 8.2 ms avg (16.1 max),
  live_late 5.6, pile 5.5. Gate: 49300 + d (420) + e (300) upper = 50020,
  under 50182: no fallback)
- c2-fix0: image 49340 B, RAM 14756 B (+40 B: the review's fixes to c2).
  The human's edge arrow (`Field.cpp`, the tap meter's block) now draws only
  when his man is wholly off the screen (x < -6, x > 134, y < 9 or
  y - 16 > 127) and never for your QB before the snap (+24 B, +16 B). At
  the offensive SET the QB stands wholly below the frame behind his center
  (checked by painting the human's man solid: none of him shows), so the
  off-screen test alone kept the box on the center's helmet every snap; the
  phase test removes it. The kickoff (the kicker off the bottom), the deep
  safety at the snap and the QB under a long pass keep their arrow
  (pass_air, pass_catch: the QB is wholly off the bottom; the box there sits
  over a rusher). Game.cpp, Screens.cpp and tools/tests/test_game.cpp back
  to LF. Still for the user to sign off: the CPU passer's read time 30 -> 40
  ticks in `quarterback()` (a lever outside c2's list; without it PASS v
  CLOSE stays at 2-4 yd at every grid point, see c2). `chgame test`
  unchanged from c2 (PASS 33.1 / 2.5 / 12.4, CPU 9.8, masher 2.40, drifter
  10.94, timer 53.50, tiers 70.3 / 24.1 / 5.6). Gate: 49340 + 420 + 300 =
  50060, under 50182: no fallback.
- d: image 49760 B, RAM 14856 B (step d of the trims-and-the-ball spec, the
  drift: +576 B for the drift on c2-fix0's 49340, then fallback F1 -156 B;
  RAM +100: the pop pool 48 -> 56, +96, and Play's charge, arc, drift).
  `Man.near` is `Man.slip` (Man stays 32 B): his speed across the velocity
  he wants (all of it braking against it), /4 to 255, and 0 under DRIFT_SP
  (so `dust()` needs no `dist()`; the spec had the speed test in the
  presentation). It is measured against T (`tvx, tvy`, the velocity he
  wants) rather than a x64 unit vector: one division instead of four, the
  angle tests are ratios so the scale drops out (-108 B against the first
  cut). The human's drift in `move()` as the spec's table: under 15 degrees
  (or `<=`: with nowhere to go al = cr = 0), letting go or a cutback
  `release()`s (CH_V x charge along T, `boost = charge`, V_BOOST); past 104
  a skid clears the charge; 25-104 at DRIFT_SP charges to CH_CAP 48 (V_CHARGE
  at CH_MIN 24). A B tap releases first (the slingshot). `give()` and
  `follow()` clear the charge; `step()` zeroes `drift`. Presentation:
  `screens::trail(i)` for the carrier and your man (at most two sources): the
  FX_A hip trail above 560, rainbow every tick while your boost runs;
  drifting, dust at the shoes (sx +- 6, sy + 1, a side every 2 ticks), green
  (AQUA / SURF_LT every 4 ticks) every other tick, rainbow every tick once
  charged; the CHARGE / BOOST bursts are thrown there too (6 dots at 24, 10
  at 40: their x, y are already worked out). onEvents: `Sfx::CHARGE`
  (2637 + 3520 Hz, priority 2) and the JUKE whoosh on V_BOOST. Field
  `poseFor(..., dr)`: drifting holds the braced frame, charged it judders
  (`t & 2`); `dust(p, i)` (Game.cpp) is the level for both: your man
  `p.drift`, another carrier 1 at `slip >= DUST_SLIP` (40). The debug `H`
  line appends `charge boost turbo` now (step f's item: drift.txt reads it).
  Measured (removal, map diff): move +256, trail 214, release 54, dust 46,
  onEvents +28, step +14, the sound +14, Field/update -64 (LTO). The spec's
  estimate was +340 (range to +420): over by about 160, so the gate (49916
  + e's 300 = 50216 > 50182) took **F1**: the stands' fans and
  `field::crowd()` (its 4 calls) are gone, the plum track stays (-156 B).
  Gate now: 49760 + 300 = 50060, under 50182.
  `chgame test`: the matchup table, CPU 9.8 points, masher 2.40, timer
  53.50, sprinter 3.90, drifter 10.94, tiers 70.3 / 24.1 / 5.6 all identical
  to c2 (the CPU never drifts; none of the bots holds an arc to 24). New
  `driftTest`: straight slip 0, no charge; a held 90-degree snap charges 20
  (20 green ticks), no boost; a U-turn rolled every 12 charges 43 (23 green +
  20 rainbow ticks), one boost, peak 125 % of top (push 185); a 135-degree
  arc rolled every 10 then the cutback: one boost at tick 31 along the new
  line (+x, +y); yanked back: a skid, charge 0, no boost; rolled every 4
  (2-8 steps): at most 20, no boost; a tap at tick 37 of the U-turn: one
  boost with the tap (push 274); `give()` (a pitch) clears a held charge.
  The steering pass of determinism / settleChecks now rolls the pad round
  every other 96 ticks (97 boosts fired): piles 456 of 500 (105 of 2+), 0
  stragglers, whistle by S48. New `tools/scripts/drift.txt`: 1. J K0 the
  cutback (green tracks, the ting and puff at charge 24, rainbow, the
  burst, the boost's rainbow trail); 2. J K0 the rolled U-turn (charge 39,
  boost 30 on lining up); 3. J K1 the rival's returner cutting as the
  coverage closes (green at his shoes); 4. J D RUSH: the QB's plant at the
  end of his drop (green). Spec deviation: the CPU carrier's cut is shown on
  a kick return as well as J D (on J D the carrier is tackled before he
  cuts in the open). perf: `perf drift` (20 rainbow ticks of the U-turn)
  4.2-4.9 ms avg (7.4 max), drift_green 4.1; live 7.2-7.5, pile 5.2-5.7.
  look, ball, hits, pass, td run clean.
- e: image 50028 B, RAM 14840 B (step e of the trims-and-the-ball spec, the
  flying hits: +268 B on d's 49760; RAM -16). Measured (map diff against d):
  `hit()` +144, `settle()` +132, Screens about -8. `hit()`: the knock is
  `clamp(rel x FLY/16, KN_MIN[tier], KN_MAX)` (FLY 9, KN_MIN {0, 420, 560,
  720} by tier 1-4, KN_MAX 880) along today's direction (3 x the hitter's
  velocity + the carrier's; a sack straight back); the victim's `t` = T =
  min(kn/48 + 6, 20) air ticks, `want` = kn/80 px of lift, `cool` the arc's
  first tick, `g` = his rest point (`c + v x (T + 6)`, T + 5 under 9 ticks;
  clamped to the 3-yd track), measured within 1 px of where he stops. Under
  TUMBLE_KN 256 the tackler rides him glued (`d.g` = the offset a third of a
  yard behind along the knock, placed at contact for the hitstop frames);
  above it he goes down where they met. `KNOCK`, `QTURN`, `LIFT` are gone.
  `settle()`: A_HIT -> A_TUMBLE (P_TUMBLE from TUMBLE_KN, else P_HIT); no
  friction in the air (`slide(m, 16)` for A_HIT and A_TUMBLE); `z = want x 4
  a (T - a) / T^2`; on landing V_LAND, `at` rounds to the nearest lying
  quarter ((at + 3) / 6 x 6: FLY_R or FLY_RV, never a turn backward); T >= 9
  hops once (6 ticks, v/2, want/4, two quarter turns, a second V_LAND), then
  A_LIE at 13/16 (a P_HIT victim lies P_DOWN). A_RIDE copies the victim's
  position + offset and velocity, `z + 2`, down when he lies. The pile runs
  to, loads at and dives around the rest point; the whistle waits while the
  victim is A_HIT or A_TUMBLE, cap S56. `slide()` clamps x 3 yd past the
  sidelines (was 4). Screens: `impact()` aims the camera at `v.g`, and scuffs
  the contact only when the hitter rides (`h.act == A_RIDE`, the kn < 256
  wrap); V_LAND grooves `decal(l, 4)` (was 16); the WHISTLE camera moves onto
  the victim once he lies (`act >= A_LIE`, was S16); the perfect hit's half
  speed is 56 frames (S28: the flight and the hop; was 48, 0 B). The debug
  `H` line appends the victim's act z x y gx gy (px), the hitter's act, your
  man's x y and the carrier's (debug builds only: the release image is the
  same). **Deviation**: the pile's reach is 6 / 4.5 / 3 yd (`12 - 3k` half
  yards), not +1 yd on each (6 / 5 / 4): with 6 / 5 / 4 the steering pass had
  15 of 619 bodies after the whistle (2.4 %, the check allows 2 %); 6 / 4.5 /
  3 has 0 stragglers in both passes and more multi-piles than c2 (5.5 / 4.5 /
  3.5 also passed with 0, but fewer piles: 339 / 57). `chgame test`: the
  matchup table, CPU 9.8 points, masher 2.40, timer 53.50, sprinter 3.90,
  drifter 10.94, tiers 70.3 / 24.1 / 5.6 %, fumbles 1.08 % all identical to d
  (cosmetic step; the 3-yd clamp moved no result). New `flightTest` (px, S
  at rest) at closing speeds about 150 / 600 / 920 / 1250 / 1650: tier 1
  1/S11 (the rider), 8/S25, 16/S31, 25/S36, 35/S38; tier 2 13, 13, 16, 25,
  35; tier 3 20, 20, 20, 25, 35; tier 4 29, 29, 29, 29, 35; the rest point
  off by 0 px, the spot where they met. settleChecks: piles 355 of 500 (58 of
  2+), 0 stragglers, whistle by S56; flights T1 10/20 T2 17/20 T3 20/30 T4
  29/29 px avg/max; 0 of 976 landings after the whistle; nobody past the 3-yd
  clamp; the victim lands by S40; steering pass 450 / 103, 0 stragglers.
  `hits.txt` re-cut: 1-2 as before; 3 your perfect dive at the gold triangle
  (J D, RUSH: the triangle white with its "A", PERFECT!, 29 px, the hop, the
  pile lands on the rest point at S39); 4 the head-on crush (I 3, 25 px:
  rise, peak 6 px upside down, fall, the thump at S20, the hop, at rest
  S27, no pile: he flew away from the tacklers); 5 the late hit (whistle S23
  after the landing, LATE HIT! by S39); 6 a wrap from behind (I 1, the QB
  rolled up then cut left, a pursuer dives at a low closing speed: 5 px,
  the rider glued through the hop, down at S17); 7 a sack (17 px straight
  back, half speed); 8 a sideline crush (I 3): over the line, stopping on
  the track 1.4 yd past it, on screen. perf: `perf flight` (40 frames of the
  perfect hit's flight at half speed) 5.7-8.2 ms avg, flight_land 4.9-5.6,
  hitstop_tumble 6.7-9.0, live 6.6-8.2. look, pass, td, ball, drift run
  clean. Gate: 50028 + f (0) = 50028, under 50182: no fallback (154 B spare).
- f: image 50028 B, RAM 14840 B (step f of the trims-and-the-ball spec: docs,
  scripts, the GIF and the cart; no game code, so the image is e's, 0 B; 154 B
  under the pass's target of 50182, 404 under the limit). README.md: the
  controls as they are now (the D-pad steers a ball, tap B to sprint, B on the
  click to juke, roll an arc for the drift and the boost; defense taps B and
  dives at the yellow triangle; START pauses, RESUME / QUIT; mash A frees you
  from a block; gone: hold B, the carrier's dive, laterals, the swat, SELECT).
  DESIGN.md: "Turbo and the juke" is "The ball, B and the drift" (the law, the
  tap, the juke's windows, the drift and the boost); the hit table's victim
  column is the flight by closing speed (flightTest's table); the dogpile on
  the rest point, S56; the world without the wide view; budgets; a "Cut, and
  why" section. NOTES.md: the verifying list (every script, the H line's
  fields), the matchup table after c2, every lever (the ball, B, the drift,
  the dive, the hit and the flight, kicks), tier shares, frame times, the cut
  features with their measured bytes, not-yet-done. The H line already
  appended `charge boost turbo` (step d) and the flight's fields (step e).
  `tools/chsim/chdrive.py`: its docstring was BLPool's and it carried Pool's
  `idle` op (unused here): both gone. perf.txt: two stale comments.
  gameplay.txt re-cut, every clip every 3rd frame, real plays (no `I`/`Y`),
  found by probing frame by frame with `state` (scratchpad fwork): 01 title,
  menu, rival (29 frames); 02 a pass, recorded from the call's A (59); 03 the
  drift on a J K0 return: DOWN 116 ticks after the catch, then DOWN+RIGHT,
  RIGHT, UP+RIGHT 10 each as the coverage closes (green, the ting at tick 143,
  rainbow), the cutback DOWN+RIGHT fires the boost (tick 147), a B tap on it
  and taps every 8 down the field: BROKE! through the wall (50); 04 the juke:
  J O QB run, B every 8 ticks to tick 72 (the meter runs short), the "!" at
  about 78, the click at 95, B at 98 (inside the window; at 96 the GIF's every
  3rd frame skips the B button): ANKLES (50); 05 the hit: J D CLOSE (the QB
  run, GOOD CALL!), no pad, B every 8 ticks from tick 100 of the call, A at 143
  in the white band: PERFECT!, head on, 28 px, the hop and skid, one piler
  lands on the rest point (S46) (54). Searched for a head-on perfect hit with
  a pile: on CLOSE with B from tick 96 he flies back into an empty backfield
  (no pile, 27-29 px); steering the linebacker off his job lets a CPU man make
  the tackle first; RUSH cut-offs gave perfects with no pile; tapping from tick
  100 meets the QB a little later and to the side, so a teammate is in reach.
  The GIF: 242 frames, 16.1 s, 893,389 B (was 935 KB). Frames checked clip by
  clip: the drift's green and rainbow tracks, the burst and trail; the juke's
  "!", the white strobe with the B button, ANKLES; the gold triangle, the "A",
  PERFECT!, the smash frame, the flight, the pile. The cart: `python
  tools/card.py` (18 games, out/CHGame-Balls.chgame 1,895,951 B); the
  collection README's football line names no stale control. `chgame test`
  unchanged from e (PASS 33.1 / 2.5 / 12.4, HANDOFF 1.6 / 4.6 / 0.6, QB RUN
  0.0 / 3.4 / 11.4; CPU 9.8 points; masher 2.40, timer 53.50, sprinter 3.90,
  drifter 10.94 yd a play; tiers 70.3 / 24.1 / 5.6 %, fumbles 1.08 %). look,
  hits, pass, td, ball, drift run clean. perf (7 runs, a busy host): live
  7.1-8.4 ms avg, drift 5.2-7.3, flight 7.2-11.7 (e: 5.7-8.2 on a quieter
  host; no render code changed since))
- review2: image 50128 B, RAM 14840 B
  (+100 after f. The drift's green dust was one or two dots: now a clod a
  tick off each shoe (pop::spawn, size 3, thrown out and falling back,
  AQUA and SURF_LT alternating), so the drift reads before the charge. A
  charged human who is blocked, stunned or downed loses the charge without
  a boost (it used to fire V_BOOST with no push). gameplay.gif re-recorded,
  894 KB)
- s1: image 46808 B, RAM 14640 B
  (-3320, the zoom pass's first step. Cut: the spinning title ball
  (TitleBall.inc and its leather palette), the rivals (portraits, barks:
  the trash talk, the roster, the menu's rival item, Save.rival; the kit's
  Rivals/RivalArt are no longer included, LTO drops them), the VERSUS
  screen (its Scr slot 2 kept empty so the H line's numbers hold). You are
  the NEON (AQUA/VIOLET), the CPU the BOLTS (HOT/NIGHT), HUD YOU / CPU;
  the CPU's side by the level alone: {7 + 2L, 6, 5 + 4L}. Save VERSION 3
  {level, qlen, sound}, fresh {ROOKIE, 2 MIN, SOUND ON}. MENU: LEVEL /
  QUARTERS / SOUND / PLAY!, "NEON VS BOLTS" under the title; PLAY! goes to
  the opening kickoff behind the wipe. HALF/FINAL: no portrait or bark, the
  bars centred (y 60, 80). The title: a live CPU-v-CPU play (humanSide 2)
  under a dimmed band with FOOTBALL / BLITZ NIGHT and PRESS A on its plate,
  silent (sfx() plays only off the title), field::focus 82 (72 in play),
  the camera block moved into camera() for LIVE and TITLE; it cycles PASS v
  CLOSE, QB RUN v RUSH, HANDOFF v DEEP, PASS v RUSH, a new play 90 settle
  ticks after each whistle. The spec's kickoff demo was tried and dropped:
  about five seconds of empty grass while the camera rides the ball. perf:
  title 7.0-8.5 ms avg, title_pile 7.6-7.8 (the ball was 45-60). Debug: J T
  restarts the cycle; Z sets the carrier's vy to +-1800. Tests: identical
  numbers (no engine change))
- s1-fix0: image 46888 B, RAM 14652 B (+80 B: fx::clear() and pop::clear()
  in newGame(), so the title play's banner, floats and pops never reach the
  opening kickoff. The debug `J` jumps set scr = CALL before newGame(): a
  `J K<r>` sent from the title (drift.txt from power-on) had set the kickoff
  up as a CPU-v-CPU title play, since setPlay() keys the title play on scr 0.
  drift.txt re-run: all four sections are the kick return, the U-turn, the
  CPU's cut and the QB's plant again)
- s2: image 48132 B, RAM 15060 B
  (+1244, the pass made cinematic. The ball in the air grows with its
  height (`pose()` gained a scale; 384 + lift*5, at most 768: 1.6x off the
  hand, 3x at a bomb's peak; the snap and a pitch from 1.1x) and spirals end
  on too (BALL_V2, after MARK so the kick's tumble keeps its four in a row;
  sprites.py, Sprites.h, docs/sprites.png). Its trail: 16 places a tick
  (`field::track()` from camera(), RAM +129), 15 segments WHITE, GOLD,
  ORANGE, HOT, PLUM in pairs, 3 px thick at the ball, then 2, then 1, thick
  across the line (the spec's 8 places, 2 px down a row, read as a 20 px
  hair on a pass up the field: the pass flies about 3 px a tick); passes and
  kicks only. The camera leads a pass by a quarter of its height. TOSS! at
  the passer with the throw (and a pitch). Our long pass (T >= 30): its last
  10 ticks at half speed (pass.txt: S47 on, one play tick per two frames).
  The read: the chosen receiver drawn on a gold outline, strobing white;
  four lock-on corners breathing round him (+160, not in the spec: the
  gold outline alone was thin), the 2x arrow riding the top corners (white
  on the strobe; at least row 18), the dotted line marching from the
  passer; the chosen one's key box gone (the arrow is his), the others' in
  CHROME; off screen, his edge box strobes WHITE. perf: pass_read 7.4-9.1,
  pass_air 5.7-6.4 ms avg (new), the rest as before (host jitter). Tests:
  identical numbers (no engine change))
- s2-fix0: image 48,320 B, RAM 15,060 B (+188 B: the read when the back is
  the pick. The chosen man sorts last in the draw order, so his gold outline
  and white strobe sit over the QB and a rusher in front of him; within
  16 px of the passer (the back at the snap) or with his head under the
  score bar (feet above row 43), the 2x down arrow becomes an inked 8x15
  triangle at his side pointing at him, away from the passer (flipped to
  stay on screen), at least row 17, and close in there is no dotted line;
  the choice of arrow tests y, not the breathing ay, so it never flickers.
  The on-screen test now uses his feet (row 20 and down, was 32): a deep
  route near the top gets the corners, the side arrow and the line instead
  of a 7x7 edge box. perf: pass_read 8.1-9.0, pass_air 6.2-7.2 ms avg; the
  odd 17 ms max moves between labels from run to run (host jitter; the
  pre-fix build: pass_read 7.9 avg, 10.6 max). Tests: identical numbers)
- s3: image 48,768 B, RAM 15,060 B (+448 B on s2-fix0's 48,320; RAM 0:
  Play loses `turbo`). The heavy, strong ball. Your man: GRIP 20, CAP 12 +
  speed + |v|/40, the keep (what he has he keeps, the pad's way, less 1/96 a
  tick, to VMAX 2,048; not DOWNED, STUN, ENGAGED or HELD: an arm tackle's
  stumble still slows him), TAP_V 256, TAP_CD 10, no meter (Field's bar
  gone; the H line's field 21 is now your man's speed / 8), the VMAX clamp
  in `shove()` (taps, jukes, a drift's release), your dive's carry at most
  400. **Deviations**: (1) with the pad within 90 degrees of his run the
  kept speed is restored after the step (the turn keeps |v| at the keep):
  without it the per-component GRIP division let a weaving path skip the
  drag, and a weave beat straight up the field (87 v 102 ticks to 20 yd);
  the spec's heavyTest bound (RIGHT at 1,500 keeps 90 % for 30 ticks) is
  against UP's 30 ticks instead, since the drag alone takes 1,500 to 1,108.
  (2) A tap fires a charged drift but no longer zeroes a charging one: with
  free taps every 12 ticks the steering pass never charged an arc (0
  boosts; 242 now). (3) The retune: GRIP_CPU 12 (11 and 12 both lost
  HANDOFF's row on seed 11, CLOSE 5.1-5.5 over DEEP 4.5-4.9, whatever the
  read time or coverage step), so the CLOSE safety plays 7 yd off (was 9)
  and the coverage step is 2 % (was 4; the spec's 6 % raised the CPU to
  12-14 points). Over seeds 7, 11, 12345, 99991 (c2's): every row's best
  and worst call, CPU 9.9 / 9.2 / 10.0 / 10.4 points. HIT_BIG 875 -> 926
  (Tier calibration). The CPU passer's read time stays 40.
  The look: the drift throws a clod off each shoe every tick far out ahead
  and to the outside (3-6 px a tick along his run, fanned out, kicked up,
  gravity 2, life 14-21: 18-25 in the spec, cut so one source keeps about
  35 of the 56 dots), rainbow every other tick when charged or boosting,
  the SCREECH every 8 ticks; the sizzle by tier (1 from 560, then 400 a
  step to 5 at 2,000): FX_A every other tick; every tick gold and FX_A; a
  dot thrown back (size 3, life 12); rainbow (life 14); size 4, life 16.
  Taps zoom: BOOST under 900, ZOOM2 to 1,400, ZOOM3 above (sounds 30-32;
  BLAMMO will be 33).
  `chgame test`: PASS 29.8 / 2.8 / 10.8, HANDOFF 1.3 / 4.0 / 0.8, QB RUN
  0.0 / 3.5 / 12.4; CPU 9.9 points (5.72 yd a play); masher 1.50, timer
  50.15, sprinter 9.84 (zoomBot 20.2 points a game), drifter 33.24 yd a
  play (bound re-based: the sprinter's to 45); tiers 69.0 / 24.6 / 6.4 %,
  fumbles 1.08 %; kick catch 0.49 yd at worst; mash 50 of 50 tackled, 0
  ANKLES; perfect juke 50 / 50; straight 102 ticks, best rolled 106; the
  drift's 90-degree snap charges 23 (under 24), rolling every 4 charges 25
  once in 7 runs (check re-based: at most one boost a run); heavy: 90 % of
  top at tick 50, RIGHT at 1,500 for 30 ticks 1,093 (UP 1,108, DOWN 286),
  turned 57 degrees. Speeds by tick from a standstill (the QB, top 566):

  | | 30 | 60 | 90 | 120 | 150 | 180+ |
  |---|---|---|---|---|---|---|
  | no taps | 431 | 529 | 566 | 566 | 566 | 566 |
  | B every 10 | 748 | 1,182 | 1,500 | 1,732 | 1,849 | 1,849 (peaks 2,027 after each tap) |
  | B every 20 | 639 | 685 | 929 | 898 | 1,085 | 1,013-1,213 |
  | B every 4 (TAP_CD: every 10) | 784 | 1,009 | 1,386 | 1,448 | 1,708 | 1,808-1,926 |

  Scripts: ball.txt re-cut (1: a kick return tapping every 10, BOOST ->
  ZOOM2 -> ZOOM3, the sizzle from none to rainbow, through the coverage at
  1,992; 2: one tap, then B on the click of the spy's lock: ANKLES; 2b: a
  press 8 ticks before the lock: a tap, then nothing on the click; 3 as
  before. The old Y diver locked 5 yd off a QB now running 900: outside
  the juke's 6-yd box). drift.txt comments (screech, the far clods); the
  frames: the clods spray 20-60 px ahead of the slide. New zoom.txt (J O,
  UP + B every 10, Z at tick 90: tiers 1-5, his feet about row 100 at VMAX,
  a BOOM! at tick 102). td.txt's QB run (no taps) no longer scores from the
  3 with the heavier start (a crush at the line): s4 re-cuts it.
  gameplay.txt not re-cut (s5). perf: zoom 6.3-7.8, drift 4.9, live 6.6,
  live_late 5.1, pass_read 7.5 ms avg (title 10.8 over its first 10
  frames, s1's). Gate: 48,768 + s4 (about 560) + s5 (about 374) = 49,702,
  under 50,182)
- s4: image 49,564 B, RAM 15,060 B (+796 B on s3's 48,768; RAM 0: the
  end-zone roll and the wall. Game: the scorer (E_TD's carrier, no act)
  keeps 63/64 a tick over ROLL_SLOW 300, 15/16 under (slide() now takes f
  of 64: same numbers for every other caller); at slide()'s clamp 3 yd past
  either end line, |vy| >= WALL_V 300 is V_WALL (1 << 27; lander him) and he
  bounces off at vy/4 + 320 (always over TUMBLE_KN: every slam tumbles) on
  the hit's flight (A_HIT, 14 ticks, 10 px, the hop, A_LIE); slower, vy 0.
  Never end/endX/endY/turnover. Field: the padded HOT walls (white edge
  field side, ink seams every 8 px anchored to the field), strobing white 8
  ticks on a slam (wallHit); the camera clamp 8 yd past the end lines.
  Screens: on a TD the camera rides the scorer (aim + lead); the spike and
  its shake wait until he stands still on his feet (none after a slam);
  RESULT holds while he moves or slam is up; V_WALL: a 6-tick hitstop on
  the smash frames (INVERT, NEG), a gold star (r 16) at the wall, shake 36/4,
  the kick away from the wall, sparks, rainbow 28 and a fountain 28 at him,
  BLAMMO sound (33, priority 5). Deviation: BLAMMO! is the Sizzle banner
  (B_RAINBOW at y 58, 60 ticks: it pops in 2x-4x-3x) and TOUCHDOWN! stays
  under it as 2x text strobing gold/white, instead of a 3x neonTitle over
  the TD banner: the neon on top of the rainbow banner measured perf blammo
  16-20 ms (the TD banner alone 10-14); now 12.5-17.0 ms over 5 runs of
  this noisy host (14.9 in the td.txt run). pal::flash(WHITE, 0xFFF) was a
  no-op (white to white): the smash frames are the flash. The bottom
  fountain cut (the TD's own is still up). Measured by function against
  s3: settle +216 (then -24 with slide's f/64), update +182, onEvents +160,
  render +148, the sound and strings about 60.
  `chgame test`: unchanged numbers elsewhere (CPU 9.9, tiers 69.0 / 24.6 /
  6.4 %, fumbles 1.08 %); new zoomTest, both walls (the near one: the play
  mirrored end for end): at 566 rests S65 5.0 yd deep, no slam; at 1,248
  at the line BLAMMO x1 at S70, lies S90; at 1,106 no slam, at rest on the
  wall S100 (the soft window is narrow, about 1,090-1,160 at the line); the
  result and the rulebook's score/spot/down/poss identical, settle twice
  the same hash. settleChecks (rest by S150, the 3-yd clamp, one whistle)
  pass with the rolling scorers. td.txt re-cut: 1 soft (J G, a step left,
  one tap, UP: 570 at the line, the TD at S23 while he rolls, the spike
  where he stops about 5 yd deep, S71); 2 the slam (J G, Z two ticks after
  the snap: 1,560 at the line, the wall in view up top, BLAMMO at S49 at
  780, the tumble, he lies, RESULT held, then the try with no BLAMMO!);
  perf blammo there (zoom.txt's second half lives in td.txt). Gate: 49,564
  + s5 (about 374) = 49,938, under 50,182)
- w: image 49,564 B, RAM 15,060 B (docs and media, no code change; the
  zoom pass ends 618 B under its 50,182 gate, 868 B under 50,432; s5's
  optional extras were not taken). README (the pass read, tap B is the gas
  and unlimited, steering bends, the end zone and the wall, the NEON v the
  BOLTS, no rivals), DESIGN (the pass, the law and the keep, the tap, the
  drift's dust, the end zone and the wall, the title, the BOLTS, budgets,
  cut and why), NOTES (verifying, the H line's sounds 30-33 and field 20,
  the end zone's levers, frame times, the zoom pass's cuts with bytes, not
  yet done). Scripts: hits.txt section 3 and perf.txt's flight re-timed
  (CLOSE, B every 8 to close, A at tick 144 after the call: PERFECT!
  again; the old RUSH timing had only made wraps since s3), look.txt's
  and perf.txt's comments; gameplay.txt re-cut as four real plays (no
  I/Y/Z): 01 the live title, 02 TOSS! to BLAMMO! in one play (J O, PASS
  LEFT, BROKE!, taps every 10, a weave, VMAX, the wall at about 1,200),
  03 the juke, 04 the perfect hit; docs/gameplay.gif 960,209 B, 250 frames,
  15.4 s. `chgame test` unchanged (CPU 9.9 points, tiers 69.0 / 24.6 / 6.4
  %, fumbles 1.08 %, roll and slam as s4); look, hits, pass, td, ball,
  drift, zoom, hit and perf run clean.)
- review3: image 49616 B, RAM 15348 B
  (+52 B, RAM +288. The drift's far clods shrank to specks (Pop shrinks a
  dot with its life): now two clods a shoe a tick, a pixel apart, so each
  flies as a chunk; the pop pool 56 -> 80. perf: drift 6.5 ms avg, live
  7.3; blammo 16.6 avg (its first 30 frames, at the line; trim the sparks
  spray or the rainbow pop first if the board drops frames there))
- j: image 49728 B, RAM 15372 B
  (+112 B, RAM +24. The jitter: every layer rounded (x - camL) x 6.4 px on
  its own, so as the camera moved by a fraction the yard lines, the hashes,
  the numbers and the men each crossed their pixel on a different frame (the
  flecks, the sidelines and the pops, all off sx(0), moved together, the
  rest a frame early or late). Now `place()` turns the camera into whole
  pixels once a frame (pxL, pxU) and `sx`/`sy` are a thing's own world pixel
  less them: one step for everything. The whole-pixel camera is the floor of
  the true one or a pixel past it, picked to keep the man it rides (the
  carrier, a scorer, a flying victim: `field::lead`/`anchor`) at the floor
  of his true offset, so he never rocks against the screen, and only ever
  the way the camera moved (still: it holds). The follow camera now glides
  only on the ticks the play steps (`field::update(glide)`: not in the
  hitstop, slow motion's skipped ticks or the pause; its kick spring runs
  on), so in slow motion the turf and the men move on the same frames. The
  end zone's name centres with >> 1 (a negative sum halved the other way).
  `tools/jitter.py` on `tools/scripts/jitter.txt`, mismatches / steps
  compared, before -> after (all 7 tracks, 502 frames):
  yard lines 263/1592 -> 0/1598; hashes 5833/11706 -> 0/11733; numbers
  18/68 -> 0/68; sidelines 0/84 -> 0/85; pops 0/495 -> 0/495; the "you"
  cue 0/29 -> 0/28; men exact 1600, visible 756 of 2767 -> 0, 0 of 2778;
  the ball exact 75, visible 28 of 122 -> 0, 0 of 122; still 18 -> 9 (the
  kick in a hitstop; the pass's slow motion gave the other 9); rocks:
  carrier 0 -> 1 (a real wobble of the crush's camera), others 27 -> 21.
  Without the anchor the carrier rocked 91 times. perf unchanged (live 6.6,
  pass_read 7.4, title 11.4 ms avg). `chgame test` unchanged.)
- t: image 49220 B, RAM 15308 B
  (-508 B, RAM -64. The words went: every floatText (TOSS!, JUKE!,
  ANKLES!, SWAT!, LATE HIT!, MISS, BOOM!, CRUSH!, PERFECT!, BROKE!,
  BOUNCED), the BLAMMO! banner and the 2x TOUCHDOWN! under it (the TD banner
  stays), the kick meter's PERFECT! banner (its rainbow stays); Sizzle's
  floats compiled out (SIZZLE_FLOATS 0). Sounds: BOUNCED, LATE, WHIFF, SWAT,
  KICKP, LAUNCH new (ids 34-39, appended), THROW, BREAK, CRUSH/PERFECT,
  ANKLES, JUKE and BLAMMO redone (the list under "The sounds"). The cone:
  the drift's clods were thrown 3-6 px a tick along his run with gravity
  (no drag), so from about 1,900 they outran him and fanned out ahead in a
  V. Now each shoe's throw is its own: on at 1/12 to 1/3 of his speed, from
  4 px behind his shoes, out to the side at 1.25-3.2 px a tick, and an arc
  that lands as it dies (up = life - 1, gravity 2): seen at VMAX (a weave
  after Z), all behind him; the sizzle's back dot and trail were already
  behind. perf: drift 4.5 ms avg (was 6.5), drift_green 4.4, blammo 14.0
  (was 16.6), live 6.4, title 10.0. Heard in the simulator's H line: 39
  LAUNCH (drift.txt g, o), 38 KICKP on a meter stopped at the top (21 KICK
  otherwise), 17 ANKLES, 7 BREAK, 33 BLAMMO; JUKE, BOUNCED, LATE, WHIFF and
  SWAT are not reached by a script. `chgame test` unchanged.)
- p: image 50132 B, RAM 15316 B
  (+912 B, RAM +8; 50 B under the 50,182 gate, 300 under 50,432. The faux
  perspective, an experiment, on by default, SELECT (CALL to RESULT) turns
  it off and on with the PAGE sound, not saved: "The perspective" above.
  Field.cpp only (Screens: sx() takes the row's y; the pops scroll by the
  flat camera, -pxL / -pxU, as before). The turf is now one pass a flat row
  at a time (track, sidelines, band or end zone and its stripes; one span a
  row in midfield); flat, it draws as step t did but for the flecks in
  the leftmost 3 columns (missing before: the 4 px grid started at x >= 0)
  and a fleck's tip on the row over its band (no longer painted over by the
  next band). tools/jitter.py redoes the mapping (`View`) and compares
  every layer with where the turf under it went; flat it gives step j's
  counts (sidelines now row by row: 0/9327). ON, 7 tracks, 502 frames:
  lines 0/1664, hashes 0/11984, numbers 0/102, sidelines 0/8971, pops
  0/495, cue 0/20, men exact 0 and visible 0 of 2741 (23 steps of 1-1.8 px
  against the unrounded motion, all where the turf's own grid steps 0 or 2
  for a flat pixel: the 2 px threshold), ball 0/0 of 122, still 9, rocks
  1/11 (flat: 1/21). docs/perspective_on_off.png from tools/persp.py
  (tools/scripts/persp.txt). perf ON on a noisy host, three rounds: the
  quiet one title 7.3, call 9.8, live 5.6, the hit 5.0-7.6, drift 5.1-5.5,
  pass 8.3 / 9.9 ms avg (every label under 16.7 in rounds 2 and 3; round
  1's title 23.1 is a 91 ms host stall); blammo (td.txt) 15.3-20.0 ON
  against 23.1-25.7 flat in the same rounds (step t measured 14.0 on a
  quieter host); a call-screen A/B in one run: ON about 0.5 ms over flat.
  `chgame test` unchanged.)
- w: image 50132 B, RAM 15316 B
  (+0: docs and media, no code change; the tweaks pass's step w, not the
  zoom pass's. README (no words over the play, the sounds, SELECT and the
  perspective), DESIGN (Sounds, not words; the perspective's levers and
  cost; one picture; the clods; the hit table's sounds; budgets; the
  words' cut), NOTES (the jitter counts, ON and flat, step p's exactly;
  the perspective's levers and cost; the frame times, re-measured on a
  busy host: all under 16.7 but blammo's 14.5-18.8 ON, 14.0-21.4 flat).
  Scripts: hits.txt sections 4, 5, 6 and 8 re-cut (your crush plays CRUSH,
  the late man comes at S38 with LATE, the wrap from behind rides, the
  sideline crush ends on the track); pass, perf and gameplay comments
  without the callouts. docs/gameplay.gif re-recorded with the
  perspective on: 966,517 B, 250 frames, every clip checked frame by frame
  (no words, the clods behind him, the slam). docs/cart.png is the drawn
  cover (tools/sports_cover.py), not the field: not redrawn.
  out/CHGame-Balls.chgame rebuilt (18 games, 1,896,113 B). `chgame test`
  OK.)
- a: image 49,268 B, RAM 15,308 B (from 50,132 / 15,316: -864 / -8).
  The perspective experiment removed whole (Field.cpp, Field.h,
  Screens.cpp, tools/jitter.py and look.txt back to step p's starting
  files, which differ from step w's only by it; tools/persp.py,
  tools/scripts/persp.txt, docs/perspective_on_off.png deleted); the step
  j fix kept: jitter.txt + tools/jitter.py 0 mismatches in every column
  (502 frames). The green dust is a skid: move() keeps his velocity before
  the tick and sets Man.slip and Play.drift 1 only when his run turns 1/32
  rad or more that tick (its bytes inside the -864); braking straight back, a
  tapped straight run and a gentle carve at breakaway speed throw none;
  the charge, the boosts, the rainbow and the sizzle are unchanged (the
  matchup table and every game identical). Bots over 10 games: the
  drifter's green ticks 9,709 -> 4,908 of 31,729 carrying, the sprinter
  0; driftTest gained a check (a tapped straight run and its brake: no
  dust). drift.txt section 5 (u_tapped, v_brake, w_brake2: the sizzle, no
  green); sections 1-3 still green on the cuts. Renamed GRIDIRON: the
  title and menu's neon title, chgame.json, README heading and pitch, the
  collection README row (its stale TOSS!/BLAMMO! words dropped),
  tools/cart.py and tools/sports_cover.py (docs/cart.png redrawn),
  tools/gameplay_gallery.py's label; balls.json holds no name. Folder,
  BLFT, save magic and debug id unchanged. docs/gameplay.gif re-recorded
  flat with the new title (941,645 B, 250 frames; the weave still
  screeches green). Frame times all under 16.7 (blammo 12.7).
  out/CHGame-Balls.chgame rebuilt (18 games, 1,869,060 B). `chgame test`
  OK. (The skid test as first written, a 1/32 rad turn a tick, missed hard
  cuts at speed: see a-fix0.)
- a-fix0: image 49,276 B, RAM 15,308 B (+8 / 0). The review found step
  a's skid test blind at speed: the heavy carrier turns by at most about
  acc / sqrt 2 sideways a tick (acc = 12 + speed / 40 + side), about 1.4
  degrees at 1,849, so a hard RIGHT out of a tapped breakaway was green
  from tick 20 (3 ticks) where it had been green from tick 0. The test is
  now the sideways push itself: |tw| / cur (the velocity's change across
  his old run) of sp / 32 or SKID_DV = 12 a tick, the less (the angle
  bar below 384, a fixed bar above). Probe (a copy in the scratchpad: up,
  B every 10, then 40 ticks of a pad): RIGHT, up-right and down-right are
  green from tick 0 at 908, 1,405 and 1,849 (step a: down-right from 14,
  23 and 28; RIGHT at 1,405 / 1,849 from 11 / 20); straight up held,
  tapped straight runs (up or diagonal), letting go and pulling straight
  back stay clean at every speed. driftTest gained the check (a hard cut
  at about 1,850: green on its first tick, 10+ of 20). Bots over 40 games:
  the drifter's green ticks 19,624 -> 36,214 of 125,367 carrying (he
  zigzags every 8 ticks at tapped speed), the sprinter and the timer 0,
  every play and score unchanged (slip and drift are drawn, never played).
  One new puff in the zoom pass: the QB, scrambling left, presses UP and
  curves upfield at 520 (about 1.6 degrees a tick, 30 off his line): 4
  green ticks, a real turn. jitter.txt + tools/jitter.py: 0 mismatches
  (502 frames; still 9, rocks 1/21, kick hook 1/182 as before). drift.txt:
  cuts, snaps and U-turns green, u_tapped / v_brake / w_brake2 clean. All
  perf averages under 16.7 (title 12.2). `chgame test` OK.
- b: image 49,496 B, RAM 15,308 B (+220 / 0 on a-fix0's 49,276). The
  arcs: the QB's aim line to the picked receiver is the throw's parabola,
  lifted as the ball would fly (6.4 px a whole 5 yd of the throw, at least
  one: the engine's peak), its 15 marching dots 3 px white near the top
  (nearer us), 2 px gold, 1 px orange at the ends, a NIGHT pixel under
  each on the turf (the arc's shadow). The ball's trail (a pass or a kick)
  keeps its 16 lifted places but takes its thickness from the height of
  each place in its flight (recomputed from b.t, b.T: no RAM): 3 px near
  the apex, 2, then 1 toward the ends, its colour two shades dimmer a step
  down and fading to plum down the tail (TC[k / 4 + 6 - 2n]), and a NIGHT
  dot a place on the turf under it. TC moved to file scope and the aim's
  dots index it (a table of their own cost 8 B of RAM). First cut +264
  (the aim 160, the trail 104), trimmed to +220; the two shadows are 80 B
  of it (the first thing to cut if the later steps need room). The
  receiver's lock-on, glow and arrow are still the brightest thing on
  screen. pass.txt re-cut: pass_read_march (the dots step), pass_switch
  (a taller arc), and a cross-field throw (cross_read, cross_air1-5: the
  arc bows up the screen); every frame read. Frame times (one round):
  pass_read 8.5, pass_air 5.9 (step a: 8.5 / 6.5); title 12.8, all under
  16.7. look.txt unchanged but for the kick's trail. `chgame test` OK.
  (docs/gameplay.gif not re-recorded: it still shows the dotted line.)
- c: image 49,916 B, RAM 15,308 B (+420 / 0 on b's 49,496). You are always
  at the bottom: when the human defends (humanSide 1: scrimmage downs, the
  CPU's kicks, so every kick he receives) the view turns 180 degrees about
  the camera (Field.h `flip`, set at setPlay; a change of turn between plays
  forces the wipe, as a kick return into your own offense had none). The
  turf (ground()) is drawn unturned and then turned as a whole (the
  framebuffer reversed, each byte's two pixels swapped: within perf.txt's
  run-to-run noise, under 1 ms a frame); sx()/sy() return 127 - p turned, so the men, the ball, the cues,
  the pops (their scroll included) and the edge arrows all follow; the
  end zones' names moved out of ground() into names(), drawn after the
  turn, so they read upright. Men are drawn as their mirror (face ^ 2, the
  run negated: poses and flips as they are, the set stance by side ^ turn),
  far to near on ~y. The trail's lifted places add -z turned (lift is up
  the screen either way); the clods' and the knock's screen directions are
  negated (the camera's kick stays the unturned picture's: the knock, the
  wall jolt and the TD jolt turn with the world; the pile's nod is the one
  that goes up the screen when turned, kept for the bytes). The camera's
  aim row is mirrored too (127 - focus in the unturned frame), so the aim
  sits on row 72 either way: on defense the line of scrimmage is at row 40
  with the offense's backfield in view, as an offense sees the defense (a
  plain rotation had it at row 24 under the HUD and the HUT plate, the QB
  off the top). Pad: Screens' pad() multiplies dx, dy by -1 turned (up is
  up the screen). Cost by piece (each measured by removing it): the
  framebuffer turn 60, names() split out 40, sx/sy 28, poseFor 28, setPlay's
  wipe 32, the knock 28, pad 24 (negating Pad's int8s was 56), the draw
  order 12, the focus 12, the clods 14, the trail 12; a word-wide turn was
  +76, an out-of-line one +4. Scripts: the pad holds of every J D (after
  the call) and J K0 section are mirrored in ball.txt, drift.txt, perf.txt
  and jitter.txt's drift track (UP <-> DOWN, LEFT <-> RIGHT) and their prose
  updated, so the plays are the same tick for tick: hits.txt, drift.txt and
  ball.txt H lines identical to the pre-step build; look.txt's unturned
  frames pixel-identical (the turned ones: set/live defense, the opening
  kickoff you receive, pause). jitter.txt gained track 8, defense (J D,
  CLOSE, the linebacker up and across with taps, 100 frames); jitter.py
  reads the W line's new last number (flip), finds the field's layers in
  the frame turned back and negates the men's and ball's world numbers:
  all zeros on lines, hashes, numbers, sidelines, pops, men and ball (602
  frames; hit, crush, drift and defense turned); still 12 (the defense
  track's 3 are a hitstop's kick thud, as counted before), rocks 1/22 (one
  CPU back's own +1/-1), cue 1/44: one false find, the "you" underline
  lying on a yard line's white row (the detector takes any 13 white px).
  Frames read: set/live defense, a J D play on each card, J K0 (the kick
  down the screen at your returners, the catch, the run up, a cut and a
  skid), hits.txt's p_ and d_ to g_ sections, drift.txt turned. perf.txt
  averages all under 16.7 (turned: before_contact 6.8, smash 8.6, pile 7.2,
  drift 5.5; title 11.5). `chgame test` OK. Not done: docs/gameplay.gif
  still shows the defense clip unturned (not re-recorded).
- c-fix0: image 49,948 B, RAM 15,308 B (+32 / 0 on c's 49,916). The
  review's fixes for c. Turned, the throw and the kick face the camera:
  poseFor() maps THROW (a back view) to CATCH (front, arm up) and KICK to
  RUN_D (front, the stride's leg out) when field::flip; new front poses
  (THROW_D, KICK_D) do not fit: sprites.py's pose table is already at its
  255-byte cap (+12 B). The pile's nod and the touchdown's jolt go through
  a new nod() in Screens.cpp, negated when turned, so they move the screen
  the same way on defense as on offense (+20 B); the wall slam's jolt and
  impact()'s kick are world-directed and were already right. Re-proved:
  jitter.py 0 mismatches on every layer but the known you-underline cue
  (1/35), as in c; look.txt pixel-identical to c; hits.txt differs only in
  p_pile (the nod); a J K0 probe and four J D downs show the CPU's kicker
  and punter front-facing kicking down at you and the QB front-facing as
  the pass leaves. perf.txt averages all under 16.7 (highest: title 9.5).
  docs/gameplay.gif re-recorded (`chgame gif`, 941,695 B): its defense
  clip is now turned. `chgame test` OK.
- d: image 50,172 B, RAM 15,308 B (+224 / 0 on c-fix0's 49,948). The
  end zones: the team's name once, huge (the 3x5 font, each pixel a block
  330 / width px wide, 17 for BOLTS, 22 for NEON, and 10 tall: 50 px of the
  zone's 64, about 330 of its 341), a 50 % checker of NIGHT written straight
  into the framebuffer row by row (a byte's nibble a pixel: a block's edge
  may be a pixel ragged, as a checker's is), no shadow; the checker's phase
  is pxL + pxU, so it rides the turf (and keeps its parity turned); drawn
  in names() after the turn, so it reads upright on defense. The three
  repeated names with their ink shadow and the PLUM diagonal stripes (they
  were invisible on the BOLTS' PLUM) are gone. gfx_dither was tried first:
  +724 B and +296 B of RAM (the library's span routine runs from RAM). One
  colour, NIGHT, for both zones (a step under each, ramp(ramp(c).dk).dk,
  cost 72 B; a two-way pick 28): on the NEON's VIOLET it is a firmer tone
  than on the BOLTS' PLUM. The goalposts: the post from its base on the end
  line to the crossbar 7 px out, the uprights 16 px on, leaning away and
  in as before, all drawn in three passes (an INK shadow 2 px down-right,
  ORANGE 1 px, GOLD): 200 B as first written, drawn after (and in the same
  loop as) the walls, so the uprights stand over them; the end zone fill
  lost its visibility test and its INK guard (fillRect clips; neither team
  colour ramps to INK). Not built: the post collision (knocked down, the
  rainbow blink, a sound): 10 B were left under 50,182 and it needs about
  120-160 (a test in settle(), an event, a sound, the blink). td.txt
  re-cut in its notes only (every frame from td_glide on shows the end
  zone: the name's blocks, the post and its shading; the slam). Frames
  read: td.txt all, a probe of the CPU's first and goal at your 3 (turned:
  the NEON's E and O upright at the bottom) and of your own 5. jitter.txt
  + tools/jitter.py as c-fix0 (0 on every layer, the known cue 1/35);
  perf.txt averages all under 16.7 (title 11.0), td.txt's before 7.6 and
  blammo 11.8. look.txt run (no end zone in its frames). `chgame test` OK.
- w: image 50,172 B, RAM 15,308 B (+0 / 0 on d: docs and media, no code
  change; the GRIDIRON pass's step w). README (GRIDIRON; no SELECT toggle;
  always at the bottom; the arcs; the skid; the end zone), DESIGN (the
  budgets at 50,172; step d's and step a's cuts, the post collision not
  built), NOTES (the jitter counts, eight tracks; "The picture" levers and
  the skid's; the frame times re-measured, all under 16.7 ms: title 12.2,
  pass read 7.9, blammo 11.8; the cuts of this pass; not done: the post
  collision, the auto-pick's flicker; spare 260 B). Scripts: look.txt's
  comments (GRIDIRON, the turned kickoff); every script run (look, hits,
  pass, td, ball, drift, zoom, hit, jitter, perf: all ok; jitter.py 0 on
  every layer, the known cue 1/35). gameplay.txt re-cut as five clips of
  real plays (01 title; 02 the pass, the aim arc and the arced trail; 03
  the boosted run and the skid; 04 the TD, the huge name, the slam; 05
  defense from the bottom, a PERFECT hit), the juke clip dropped; the
  sounds checked with `state` every tick; docs/gameplay.gif 810,533 B,
  218 frames, every clip read frame by frame. docs/cart.png from
  tools/cart.py: unchanged (GRIDIRON since step a). out/CHGame-Balls.chgame
  rebuilt (18 games, 1,870,085 B). `chgame test` OK.
- u: image 50,356 B, RAM 15,308 B (+184 / 0 on w's 50,172; 76 B spare
  under 50,432). The user: no HUT text, no text selector for the throw, a
  flashing back-button sprite instead; a second, bigger ball as it zooms at
  the camera. The CPU's HUT... HUT... plate is gone (A: HIKE and the kick
  prompts stay; the HUT sound stays). The pass read's strip is gone (the
  three chips, their words and the INK band): the cues on the field are the
  selector, unchanged (so the open colours now show only on an off-screen
  man's edge box). In its place a D-pad (sprites.py dpad_down, 11x12, NIGHT
  arms, its down arm a row longer) at the bottom centre (59, 112), its down
  key painted over the art by one fillRect: gold while the back is the
  pick, else WHITE / CHROME every 16 frames; the sack clock is a 2 px bar
  along the bottom edge (y 126) on a 3-row INK band. A remap for the key's
  colour cost 4 B more than the fillRect. The big ball: sprites.py
  ball_big_h (12x8) and ball_big_v (8x12), laces and stitches, PLUM noses,
  drawn as loose parts (sprite4 by PART_AT, no pose: the POSE table stays
  248 of its 255) once sc >= 512, at sc / 2 (256-384), so the swap from the
  small ball at 2x is seamless and it peaks at 3x as before. Its spiral is
  SPR_FLIP_V (the library mirrors H only at 1:1); a high kick's tumble is
  big_h, big_v, big_v flipped, big_h flipped (about 12 B). Costs: the big
  ball 120 B of art and about 60 of code; the pad 55 of art and about 70
  of code; the strip and plate gave back about 130. pass.txt re-cut: the
  read with the pad (pass_read: the key white; pass_read2: the auto-pick on
  the back, gold), LEFT (pass_read3 white, pass_read4 chrome), DOWN
  (pass_back, pass_back2 gold), the throw with the big ball near the apex
  (pass_air2 to air4), the kick's big ball (kick_air2, 3). Frames read:
  pass.txt all, look.txt set_offense (A: HIKE) and set_defense (no plate).
  perf.txt (calibration 735, a busy host) averages all under 16.7: title
  12.4, smash 12.9, pass_read 9.6, pass_air 9.6. jitter.txt + jitter.py as
  w (0 on every layer, men and ball; the known cue 1/35, rocks 1/22).
  docs/sprites.png regenerated (the loose parts last). docs/gameplay.gif
  re-recorded (809,147 B, 218 frames; the pass clip read frame by frame:
  the pad gold on the back, white on the others, the big ball near the
  top). out/CHGame-Balls.chgame rebuilt (18 games, 1,870,264 B). The
  goalpost as drawn, for the user to redraw: out/goalpost/goalpost_1x.png
  and goalpost_grid.png (12x, a pixel grid). `chgame test` OK.
- arc: image 50312 B, RAM 15308 B
  (-44 B. The aim arc is seven 1-px GOLD dots, 8 steps apart, marching to
  the receiver a step every 2 ticks and blinking (frame & 8); the turf
  shadow dots stay)
- arc2: image 50388 B, RAM 15308 B
  (+76 B. The aim arc's dots 2x2. A pass is drawn 1.5x as high (the ball's
  lift, its trail via track(), the aim arc's peak 48/5 px a 5 yd) and the
  pass camera rises half that (3/4 z, turned with field::flip). The D-pad
  hint 15x14: four separate CHROME keys with gaps, the down key painted at
  (63,120); drawn at (57,111). 44 B spare)
- dpad3: image 50396 B, RAM 15308 B
  (+8 B. The D-pad's four keys all 5x5 (a 3x3 face), 15x15 at (57,109): its
  bottom row is 123, a pixel clear of the sack bar's ink at 125; the down
  key painted at (63,120) 3x3. 36 B spare)
- release: image 49772 B (rev 0) / 49848 B (rev 1), RAM 15316 B
  (the release polish: the cover's lettering on the title and the menu, the
  2x figures of HALFTIME and the final in `text35x2`. `passing()` replaces
  six copies of "the passer still has it"; `chgame test`'s statistics
  proved it changes nothing. Rules fixed, each with a check in
  `rulesTests()`: a returner's fumble that the kicking side recovers is
  their ball where they fell on it (they got it back at the kickoff spot,
  or on fourth down again); a kick returned for a touchdown is no
  takeaway; the yards are signed, so a side with a net loss no longer
  fills the final's bar. QUIT during a touchdown no longer leaves the
  strobe on. The size search over `noinline`s and optimizer flags in
  Game.cpp, Fx.cpp and Save.cpp, with a few shorter forms of the same
  drawing, took 508 B back, room for the kit. 584 B spare on rev 1)
- signs: image 50244 B (rev 0) / 50316 B (rev 1), RAM 15324 B
  (HALFTIME and the final's headline are the kit's signboard, `neonTitle`, as
  on the other sports' result; the score under it moved from y 28 to 33. The
  kit's lettering fades from white to aqua to violet in dots. 116 B spare on
  rev 1)
