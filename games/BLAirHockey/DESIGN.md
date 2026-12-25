# BLAirHockey: the design pass

The method is `docs/design-method.md`: classify, ask the lenses and the
stage checks, fix the biggest `no` first, one change at a time, measured.

## Classification

| | |
|---|---|
| Core verb | drive the mallet and time the strike (the lunge) |
| Moment-to-moment intent | **Read the puck, get between it and your slot, and strike it past the rival at the moment it comes into reach: fast, twitchy rallies where every goal is earned by an angle or a well-timed smash, and every goal against is a read you got wrong.** |
| Structure | simultaneous real time; first to 7; a match is ~2-3 minutes |
| Skill vs chance | skill: positioning, reading angles, timing the lunge. Chance: only in the rival's misread and shot choice |
| Head vs hands | mostly hands (reaction, positioning), some head (angles, banks, when to commit the lunge) |
| Competition | symmetric; the rival is a real opponent with a skill, power and nerve |
| Play type | agon with ilinx (speed); physical sport, arcade |
| Key moments | the smash; the save; the goal (and the bank shot); match point and the deciding shot in slow motion |

## How it was measured

- **The simulator**: `look.txt`, `match.txt`, `moments.txt`, and two new
  scripts: `clock.txt` (the possession clock) and `feel.txt` (the reach
  ring, the lunge, skipping a goal). All frames were read.
- **A policy harness** in the host tests (`test_hockey.exe policy`): six
  rivals x three levels x 20 seeded matches against each policy. The
  policies are: standing still; mashing the lunge; holding up and mashing;
  a goalie tracking the puck's x; chasing the puck and mashing; and two
  human models. The models are the AI's own reading on the rink as it was
  12 ticks ago ("skilled") or 18 ticks ago ("casual", sloppier), driving a
  digital D-pad. The puck-reading simple policies (goalie, chase) also see
  the puck 12 ticks late. With zero reaction time they are superhuman and
  measure nothing.
- **An analyser** (scratch, not kept) that logged every goal: shot speed,
  last toucher, banks, the defender's position and mode.

## Lens and stage findings

| Question | Answer | Evidence |
|---|---|---|
| Structure: can a match always end? | **no -> yes** | Baseline: a player who never touches the served puck stalls the match forever (still and goalie policies: 0-0 after 8 minutes, 360/360 matches). Fixed by the possession clock. |
| Simple play loses: mash the lunge | **no -> yes** | Mash won 48% / 52% / 43% (EASY / CLUB / PRO). Now 14% / 13% / 8%. |
| Simple play loses: hold up and mash | **no -> yes** | 63% / 57% / 43%, now 11% / 11% / 8%. |
| Simple play loses: chase the puck and mash | partly -> yes | 51% / 41% / 14%, now 28% / 32% / 21% (a casual player's level, still a loss). |
| Simple play loses: stand still | yes at CLUB+, weak at EASY | Now 27% / 11% / 3%. EASY rivals' own shots bounce off the still mallet and come back before they recover (see Unresolved). |
| The rivals form a ladder (skilled model) | yes | Baseline 92% / 81% / 46%; now 89% / 82% / 54%. PIXEL (home field) is each level's boss: 75% / 45% / 15%. |
| EASY beatable by a first-timer (casual model) | **unknown, worse** | Casual model 70% / 53% / 27% at baseline, now 41% / 23% / 7%. See Unresolved. |
| Goals: is every goal readable? | mostly | Baseline: about a third of the AI's conceded goals were glancing failed saves. The misread was a flat offset scaled by speed (up to 6.7x at top speed), so the AI stepped away from straight shots dead centre. Now it misreads angles, so straight shots get read and slanted shots or banks beat it. |
| Input is immediate | **no -> yes** | A lunge pressed during hitstop (3-5 ticks) or on a slow-motion skip tick (2 ticks in 3) was dropped. Now it is kept for the next physics tick. Movement and lunge act on the tick of the press. |
| No dead time | partly -> yes | From goal to live puck took 110 + 50 ticks (2.7 s) with nothing to do in the first 110. A/B now cuts the celebration after 30 ticks (top view: straight to the serve; rink cam: the 30-tick swoop back). The serve's 50 ticks let you position, so they stay. Versus card: A after 20 ticks. Result: A after 40. |
| Meaningful choices (Triangularity) | **no -> yes** | The lunge homed on the puck from any distance with perfect instant aim, so pressing it was always right. Now it homes only within reach (320 mm) and a press outside it spends the cooldown: wait for the ring, or commit early and be out of position. Shot choice also matters now: straight shots get read, angles and banks score. |
| Do not keep what cannot be seen | yes | The new reach is drawn: an aqua ring round your mallet while the lunge is ready and the puck is inside it. The possession clock counts 3, 2, 1 over the puck with a tick sound. |
| Control: fine and coarse aim | yes | Accel 3 mm/tick^2 to 20 mm/tick, about 7 ticks to full speed. A one-tick tap drifts about 12 mm (under 1 px). Diagonals are normalised. |
| Feedback / the strongest feedback on the biggest event | yes | Goal: hitstop 5, banner, shake 18, flash, three particle bursts, sound, goal cam in 3D. Smash: hitstop 3-5, shake, flash, sparks. The deciding shot gets slow motion and a strobe. MATCH POINT banner. |
| Visible progress / interest curve | yes | Score columns, "TO 7", MATCH POINT, slow motion on the deciding shot, the result shows hits and smashes. |
| Spectation (WATCH) | yes | VEX v PIXEL matches last 133 / 174 / 205 s, goal waits included (30 matches per level, all finished). PIXEL wins 63-80%. |
| A display earns its place: the SPD column | weak, kept | It is labelled and shows your fastest shot, but no decision uses it. Kept as flavour: it shows smash power (Juiciness). |
| Accessibility | yes | "A/B LUNGE" is printed in the top view's HUD; READY blinks on the serve; the ring teaches the reach. |

## Revision log

1. **The possession clock (kept).** *Observation:* still and goalie
   policies: 0-0 after 8 minutes. *Cause:* the served puck rests on the
   server's side and nothing moves it. *Options:* tilt the table toward
   the centre; nudge the puck; the real game's rule (the puck may stay in
   your half only so long). *Change:* `HOLD` = 300 ticks in one half, then
   TOO SLOW! and the other side serves. The last 3 s are counted over the
   puck, with a tick each second. `tick()` returns `TIME0` / `TIME1`;
   `serveAfter()` says who serves. Host test `clock`. *After:* every
   match ends. Standing still loses 97% at PRO.
