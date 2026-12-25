# BLPong: design pass

The method is in [docs/design-method.md](../../docs/design-method.md).
Evidence comes from the simulator (`look.txt`, `match.txt`, a probe script
that snaps a REMIX rally every 6 frames), the host tests, and a scratch
policy harness. The harness compiled `Pong.cpp` with test policies for
side 0 and played 6 matches per rival per level:

- **TRACK**: follows the incoming ball's current x with no lag. This is
  the "simple play" policy.
- **NOVICE**: TRACK with 14 ticks of lag and ±50 mm of noise.
- **SKILLED**: predicts the crossing with 10 ticks of lag and ±25 mm of
  noise, and hits away from the rival.
- **EXPERT**: the same as SKILLED with 6 ticks of lag and ±15 mm of noise.
- **AI-230**: the rival AI at skill 230, with power set to 0 or 255.

## Classification

| | |
|---|---|
| Core verb | slide the paddle to meet the ball; choose where on the paddle (angle) and, in REMIX, whether to step in (smash) and swing (curve) |
| Intent | *Every return is a little bet: play it safe off the middle, or take it on the edge or step in for a smash, and feel the rally heat up until somebody cracks.* |
| Structure | simultaneous real time; first to 11, the player who lost the point serves; about 2 to 4 minutes |
| Skill vs chance | almost all skill: reading the ball and positioning. Chance comes from the serve's ±1500 angle jitter and the power-up spawn spot |
| Head vs hands | about 20/80: reading the angle and the hop, and choosing the edge or the step-in; the rest is hands |
| Competition | symmetric; the rival is a real opponent |
| Play type | agon, arcade |
| Key moments | the rally heating up (speed bar), the angled winner, the smash, MULTI-BALL, the match-point slow motion |

## Lens and stage findings (before the pass)

| Question | Answer | Evidence |
|---|---|---|
| Simple play loses? | **no** | TRACK won 11-0 against every EASY and CLUB rival in both modes, and against most PRO rivals. The rivals never scored against a paddle that just follows the ball. |
| Rivals form a ladder? | **no** | The rivals lost only through their own random error. NOVICE lost every match; TRACK won every one. PRO PIXEL in CLASSIC could not miss: EXPERT and SKILLED scored 0 points, and rallies averaged 179 hits over 1310 s. |
| Each rival's style visible? | **no** | High-nerve rivals (PIXEL, BLAZE) were the *weakest*. Their contact "swing" pulled the paddle off the ball, and they lost 11-1 to TRACK. |
| Smash is a choice (step in)? | **no** | In 10 AI matches, 296 height smashes happened and none came from stepping in. The second hop peaked at the home line, so stepping in met the ball lower. Smashes happened by accident. |
| Match has a shape / no dead time? | **no** | CLUB vs CLUB in CLASSIC lasted 634 s. Early rally hits (speed 21) could never be missed, so they were filler. AI serve delay was 35-85 ticks on top of the 80-tick point pause. |
| Input is immediate? | partly | Paddles respond on the next tick. An A press in the first 20 ticks of SERVE was lost. |
| Strongest feedback to the biggest event? | **no** | Every return over 40 mm/tick got the smash treatment (4-frame hitstop, shake, flash, SMASH sfx), so fast late-rally returns looked like smashes. |
| Failures readable? | yes | The ball goes past the paddle, an OUCH! banner shows and the end line flashes. |
| Rules the screen never shows? | **no** | The smash height was invisible. Only the ring and drop line showed height, in the arena cam only. |
| Visible progress / interest curve | yes | The score, the RALLY counter, the speed bar, the MATCH POINT banner and slow motion are all present. |
| Accessibility / modes | yes | The menu defaults to PLAY!, A SERVE blinks, and SELECT toggles the view at any time. |
| Fine and coarse aim | yes | A 1-tick tap moves the paddle about 7 mm (0.4 px). A full sweep of the court takes about 0.7 s. |

## Revision log

