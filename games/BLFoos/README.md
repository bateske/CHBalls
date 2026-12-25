# Foosball

Neon table football for the CHGame handheld, a game of CHBalls.

![Foosball](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/foosball)**

- **A real table.** Eight rods and twenty-two men: goalie, defence,
  midfield and attack for each side, in the real order. A rod slides and
  spins; the men's feet are moving bodies in the ball physics, so a foot
  hits the ball with its own speed and where it meets the ball sets the
  angle.
- **Against any of the six rivals** (three levels; CHAZ is at home here)
  or a second player on the same handheld. First to 5 or 10.
- **Two views.** SELECT switches between the strategy view straight down
  and the broadcast view, a 3D camera on the long side that follows the
  play, leans in on a shot at goal and runs it in slow motion.

## Controls

| | |
|---|---|
| UP / DOWN | slide the rod you hold |
| A (tap) | kick |
| A (hold, release) | wind the rod back (the feet rise: the ball can pass under), then a harder shot |
| B | hold the next rod (goalie, defence, midfield, attack) |
| LEFT / RIGHT | hold the rod behind / ahead |
| SELECT | strategy view / broadcast view |
| START | pause |
| A (after a goal) | skip the rest of the celebration |

The rod nearest the ball is picked for you; a rod you choose yourself stays
yours for a moment (its name turns gold). Until you have done each thing,
the bottom bar tells you what to press, and "A!" over the ball marks a
ball your men can kick. Your other rods follow the ball on
their own, more slowly than you can, and lift their feet to let your own hard
shots through.

The feet are flat: a kick goes straight ahead, and sliding the rod (UP /
DOWN) while you kick angles it. A ball just behind your goalie or defence:
A rolls the rod over the top and clears it. Just behind your midfield or
attack: a soft back heel.

Two players: P1 slides with UP / DOWN and kicks with LEFT or RIGHT; P2
slides with A (up) and B (down) and kicks with SELECT. The view is in the
pause menu.

## Rules

The ball comes in from the side at the halfway line, toward the side that
was scored on. A ball that sits still for four seconds (two between the
midfields) is a dead ball and comes in again, toward the side that left it
lying. On EASY (the default) every rival plays gently: slow, soft kicks.
First to 5 (or 10) wins. A shot that beats every man in front of the goal
runs in slow motion. The result counts each side's shots on goal (from the
midfield and attack) and the goalie's saves.

Your settings, the view you last played in and your wins and losses against
each rival are saved; the menu shows the record of the rival you pick.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
