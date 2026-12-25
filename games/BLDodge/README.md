# Dodgeball

Neon dodgeball for the CHGame handheld, a game of CHBalls, played the way
Super Dodge Ball played it: one ball, hit points, an outfield, and power
shots you earn with a run-up.

![Dodgeball](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/dodgeball)**

- **Three on three, plus the outfield.** Each team has three inner players
  on its own half and three outfielders round the *other* half: one past
  each sideline and one past the end line. A throw can come from the
  front, a flank or behind. Knock out all three of their inner players to
  win; outfielders have no hit points.
- **Catch it or wear it.** B as their throw arrives catches it, and the
  ball is yours, but only if you are facing it. A ball from behind gets
  you. A ducks under a high throw. A hit costs hit points (the original's
  arithmetic: power x defence / 16); a big one sends the body flying.
- **Earn the special.** Double-tap left or right to run. Throw while the
  run is in its window (your jersey burns gold and the speaker ticks) and
  the ball becomes your player's special: BLAST goes straight through a
  line of bodies, METEOR lofts and dives, WAVE weaves through the duck
  height, ZIGZAG snakes, BURST stops dead and fires again, UPPERCUT
  launches its victim. A running jump (A+B) thrown near the top of the jump
  gives the second special. The rival has signature shots of their own.
- **The payoff.** Hits freeze the frame by their damage. Blasted bodies
  spin through the air, bounce and skid, and a knocked-out player floats
  away as a ghost. Hit someone hard enough and they fly off one side of the
  screen and back in from the other before they land: AROUND THE WORLD.
  The last knock-out (and catching a special) gets the bullet time: the
  camera swings round behind the thrower, goes once round the moment at
  quarter speed, and whips back to play.
- **The NES camera, punched in.** A side-on view of about half the court,
  close enough that the play area (outfielders included) fills the screen
  top to bottom, sliding along after the ball. The players are drawn 1:1 at
  16 x 24, lightly shaded; the gym is kept dark and plain, so anything
  bright is a player or the ball.
- **The rivals up close.** Each rival gets a 40 x 40 portrait with three
  faces (calm, happy, cross) on the versus card, the menu and the result,
  and stars in the title screen, taking a ball to the face or ducking it.

EASY, CLUB or PRO; six rivals. The rival, the level, the sound setting and
your record against each rival are saved.

## Controls

| | with the ball | without |
|---|---|---|
| D-pad | move; up / down picks who you throw at | move |
| Left or right twice | run (up / down steers) | run |
| B | throw (in a run's window: your special) | catch |
| A | pass (the D-pad picks the teammate) | duck (hold) |
| A + B | jump; throw near the top of a running jump for the jump special | jump (B in the air takes a pass) |
| START | pause | |

Control follows the play: the player holding the ball (an outfielder
included), the receiver of your pass, or the inner player their throw is
coming at. Prompts over your player (B THROW A PASS, >> RUN, B NOW!,
TURN!, B CATCH) show until you have done each thing once.

## Rules

A thrown ball is dangerous until it touches the floor or a wall. It passes
through the thrower's own inner players; an outfielder of the thrower's
team takes a ball that got past everybody, and attacks from there. A pass
hurts nobody, and the other team can jump and take it out of the air. A
loose ball belongs to whoever reaches it. Landing past the centre line
after a jump walks you back. There is no clock: the match is over when one
team's three inner players are all knocked out.

EASY gives your team three ticks more to catch and the widest power window;
PRO the narrowest.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`); the players'
sprites come from `python tools/art/bodies.py`, the rivals' portraits from
`python tools/art/portraits.py` (one module per rival in
`tools/art/portraits/`). `config.h`'s `BLDG_CLOSE_CAM 0` brings back the
wider first framing.
