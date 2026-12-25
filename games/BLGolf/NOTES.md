# BLGolf notes

Golf, the CHBalls game: 25 real SD courses with eighteen holes each on the unified CHBalls
kit (not the DeadLetter engine). Config prefix `BLGF`, save magic and debug
id `BLGF`, rival field `rivals::GOLF` (BIRDIE's home), surface `neon::GRASS`.

## Design

- **Holes** (`tools/real_courses.py`, `Card.cpp`, `Course.cpp`): all 450
  normalized source routes and one complete scorecard per course. Each
  2,048-byte SD record carries a 1,890-byte active-hole structure plus an
  FNV-1a checksum. Up to eight route points, 64 exterior/interior rings,
  512 quantized vertices, 32 representative trees and a 9×9 terrain field.
  Fairway, bunker, water, tee and green polygons share the same ordered,
  even-odd material model for display and collision. Decorative mowing
  polygons (material 17) and grass point clouds (18) share the vertex cache
  but never change a lie. Opaque woodland masses are replaced with composed
  groves. Unrelated greens and small neighboring fragments are removed; the edge is
  an authored recovery boundary, not a claim of official out-of-bounds.
- **Terrain**: desktop sampling uses the actual terrain rasters, with their
  masks and source units. Missing cells use recorded nearest valid samples.
  Art recipes compress relief to 28–42% for readable arcade compositions.
  A height base and quantization step retain negative/positive relief. The
  physics and ground mesh use the same triangular 9×9 height sampler.
  Balls keep their absolute flight height as local ground rises/falls;
  rolls react to grade, with bounded arcade green slopes. Rendered surface
  boundaries sample this field at their vertices; narrow putting contours
  and detailed terrain occlusion are outside this compact model.
- **Ball** (`Golf.cpp`): Q16 decimetres, 60 Hz. Flight: gravity (about 1.8x
  real, so drives take ~3 s), linear drag, wind, curl from the swing error;
  trees are cones that catch a ball entering them. Landing: bounce and
  spin by terrain and club; roll with per-terrain friction, the green's
  tilt, cup capture and lip-outs. Clubs DR 3W 3I 5I 7I 9I PW SW PT; the
  speeds were tuned (a host harness) so full shots go the `yards` in the
  table. Power maps ~linearly to distance (speed ~ sqrt(power)).
- **v0.8 flow and meters**: see `docs/gameplay-flow-validation.md`. Every
  hole starts with a flyover and a dither into overhead aiming. Direction
  and distance use the D-pad; B cycles legal clubs. A confirms and fades
  into the 3D meter, which pauses during transitions. SELECT remains live.
  The overhead overlay is an intended target plus a heuristic dispersion
  ring; only the 3D view computes the path preview. After v0.8 the meters
  and reticle follow Golf Sunday (Johan Peitz, pending permission; see the
  polish section of that document): one stepped ramp (`meterBar`, vertical
  for full swings, horizontal for green putts) with an eased scanner
  (`golf::scanMeter`) and a dashed reticle that glides to its target.
- **Green putting**: `puttTarget`, `puttWindow` and `puttChance` determine
  a result from distance and timing. Perfect is guaranteed, near-perfect
  is probabilistic, and bad timing misses. `putt()` picks the endpoint
  once, then `step()` eases there over 60 ticks without physics. Misses
  remain on the green. Airborne approaches and fringe putts retain physics.
- **AI**: full-shot route/club/risk simulation remains. Green putting uses
  the same meter target and chance rules as the human, with skill-based
  timing scatter. The old seven-line putt search was removed. The rival
  waits for A before swinging; motion can still be fast-forwarded.
- **Pacing**: contact, first landing, tree/lip/hazard events, penalties,
  new lies, hole results, arrival cards and scorecards await a fresh A.
  The flyover automatically leads to a player-controlled aiming screen.
  Persistent result panels replace transient floating text. The scorecard
  marks the finished column and prints the human's hole result.
- **Order of play**: farthest from the cup plays; the honour (best score on
  the last hole) tees off first. Pick up at par + 5. Water/out of bounds:
  +1 and a drop back along the line.
- **Views**: automatic overhead aim / 3D shot camera, with SELECT override.
  The top camera keeps its heading while adjusting the target, reframing
  after a large direction change so the target remains in view.
- Ball rests are snapped to whole decimetres so the planner and the
  estimate start from exactly where the ball is (fractional rests made
  the AI miss short putts).

## Size

The required-SD version keeps the 50,432-byte release image limit and
18,416-byte static RAM limit, preserving both save pages and the reserved
2,048-byte stack. Re-run `chgame build` after changes; final validation
measurements are recorded in `docs/real-courses-validation.md`. The release
pass left 50,084 B (rev0) and 50,092 B (rev1) with 18,296 B of static RAM,
keeping about 300 B for kit updates. Small shared helpers in Screens.cpp are
marked `SHARED` (noinline): inlined, they cost 400 B.

The active hole occupies 1,890 bytes. Art caches are a 448-byte opponent
record (metadata, dialogue and one expression), a 1,024-byte panorama and
512 bytes of scenery. Other expressions stay on SD and load only when the
expression changes. Title and course-map images stream into the existing
framebuffer. The arbitrary-polygon filler borrows the existing 1,024-byte
chunk scratch as a 128×64 crossing mask in two passes; it needs no extra
framebuffer. Physics and AI perform no card reads.

Golf's sphere drawing executes from flash and its particle pool holds 26
particles. Both are per-game options; other games retain their defaults.

## SD content and authoring

`python tools/build_sd.py` writes `sdcard/GOLF.DAT` from portable baked
assets. Its 25 course records follow the source ranking order; keep those
indices stable because saves use them. All source identities, coordinate
transforms, selected scorecards, provenance, license notices and conversion
choices are retained in `content/courses`. Original archives are unchanged.
Ordinary builds do not require GIS packages or the original archives.

Explicit source conversion: `python tools/real_courses.py --rebuild`.
Desktop dependencies: Shapely, PyProj, Rasterio and NumPy; a local install
under repository `out/golf-course-tools` is recognized. Source defaults to
repository `out/golf-course-data`. `python tools/course_maps.py` rebuilds
course-map art from the projected source cache.

Format v4 sectors: header 0, four directory sectors 1–4, title 5–20, six
opponents 21–32, two sky sectors per course from 33, then 72 hole sectors per
course, 16 postcard sectors per course and one scenery sector per course.
For N courses the starts are 33, 33+2N, 33+74N and 33+90N; total 33+91N.
Directory records retain 64 bytes, with nine RGB444 colors at byte 36
(rough, fairway, green, foliage shadow, sky, water, reflection, sand, sand lip). Only the
selected sky and pair of tree sprites are cached, so 25 unique art banks
cost no additional RAM. Install the v4 pack and executable together.
Each course keeps a full
18-hole par list from one identified scorecard. Geometry distances follow
the mapped routes rather than being distorted to match printed yardages.

The runtime uses CHSd's real read-only FAT16/32 reader, with up to four file
extents. It validates the header, exact file length, directory, record
checksum, geometry bounds, divisions, counts and tee/cup lies before use.
Invalid/missing content stops at the card screen; A retries after correction.

Save version 3 uses 106 bytes, including 75 best-score slots for 25 courses.
Versions 1 and 2 retain settings and rival wins/losses; fictional-course
best scores reset and the course selection returns to zero.

## Newcomers

A fresh save starts on EASY. The first 3 swings teach `<>AIM A SWING`;
`POWER / A AT GOLD` and `STRIKE / A AT WHITE` remain explicit during every
human swing. Particles are the
kit's pops (rainbow for birdies and better, wins, PERFECT drives, monster
drives). `tools/scripts/sizzle.txt` captures them.

