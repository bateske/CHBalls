# Soccer

Four-on-four soccer under the lights: work a pass round a defender, beat the
keeper, and wake the stadium.

![Soccer gameplay](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/soccer)**

## Controls

| Button | Action |
|---|---|
| D-pad | Run the marked player |
| A, with the ball | Shoot: tap for a quick one, hold and release for a harder one (the bar shows how hard) |
| A, without it | Tackle |
| B | Pass to an open teammate |
| SELECT | Action view / the whole field |
| START | Pause: resume, change view, restart or quit |

The action camera follows your player and the ball, widening during long
passes. SELECT switches to the whole field, and the choice is remembered.

## Rules

Put the ball in the opposing goal. Your team attacks right; the rival attacks
left. Play lasts 90 seconds of live action: the clock stops for goals and
kick-offs, and a whistle ends the match. A tie goes to next goal wins.
There are no offsides, cards or throw-ins: side walls rebound the ball.
If it is still level after another minute, the match is a draw. Nobody may
tackle in the first moments after a kick-off. A tackle can miss and leave
the tackler on the floor; a covered teammate can have a pass knocked away.
Keepers save and distribute, teammates make supporting runs, and control
follows possession or moves to the nearest defender while you are idle.

## How to play

A fresh save starts on EASY against NANA, and a prompt over your player
shows what A or B does right now until you have done it once.
Choose any of the six rivals and EASY, CLUB or PRO. Tap A to shoot at once,
or hold it for power. B passes to a teammate with room; without the ball,
chase it and tap A close to its carrier. The bar beneath the field always
says what the buttons do, and after a goal A skips the celebration.

The rival, level, view, sound, prompts already learned and your matches won
and lost (on the menu) are saved. Build or upload from this folder with
`chgame build` / `chgame upload`.

## Developer notes

- `src/sports/Sports.cpp`: graphics-free movement, ball flight, keepers and rules.
- `src/sports/Arena.cpp`: both cameras, animated players, menus and effects.
- Both folders under `src/` are generated; see [NOTES.md](NOTES.md).

## Credits

Original CHBalls code, palette and rival artwork by bateske and contributors.
Uses the CHGame and CHGfx libraries; player poses are shared with BLDodge.
