# BLFoos: the design pass

Method: [docs/design-method.md](../../docs/design-method.md). The numbers
below come from the host tests (`chgame test`, `tools/tests/test_foos.cpp`)
and from throwaway diagnostics built on the same sources. "The reflex bot"
plays through the human controls (rod auto-picked, others on the 45 %
assist): it slides the held rod onto the ball and taps A when the ball is in
reach. It reacts instantly and never aims. "Lag 8" is the same bot seeing
the ball 8 ticks late, a stand-in for a slow first-timer. Rival skill: far
EASY 80, CHAZ EASY 150, CHAZ CLUB 205, CHAZ PRO 245. Unless noted, each
row is 24 matches to 5.

## Classification

| | |
|---|---|
| Core verb | slide a rod onto the ball's line and snap a kick (tap, or hold to wind up) |
| Moment-to-moment intent | see where the ball will cross your rod, get a foot behind it and rip a shot past the keeper before the rival does it to you |
| Structure | simultaneous, real time; first to 5 (or 10); about 2-4 minutes |
| Skill vs chance | skill; the only chance is the serve's side and pace and how the ball bounces off the men |
| Head vs hands | mostly hands: reading the ball's path, timing, alignment; the head picks the rod and the moment to wind up |
| Competition | symmetric contest against a rival AI or a second player on the same handheld |
| Play type | agon, table game (arcade foosball) |
| Key moments | the shot that beats the keeper; the goal; the save; the clearance from your own goalmouth; match point |

## Findings (lenses and stage checks)

Answers as the game played before the pass, with the evidence.