2. **The defence misread, speed scaling (superseded).** The misread grew
   x(1 + sp/12). x(1 + sp/24) stopped simple play, but AI-vs-AI matches
   stopped finishing (4/10 in 6 min). x(1 + sp/16) was in between, and
   chase-and-mash still beat CLUB rivals 13-17/20. Replaced by 6.
3. **Aiming at the open side (kept).** *Observation:* rival shots chose
   at random between the middle and two banks. *Change:* with chance
   skill/255, a straight shot aims at the side of the mouth the other
   mallet leaves open. *After:* the rivals got stronger against the human
   models (skilled v PRO 4/20 -> 1/20 VEX). Kept; the ladder was
   rebalanced in 7-8.
4. **The AI's "go round" retreat (reverted).** *Observation:* many AI
   conceded goals were last touched by the AI 4-7 ticks earlier. I
   assumed own goals and made the AI drop to the mouth when the puck got
   behind it. *After:* no change (62 -> 64 such goals). The dump showed
   these were glancing failed saves, not own goals. Reverted.
5. **The lunge's reach (kept).** *Observation:* mash and hold-up (not
   even reading the puck) beat most rivals ~50%. *Cause:* the lunge homed
   on the puck from any distance with perfect, instant aim: an automatic
   chase, block and smash. *Options:* lunge in the D-pad's direction only;
   a longer cooldown; homing only within reach. *Change:* homing within
   `REACH` (320 mm centre to centre); further off, a stab where the stick
   points (or up the rink) that still spends the 34-tick cooldown; an aqua
   reach ring when it would home. *After:* mash at CLUB 52% -> 40% on its
   own, and down to 13% together with 6.
6. **The misread is of the angle (kept).** *Observation:* hold-up's goals
   were straight shots up the middle at 68 mm/tick, with the AI's mallet
   200-260 mm off centre. *Cause:* a flat misread x5-7 at top speed made
   the AI step away from the easiest shot to read. *Change:* the AI
   misjudges the puck's sideways speed (`vx * err / 96`), plus a small
   offset that grows with speed (`err * (8 + sp) / 24`). The first try
   (`/128`, `sp / 64`) made the AI a wall: AI-vs-AI 0/10 finished.
   *After:* simple play 10-30%. But the human models now lost too
   (skilled v PRO ~5%), which led to 7-8.
