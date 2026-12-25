# Beer Pong

Neon beer pong for the CHGame handheld, part of CHBalls.

![Beer Pong](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/beer-pong)**

- **Ten cups (or six) a side**, filled with neon soda. You play one of the six rivals (three
  levels) or a second player on the same handheld.
- **Two views.** SELECT switches between the strategy view, which looks straight down on the rack
  you are attacking (landing marker, aim line, a side view of the arc), and the thrower's cam
  behind your hand, which chases the ball down the table and drops to a slow-motion rim cam when
  the ball rattles.
- **Real flight.** The ball flies in 3D under gravity. It bounces on the table, deflects off rims
  and cup walls, and drops into cups.
- **Four tables** and three rival levels, from a gentle EASY to PRO.

## Controls

| | |
|---|---|
| LEFT / RIGHT | aim (hold to turn faster) |
| UP / DOWN | snap the aim to the next cup |
| A | start the power meter, then lock it, start the arc meter, then lock it and throw; after a throw, skip ahead |
| B | step back a meter |
| SELECT | strategy view / thrower's cam |
| START | pause |

Power sets how far the ball goes (the marker); the power bar turns gold over the cups on your aim line
(on EASY a white tick marks each one). Arc sets how high it flies. Low arcs come in flat
and fast and rattle off front rims. High arcs drop in cleanly, but above the aqua sweet spot (the
orange part of the arc bar) the release wobbles. Stop the power meter early, with the marker in the
middle of the table, and the ball bounces once on its way: a bounce shot.

## Rules

Each turn is two balls. If both go in, you get BALLS BACK and throw two more. A bounce shot (one
that hits the table first) takes a second cup, the nearest one. Three hits in a row puts you ON
FIRE, and you keep throwing until you miss. The rack re-forms into a tighter triangle at 6 and at 3
cups, and the last cup slides to the middle. When a rack is empty, its owner gets a LAST CHANCE:
they throw until they miss. Miss, and the other side wins; empty the other rack too, and it is
OVERTIME, three cups each.

Your settings, the view you last threw in and your wins and losses against each rival are saved; the
menu shows the record of the rival you pick.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run tools/scripts/look.txt out/look`,
`chgame test`, `chgame build`. The kit in `src/kit/` is generated (`python ../../tools/kit.py sync`).
