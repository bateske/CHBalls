# Air Hockey

Neon air hockey for the CHGame handheld, a CHBalls game.

![Air Hockey](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/air-hockey)**

- **First to seven** against any of the six rivals (three levels), or sit
  back and watch VEX play LIAM.
- **Fast, crisp physics.** The puck floats on air: almost no friction,
  lively walls, goal slots at both ends. Your mallet has momentum, and a
  moving mallet hands its speed to the puck.
- **Two views of one rink.** SELECT switches between the strategy view
  straight down (the whole rink at 60 fps) and the rink cam, low behind
  your mallet looking down the ice, which swings round to the slot when a
  goal goes in.
- **Kind to beginners.** EASY (the default) gives you a longer lunge, slower
  rival shots and a gentle pull toward shots coming at you; arrows and an
  "A" by your mallet show what to press until you have done it.
- **Sizzle.** Smashes freeze a beat and throw sparks, goals explode in rainbow pops with
  a banner and a shake (bigger with every goal in a row), the deciding shot of a match runs in slow motion,
  the puck leaves a neon trail.

## Controls

| | |
|---|---|
| D-pad | drive your mallet (it has momentum) |
| A or B | lunge: a burst at the puck when it is within reach (the aqua ring shows it); a smash when it connects |
| SELECT | strategy view / rink cam |
| START | pause (resume, view, restart, quit) |

## Rules

Each player keeps to their own half. A goal counts when the puck drops
through the slot; the player scored on serves next, from their own side.
Keep the puck in your half for five seconds and it passes to the other
side (the last three are counted over the puck). First to seven wins.
A or B skips a goal's celebration.

## What is saved

Your settings (rival, level, view, sound) and your wins and losses
against each rival, with your winning streak, kept when the power goes off.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
