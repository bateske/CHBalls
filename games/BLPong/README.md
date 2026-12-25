# Pong

Neon pong for the CHGame handheld, a game of CHBalls.

![Pong](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/pong)**

- **CLASSIC and REMIX.** Classic is pure pong: where the ball meets your
  paddle sets its angle (the edge sends it steeper and faster), and the
  rally speeds up. Remix gives the ball
  height: it hops on the floor over its shadow, your paddle's swing curls
  it, you can step in and take it high for a SMASH (its ring glows gold
  when it is high enough), the rally speeds up
  faster, and power-ups appear on the court (MULTI-BALL, WIDE paddle,
  FIRE: your next return is a smash).
- **Against any of the six rivals** (three levels; a new game starts on
  EASY against NANA, where your paddle is a little forgiving; LIAM is the arcade
  ace) **or a second player** on the same handheld. First to 11.
- **Two views of one court.** SELECT switches between the strategy view
  straight down and the arena cam, tilted behind your paddle, where the
  ball is a rolling sphere hopping over its shadow and a dotted drop line.

## Controls

| | |
|---|---|
| LEFT / RIGHT | move your paddle |
| UP / DOWN | REMIX: step in toward the net / back (smash a high ball) |
| A | serve (it goes by itself after 4 s) |
| SELECT | strategy view / arena cam |
| START | pause (resume, view, restart, quit) |
| B / A | two players: the second player's paddle, left / right (serves go by themselves) |

## Rules

Against a rival you serve first; after that the player who lost the point
serves. A ball past your paddle is the other
side's point; with several balls up, the first one out ends the rally.
First to 11 wins. In REMIX a power-up goes to whoever touched the ball
last when it rolls through it.

## What is saved

Your settings (game, rival, level, sound, view) and your wins and losses
against each rival, kept when the power goes off.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