1. **Rival error vs ball difficulty** (Pong.cpp `aiThink`). *Observation:* simple play shut out EASY and CLUB. *Cause:* the error ±((255-skill)·2+10)·speed ratio made the AI whiff easy balls, and its angles never beat a paddle that just followed the ball. *Options:* make the angles stronger; scale the error with speed; slow the paddles. *Change:* halved the base error (this reverted nothing), and made the error grow with the square of the rally speed with a floor: `((255-skill)+30)·(r²+16r)/512`. *After:* TRACK went from 36/36 to 13/36 wins against CLUB (REMIX). The CLASSIC PRO PIXEL stalemate ended: rallies dropped from 179 to 24 hits and matches from 1310 to 278 s.
2. **Swing compensation.** *Cause:* nerve>150 rivals forced the paddle sideways for 7 ticks before contact, carrying it about 80 mm off the ball. *Change:* the AI starts 70 mm back on the other side of its swing. *After:* PIXEL and BLAZE CLUB went from losing 11-0/11-1 to TRACK to winning.
3. **Angle pays.** Edge hits fly up to 39% faster (`ANGLE_BOOST`, capped at `SPEED_TOP` 62). The rival's lean scales with nerve and skill (`(nerve+skill)·skill/255·half/600`), so PRO PIXEL hunts the corners and EASY rarely does. This is the triangularity: the edge is a faster, steeper ball, and you risk missing it.
4. **Hotter rallies.** `SPEED0` went from 21 to 26, `SPEED_MAX` from 50 to 58, and the per-hit ramp from 2.7/4.7% to 5.5/7.0%. *After:* matches dropped from 100-630 s to 100-290 s. Rallies against CLUB average 10-15 hits. Trying `SPEED_MAX` 52 lengthened CLASSIC PRO rallies by about 50%, so 58 was kept.
5. **The smash made a choice** (the biggest REMIX change).
   - *Cause:* the hop was computed from real speed, so its shape changed with speed. The second hop peaked at the home line, and launching from the contact height added to the arc.
   - *Attempts:*
     - (a) `LOFT_VY` (keep a slow ball's loft) gave 2400 smashes a match and smash-for-smash stalemates. **Reverted.**
     - (b) Lowering `SMASH_Z` alone gave automatic smashes at the home line. **Reverted.**
     - (c) Gravity per ball, scaled with vy² (`Ball::grav`, `ARC_VY` 31). Every return now traces the same arc and comes down just in front of the far paddle's home line, launched from whatever height it was hit at, with `SMASH_Z` at 110 mm. **Kept.**
   - *After:* host test `arc`, at both speeds and both contact heights: the ball peaks at 159-193 mm over the step box and is at 8-21 mm at home. Of 421 height smashes in AI matches, 416 came from stepping in, against 0 of 296 before.
   - *Rival styles:* BLAZE and BRICK smash 4-8 times a match, PIXEL 4, VEX about 1, and NANA and BIRDIE never.
   - *Balance:* a smash-heavy AI-230 beats a no-smash one 25/36 to 23/36 against PRO. That is a reward, not a dominant strategy.
   - *Fix along the way:* the rival AI now plans the step in from the ball's height at each depth and the time it has. It no longer retreats halfway because the ball already reads high.
6. **The smash is visible.** The ball's ring turns gold when the ball is high enough to smash *and* over a step box, in both views. Before, the arena cam showed it in violet only and the top view showed nothing. Over mid court the ring stays plain, because nobody can hit it there.
7. **Feedback matches weight.** Hitstop, flash, the SMASH sfx and "SMASH!" now go to smashes only. A fast late-rally return gets a small shake and a star burst.
8. **Less waiting, nothing lost.** A pressed during the ball's 20-tick settle is queued for the serve. The rival serves after 25-55 ticks instead of 35-85.
9. **EASY a first-timer can beat** (game-local, so CLUB and PRO are untouched).
   - *Observation:* NOVICE won 0-1 of 36 against EASY in each mode, with rallies of about 2-5 hits. The ladder check says a first-time player must be able to beat EASY.
   - *Attempts:*
     - (a) A skill offset alone (-40, -60, -80). At -80 NOVICE won about 55%, but rallies were only 2.7 hits: points ended in mutual whiffs. **Not kept.**
     - (b) A "gentle" rival alone: it aims toward you instead of away, with no curve swing and no step-in. Rallies got longer, but NOVICE still won 0-1 of 36. **Not kept alone.**
     - (c) Gentle plus the old, slower rally (`Game::easy`: serve 21, ramp 2.7/4.7%, top 50, with the AI's error measured against that pace). NOVICE still won 0-1 of 36. **Not kept alone.**
     - (d) (b) and (c) plus a skill cut (`GENTLE_CUT`). At 40 NOVICE won 31-33%, at 45 it won 40% / 33%, at 48 it won 35% / 31%, and at 50 it won 60% / 63% (48 matches per mode). **Kept at 50.**
   - *Change:* `Ai::gentle` and `Game::easy`. Screens sets both for EASY against a rival, and the HUD speed bar spans the pace in use.
   - *After:* NOVICE wins 29/48 in REMIX and 30/48 in CLASSIC against EASY, with rallies of 4-8 hits. CLUB and PRO run the same code as before.

## Final ladder (REMIX / CLASSIC)

EASY is from 8 seeds per rival (wins out of 48). CLUB and PRO are from 6 seeds per rival (wins out of 36); that code path is unchanged by #9.

| policy | EASY | CLUB | PRO |
|---|---|---|---|
| NOVICE (lag 14, noise 50) | 29 / 30 (60%) | 0 / 0 | 0 / 0 |
| TRACK (simple, no lag) | 48 / 48 | 13 / 9 | 2 / 0 |
| SKILLED | 48 / 48 | 35 / 34 | 23 / 22 |
| EXPERT (lag 6, noise 15) | | | 33 / 35 |

Within each level the order follows the kit's field distance: PIXEL (home) is the hardest, then VEX, then BLAZE, BIRDIE, NANA and BRICK. At EASY, PIXEL (0/8) is clearly the hardest rival for a novice.

Host tests added:

- `simple`: TRACK wins ≤ 2 of 6 against CLUB PIXEL in each mode (it measured 1/6).
- `easy`: a 14-tick-late tracker wins ≥ 3 of 12 against EASY NANA and PIXEL (it measured 5/12 and 4/12) and ≤ 1 of 6 against CLUB PIXEL (it measured 0).
- `arc`: a smash only comes from stepping in, and a smash skims.

## Unresolved

- EASY was tuned to a model player (NOVICE); a real first-timer may differ. `GENTLE_CUT` is steep: between 45 and 50 NOVICE's win rate jumps from about 35% to about 60%. Retune it after a playtest. EASY PIXEL stays hard for a novice (0/8).
- CLUB far-field rivals (BLAZE and BRICK at skill 130) still lose about half their matches to TRACK. That is the kit's skill table.
- Match-point slow motion runs at a third of real time but gives the human three times the wall-clock time to react. This may be an unintended clutch assist. It was kept as drama.

## Playtest questions

- Is the gold ring noticed, and do players learn UP = step in = smash without reading the README?
- Does the uniform hop arc feel natural at top speed, where gravity is strong?
- With speed 26 to start, is the first return comfortable for a new player?
- Is first to 11 too long on the handheld (about 3 minutes against CLUB)?

## Kit proposals

- `rivals::skill`: real-time games may all need what Pong does locally (a gentler EASY: a feeding rival, a slower pace, skill -50). A shared "real time EASY" helper could replace each game's copy.
- The ones already in NOTES.md (shadow ring helper, `view::hall`, a generic `predict`).

## Sizzle pass

Particles are the kit's pops (`SIZZLE_NO_PARTICLES 1` in Fx.h). Sizzle still
draws the banners, floats and shake.

### Event -> feedback

| Event | Pops | Other feedback |
|---|---|---|
| Your point (P1 or P2 in 2 players) | **RAINBOW** (`pop::rainbow`, 24 + ring) at the goal | POINT! banner, shake 14, flash, POINT jingle |
| The rival's point | single burst (12) in the rival's colour | OUCH! banner, shake, red flash, LOST; **"SO CLOSE!"** float by your paddle if it missed by < 70 mm |
| Smash | **RAINBOW** (16) | 5-frame hitstop, shake 10, flash, SMASH sfx, SMASH! float |
| Rally 10 / 15 / 20 / 30 / 50 | **RAINBOW** (12, 20 from 20 hits) | RAINBOW banner |
| Rally 5 | none extra | cyan banner (new: EASY rallies run 4-8 hits) |
| Match won | **RAINBOW** fountain (30) + a burst under the banner | YOU WIN! rainbow banner, strobe, WIN, LED party |
| Return | single burst in the hitter's colour, 3-12 dots by speed + rally length | sfx pitched by speed, paddle glow |
| Your first return (this power-on) | gold burst (10) | NICE! float, small shake |
| Blistering return (> 46 mm/tick) | white burst (4) | shake 5 |
| Power-up collected / appears | burst (14 / 6) in its colour | banner / SPAWN |
| Wall / floor hop | 3 violet / 2 floor-coloured dots | WALL / BOUNCE |
| Hot rally (speed bar past gold) | a spark trail off each ball every 4 ticks (gold, then hot) | the speed bar |

### Newcomer findings

- **Time to fun.** A fresh save was REMIX against **PIXEL on CLUB**, the
  hardest rival in the game for a novice (0/8 even on EASY). The versus card
  dropped an A press in its first 20 ticks, and the first server was random.
  Before, a player mashing A from the title got PIXEL CLUB, lost the third
  press, and the earliest serve was 4 presses and about 45 ticks after the
  title (one time in two the rival served first, adding 25-55 ticks plus the
  flight). After: a fresh save is REMIX against **NANA on EASY**. The versus
  card takes A after 4 ticks, and you always serve the first point. A, A, A
  reaches your serve in about 10 ticks, and the fourth A (queued while the
  ball settles) launches the ball at about 25 ticks.
- **Prompts** (coaching for this power-on, gold/white blinking, beside your
  paddle in both views): `<` `>` arrows until you have moved the paddle for
  24 ticks; "UP!" above the paddle in REMIX while a ball coming at you is
  smashable over your step box (its ring is gold), until your first smash;
  "A SERVE" now alternates gold/white instead of blinking off.
- **Forgiving start.** On EASY your paddle catches a ball up to 30 mm past
  its ends (`EASY_REACH`, side 0 only, a little magnetism). Host test
  `easy`: the late tracker beat EASY NANA+PIXEL 5/12 and 6/12 (was 5/12 and
  4/12). CLUB stays at 0/6, and CLUB and PRO run the same code as before.
- **Losing.** A AGAIN / B MENU now works after 24 ticks (was 40), and the
  versus card is skippable at once, so a retry takes 2 presses.

### Kept / reverted

- Kept all of the above. Measured in the simulator: first-time prompts
  (arrows, UP!, NICE!, SO CLOSE!), a smash's rainbow mid-life, the point
  rainbow and the rival's single-colour burst.
- "SO CLOSE!" was first at < 90 mm. It fired for a ball that went round
  the wall well wide, so it is now < 70 mm. Sizzle's float holds 7
  characters, so `SIZZLE_FLOAT_CHARS` is 10.
- The "UP!" prompt first also fired for a ball behind the paddle after a
  wall bounce. It now needs the ball in front of the paddle's face.
- Flash: 43,420 B before, 44,252 B after.

### Playtest questions (sizzle)

- Does "UP!" come early enough to step in, or does it only teach the idea?
- Is EASY_REACH visible as "it went through my paddle's air"? At 30 mm
  (1.6 px top view) it should not be.