## Drawing

The v0.7 title is one 8,192-byte SD bitmap derived with the built-in ImageGen
tool, then reduced and corrected on the 128x128 device grid. Its lettering is
the cover's (`tools/art/title.txt`), painted over the source's own by
`logos.draw()` as every title of the collection has it, the tube in the slot
that cycles (FX_A). The menu carries the same lettering: on entry it reads the
picture's first five sectors again (`card::title(5)`), turns all but the
letters' five colours to NIGHT and leaves those rows alone from then on, so the
sketch needs neither a `Logo.h` nor `hud::logo` (about 700 B).
`build_title.py` assigns 23 selected reflection/rim pixels to FX_B after
quantization. The existing gold-to-warm-white palette cycle animates them together, with no
extra frames, card reads or cache. The large sun and water masses stay still.
The prompt strip at y112..127 remains owned by the title renderer. Source,
prompt and finished indexed PNG are retained beside the baked asset.

Golf v0.5 shares its parity-mask filler between course surfaces, the DEM
skyline and the flag. Base cells below the horizon reuse the existing rough
clear. Packed-nibble mowing writes preserve the other pixel in each byte.
Tree sprites decode each source row once and stretch its runs as rectangles;
a small row shear moves upper boughs while roots stay fixed. Sky rows 0–5
and 6–15 scroll separately from the same cache. Six bytes of heading state
(eight with alignment) unwrap the slower cloud layer across north.
Water runs after terrain and before actors/HUD, only over the rows a water
ring touched. The framebuffer's water color is its mask, read once into one
bit a pixel (32 rows at a time in the chunk scratch), so the shore test and
the wavelets (`wavelets()`, run from SRAM) work on 32 pixels at once. The
picture is unchanged; by the RV32 emulator's estimate a flyover frame over
water went from 153 ms to 34 ms. Each scanline inverse-projects a horizontal plane
at the terrain height under the camera target, then walks Q8 world positions.
Ripples follow camera yaw, pitch and distance; wind controls their length,
density and speed. Subpixel distant wavelets fade to the water base color.
A shrinking, camera-scaled four-axis neighborhood traces an animated foam
band toward the visible shoreline. Existing highlights preserve water-mask
membership; offscreen and unloaded-edge samples do not invent a bank.
This is a local planar approximation, not a water mesh or terrain simulation.
It needs no new art cache or persistent RAM. The perspective flag uses a
specialized line path; the cup is a three-pixel mark and the landing ring
used a projected ellipse outline in v0.6. v0.8 replaces it with a compact
screen marker; the 3D flight path remains.

