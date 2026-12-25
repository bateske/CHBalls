# Golf

450 holes across 25 real courses for the CHGame handheld, a
CHBalls game. An SD card with `GOLF.DAT` is required.

- **25 complete courses**, with a front nine, back nine or full eighteen
  at each. Play any of six rivals (CHIP is the golfer), a second player,
  or solo against par. Each venue keeps its own best scores; the menu shows
  the best round there and your record against the rival.
- **Mapped layouts:** multiple doglegs, irregular fairways and greens,
  concave bunkers, water and islands, with sampled course elevation.
- **Illustrated landscapes:** dithered mowing bands follow the real routes,
  with sculpted bunkers, grass tufts, framing groves and clear putting greens.
  Each of the 25 venues has its own palette, foliage and horizon artwork.
  Layered skies drift behind detailed landmarks, trees sway in the breeze,
  and water ripples turn and shrink with the camera. Calm water sparkles;
  wind lengthens the wavelets, while a bright band laps against the shore.
- **Artwork from SD:** a painted title, real course overview maps, panoramic
  scenery, and all six opponents with three expressions and dialogue.
  The title pairs a detailed sunset coast and dimpled ball with gold-to-white
  water glints, using palette animation with no extra frames or RAM.
- **Automatic cameras:** each hole opens with a tee-to-green flyover, then
  dithers into overhead aiming. Confirm your target to dither back to 3D
  and start the swing meter. SELECT still switches views, even during a swing.
- **A point and a ring:** D-pad aiming adjusts direction and distance. The
  overhead reticle glides out from the ball, its dashes turning slowly over
  a drop shadow, and flashes red when the distance reaches a stop. It grows
  with distance, club curvature, difficult lies, wind and difficulty: a
  loose uncertainty cue, not a simulated landing zone; the 3D view retains
  its shot-path preview. A flag off the edge of the view waits there,
  blinking, to show the way to the hole.
- **Stepped ramp meters:** one asset, standing at the right edge for shots
  and lying above the HUD for putts on the green. It steps up in height
  as power grows, a white embossed rim with a drop shadow, its gradient
  taken from each venue (night sky, water, fairway, gold, the flag's pink).
  The ball itself is the scanner: it leaves the bottom slowly, runs fastest
  into the top and bounces back. A gold arrow marks the target; the rim
  turns gold on a PERFECT. Long shots keep power and accuracy timing (the
  return always meets the white mark). Green putting is a timing minigame:
  distance moves the target and changes its width, perfect always sinks,
  near-perfect has a declining chance, and misses leave another putt.
  The result is animated without green-putt physics.
- **Time to read:** arrival cards, shot contact feedback, first touchdown,
  tree hits, lip-outs, hazards, penalties, lies, hole results and scorecards
  wait for a fresh A press. Rivals also wait before starting their swing.
  The scorecard highlights the completed hole and shows its result.

![Golf gameplay](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/golf)**

The meters and the overhead reticle follow Golf Sunday by Johan Peitz
(<https://www.lexaloffle.com/bbs/?tid=44343>): its putting bar's stepped
shape, embossed rim and eased motion, and its turning dashed reticle,
redrawn for this screen and palette. Used pending the author's permission.

[Calm water, wind and the flight camera](docs/water.gif)

[Animated title screen](docs/title.gif)

## The courses

One tee from each of the 25.

![A tee shot on each of the 25 courses, from Pine Valley to North Berwick West](docs/courses.png)

Each course's map, shown as you arrive.

![The maps of all 25 courses](docs/maps.png)

## SD card

Install the Golf `.chgame` package with CHGame's cart tools; its required
`GOLF.DAT` and the attribution file `GOLF.TXT` are included at the card root.
For a manual install, copy both files from `sdcard/` to a FAT16 or FAT32 card. The game asks
for the card when it is absent or unreadable; insert it and press A to
retry. Keep the card inserted during play.

The card holds courses and artwork. The settings, wins and losses against
each rival, and the best front nine, back nine and eighteen on every course
are saved in the handheld itself. Older settings and rival records
migrate; fictional-course best scores reset instead of being assigned to
unrelated real courses.

Layouts come from the supplied Golf World 25 dataset. Geometry is simplified
for a 128×128 screen and a small per-hole RAM cache. Tee starts and cups are
representative playable positions, not verified current tournament placements.
The artwork takes deliberate liberties: mown approaches connect the real
routes, tiny fragments are removed, tee pads are standardized, and relief is
softened. Trees are composed for clear sightlines. The coarse terrain model
conveys hills; it does not reproduce surveyed green contours. Each hole has a
gameplay recovery rule outside its loaded neighborhood. See
[course attribution](content/courses/LICENSES_AND_ATTRIBUTION.md).

## Controls

| | |
|---|---|
| LEFT / RIGHT | aim direction |
| UP / DOWN | target distance |
| B | next legal club while aiming; cancel a meter |
| A, A, A | confirm target/start meter, set power, set accuracy |
| A, A on green | start putt meter, stop scanner at gold |
| A on a message/card | continue (release and press again) |
| hold A during motion | fast forward flight |
| SELECT | overhead / 3D; scanner pauses through the fade |
| START | pause between shots |

## Building

From this folder: `chgame sim`, `chgame run tools/scripts/look.txt out/look`,
`chgame test`, `chgame build`. Whole rounds: `tools/scripts/match.txt`;
frame times: `tools/scripts/perf.txt`. `NOTES.md` has the design.
Interaction assertions: `tools/scripts/flow-check.txt`; visual review:
`tools/scripts/flow-review.txt`. See `docs/gameplay-flow-validation.md` for
the v0.8 tradeoffs and measured budgets.

Run `python tools/build_sd.py` to package the baked course and art files.
Ordinary builds require neither GIS libraries nor the large source archives.
Title authoring is separate: `python tools/build_title.py` uses Pillow and
NumPy to reduce the retained ImageGen painting, apply final-pixel corrections,
paint in the cover's lettering (`tools/art/title.txt`) and mark animated
highlights. Its source and exact prompt are retained in
`content/art/title-source/`; normal builds read the finished `title.4bpp`.
For source conversion, use `python tools/real_courses.py --rebuild`; the
desktop importer requires Shapely, PyProj, Rasterio and NumPy and reads
`../../out/golf-course-data`. It preserves source identities, transforms,
scorecards, simplification choices and missing-height handling beside each
baked course. `python tools/course_maps.py` regenerates the arrival maps.
`tools/course_direction.py` holds the 25 art profiles, 18-hole pacing sheets
and individual composition overrides; `tools/course_landscape.py` applies
them before quantization. `tools/review_landscapes.py` generates the 450-hole
simulator review script and the per-course contact sheets.
The simulator driver uses the local `sdcard/GOLF.DAT` by default, through
the same FAT reader as the device. To use a different pack or a whole FAT
disk image: `chgame run --card path/to/card.img tools/scripts/look.txt out/look`.
`python tools/sd_test.py` checks missing, malformed, fragmented and ejected
cards plus `.chgame` packaging; `chgame check` includes those checks.

`chgame export` includes both the game and its SD content. From the CHBalls
root, `python tools/card.py` also includes Golf's content in the full cart.