| Question | Answer | Evidence |
|---|---|---|
| Fairness / Punishment: does losing feel like your own fault? | **no** | Own goals (a side's own touch sending the ball into its own goal) were 40-50 % of all goals. A goalie with the ball behind him could only push it in: winding up moved the foot back into the ball, a sliding assist man shoved it. Reflex bot vs CLUB: 76 own goals, 349 own blocks in 24 matches |
| Simple play loses (CLUB and up)? | **no** | Standing still won 9/24 against far CLUB (130) and 3/24 against CHAZ CLUB, mostly from the rival's own goals |
| Do the rivals form a ladder? | **no** | Reflex bot won 20, 9, 3, 7 of 24 against skill 80, 150, 205, 245: PRO was easier than CLUB. The host test's PRO vs EASY was 26-18 |
| Control / Transparency: can you aim? | **no** | A round foot turned the ball by the contact point: 6 mm off centre was 9 degrees, the whole foot +-59. The strategy view shows about 0.1 px per mm, so the angle came from offsets you can't see. From midfield, 7 mm (under a pixel) was the difference between on target and wide |
| Elegance: do your own men help you? | **no** | Assist rods tracked the ball's line, so they stood in front of your own shots: about 12 own blocks per match for the reflex bot |
| Moments: does the biggest moment get the biggest feedback? | **no** | Slow motion (the game's tension device) fired 41 times a match, about 34 s in all. Only 1.7 of those ended in a goal, and most goals got none |
| Feedback: is any feedback misleading? | **no** | A slow-motion ball off the post got POST! and the rival's happy face, then went in and got GOAL! as well |
| Judgment: does the result say how well you played? | **no** | "50 SHOTS 82 SAVES": every hard touch toward a goal counted as a shot, every block by any man as a save |
| Interest curve / Visible progress: rising stakes? | partly | The score and target are always on screen, but nothing marks match point |
| Input is immediate? | partly | A press acts on the next tick and the wind-up shows at once with a sound. A tap shorter than the hitstop (4 frames) or between slow-motion ticks was lost |
| No dead time? | partly | Goal to next serve: 170 ticks (2.8 s), the celebration. Dead balls: 240 ticks, under 1 a match in real play. Slow motion was the dead time (see above) |
| Toy: is moving the ball fun on its own? | yes | Kick speed scales from tap 17 mm/tick to full 45, sparks and hitstop on smashes, the men really spin |
| Accessibility: start within seconds? | yes | Title, A, PLAY! (A), versus card (A after 20 ticks); hint line "UD SLIDE A KICK B ROD" on the first serve |
| Modes: is it ever unclear what the buttons do? | yes, clear | The rod you hold is named in the HUD (gold if you picked it); in the broadcast view its men have a white band |
| Spectation | n/a | real time, no waiting on the AI |

## Revision log

Each change is checked with the same seeds before and after.

1. **The goalie's roll.**
   *Observation:* the human side's most common own goal was "goalie, idle,
   ball behind him" (36 of 24 matches against CHAZ EASY and CLUB). The
   rival also scored 15 own goals off its defence.
   *Cause:* the goalie and defence could not touch a ball behind them
   except by pushing it backward.
   *Options:* a slope that rolls the ball out of the goal area; assist rods
   that avoid the ball; a forward roll over the top (as on a real table).
   *Change:* A on a goalie or defender with the ball 6-100 mm behind him
   rolls the rod forward over the top (2600 per tick), and the foot comes
   down behind the ball moving forward. The AI does the same.
   *Evidence:* the rival's own goals against the still policy at CLUB
   dropped from 11 to 2. Host test `roll` fails on the old code (it scored
   an own goal) and passes now.

2. **The lift.**
   *Observation:* 12 own blocks per match. A clearance from the goalie
   rebounded off your own defence and past the raised goalie.
   *Change:* the men in front of their own side's hard ball (faster than 6
   mm/tick) raise their feet and let it through.
   *Evidence:* own blocks for the reflex bot went from 57-113 per 6 matches
   (depending on the rival) to 3-18 per 12. Host test `lift`: a goalie's shot used to stop at x 435, now it
   passes all three rods.
   *Attempts:* (a) lifting backward hit the incoming ball with the rising
   foot: the "defence, return, ball behind" own goals stayed at 10-11, so I
   reverted it. (b) Lifting forward, and dropping the lift once the ball was
   20 mm away, made the returning foot swat it back: own blocks rose, so I
   reverted that too. (c) Kept: lift forward at 4000 per tick, held until
   the ball is 60 mm past.

3. **A soft return.** The follow-through came back through the strike
   zone at 1100 per tick and knocked a ball behind back into the goal
   (about 5 of 24 own goals). Now it moves at 300 per tick inside the strike
   zone. "Defence, return, ball behind" own goals: 9 to 1-2.

4. **A soft back heel.** Back heels were full-power kicks at your own
   goal: 11-19 own goals per 24 matches were "midfield, swing, ball behind".
   A back heel now always swings at 1100 per tick, a pass. The AI back-heels
   only a slow ball. Those own goals dropped to 3-4. Reflex bot vs CLUB:
   own goals 17 to 6, wins 6/12 to 11/12.

5. **Assist rods step aside from a ball just behind them** (under 60 mm):
   they no longer slide a man into it. Lag-8 own goals against far EASY
   went from 17 to 7 per 12 matches.

6. **The rival's reactions.** The AI re-thought every 20 - skill/14 ticks:
   PRO every 3 ticks (50 ms), CLUB every 6. Once own goals were gone, PRO
   crushed the reflex bot (0/12) while CLUB lost to it 11/12: a cliff.
   Tried 24 - s/16 (PRO lost 8/12 to the bot, too soft) and 22 - s/15
   (8/12, still too soft). Kept 21 - s/15 (PRO 5, CLUB 8, EASY 11). Final
   ladder for the reflex bot: 24/24, 24/24, 21/24, 12/24 against 80 / 150
   / 205 / 245 (it was 20, 9, 3, 7). The host test's PRO vs EASY went from
   26-18 to 30-4.

7. **Slow motion only for a shot that has beaten the men.**
   `foos::threat`: the ball is heading into the mouth, hard, from within
   400 mm, and no man of a rod between it and the goal can reach its line
   in time at full rod speed. Slow motion went from 41 to about 10 a match
   (34 s to 7 s); goals among them went from 1.7 to 3.9 of 7.
   *Attempts:* full speed and inside the mouth (no reach test): 20 a match,
   2.3 goals. Half rod speed for the reach: 14, 2.6 goals; reverted.

8. **Flat feet.**
   *Observation:* the shot angle came from contact offsets under a pixel.
   *Change:* after a swing contact, the ball's direction is blended 160/256
   toward the foot's velocity (forward plus the rod's slide), and its speed
   is kept.
   *Evidence (a still kick from the midfield centre man):* the angle across
   the whole foot went from +-59 to +-21 degrees, and 7 mm off centre from
   9 to 3 degrees. Sliding up while kicking gives +13 to +22 degrees
   whatever the small offset. Against CLUB, the reflex bot's forward kicks
   on target rose from 32 % to 39 % and the match got shorter (206 s to
   180 s).
   *Attempt:* making the AI aim 2.5x wider to make up for the flat foot
   made it worse (reflex bot vs CLUB: 16 goals against instead of 34);
   reverted.