## Kit proposals

- `fix::hypot` overflows when both parts are >= 32768 (`x*x + y*y` of two
  values < 46340 can pass 2^31): scale while `(x | y) >= 32768`. BLGolf
  uses its own `course::hyp`.
- A 64-bit-free `fix::atan2` (BLGolf's `course::ang`, ~0.2 degree error)
  would let games drop `__divdi3` (~1 KB).
- `view::line` is built at -O2 (932 B); an -Os build, or BLGolf's
  `wline()` (near clip + Liang-Barsky, ~250 B), would save flash.
- A sub-unit projection (BLGolf's `projQ`, Q16 world in, for balls that
  must glide when the world unit is coarse, here 1 dm).
- `savegame::store()` from update() trips the simulator's chunk-scratch
  check (the flash write happens during a flush); BLGolf defers it to the
  start of render. Pool calls it from update too.

## Open items

- Current render estimates and limits are in `docs/real-courses-validation.md`.
  Host scheduling produces outliers; physical-device timing and play feel
  remain unverified.
- A bigger BIRDIE portrait was not made.

## Scripts and debug

- `tools/scripts/phases.txt`: a front nine with the driver's `phases N`
  op, which prints the frames spent per phase (the dead-time audit).
- `test_golf.exe human` (after `chgame test`): the human model's scores
  per level and policy, the rivals' for comparison, flight times, PERFECT
  reachability; `human x` with the putter's bar at full scale.
- `tools/sd_test.py`: the production cart export and SD preparation path,
  genuine FAT16/FAT32 card images, fragmented files, missing/invalid packs,
  malformed geometry, all venues and card ejection/retry. The game driver
  defaults to the local pack; an explicitly empty `CHSD_CARD` means no card.
- `tools/tests/test_courses.py --rounds`: all 450 real holes, record
  bounds and complete AI rounds under UBSan.
- `test_save` in `chgame test`: real CHGame CRC/two-page saves, version 1/2
  migration, all 75 best-score slots and settings bounds.
- Debug `D` reports `SD ready error count selected`; `J G0` selects a venue
  (0..24); simulator-only `Z 1` ejects and `Z 0` reinserts the card.
- Debug `W0`..`W14` sets wind strength for `tools/scripts/water.txt`, which
  captures complete calm/windy shoreline cycles and moving-camera views.

- v0.8 debug `U`: view, transition ticks, scanner, putt target, event wait.
  `I <distance-dm>` places the active ball that far south of the cup for
  interaction fixtures. `flow-check.txt` asserts the actual button flow;
  `flow-review.txt` captures both meters, ring movement, fades and results.
- Polish pass: `meter.txt` (both meters still and moving), `reticle.txt`
  (glide, stop flash, edge flag). Simulator-only A/B switches: `X 0..3`
  picks the meter's ramp (0 is the release), `E <mask>` turns on 3D effect
  candidates (1 shot tracer, 2 horizon haze, 4 wind streaks; `W <mph>` for
  a windy day): `effects.txt`, `effects-gif.txt` (the same shot per mask).
