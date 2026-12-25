# Skee-Ball

Neon skee-ball for the CHGame handheld, a game of CHBalls.

![Skee-Ball](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/skee-ball)**

- **Nine balls a game** up a maple lane, over the hump and onto the board:
  the 40 cup in the middle of the 30 and 20 rings is the safe ball; the 50
  hole at the top and the two small 100 holes in the corners pay more, but
  a miss up there is a 10. Too soft and the ball rolls back to the gutter;
  too hard and it hits the net and drops into the 10s.
- **Against a rival** (ball for ball, six of them, three levels), **a second
  player**, or **solo** for the high score. The machine prints tickets for
  your score (a 100 pays a bonus); the menu keeps your best and your
  ticket total.
- **Two views.** SELECT switches between the strategy view straight down
  (the whole alley with the aim's path, the ring board blown up beside it
  with the flight line and your last ball's mark) and the alley cam behind
  the ball, which chases it up the lane and rises over the tilted ring board.
- **Sizzle.** Ring lights chase round the lips and flash when they score; a
  ball on a lip rattles in slow motion with the camera in close; a 100
  strobes the hall with a JACKPOT banner and a burst of tickets; the last
  ball says what it needs to win.

## Controls

| | |
|---|---|
| LEFT / RIGHT | slide the release point across the lane |
| UP / DOWN | angle the throw right / left |
| B + LEFT / RIGHT | english: the ball curls that way up the lane |
| A (hold, release) | the power meter runs up and down; let go to roll (the white tick is where you let go last time) |
| B (while charging) | cancel |
| A (after a ball) | on to the next ball |
| SELECT | strategy view / alley cam |
| START | pause |

On EASY (the default for a new save) the meter is marked with what the line
scores ("40", "50", "100": let go on a number) and the views show where the
meter's power will land. The first two balls show button prompts; a tap of A
says "HOLD A" instead of rolling a ball into the gutter.

## Rules

Nine balls each, turn about; the higher score wins. The machine pays a
ticket for every 20 points and five more for each 100. Your settings, the
view you last played in, your best score, your tickets and your wins and
losses against each rival are saved; the menu shows them.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