7. **Squeezing the kit's skills (kept).** `brainSkill(k) = 50 + 5k/8`:
   80..245 -> 100..203, in the same order. *After:* casual still lost to
   EASY most of the time; the AI still out-reacted the human models
   (`ai220` won 20/20 everywhere).
8. **Reaction time for the rivals (kept).** *Observation:* the AI acted
   on the puck as it is now; a person sees it 12+ ticks late. *Change:*
   the Brain keeps the puck's last 16 states (128 B per brain) and reads
   them `delay = 2 + (255 - skill) / 12` ticks late: PRO PIXEL 3 ticks,
   CLUB 6-8, EASY 9-14. *After:* skilled 89% / 82% / 54%; simple play
   8-32%; AI-vs-AI 10/10 finish (mean 219 s).
9. **Puck top speed 76 -> 60 (reverted).** It helped the fast-reacting AI
   more than the humans (skilled v CLUB fell further), and the
   containment test's speed check failed.
10. **Input during hitstop and slow motion (kept).** A/B is latched every
    tick and consumed on the next physics tick.
11. **Skipping the goal celebration (kept).** A/B after 30 ticks; the
    banner is cleared too (the first try left GOAL! over the serve in the
    rink cam).
12. **The AI recovers after its own shot (reverted).** Aimed at standing
    still winning against EASY. The rivals got weaker overall (still v
    EASY 19% -> 25%, skilled v PRO 58% -> 61%).
13. **Bank against a parked mallet (reverted).** Still v CLUB unchanged
    (13%) and one AI-vs-AI match stopped finishing.
14. **Slower EASY reactions, `/12` -> `/10` (reverted).** The ladder went
    non-monotonic: the skilled model won 66% against EASY but 86% against
    CLUB. Very slow, high-power rivals (BLAZE, BRICK) play chaotically.
15. **A lower squeeze, `20 + 3k/4` (reverted).** The same non-monotonic
    effect (skilled 66% v EASY, 83% v CLUB).
16. **Lunge chance scaled by skill (reverted).** Casual v EASY did not
    move (41% -> 33%, within noise).

Flash: 40,940 B before, 41,768 B after (+828). RAM: 15,536 -> 15,804 B
(the two brains' puck history). Save layout unchanged.

## Unresolved

- **Casual players against EASY.** The casual model won 70% against EASY
  at baseline and 41% now: the price of closing the mash exploit and of a
  rival defence that reads straight shots. Three attempts (14-16) could
  not lower EASY without making the ladder non-monotonic. The casual model
  is crude: the AI's brain with 18 ticks of lag. A first-timer may do
  better once they learn the reach ring, or worse. Needs a playtest.
- **Standing still against EASY wins ~20-27%**, and a goalie that only
  tracks the puck wins ~40% against EASY and ~30% against CLUB. EASY
  rivals' shots come back off a parked mallet before they recover. Two
  attempts (12, 13) reverted. Rivals at CLUB+ beat standing still about
  90% of the time, which meets the method's rule.
- **PRO PIXEL** beats the skilled model 85% of the time. That is the
  kit's home-field design (skill 245 at PRO), kept on purpose; 15% wins
  is "beatable".

## Questions for a human playtest

1. Is the reach ring clear enough, and does the lunge feel fair when a
   press out of reach "stabs"? (Is 320 mm the right reach?)
2. Is EASY beatable on a first match? (The models say 40%.)
3. Is the 5-second possession clock ever hit in normal play, and does the
   3-2-1 read as a warning?
4. Can you save a straight smash from the far half at top speed (76
   mm/tick, about 19 ticks across the rink)? The models say yes when
   already in line, no when out of position.
5. In the rink cam, can you judge the reach and the angles, or is it a
   view for watching only?

## Kit proposals

- **A reaction-delay helper for rival AIs** (`rivals::Senses`): a small
  ring of a ball's past states read N ticks late, N from skill. Any
  real-time rival (pong, foosball, dodgeball, air hockey) needs it, or it
  out-reacts every human.
- **A per-game skill squeeze**, or a documented range: the kit's
  80..245 spread is far wider than real-time games can use. EASY far from
  home plays chaotically; PRO at home is unbeatable.
- (From before) a kinematic body for Phys, `predictX()`, an `arc()`
  polyline on the surface.

## Sizzle pass

Particles moved to the kit's pops (`SIZZLE_NO_PARTICLES`); banners, floats,
shake and flashes stay Sizzle's.

| Event | Pops | Also |
|---|---|---|
| **Your goal** (and goals in WATCH) | **rainbow** (18 dots + 6 per goal of your streak, up to 36) + white burst | hitstop 5, shake 18 + 4 per streak goal, flash, GOAL sound, LED party; banner FIRST GOAL! (first of the session) / DOUBLE! / HAT TRICK! / ON FIRE! / BANK SHOT! |
| **You win the match** | **rainbow fountain** + rainbow burst | YOU WIN! rainbow banner, strobe, WIN, LED party |
| Goal against you | 14-dot burst in the rival's colour (no rainbow) | red banner, CONCEDE sound |
| Smash | white burst, 6 dots (10 when over 56 mm/tick) | hitstop 3/5, shake 6/10 by force, flash, SMASH!; sound |
| Save (hard shot stopped near your slot) | 6 aqua dots | SAVE! |
| Post | 5 gold dots | SO CLOSE! when your shot comes back out of their mouth, else POST! |
| Mallet hit over 20 mm/tick | 3 dots (5 over 40) in the hitter's colour | HIT pitched by speed (3 steps) |
| Hard wall bank | 2 dots | WALL |
| A lunge | the lunging mallet sheds a trail of dots in its colour | LUNGE sound |

### Newcomer findings

- **Time to first action**: A, A, A (title, menu with the cursor on PLAY!,
  versus card after 20 ticks): you drive your mallet from about tick 23 and
  the puck is live at about tick 83. Unchanged, it was already short. The
  problem was *what* A, A, A started: a fresh save defaulted to **PIXEL
  (the boss) on CLUB**, where the casual model wins 1 match in 20. A fresh
  save now starts **BIRDIE on EASY** (casual model 10-12/20 before the
  assists, see below for after). Save layout unchanged, no version bump:
  only the fresh-save defaults moved.
- **Prompts** (per power-on, RAM): blinking gold `<` `>` either side of your
  mallet until you first drive it; then a big `A` beside it whenever the
  reach ring shows, until you first lunge. Both views. A lost result
  alternates the rival's jibe with `TIP: A IN THE RING`. `J T` (debug)
  resets them.
- **EASY's assists** (`Game::assist`, only for the human, only on EASY,
  never in WATCH): the lunge homes from 400 mm instead of 320 (the ring
  grows to match); the rival's hits leave its mallet at most 54 mm/tick
  (76 otherwise); and a gentle *magnetism*: while you are pressing the
  D-pad, a shot coming at you pulls your mallet sideways toward where it
  will cross (6 x mm off, capped at half your push).

