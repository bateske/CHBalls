# Design pass, 2026-10-10: results

Every game was put through [the design method](design-method.md). Each
game's `DESIGN.md` has its classification, lens findings, revision log
(kept and reverted changes, before/after numbers) and playtest questions.
All numbers come from the simulator and from host tests that play modelled
humans and simple policies against the rivals. **None of it has been played
by a person or on the board yet.**

## What each game had wrong, and the headline fix

| Game | Classification | Worst finding before | Headline fix | Flash after |
|---|---|---|---|---|
| Pool | turn-based agon, aim+strike | AI smashed every shot; half of 8-ball frames ended on an early 8 | AI plays pace, safeties and position; 0.04° aim taps, curved power bar | 49,796 |
| Air Hockey | real-time agon | mashing the homing lunge won ~50% even vs PRO; never touching the puck stalled forever | lunge homes only within reach (ring shown); 5 s possession clock; human-like AI reaction | 41,768 |
| Pong | real-time agon | a paddle that just follows the ball beat EASY/CLUB 11-0; smash was accidental | rival errors grow with rally speed; smash = step in under a gold ring; gentle EASY | 43,420 |
| Foosball | real-time agon | 40-50% own goals; PRO easier than CLUB | rods roll/lift to clear; AI reaction ladder; gentle EASY; dead-ball breaker | 47,356 |
| Pinball | arcade, agon+ilinx | trapped ball stuck in the flipper crook; 5 of 6 rival modes never reached | inlane fix makes trap-and-aim work; modes easiest-first; real AI hands | 49,824 |
| Pachinko | alea, then agon | the knob did nothing; never touching it was best | aim zones (left = start pocket, right = tulip); 2.5x pace; AIM prompts | 47,436 |
| Skee-Ball | turn-based score race | aiming at the 50 every ball beat every rival; full power scored 30 | real arcade board (safe 40, risky 50/100); per-level rival ladder | 45,720 |
| Marble Rush | real-time race, ilinx+agon | EASY rival stuck forever by a stomper; 1ST/2ND wrong | hazard-aware routing; true path progress; quicker start and respawn | 49,292 |
| Bowling | turn-based sport sim | a straight line struck 92% at any power: the hook was a trap | release-timing press (PERFECT/EARLY/LATE); fine aim; skippable rival turn | 49,360 |
| Lawn Games | turn-based agon | max power beat shuffleboard PRO 20/20; shuffle matches could never end | delivery-offset AI that hits guards; shuffle to 30 or 8 ends; reach ring in both views | 50,244 |
| Beer Pong | turn-based agon | tapping A twice sank 30% of throws; no comeback | re-ranged meters; LAST CHANCE rebuttal + OVERTIME; real ladder | 44,620 |
| Dodgeball | real-time arcade sport | mashing A+B beat PRO; the sidestep was invulnerable | 9-tick catch window, whiff cost; B commits to a catch; honest catch ring | 49,348 |
| Golf | turn-based sport sim | aim preview showed a full shot the meter didn't ask for; PERFECT unreachable | preview at the gold-tick power; reachable PERFECT; scaled putter | 50,432 |
| Mini Golf | turn-based agon | full power aced hole 2 every time; flat rival ladder | moved cup; fast-forward; AI wobble ladder; guide to the cup | 50,348 |

Flash limit 50,432 B. Golf, Mini Golf and Lawn have under 200 B left.

## Patterns across the collection

- **Simple play won almost everywhere.** In 12 of 14 games a monotonous
  policy (max power, mash, a fixed line, standing still) beat CLUB or PRO.
  Every game now has a host test that checks it loses.
- **The kit's rival skills made a flat ladder** for rivals away from home,
  and EASY was too hard in the real-time games. Pong and Foosball gained a
  gentle EASY rival; Air Hockey, Skee-Ball and Lawn remap skill locally.
- **Dead time** was everywhere: rival think time, unskippable settles and
  banners. Rival turns are shorter and holding A fast-forwards (B in Lawn
  Games, where A sweeps).
- **Feedback lied** in several games (BANK SHOT on any pot, POST! then a
  goal, "YOU +0" on a tied end). Banners now fire on the event they name.
- **Floating text** cut at 7 letters: fixed per game (Skee-Ball, Dodgeball,
  Golf, Marble Rush raise `SIZZLE_FLOAT_CHARS`).

## Kit proposals (not done: other work shares the kit)

1. `rivals`: BIRDIE's colour is AQUA, the human's colour, in every game.
   Mini Golf swaps to her accent; the roster should change instead.
2. `rivals`: a per-level skill curve that widens the gap between EASY,
   CLUB and PRO away from home, and a softer real-time EASY.
3. `rivals`: use `nerve` (the trait is unused in most games).
4. `phys::step`: round the rolling slowdown (it truncates and bends slow
   balls up to 3°); `fix::atan2` is off by up to 1° (both found in Pool).
5. A shared host-test "model human" (reaction delay, timing spread) so
   every game measures its ladder the same way.

## For a human playtest, first

- Can a first-timer beat EASY in each real-time game (Air Hockey's casual
  model wins ~40%)?
- Are the new timing windows fair on the real D-pad (Bowling's release,
  Dodgeball's 9-tick catch, Golf's PERFECT, Beer Pong's faster meters)?
- Are the fast-forward hints found?
- Is the device frame time still within budget where physics got heavier
  (Pachinko 2.5x, Pool's AI search)?
