# Pool

Neon pool for the CHGame handheld, the first game of CHBalls.

![Pool](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/pool)**

- **8-ball, 9-ball and practice**, against any of the six rivals (three
  levels) or a second player.
- **Two views of one table.** SELECT switches between the strategy view
  straight down (aim line, ghost ball, where the object ball goes) and the
  cue cam crouched behind the cue ball, which follows the shot and drops
  to a slow-motion pocket cam when the deciding ball creeps to the hole.
- **Real balls.** Every ball is a sphere lit pixel by pixel: the stripes
  and numbers roll as the balls do.

## Controls

| | |
|---|---|
| LEFT / RIGHT | aim: a tap is one fine step; hold to creep, keep holding to sweep |
| UP / DOWN | snap the aim to the next ball you may hit |
| B + UP / DOWN | top spin (follow) / back spin (draw) |
| A (hold, release) | charge the cue, shoot (the lower half of the bar is touch, the top quarter is a smash) |
| A (held while the balls run) | fast-forward; also hurries the rival's turn |
| SELECT | strategy view / cue cam |
| START | pause, at any time (resume, view, restart, quit) |
| D-pad, A | ball in hand: move the cue ball (tap to nudge, hold to cross), put it down |

New to pool? Leave LEVEL on EASY (a fresh save starts there): each turn
your cue starts lined up on the easiest pot, and the power bar has a white
mark: hold A and let go at the mark.

## Rules

8-ball: the first legal pot decides solids or stripes; clear yours, then
the 8. Potting the 8 early, or scratching on it, loses (the result says
which). Fouls (scratch, no hit, hitting the wrong group first) give ball in
hand; the banner names the foul. 9-ball: hit the lowest ball first; pot
anything to stay at the table; the 9 wins when it is the last ball or goes
in off the lowest ball (a combination). A 9 that drops any other way, a
slop, is spotted and the turn passes.

The rivals pot, play position with follow and draw (CLUB and PRO), kick
off a cushion when they are hidden, and play safe when nothing is on;
each hits as hard as their nature (NANA softly, CHAZ hard). See
[DESIGN.md](DESIGN.md) for how the game was tuned.

## What is saved

Your settings (game, rival, level, table, sound, view) and your wins and losses
against each rival, kept when the power goes off.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
