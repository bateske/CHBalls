# Hoops

Two on two arcade basketball: drive, fake, dish out of a dunk, swat a shot,
shove a body out of the lane, catch fire. You play one athlete for the whole
match; your CPU teammate takes orders.

![Hoops gameplay](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/hoops)**

## Controls

| Button | With the ball | Your teammate has it | On defence / loose ball |
|---|---|---|---|
| D-pad | dribble | get open | guard, chase |
| A | hold to jump, let go at the top to shoot; tap to pump-fake; driving at the rim: dunk | "SHOOT!" | jump: block or rebound |
| B | pass (also out of a dunk or jump shot in mid-air) | "HERE!": pass it to me | swipe for a steal |
| Turbo: tap a direction twice and hold, or hold SELECT | sprint; dunk from far out; bullet pass | turbo + A: go and dunk it | turbo + B: shove; higher jump |
| START | pause, restart or quit | | |

A turbo meter drains while you sprint and refills when you don't. A fake
picks up your dribble: after one you can only shoot or pass.

## Rules

**The match.** Four three-minute quarters, with the clock running at arcade
speed (a quarter is a minute of play). The clock stops for inbounds and
after baskets. Q1 opens with a tip-off; you inbound to start Q2 and Q4, the
rival Q3. A tie goes to a one-minute overtime (opened by a tip-off), then a
second; still tied, a draw.

**Scoring.** Twos and threes, judged from where the shooter took off; dunks
are always two. A shot released before the horn counts if it goes in; a dunk
still in the air at the horn does not. After a basket the other team
inbounds from under the rim it just conceded.

**The shot clock.** 24 seconds. Holding the ball when it runs out turns it
over (the other team inbounds). It resets when the other team takes the ball
or a shot hits the rim; an ordinary pass, or an airball you recover, does not
reset it.

**Contact.** No fouls. A swipe can take the ball clean, knock it loose or
miss; it is easier against a player who has picked up their dribble. Turbo + B
shoves whoever is in front, your own teammate included: they go down for
about three-quarters of a second and drop the ball if they had it. A downed
player can't be knocked down again until they are back up. Passes can be
picked off or tipped by a defender standing in the lane.

**Blocks and goaltending.** A shot can be blocked on its way up. Touching an
untouched shot on its way down is goaltending: it counts. Once it has hit the
rim it is a rebound, free for anyone. A dunk can be blocked until the ball
reaches the rim, but a powerful dunker sometimes goes through the block and
flattens the defender.

**Fire.** Two baskets in a row by one player: heating up. Three: on fire
(better shooting, unlimited turbo), until four more baskets or an opposing
basket. Before the fire starts, a miss or a teammate's basket resets the count;
once on fire, neither puts it out. Goaltending points don't count toward it.

**The ball.** No out-of-bounds stoppages: a ball going out bounces back in.

## How to play

A fresh save starts on EASY against NANA. Prompts over your head ("HOLD A",
"LET GO!", "A DUNK!", "B PASS ME", "A BLOCK!") show until you have done each
thing once. Your teammate flashes "!" when open. EASY widens the release
window and gives your team a small boost when it trails by five.

The rival, level, sound, prompts already learned and your matches won and
lost (on the menu) are saved. Build or upload from this folder with
`chgame build` / `chgame upload`.

## Developer notes

- `Jam.cpp`: the rules engine (graphics-free): actions, passes, shots, dunks, blocks, AI, clocks.
- `Arena.cpp`: court, camera, HUD, prompts, announcer and screens.
- Design, tuning and the recreation guide mapping: [DESIGN.md](DESIGN.md); verification: [NOTES.md](NOTES.md).

## Credits

Original CHBalls code, palette and rival artwork by bateske and contributors.
Uses CHGame, CHGfx and the established BLDodge player poses. Gameplay modelled
on the behaviour of NBA Jam (Acclaim/Midway, SNES); no original assets.