9. **The verdict waits.** The SAVE! / POST! / SO CLOSE! banner and the
   rival's face come 24 ticks after the slow motion ends, and not at all if
   the ball goes in. Before, the GIF's shot showed POST! and CHAZ's happy
   face, then GOAL!.

10. **The result's stats** count shots on goal from the midfield and attack
    and the goalie's saves. A match against CLUB now reads, for example,
    "11 SHOTS 4 SAVES / 15 SHOTS 3 SAVES" (it was 50 / 82).

11. **MATCH POINT** is bannered (gold) at the serve when either side is one
    goal from winning.

12. **The kick latch.** A tap of A that starts and ends during hitstop or
    between slow-motion ticks is held until the next physics tick, so it
    still kicks.

13. **The rival aims by sliding** (all levels). Flat feet (8) took away
    the AI's aim, which came from the point of contact. Its clearances went
    straight into your assist men and rebounded past its own raised feet,
    and that is how passive play scored. Now, while its foot swings, the
    rival slides the rod away from the first man in its way, or to its aim
    side. Against far EASY, hold-A went from 15/24 to 0/24. CLUB and PRO got
    a little stronger: the reflex bot wins 12/24 and 8/24, not 21 and 12.

14. **The gentle rival (EASY).** EASY was broken at both ends: passive
    play won about half against far EASY, in stalled 7-8 minute matches,
    and the lag-8 bot won 0/24 against CHAZ EASY. On EASY, any rival now
    plays as one gentle rival:
    - fixed skill 90 whoever it is
    - re-thinks every 18 ticks
    - rods at 20 % speed
    - every kick soft (spin 1200; a tap is 1700)
    - never dozes, so it always plays the ball forward
    - won't kick a ball pinned against one of your men within 90 mm; it
      slides it off the man's line instead

    CLUB and PRO code paths are unchanged (`Ai::gentle`, set in Screens
    when the level is EASY). Tuning was done at 24-36 matches per point:

    | skill / think / speed | lag 8 | mash A | hold A |
    |---|---|---|---|
    | 90 / 18 / 30 (hard kicks) | 3/24 | 1 | 0 |
    | 90 / 18 / 20 (hard kicks) | 8/24 | 2 | 0 |
    | 90 / 18 / 12 (hard kicks) | 7/24 | 5 | 0 |
    | 40 / 24 / 12 (hard kicks) | 7/24 | 7 | 2 |
    | 90 / 18 / 20, soft kicks (kept) | 17/36 | 8/36 | 0/36 |
    | 90 / 22 / 20, soft | 17/36 | 10/36 | 0/36 |
    | 60 / 18 / 20, soft | 16/36 | 16/36 | 0/36 |

    Lowering skill alone moved the lag bot and passive play together.
    Rod speed and soft kicks are what help a slow, active player.
    *Attempt:* straight shots for the gentle rival's front rods (no slide)
    let rebounds back in (hold-A 7-11/24); reverted.

15. **Stall breaker.** A ball still between the two midfields is dead after
    2 s instead of 4. A dead ball is served toward the side whose rod was
    not nearest it, so whoever left it lying gives it away.

