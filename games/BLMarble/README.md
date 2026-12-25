# Marble Rush

Neon marble racing for the CHGame handheld, a CHBalls game: a faithful,
clean-room implementation of an entertainment system classic. Six courses
laid out after the original's six races, its hazards, its momentum and its
unforgiving clock, drawn in the collection's own neon style.

![Marble Rush](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/marble-rush)**

- **Six courses**: WARM UP, INK ALLEY, GOO GARDEN, SKY WIRES, TOPSY TURVY
  and LAST ROLL, each following the layout of the corresponding original
  race. The original's framing shows the whole width of a course at half
  its scale and scrolls with you; SELECT swaps to a closer view (the
  original's own scale) that follows you across as well.
- **The marble rolls the original's way**: each axis has its own speed,
  the D-pad pushes and brakes digitally, slopes pull harder uphill than
  they help downhill, slick floors take away your steering, walls bounce
  you straight back, and A is turbo, not a jump. A short drop dazes the
  marble; a long one (24 ticks in the air) breaks it, and a broom sweeps
  the pieces away while the clock runs.
- **The clock**: 60 seconds for the first course, 65 for the second (what
  was left is gone), then 35, 30, 20 and 20 more on top of what you kept,
  never past 99. Run out and it is over.
- **Hazards**: INKY the steel marble (knock it off a ledge for 1,000),
  hopping coils that stop you dead, goo pools that dissolve you, vacuums
  that pull and swallow, pistons that throw you up, a catapult, hammers
  that strike in patterns, birds, a wave to ride, little hazards worth
  three seconds each, floors that retract under you, pipes, and now and
  then a time star worth ten seconds.
- **Score**: 100 for each second left at every goal; finishing all six
  adds 20,000 and 1,000 a second left, less 1,000 for every marble lost.

## The courses

All six, top to bottom, as the game draws them. TOPSY TURVY is the one you
climb: it starts at the foot and finishes at the top.

![The six courses whole: Warm Up, Ink Alley, Goo Garden, Sky Wires, Topsy Turvy and Last Roll](docs/courses.png)

## Controls

| | |
|---|---|
| D-pad | push the marble: with PAD SCREEN (default) along the screen; with PAD GRID along the course's own axes (RIGHT is down-right) |
| A (hold) | turbo: the marble covers half as much ground again |
| SELECT | the view: the original's framing (the whole width) or closer (saved) |
| START | pause (resume, restart, quit) |
| In the menu | up/down: choose a line; left/right: change it; A: go to PLAY!, and on it, play; B: back to the title |

## The menu

- **MODE**: RACE runs all six courses on one clock; PRACTICE is one course,
  for its best time (COURSE picks it).
- **LEVEL**: CLUB is the original's clock; EASY gives ten seconds more on
  every course.
- **PAD**: which way the D-pad pushes (above).

## What is saved

The best race score, the best time on each course, the menu's settings and
the view (SELECT). A race in progress is not.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look` (every screen; `hazards.txt` shows each
hazard up close), `chgame test`, `chgame build`. The courses come from
`tools/levels.py` (`python tools/levels.py --preview out/levels` also
paints each course); it reads the reconstruction guide's terrain tables,
which are not in this repository. The kit in `src/kit/` is generated
(`python ../../tools/kit.py sync`).