Policy table v EASY, 120 matches each (`test_hockey.exe policy`):

| Policy | before | reach + slow shots | + magnet x16 (rev.) | + magnet x6, driving only (kept) |
|---|---|---|---|---|
| casual model | 41% | 38% | 88% | **62%** |
| still | 27% | 15% | 99% | 15% |
| mash | 14% | 7% | 48% | 7% |
| hold up + mash | 11% | 18% | 46% | 18% |
| goalie | 42% | 40% | 75% | 40% |
| chase + mash | 28% | 39% | 72% | 39% |
| skilled model | 89% | 98% | 100% | 100% |

Kept and reverted:
- Slower rival shots alone (54, 44, 36 mm/tick) did not help the casual
  model (38%, 31%, 40%): it loses on positioning, not on reading speed.
  54 kept, as it removes the rebound wins of standing still.
- Magnetism always on (x16, x48): a still mallet became a perfect goalie
  (still won 99-100%). Reverted to "only while you drive", x4 / x6 / x8
  measured: 53% / 62% / 55% casual, the goalie policy 41 / 40 / 55%. x6
  kept.
- CLUB and PRO are untouched (the design pass's ladder tests read the
  same: mash 13%, hold-up 13%, chase 27%, still 13% v CLUB; skilled 77% v
  CLUB, 58% v PRO). New ladder checks: casual v EASY >= 52% (66% on the
  36-match sample), mash v EASY <= 30% (8%), goalie v EASY <= 50% (25%),
  chase v EASY <= 50% (47%).

Flash: 41,768 B before, 42,788 B after. RAM 15,804 -> 15,740 B (pops
replace Sizzle's particle pool). New script `tools/scripts/first.txt`: a
fresh power-on through A, A, A, the prompts in both views, a first lunge,
FIRST GOAL! and DOUBLE! rainbows, a conceded goal.

### Playtest questions (sizzle)

1. Does the magnetism feel like help or like the game steering you? (Is
   the pull noticeable at all?)
2. Are `<` `>` and `A` read as "press this", with no words?
3. Chase-and-mash on EASY is 39-47%: close to winning. Fine for EASY?
