# Silver Circuit Pinball

Play 19 original tables. Light two goals, shoot the flashing scoop and keep three balls in play for a jackpot.

![Silver Circuit on Redline Rush](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/silver-circuit)**

## Controls

| Button | Action |
|---|---|
| A or Start at the title | Open table selection |
| Left or Right at the selector | Choose a table |
| A or B at the selector | Play or return to the title |
| Start at the selector | Set ball save, print brightness and sound |
| Hold Down or A, then release | Plunge |
| B or Left | Left flipper |
| A or Right | Right flipper |
| Up | Nudge, optionally with Left or Right |
| Start in play | Pause, resume, restart or quit |
| Up, Down and A after a high score | Change a letter and confirm |

## Rules

The counters at the top show the two goals. Each completed goal lights a diamond. Earn both in either order, except on Redline Rush where the fork switches automatically between laps. A flashing arrow points to the scoop when it's ready for multiball.

Clear every drop in a named bank to finish it. Ordinary drop counts accept hits across banks. The completed bank resets on its own. On Scarlet Siege, the gate stays open until you shoot the lit scoop.

During multiball, shoot ramps for jackpots. Scarlet Siege pays for clearing the top bank again. On tables without ramps, hit drops instead. The two goals reopen when one ball remains. Earned goal flags survive ordinary drains.

## How to play

**Try Redline Rush first, table 9.** Fully pull Down, release, then hold B and Right until the ball settles on the left flipper. Release both for just under half a second, then hold both again. The first ramp feeds the left flipper for the same shot. The second feeds the right for the flashing scoop. Try the same rhythm three times.

Play solo with three balls. Each table has an Easy, Club or Expert rating and keeps its own best score and initials. Start with a 15-second ball save, keep the 10-second default or try 6 seconds. The print can be darkened for extra contrast.

[All 19 tables](#the-tables) · [Table guide](DESIGN.md) · [Interactive shot map](docs/shot-map.html) · [Redline Rush lesson](docs/shot-map.html#redline)

Choose **ARCADE → SILVER CIRCUIT** on the CHBalls card or install the individual CHGame export for your board. Keep the bundled `PNSILVER.DAT` at the SD card root. Without it, or with a damaged copy, the game says so and tries again when you press A. The game supports rev0 and rev1.

## The tables

All nineteen, just as the game draws them.

![The 19 tables: High Seas, Robo Romance, Cinder Shrine, Scarlet Siege, After Hours, Velvet Hustle, Deep Current, Fusion Storm, Redline Rush, Night Fare, Grand Illusion, Iron Comet, Odd Manor, Vertigo Park, Neon Riders, Ember Temple, Kite Festival, Orbital Dock and Tidal Vault](docs/overview.png)

## Developer notes

- `Pin.cpp` simulates the ball, flippers and ramps in fixed steps. `Rules.cpp` processes the scoring events.
- `Board.cpp` draws the playfield at native resolution. `Card.cpp` streams the selected machine and its artwork.
- `Save.cpp` keeps the 19 personal bests in the game's own save journal.
- `tools/tests/test_cycles.cpp` plays two multiball cycles on each table using recorded button presses.

See [build, migration and test notes](NOTES.md) for the previous project location and instructions for future changes.
