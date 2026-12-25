# BLBasket: design

The aim is NBA Jam's 5-to-30-second possession loop on two buttons:
**secure, make space, force a commitment, choose a finish, contest it,
scramble, go again.** The source is the clean-room *NBA Jam SNES On-Court
Recreation Guide*. Its proposed (P) values were scaled to this court (6000
by 3600 mm; the guide's 512 units are about 11.7 mm each) and tuned by
measurement. None of them are SNES constants.

## Two buttons and a d-pad

| SNES | Here | Why |
|---|---|---|
| B shoot/block | A | hold, release at the apex; tap fakes |
| Y pass/steal | B | |
| L/R turbo | double-tap a direction and hold, **or** SELECT | the d-pad is always under the thumb; SELECT stays for players who like a held modifier. The full-field view it used to toggle is gone (size, and one camera is the NBA Jam presentation) |
| Turbo + shoot near the rim: dunk | A while driving at the rim (or with turbo, from up to 2300 mm) | "driving at the rim" means the d-pad points toward it. Standing still close in gives a high-percentage jumper instead |
| Turbo + Y: shove / super pass | the same | |
| Elbows | not implemented | |
| Tag mode | not implemented: fixed athlete (the manual's default) | |

## The conversation

What NBA Jam asks of you, and what answers back:

- **Your teammate.** B calls for the ball ("HERE!") and A orders the shot
  ("SHOOT!"); turbo + A asks for a dunk. The teammate answers at once, and
  B passes out of their dunk. The teammate flashes "!" when open and feeds
  you when you are open and closer to the rim.
- **The defender.** A fake asks a question: weaker rivals bite (a jump you
  can shoot over or drive past while they come down); stronger ones wait.
  Defenders re-read a driver every 3-7 ticks by skill, so turbo and a cut can
  beat them, and they react to a jump shot or a dunk with a skill-scaled
  timing error.
- **The dunk.** It is an authored flight with a delivery tick. Until then a
  defender whose hands meet the ball blocks it (the rival's power sometimes
  goes through: "POSTERIZED!"), and you can dish.
- **The rival.** Their portrait and a bark appear in the corner on big
  moments (a dunk on you, your dunk on them, their fire), at most once every
  seven seconds.
- **The announcer.** A rotating line for each kind of moment: dunks, threes
  ("DOWNTOWN!"), blocks, goaltending, steals, heating up, on fire.

## Guide mapping

Implemented: separate floor position and height for every body; ball states
HELD / PASS / SHOT / LOOSE / NET with an untouched-shot `rimTouched` flag;
real pass flight (9-27 ticks, turbo x0.72) with a lead, interceptable only
by a defender standing in the lane (one roll each); jump shot with a 6-tick
fake window, a 34-tick jump, release quality around the apex (+-3, EASY +-5)
and auto-release; region + timing + contest + fire shot probability; physical
blocks before the peak and goaltending on the way down; dunks with launch
limits, authored flight, contest, pass-out and the horn rule; swipe
(2/4/8 ticks, clean steal / dislodge / miss), shove (3/4/13, knocks anyone
down including a teammate, costs turbo), knockdown 44 ticks plus grace;
loose balls and rebounds by reach and height (jump to win them); tip-off;
inbounds after scores, violations and quarters (the possession table);
shot clock with the starter reset table; quarters, overtime and the horn
with pending shots; fire per player (three in a row; four more makes or an
opposing basket ends it); input buffer of 4 ticks that never survives a
change of hands; offscreen marker for you; camera on ball and you with a
lift for flights.

Provisional or simplified (P/U in the guide): the clock runs at three times
real time (a quarter is a minute); overtime is one displayed minute, two at
most, then a draw; out-of-bounds balls bounce back in; no backcourt or
backboard; dunks are always two; the assistance option is EASY only (your
team, trailing by five, +15/256).

## Measured (CPU against CPU, 12 matches per level; `test_jam report`)

| | skill 80 | 165 | 245 |
|---|---|---|---|
| jumpers / dunk tries per match | 52 / 55 | 54 / 54 | 59 / 54 |
| blocks / steals | 19 / 25 | 18 / 25 | 21 / 34 |
| fires | 0.7 | 0.8 | 1.2 |
| match length | 5.8 min | 5.8 min | 5.9 min |

Before the tuning pass: 300+ passes and 100+ steals a match, average
possession under two seconds; then 80 % of jumpers blocked. Fixes: AI lane
checks before passing, interceptions only in the lane, fewer swipes,
skill-scaled reaction jumps, help defence at the rim, an offence that spaces
the floor.

Simple play loses at every level (idle, mash A, mash B, right + A, chase and
mash). The computer playing for you wins about 10-12 of 12 at EASY, 9 at
CLUB, 0-2 at PRO.

## Open questions for a handheld playtest

Is the 14-tick double-tap window comfortable? Is the apex (and "LET GO!")
learnable without a meter? Does the fake's picked-up dribble feel fair? Are
PRO's steals too frequent for a human?
