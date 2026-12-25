# Silver Circuit table guide

## First ball

1. Press **A** at the title, choose **Redline Rush** at slot 9 with Left or Right and press **A** again.
2. Hold **Down** until the gauge fills, release it, then hold **B + Right**. Keep holding through the bounces until the ball rests against the left flipper.
3. Let go of both. When the ball has rolled a little past the middle of the flipper, press and hold both again. Try a gap of **about 0.45 seconds**. The left ramp loops back to the same flipper. Repeat the shot for lap two. The fork now carries the ball across to the other side.
4. When the ball settles on the right, repeat that same 0.45-second rhythm for the flashing scoop. The third shot starts three-ball multiball. Hit another ramp for a jackpot.

[Step through all three shots](docs/shot-map.html#redline). Use the Lap 1, Lap 2 and Scoop buttons to see the exact flip points. With full catches between shots, all 704 tested combinations worked at the default setting. Release for 24–31 ticks on each lap and 18–28 ticks on the scoop. A 27-tick gap is inside all three ranges.

In the [offline shot map](docs/shot-map.html), choose **First shot** in the replay menu and use **See flip point**. The next tick shows the buttons light up. Each lesson starts just before release. Rewind for the full plunge. For other shots, click a part on the board, jump to the marked contact, or step through a rebound with the arrow keys.

| Action | Controls |
|---|---|
| Enter table selection | A or Start |
| Select a table | Left or Right, A to play, B to return to the title |
| Change options | Start at the selector, Up or Down to choose, Left or Right to change |
| Launch | Hold Down or A and release |
| Left flipper | B or Left |
| Right flipper | A or Right |
| Nudge | Up, optionally with Left or Right |
| Pause | Start, then choose resume, restart or quit |
| Enter initials | Up or Down changes a letter, A confirms |

Choose a 15, 10 or 6 second ball save, normal or dark print, and sound on or off. The default save is 10 seconds. Difficulty badges describe the layouts and goals. Changing the saver leaves the layout alone.

## Table guide

Watch the two counters at the top. Each goal lights a diamond. Complete both in either order except for Redline's two laps. The flashing arrow points to the scoop. Goal flags survive ordinary drains. In multiball, shoot ramps for jackpots. On Scarlet Siege, clear the top bank again. On tables without ramps, shoot drops. Once only one ball remains the goals reopen.

A **bank** means every drop in that group. An ordinary drop count accepts any qualifying hits. A completed bank pops back up without erasing progress on another bank. Scarlet Siege keeps the top gate open until you collect the lit scoop.

The opening column shows how long to release both flippers after the full-plunge catch, in ticks at 60 Hz. Every tick in the listed range worked in all six tested setups. These are examples of one scoring shot per table. Other timings and shots can work too.

| # | Table | Grade | Goal one | Goal two | Opening · ticks |
|---:|---|---|---|---|---|
| 1 | High Seas | Easy | Ramp | 3 bumper hits | Ramp · 24–31 |
| 2 | Robo Romance | Club | Both drops | Ramp | Ramp · 24–32 |
| 3 | Cinder Shrine | Expert | 4 drops | 3 bumper hits | Drop · 27–32 |
| 4 | Scarlet Siege | Club | Top bank of 3 | Either ramp | Ramp · 25–31 |
| 5 | After Hours | Expert | Bank of 3 | 3 bumper hits | Bumper · 32 |
| 6 | Velvet Hustle | Expert | 3 drops | 2 lane crossings | Lane · 24–25 |
| 7 | Deep Current | Expert | Both middle drops | 3 bumper hits | Bumper · 14 |
| 8 | Fusion Storm | Easy | Left ramp | Right ramp | Ramp · 24–25 |
| 9 | Redline Rush | Easy | Lap 1 | Lap 2, same entrance | Ramp · 24–31 |
| 10 | Night Fare | Easy | 2 ramp rides | 2 drops | Ramp · 24–31 |
| 11 | Grand Illusion | Easy | 3 drops | Ramp | Ramp · 24–31 |
| 12 | Iron Comet | Club | 3 bumper hits | Either ramp | Ramp · 32–33 |
| 13 | Odd Manor | Club | 4 bumper hits | 2 drops | Bumper · 30–31 |
| 14 | Vertigo Park | Club | 2 ramp rides | 2 bumper hits | Ramp · 27–32 |
| 15 | Neon Riders | Club | 4 drops | 3 bumper hits | Drop · 13–14 |
| 16 | Ember Temple | Club | Left seal, both drops | Right seal, both drops | Bank · 24 |
| 17 | Kite Festival | Expert | All 4 drops | Light all 4 top lanes | Drop · 32–33 |
| 18 | Orbital Dock | Easy | Left ramp | Right ramp | Ramp · 24–31 |
| 19 | Tidal Vault | Expert | All 3 keys | 2 bumper hits | Bumper · 26–28 |


## Reading the shot map

Open [the local HTML file](docs/shot-map.html) in a browser. It includes all the frames it needs. Pick **First shot** for each table, click a playfield element or choose a replay. The colored bars show changes in the path as you vary a flip by one tick. A single bar starts from a controlled catch. Launch and contact replays follow a ball from a real serve. The view shows the whole table, while the game scrolls a 128×128 window.

Use the arrow keys for one tick at a time, Space to play, and brackets to switch tables. [View all the decks together](docs/overview.png).

## Design and validation

The pack combines the 15 illustrated originals and four adaptations of the editor originals. Each table uses a 128×256 playfield. The first 15 use the original paintings and palettes. Kite Festival uses a new dusk painting. The four lane lights across the top show which lanes you still need. [See Kite Festival in play](docs/kite-festival.png). The rails frame the main subject, including the sails on High Seas and the skyline above the car on Redline Rush. The entrances stay wide enough for the tested shots, with the last part of each return left open to the inlane. The lower bats have nine native poses, and a settled ball comes to rest against the return guide.

The simulator checked 2,432 plunger cases and found a powered return opportunity in each one. It verified 410 contacts and awards in 282 button histories ending in another stable catch. It also checked that all 19 tables can pay a jackpot, go back to one ball and qualify again. Test inputs are samples of possible play. Those results cannot predict a player's skill or enjoyment.

[Controls](README.md) · [Build and test notes](NOTES.md) · [Per-table results](docs/review.json)
