# Silver Circuit integration notes

## Where the previous game went

The active CHBalls pinball project lives at `games/BLPinball`. **Silver Circuit replaces the earlier BLPinball release** in the existing ARCADE slot of `tools/sdcard/balls.json`. Its 19 originals include the 15 illustrated tables and four adaptations of the editor originals.

On the development machine the entire previous directory moved to `.legacy/BLPinball`, at the root of this repository. It still contains the earlier firmware, Table Studio, the 39-table workbench, the restored 15-table card, artwork, tests and local outputs. The earlier collection, shared-card images and game exports are preserved under `.legacy/packages`. The archive is outside the normal build directories and ignored by Git. Keep a local backup before cleaning ignored files. A fresh clone does not contain this archive.

The active game includes its own tested card, sprite and HUD headers, source, menu art, player guide, shot map and host tests. Normal builds and exports use this tree and the CHGame SDK. The archive is only needed for earlier projects and regenerating original artwork from source.

## Gameplay changes

- Full-power launches feed the lower field. The held flipper and return guide let a ball settle completely before a timed shot.
- Rail mouths, printed routes and actual travel are aligned. Inclines roll back cleanly on a short shot. A return joins the open inlane before the flippers.
- Drop banks reset independently. The firmware handles slow balls on a reset drop face and near-flat ramp travel. The same scoop, ball accounting and multiball cycle work across all 19 tables.
- The selector shows two goals and a difficulty rating. Progress lights the playfield, then the scoop arrow. In play the device draws native cells and tracks the ball vertically.
- The sketch keeps debug ID `BLPB` and uses save magic `PNSV`. The previous game's scores are separate. A new game starts its own records.

## Build and test

From the CHBalls root with CHGame installed and both board targets available, run the following.

~~~sh
chgame --sketch games/BLPinball check
chgame --sketch games/BLPinball gif
chgame --sketch games/BLPinball export --no-build
chgame cart verify games/BLPinball/build/BLPinball.chgame
~~~

The standard standalone package is `games/BLPinball/build/BLPinball.chgame`. The handoff also places a copy at `out/BLPinball.chgame`. Both include the same firmware and SD image. Export with a build after changing firmware. For a normal collection build use `python tools/card.py`. Use `python tools/card.py --no-build` to package already compiled board images. Run `python tools/tests/machine_cards.py --sim` after building the three SD games and their simulators to exercise fragmented shared FAT16 and FAT32 cards.

In the simulator the debug command `z1` pulls the card out and `z0` puts it back. `card::error()` separates no card (1), a damaged or older pack (2) and a card without `PNSILVER.DAT` (3), each with its own message. The menus write only in the inks that are bright in every table's palette (`WHITE`, `CHROME`, `GOLD`, `SURF_LT`); `AQUA` and `HOT` are nearly black in some.

The release images are 48,608 bytes on rev0 and 48,688 bytes on rev1. Each has two save pages. Static RAM is 18,376 bytes on both, out of 18,416. Check both after any change. The extra 2,048-byte stack reservation is separate.

`chgame test` runs physics checks, scripted rule checks and button replays. `tools/tests/cycles.h` holds one continuous input tape per table from the Silver Circuit endurance report. `test_cycles.cpp` checks both multiball awards, three live balls, a scored jackpot, two unsaved drains and the final score. These tapes are sensitive to physics and scoring changes. Reproduce and investigate the first failing tick before re-recording a tape.

The [reference results](docs/review.json) include timing windows, paired simulator counts, and CH32EMU display-write estimates. The estimates cover eight-second samples on both board versions. The ordinary controller had 64 trials per table with a 60-second cap per ball. The timing-aware controller had 192 trials per table across three timing spreads. Human difficulty and physical hardware remain untested.

## Collection handoff

The delivered `out/CHGame-Balls.chgame` contains 18 games and 36 board images. Silver Circuit is in ARCADE. The standalone and combined cartridges contain identical pinball firmware, picture and card bytes. Both exports passed CHGame verification. On the full cartridge CH32EMU booted Redline Rush on rev0 and Tidal Vault on rev1. All three SD games loaded on both fragmented FAT16 and FAT32 test images. The gallery is a local build artifact.

With the installed SDK, the default rev1 GRIDIRON and Dodgeball builds exceeded the two-save-page limit by 56 and 132 bytes. This handoff disabled the unused external-interrupt module for those two builds only, preserving both save pages. Their rev1 images now use 50,036 and 50,116 bytes. Their checked-out source files and build settings are unchanged.

From this working tree, `python tools/card.py --no-build` repacks the existing builds. To rebuild all 36 images from source with the same settings, run this PowerShell block from the CHBalls root.

~~~powershell
$recipe = Get-Content -Raw tools/sdcard/balls.json | ConvertFrom-Json
foreach ($game in $recipe.games) {
    foreach ($board in 'rev0','rev1') {
        $sketch = $game.sketch
        if ($board -eq 'rev1' -and $sketch -in 'games/BLFootball','games/BLDodge') {
            chgame --sketch $sketch --board $board build -D=-DEXTI_MODULE_DISABLED
        } else {
            chgame --sketch $sketch --board $board build
        }
        if ($LASTEXITCODE) { throw "Build failed for $sketch on $board" }
    }
}
python tools/card.py --no-build
if ($LASTEXITCODE) { throw "Collection export failed" }
chgame cart verify out/CHGame-Balls.chgame
~~~

Pinball passes the shared kit comparison and shader checks. The repository-wide `python tools/kit.py check` currently flags BLMarble because `Iso.cpp` uses `sphere::PLAIN` while its shader mask omits that type. That separate game was left unchanged.

## Background restoration

The first 15 tables use their original painted scenes and palettes fitted around the new hardware. Three more use the embedded editor paintings. Kite Festival uses a new image from the Pinball project at `tools/flow/kite-festival.png` because the editor version had a flat theme. The four upper lanes retain their lights without the K-I-T-E lettering.

Only `silver-circuit/sdcard/PNSILVER.DAT` changed inside the exported collection. Both board binaries stayed identical. The shot, catch, opening, endurance and paired player results matched the prior release. CH32EMU checked all 19 menu selections and playfields on both board versions.

## The title picture

The title is one 16-sector picture, the same in all 19 records. `tools/title.py` paints it into `sdcard/PNSILVER.DAT`: the scene (`tools/art/scene.png`), then the cover's lettering (`tools/art/title.txt`, `title2.txt`) in the collection's white, aqua and violet, its tube in the slot that cycles. It also writes the first line of `Marquee.h` (the title's inks) and the hashes in each record. `python tools/title.py --check` says whether the card is up to date. The card's checksum in `docs/review.json` is from before this repaint; no table, rule or playfield sector changed.

## Editing tables and art

The SD filename is **PNSILVER.DAT**. This renderer uses custom SD10 records. The old `PINBALL.DAT`, its editor and the older automatic SD build hook use different layouts. Do not mix the two releases.

The separate Pinball development project retains the editable recipes, source painters, simulator search and detailed reports. See that project's `tools/flow/SILVER.md`. Its bake-23 reader now finds the old painting sources inside `.legacy/BLPinball`. The source project can reproduce the card byte for byte.

For new art or layout revisions, generate and test the card in Pinball first. Bring over the matching card, generated headers (`Goals.h`, `CommonArt.h`, `Marquee.h`), affected firmware, cartridge picture and refreshed guide assets together. Run `python tools/title.py` on the new card, which still has the older title. Keep direct CHBalls changes when comparing the two sketches. Regenerate the gameplay GIF and rerun the replay tests and both builds. The earlier Table Studio cannot edit Silver Circuit directly.
