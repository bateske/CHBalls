# GRIDIRON

GRIDIRON is five-a-side arcade football on a full-size field, with the camera right
down on the play and big-helmet chibi players who roll like heavy balls.
Every play is a ten-second duel. Call PASS, HANDOFF or QB RUN against
CLOSE, DEEP or RUSH (rock, paper, scissors), then win it with timing, and
when you break away, tap B until it gets silly: ZOOM ZOOM ZOOM,
through the end zone and into the wall behind it. TOUCHDOWN!

![GRIDIRON gameplay](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/gridiron)**

## Controls

| | |
|---|---|
| The call | left/right: pick a card; on fourth down, down for PUNT or FIELD GOAL; A: call it |
| Before the snap | A: hike (or it goes on its own; the CPU snaps on its own count, unannounced) |
| Passing | The receiver you will throw to is the brightest thing on the screen: he glows gold and strobes white inside four lock-on corners, a big arrow bobs over him and the throw's arc marches to him from your QB (lifted as the ball will fly, its dots biggest and whitest at the top, its shadow on the turf); the others' keys go grey. Left / down / right: pick the left receiver, the back or the right receiver (no words: at the bottom a small D-pad flashes its DOWN key, gold when the back is your pick, over the sack clock running along the bottom edge); A: throw (the ball grows as it climbs, near the top a big, detailed ball zooming at you, and trails along its arc, thick and white hot at the top, thinner and dimmer toward the ends; a long one slows down into his hands); B: tuck it and run |
| Running | The D-pad steers a heavy ball: he faces where you push, and on his own the turf only bends his path (he keeps the speed he has). **Tap B: that is the gas.** Every tap kicks him on the way he faces, free and unlimited (one every 10 ticks), with no top speed worth the name: tap every 10 ticks and he is at three times his run in two seconds, the zoom rising, the sizzle at his hip building from sparks to gold to rainbow. Pull the pad back to brake. A diver winds up under a "!": stop tapping, and **press B on the click** (his aim locks, he flashes white, the B button over you rings down): the juke, the ankle-breaker's chime (too early it is only a tap and the juke waits; late, only a cut). **Roll a long arc** round a man: the shoes screech and the turf flies out to the sides (the green turf is a skid: only while his run turns, never on a straight line, however hard you tap or brake), then a ting and rainbow dust; straighten out (or tap B) for the boost |
| The end zone | Over the goal line the touchdown is yours, and he keeps rolling with whatever he has. Fast enough (a tapped breakaway, about twice his run at the line) and he slams into the padded wall past the end zone: the BLAMMO (a crackle, three booms and a fanfare), a freeze, a flash and a rainbow under the TOUCHDOWN!; each end zone carries its team's name once, huge and quiet (a checker of a darker shade, almost filling it), and its goalpost stands on the end line, post and all |
| Defense | You are always at the bottom of the screen: on defense (and returning a kick) the view turns round, the offense coming down at you. D-pad: run (a ball, like the carrier); tap B to close; A: dive at the carrier within 5 yards (when the yellow triangle over him flashes white with an "A": a perfect hit; a miss hands you the next man); mash A to get out of a block |
| Kicks | A stops the meter; the top notch is the perfect kick (the meter goes rainbow and it rings) |
| Menu | up/down: choose a line; left/right: change it; A: go to PLAY!, and on it, play; B: back to the title |
| Any time | START: pause (RESUME / QUIT) and resume |

Pressing only A plays a whole game: the cursor starts on a sensible call,
A snaps, A throws to the best receiver, your man runs his job and A dives,
and the meter kicks. A does nothing while you carry the ball (no dive, no
lateral), there is no swat, and B is never held.

No words float over the play. Every big moment has its own sound
instead: the throw's whirr, a juke's zip and the perfect juke's ta-DING,
a big hit's crack, a crush's booms, the perfect hit's climbing chime, a
broken tackle's boing, a late hit's referee's buzzer, a missed dive's
slide whistle, the wall slam's fanfare, the perfect kick's dings. The
banners say what happened to the game: TOUCHDOWN!, SACK!, FUMBLE!,
PICKED!, 1ST DOWN!, IT'S GOOD! and the rest.

## The calls

| | CLOSE | DEEP | RUSH |
|---|---|---|---|
| PASS | **wins**: the man coverage is beaten deep | loses: the deep shell takes it away | even: quick throws against a short sack clock |
| HANDOFF | even | **wins**: a soft front | loses: the blitz meets the back in the backfield |
| QB RUN | loses: the spy and the stacked edge | even | **wins**: the QB escapes outside the blitz |

The reveal after both calls shows them side by side: GOOD CALL!, THEY READ
IT! or EVEN UP. The CPU learns your habits and calls against them.

## The teams

You are the NEON (aqua and violet); the CPU is the BOLTS (hot pink and
night). There are no rivals in this one: the level (ROOKIE, PRO or
ALL-PRO, in the menu) sets how fast the BOLTS are and how sharply they
read you, wind up and come at you. The title screen is a live game of the
CPU against itself.

## Rules

Five a side on a full 100-yard field with end zones. Four downs to gain
thirty yards (the Blitz rule). Touchdowns (6) and an automatic kick try
(1), field goals (3) and safeties (2). Kickoffs from the 35 with
touchbacks to the 25; punts. Interceptions and fumbles. The clock runs
during plays, and an in-bounds tackle costs 10 more seconds. Quarters are
1-4 minutes. A tie after four quarters goes to sudden-death overtime.

## What is saved

The menu's settings: the level, the quarter length and the sound. A game
in progress is not: turning the handheld off (or QUIT) ends it.

## Developer notes

- `Game.cpp`: the play, the rulebook and the CPU's calls (no graphics).
- `Field.cpp`: the field, players, cues and camera.
- `Screens.cpp`: the screens.
- `tools/sprites.py` generates `Sprites.h`.
- `chgame test` runs the rulebook checks, the matchup table (every call
  against every defense) and whole CPU-vs-CPU and button-masher games.
- `tools/scripts/jitter.txt` then `python tools/jitter.py out/jitter`
  checks that the whole picture moves as one, frame by frame.
- `python tools/trace.py CALL DEFENSE [seed]` draws one play
  (0 PASS, 1 HANDOFF, 2 QB RUN against 0 CLOSE, 1 DEEP, 2 RUSH).
- More in [NOTES.md](NOTES.md) and [DESIGN.md](DESIGN.md).
