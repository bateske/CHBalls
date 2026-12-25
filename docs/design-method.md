# The design pass: how each game is judged and tuned

Every game in the collection goes through the same review: classify it,
state what it should feel like, question it through a fixed set of lenses,
then fix what the answers show, one change at a time, with evidence from
the simulator. The method combines two sources:

- Jesse Schell's *The Art of Game Design: A Deck of Lenses*
  (<https://deck.artofgamedesign.com/>): questions that look at a game
  from one angle each.
- abagames' *agentic-gamedev-skills*
  (<https://github.com/abagames/agentic-gamedev-skills>): the refinement
  loop (`refining-game-prototypes`), balance against simple policies
  (`evaluating-gameplay-balance`), the rules for compact games
  (`designing-mini-games`), game feel (`maximizing-game-feel`) and screen
  readability (`auditing-game-screen-readability`,
  `gating-intent-legibility`).

The goal is the most fun, crispest version of each game. Graphics are out
of scope, except where the screen fails the player: an element that is
unclear, missing, misleading or distracting may be added, changed or
removed. Visual fidelity and style are not touched.

Each game records its review in its own `DESIGN.md`.

## 1. Classify

| | |
|---|---|
| Core verb | the one action play consists of (aim and strike, steer, time a release ...) |
| Moment-to-moment intent | one sentence: what the player should feel while doing it |
| Structure | turn-based / simultaneous real-time; match length; how a match ends |
| Skill vs chance | where the outcome comes from; what is truly random |
| Head vs hands | planning vs execution share |
| Competition | symmetric or not; the rival as an opponent, a pace-setter or a score to beat |
| Play type | agon (contest), alea (chance), ilinx (vertigo/speed), mimicry; physical sport, table game, arcade |
| Key moments | the 3-5 moments the game exists for (the break, the strike, the goal) |

## 2. The lenses

The subset of the deck that bears on a ball game on a 128x128 handheld,
grouped by what they examine. Each question is asked of the game as it
plays now, in the simulator, not as the code intends.

**Experience**
- *Essential Experience*, *Emotion*: what should the player feel at the
  key moments, and do they?
- *Fun*, *The Toy*: is moving the ball fun with no goal at all? Is the
  physics something you want to poke?
- *Surprise*, *Moments*: what can happen that the player does not expect?
  Is each key moment as big as it can be, and the biggest one the biggest?
- *Interest Curve*: hook in the first seconds, rising tension, a climax at
  the end of the match, rests in between that are not dead time.
- *Flow*: clear goals, immediate feedback, challenge near skill, no
  distractions. Where does the player wait without deciding anything?

**Mechanics**
- *Goals*, *Rules*: is the goal of every shot and of the match readable
  from the screen? Are there rules the player must learn that the screen
  never shows?
- *Skill*, *Challenge*, *Skill vs Chance*: what skill does the game test,
  and can a player see themselves get better at it?
- *Meaningful Choices*, *Triangularity*: does each shot offer a safe
  option and a risky one with a bigger reward? Is the choice ever obvious?
- *Head and Hands*: is there something to plan and something to execute?
- *Expected Value*, *Chance*: does randomness create hope, or only
  frustration? Does the player understand the odds?
- *Fairness*, *Competition*, *Judgment*: are the rivals beatable, distinct
  and honest? Does losing feel like the player's own fault? Does the
  result say how well they played?
- *Reward*, *Punishment*: are rewards scaled to the skill shown? Is any
  punishment out of proportion, or something the player could not prevent?
- *Elegance*, *Simplicity/Complexity*: does every element serve a decision?
  Can anything be removed?
- *Balance*: does it feel right?

**Interface and feel**
- *Control*, *Physical Interface*, *Transparency*: does the D-pad and A/B
  do what the player expects, at once? Is fine aim possible and coarse aim
  fast?
- *Feedback*, *Juiciness*: does every action answer within a frame or two?
  Does every important event get a response that matches its weight?
- *Virtual Interface*, *Channels and Dimensions*: what does the player
  need to know that the world does not already show (whose turn, what
  counts, what is at stake)? Is anything shown that no decision uses?
- *Modes*: does the view toggle, the pause menu or a phase change ever
  leave the player unsure what the buttons do?
- *Accessibility*: can a first-time player start and understand within a
  few seconds, without reading anything?
- *Visible Progress*: does the player see where they stand in the match?
- *Spectation*: is the AI's turn worth watching, and short enough?

## 3. The refinement loop

From `refining-game-prototypes`, in stage order (structure, then
difficulty and progression, then presentation, then cleanup):

1. **Ask** the stage's questions, cheapest evidence first: read the rules,
   one scripted run, captured frames, an AI-vs-AI match, a host test.
   Mark each yes / no / unknown with its evidence.
2. **Pick** the `no` with the largest effect on the intent sentence.
3. **Decide** between two or three candidate changes, by the rules below,
   without waiting for a reviewer.
4. **Change one thing**, re-measure with the same script or seed.
5. **Keep or revert.** Keep only if the measured thing moved the right way
   and simple play still does not win.
6. **Log** it in `DESIGN.md`: observation, cause, options, change, before
   and after evidence, including reverted attempts.

Decision rules:

1. Move play toward the core before adding anything. Prefer changing what
   an action costs or allows over adding a meter, a mode or an enemy.
2. Do not keep what cannot be seen. A variation the player cannot perceive
   is made unmistakable or removed.
3. Keep the reward the player already feels; close exploits by raising
   their cost.
4. Fairness before difficulty.
5. A display must earn its place: connect it to an in-world event, label
   it, or remove it.
6. At most three attempts on one finding, then log it as unresolved.

Checks that apply to every game here:

- **Simple play loses.** Max power every shot, aiming straight, holding a
  direction, mashing A, standing still: each must lose to an attentive
  player (and to the rivals at CLUB and up).
- **No dead time.** Waiting for balls to settle, for the AI to think, for a
  camera to swoop, for a banner to clear: each wait either carries tension
  or can be skipped or shortened.
- **Input is immediate.** A press acts on the next tick; nothing a press
  means is lost during hitstop, slow motion or a transition.
- **The rivals form a ladder.** EASY is beatable by a first-time player,
  PRO by a skilled one, and each rival's style is visible in how they play.
- **Every failure is readable.** A foul, a gutter, a miss, a goal against:
  the player sees why it happened.
- **The strongest feedback goes to the most important event.**
- **The match has a shape**: a hook, rising stakes, a decisive end, a
  result that says how well the player did.

## 4. Constraints

- Only the game's own folder changes; the kit (`libraries/CHBalls/src`) is
  shared, and a change it needs is proposed in `DESIGN.md`.
- Flash stays at or under 50,432 B (`chgame build`); host tests pass
  under UBSan (`chgame test`).
- Save layouts that change get a new version, so old saves reset cleanly.
- Every change is checked in the simulator by frames, and the README GIF is
  re-recorded when play looks different.
