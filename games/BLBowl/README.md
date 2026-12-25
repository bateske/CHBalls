# Bowling

Neon ten-pin bowling for the CHGame handheld, a game of CHBalls.

![Bowling](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/bowling)**

- **Ten frames, full scoring**: strikes, spares, the tenth frame's bonus
  balls, a scoresheet after every round. A quick five-frame game too.
- **Against any of the six rivals** (three levels; BLAZE is the lanes'
  champion), a second player taking alternate frames, or solo for your
  best score.
- **Two views of one lane.** SELECT switches between the strategy view
  straight down (the whole lane, the ball's hook path, every pin) and the
  lane cam behind the bowler, which chases the ball down the lane, cuts to
  a pin cam at impact and drops into slow motion when the last pin teeters.
- **Real pin action.** Pins wobble, topple, fly, take their neighbours down
  and bounce off the kickbacks; the ball is a rolling sphere with its
  finger holes turning as it goes, and the hook bites where the oil ends.
- **A show for every ball.** The bowler winds up, releases and hops on a
  strike or spare; doubles, turkeys and splits are called, and the rival
  reacts to the count.

## How to play

Pick your spot on the boards, then the line and the hook; the dots show the
path (all of it on EASY, less on CLUB and PRO). A starts the power bar and A
again sets it; the marker then runs back, and a last A on the gold mark
sends the ball down the line you aimed. Most pins after ten frames wins.

## Controls

| | |
|---|---|
| LEFT / RIGHT | stance: where you stand on the foul line; aim: the line |
| A | stance -> aim -> power -> release: press again as the marker hits the gold mark (early pushes the ball right, late pulls it left) |
| UP / DOWN | hook (spin), -2 (back-up) to 4 |
| B | back a step |
| A on the rival's turn | they bowl now; hold A to speed their roll |
| SELECT | strategy view / lane cam |
| START | pause (resume, view, scores, restart, quit) |

The menu settings (length, rival, level, sound), the view, your record
against each rival and your best ten-frame score are saved.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
