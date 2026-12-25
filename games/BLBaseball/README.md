# Baseball

Three innings, one-button batting: wait for it, wait for it, CRACK, and watch
it fly over the wall.

![Baseball gameplay](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/baseball)**

## Controls

| Situation | A | B | D-pad |
|---|---|---|---|
| Batting | Swing | Bunt | Left/right steers the hit |
| Ball in play, batting | Watch the runners | Risk second base | Automatic runners |
| Pitching | Pitch | Cycle fastball / curve / changeup | Left/right moves the pitch |
| Fielding | Dive toward the ball | Throw to the base | Move the selected fielder |
| After a play | Next pitch, without the wait | | |

SELECT switches between the action view and the whole field, anywhere in a
match. START pauses: resume, change view, restart or quit.

## Rules

Swing as the pitch reaches the ring at home plate: the ring marks where it
will cross (a curve or a changeup drifts) and turns gold in the window. Better
timing hits harder. A ball caught in the air is an out; a ground-ball throw
races your runner to the base. Runners advance automatically on hits, and
B commits the batter to a risky second base. A high ball over the fence
is a home run. Three strikes make an out; three outs swap batting teams.
Fouls cannot cause a third strike.

You bat first in each inning and the rival bats second. The match ends as
soon as it is decided: a rival who is ahead in the last inning does not bat
again, and one who takes the lead in it wins on the spot.

Without left or right held, a hit finds a gap of its own. On EASY the
contact window is wider and NOW! flashes over the batter as the pitch
arrives.

## How to play

A fresh save starts on EASY against NANA, and a prompt over your player
shows what A or B does right now until you have done it once.
Pick a rival and EASY, CLUB or PRO. Pitches start automatically if you wait. The selected
fielder chases automatically until you steer; throws also release after a
short delay. Ties after three innings play extras, up to six innings, then
end as a draw. This compact version omits walks, steals and substitutions.

The rival, level, view, sound, prompts already learned and your matches won
and lost (on the menu) are saved. Build/upload with `chgame build` /
`chgame upload`.

## Developer notes

- `src/sports/Sports.cpp`: contact timing, ballistic hits, fielding races and innings.
- `src/sports/Arena.cpp`: the diamond, contact cue, animated runners and rival reactions.
- Shared source and verification details: [NOTES.md](NOTES.md).

## Credits

Original CHBalls code, palette and rival artwork by bateske and contributors.
Uses CHGame, CHGfx and the existing BLDodge player poses.