Reverted outright: **a rule against kicking a ball pinned against an
opponent's man** (the AI would slide it sideways instead). With 36 matches
per row against skill 80 / 130, hold-A won 25 / 1 with the rule against
22 / 4 without it, and mash-A 21 / 1 against 17 / 3: no clear gain.
**Aiming every rival at the open corner** (not only above skill 150) did
not stop hold-A against far EASY (19/24); reverted.

## The tables after the pass (24 matches each)

| your side | vs 80 | vs 130 | vs 150 | vs 205 | vs 245 |
|---|---|---|---|---|---|
| reflex bot | 24 (was 20) | | 24 (9) | 21 (3) | 12 (7) |
| lag 8 | 13 (6) | | 0 (2) | 0 (2) | 0 (1) |
| standing still | 3 (11) | 1 (9) | | 0 (3) | |
| mashing A | 11 (2) | 2 (2) | | 0 (1) | |
| holding A | 13 (6) | 3 (5) | | 0 (0) | |

Wins out of 24. Own goals for the reflex bot against CHAZ EASY went from
66 to 4, and own blocks from 303 to 24.

Match length (AI vs AI, first to 5) went from 154 s to 226 s. The reflex
bot against CLUB takes 181 s (was 126 s). Matches are longer because goals
now come from shots, not own goals.

Flash: 45,984 B before, 46,848 B after (of 50,432). Static RAM 16,416 B.

## After the EASY follow-up (items 13-15)

Against EASY (the gentle rival, the same for every rival):

| your side | wins |
|---|---|
| lag 8 (slow first-timer) | 17/36 (47 %) |
| reflex bot | 24/24 |
| standing still | 2/36 |
| mashing A | 8/36 |
| holding A | 0/36 |

Against CLUB and PRO (24 matches each): the reflex bot wins 24/24 against
skill 150, 12/24 against 205 and 8/24 against 245. Standing still,
mashing A and holding A win 0/24 against 130 and 205. The host test's
gentle row (18 matches) checks that lag 8 wins 30-70 %, that the reflex
bot does better than lag 8, and that each simple policy wins under a
third.

Flash after the follow-up: 47,356 B (static RAM 16,448 B).

## Sizzle pass

Particles moved to the kit's pops (`SIZZLE_NO_PARTICLES 1` in Fx.h;
`pop::update()` beside `fx::update()`, `pop::clear()` in `newMatch`,
`pop::draw()` where `fx::drawParticles()` was). Frames:
`tools/scripts/sizzle.txt` (prompts, the "A!" cue, a kick's pops, the
slow-motion trail, the goal's rainbow at 0 / 4 / 12 / 26 frames, the later
prompts).

| event | particles | hitstop / shake / sound |
|---|---|---|
| your goal (or either goal, two players) | **rainbow** at the net (kept on screen), 18 + 4 per goal in a row; banner GOAL! / DOUBLE! / ON FIRE! | hitstop 6, shake 18, flash, GOAL |
| the rival's goal | 16 pops in the rival's colour, no rainbow | shake 18, flash, CONCEDE |
| you win | **rainbow** fountain from the panel top + rainbow burst | WIN, party LED |
| your goalie's SAVE! (after slow motion) | small **rainbow** (10) at the ball | SAVE |
| the rival's save | 8 aqua pops | SAVE |
| slow motion (a shot past every man) | **rainbow** trail behind the ball | the strobe (as before) |
| smash (swing > 8500) | 8 gold + 4 white | hitstop 4, shake 8, SMASH |
| kick (swing) | 4 (6 if hard) in the kicker's colour | KICK pitched by speed; shake 3 if hard |
| hard ball (> 7000) | white trail | |
| hard block (> 3000) | 2 chrome pops | BLOCK |
| post | 6 white pops | shake 6, POST |
| POST! / SO CLOSE! verdict | 5 gold pops at the ball | |

Rainbow is kept to the moments the classification lists as key: the goal,
the save, the shot that beat the men, the win.

