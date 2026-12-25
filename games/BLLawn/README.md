# Lawn Games

Four lawn games in one for the CHGame handheld, a game of CHBalls.

![Lawn](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/lawn-games)**

- **Bocce, shuffleboard, curling and croquet** on one physics model, each
  against any of the six rivals (NANA is the lawn champion; three levels)
  or a second player.
- **Two views of every field.** SELECT switches between the strategy view
  straight down and an isometric view in the action that follows the ball,
  drops in close and slows to a third when a ball creeps to the jack, the
  button, the ten or the hoop. In both, while you charge, a ring shows where
  the throw will stop (curling: where the curl carries it).
- **Real balls.** Bocce and croquet balls are spheres lit pixel by pixel and
  rolling; discs and stones are extruded pucks, the stones' handles turning.

## Controls

| | |
|---|---|
| LEFT / RIGHT | aim (hold to turn faster) |
| UP / DOWN | move along the delivery line (croquet: snap between the hoop and the other ball) |
| B + UP / DOWN | bocce: loft (a lob lands and stops); curling: curl left / right |
| A (hold, release) | charge, throw: let go when the ring (where the ball will stop) is on the target; a quick tap is not a throw. EASY charges slower |
| A, mashed | curling: sweep the running stone (less friction, less curl) |
| B, held | while the balls run or the rival lines up: fast-forward |
| SELECT | strategy view / isometric view |
| START | pause (resume, view, restart, quit) |

The menu settings (game, rival, level, sound), the view and your record
against each rival are saved.

## Rules

**Bocce**: the end's starter throws the jack (it must pass the half-way
mark), then a ball; after that the side that is not closest throws until
it is or runs out of its four. Each of your balls closer than the other
side's best scores one; first to 7. The winner of an end throws the next
jack.

**Shuffleboard**: four discs each, alternating. A disc whose middle
lies in the triangle scores 10, 8 or 7; behind it is 10 OFF (a score never
drops below 0). Discs short of the dead line, off the end or off a side are
gone. First to 30, or the lead after eight ends.

**Curling**: four stones each per end; stones short of the hog line or past
the back line are out. Stones in the house closer to the button than the
other side's best each score one; the side that scores throws first next
end (the other keeps the hammer). Four ends, an extra end on a tie.

**Croquet**: one ball each. Run the five hoops in order, the right way
through, then hit the peg. A hoop earns one more stroke; a roquet (hitting
the other ball, once between hoops) two. Hitting the boundary ends the
turn.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. Whole
matches: `chgame run tools/scripts/match.txt out/match`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
