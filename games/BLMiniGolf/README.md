# Mini Golf

Neon crazy golf for the CHGame handheld, a game of CHBalls.

![Mini Golf](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/mini-golf)**

- **Nine holes**: ramps up to plateaus, sand, water, a windmill whose
  blades swat the ball, sliding bumpers and fixed posts, a tunnel and a
  speed pad.
- **Against a rival** (CHIP is at home on the green; three levels), a
  second player, or solo against your best round. Both balls are on the
  course together and the one farther from the cup putts next.
- **Two views of one hole.** SELECT switches between the strategy view
  straight down (aim line to the cup with its first bank, chevrons down each ramp)
  and the isometric view: walls extruded, plateaus and ramps raised, the
  flag flying, the camera following the ball and dropping into slow motion
  when it creeps up on the cup.
- **The cup is real**: a slow ball drops, a quicker one goes round the lip
  and out, a fast one hops it. HOLE IN ONE! sets off fireworks.

## Controls

| | |
|---|---|
| LEFT / RIGHT | aim (hold to turn faster) |
| UP / DOWN | fine aim |
| B | aim straight at the cup |
| A (hold, release) | the power meter swings and the aim line stretches to where the putt would stop on the flat; let go to putt (a quick tap before your first putt does not count) |
| A (hold, while rolling) | fast forward |
| SELECT | strategy view / isometric view |
| START | pause (resume, view, restart, quit) |

The menu settings (rival, level, sound), the view, your record against each
rival and your best solo round are saved.

## How to play

Turn the aim line where you want the ball to start (it shows the first
bank), hold A while the meter swings and let go: the line's end is where the
putt stops on the flat. Uphill needs more, sand a lot more, and a windmill
or a sliding post needs the right moment. Arrive at the cup slowly: a quick
ball goes round the lip.

On EASY (the first level) the cup pulls your ball in a little harder and
the meter swings slower.

Six strokes at most on a hole (7 goes on the card). Water costs a stroke
and the ball goes back where it was. Lowest total over the round wins.

## Building

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The holes
are drawn as text in `tools/holes.py` (`python tools/holes.py` writes
`Holes.cpp`). The kit in `src/kit/` is generated.