**Newcomer findings (simulator, `look` and `sizzle` scripts):**

- *Time to fun:* power-on to the ball rolling in was A (title), A (menu,
  cursor on PLAY!), A on the versus card after 20 ticks, then the 60-tick
  serve: 3 presses, about 83 ticks. Now the card takes A after 12 ticks:
  3 presses, about 75 ticks. A fresh save starts on **EASY** (was CLUB);
  the layout is unchanged, so no version bump and old saves keep their
  level.
- *Knowing what to do:* the one hint ("UD SLIDE A KICK B ROD") showed only
  during the first serve, 60 ticks, and was gone before the ball was in
  play. Now the bottom bar teaches until each thing has been done (this
  power-on): "UP/DOWN SLIDE  A KICK", then whichever is left, then after 3
  kicks "HOLD A: BIG SHOT" until a wind-up of 12+ ticks. The wind-up's
  power bar always wins the bar. For your first 5 kicks, a blinking "A!"
  sits over the ball whenever your held rod has a man lined up on it (20 mm
  behind to 75 mm in front): the eye is on the ball, so the cue is too. The
  two-player hint now shows for the first 300 ticks of 0-0, not only during
  the serve.
- *Forgiving start:* EASY by default (the gentle rival: a lag-8 bot wins
  about half). I did not add rod magnetism to the held rod: it would turn
  "mash A" into the reflex bot, which the design pass worked to keep from
  winning on EASY.
- *Punch:* hitstop on your goal, shake on hard kicks, kick pops scaled by
  speed, streak banners (DOUBLE!, ON FIRE!). Near misses (POST!, SO CLOSE!)
  get gold pops only, below a goal or a save.
- *Losing:* lost by one goal, the banner reads SO CLOSE! instead of YOU
  LOSE. A rematch is A (as before), with the rival's face and bark.
- *Pace:* A cuts the goal celebration short after 60 of its 110 ticks.

No game rules changed: `chgame test` gives the same tables as before (the
gentle row: lag 8 7/18, simple play 0-3/18; CLUB/PRO simple play 0/6).

Kept and reverted: the goal burst at the net's real position sat at the
screen's right edge, behind the GOAL! banner and the rival's face
(frames goal0/goal4); it is now clamped to x 24..104, y 66..96 and the goal
banner moved up to y 48. The win fountain from y 70 was hidden behind the
result panel; it now rises from y 56. "2 IN A ROW!" did not fit the banner;
it is DOUBLE!.

Flash: 47,356 B before, 48,444 B after. Static RAM 16,380 B.

## Unresolved

- **Fixed by items 13-15:** far EASY losing to passive play, and CHAZ
  EASY being too hard for a slow player. EASY now plays the same for every
  rival, so the rivals differ only from CLUB up. Mashing A still wins
  about one match in five against EASY.
- **Matches got longer** (about 3-4 minutes to 5). If that feels slow, the
  next levers are the goal-to-serve wait (170 ticks) and the dead-ball wait
  (240).

## Questions for a human playtest

1. Can you aim by sliding while you kick? Do straight kicks feel too
   straight now?
2. Does the roll out of your own goalmouth read as yours (you press A, the
   man flips over)? Is it discoverable without the README?
3. Does the auto-lift ever take away a ball you wanted to stop with the rod
   you hold? (It never lifts while A is held.)
4. Ladder: does EASY feel beatable and still alive (it attacks, slowly)?
   Can a good player beat CHAZ on PRO?
5. Is about 10 slow motions a match right, or still too many?

## Kit proposals

- `phys`: kinematic bodies (see NOTES.md). They would also give flat feet
  for free: a kinematic body with a box or capsule shape instead of a
  circle.
- `rivals`: a game-side reaction curve. Rival skill drives the AI's
  re-think interval almost linearly, but strength is very non-linear in it
  (in foosball, 3-tick vs 6-tick reactions decide PRO). A per-game curve,
  or a separate "reaction" field per level, would let each game shape its
  ladder without touching BASE.
