# Arcade sports validation

Validated on 2026-10-10 with CHGame board package 0.3.0 and the sibling
CHGame repository's simulator and graphics libraries. No hardware upload.

| Game | Release image (bytes) | Static RAM (bytes) |
|---|---:|---:|
| BLSoccer | 39,272 | 15,588 |
| BLBasket | 39,268 | 15,588 |
| BLBaseball | 39,272 | 15,588 |
| BLFootball | 39,272 | 15,588 |
| BLDodge | 49,348 | 16,396 |
| BLBowl | 49,976 | 16,600 |

All six retain both save pages: image limit 50,432 B. Static RAM limit is
18,416 B, with a separate 2,048 B stack. Bowling has 456 B of image headroom.

## Checks completed

- `chgame test` for the shared new-sports suite: scoring boundaries, shot
  timing, shot-clock turnover, touchdown/down rules, passes, strikeouts,
  grand slams, inning transitions and 24 complete matches for each sport.
  All 96 CPU matches finish; both teams score across varied rival settings.
- `chgame test` for BLDodge: existing full-match, catch-window, cue and
  human-policy difficulty tests, plus meter consumption, safe cannon
  velocity, round reset and catching a super throw.
- `chgame test` for BLBowl: existing scoring, pin physics, AI, prediction
  and release-timing regressions.
- All six `look.txt` simulator scripts reach results and exercise both
  views. The four new games were rerun after their final source changes.
  Rendered screen sheets were inspected, including scores and reactions.
- All six gameplay GIFs regenerated and below the 1 MB limit. The four
  new covers and SPORTS folder cover pass CHGame's palette validation.
- `tools/sports.py check`, `tools/kit.py check`, metadata uniqueness and
  scoped `git diff --check` pass.
- Final device builds of all six pass. `out/CHGame-Balls.chgame` contains
  18 games (709,308 B): the six rebuilt games and the existing release
  binaries for the other twelve. Cart format verification passes.

## Performance and limits

Simulator-calibrated average render costs for the new games were 6.0-8.4 ms
in the tilted view and 5.5-10.9 ms in the strategy view. Peak sampled render
costs reached 46.4 ms during effects; these are estimates, not guaranteed
hardware frame times. The loop supports up to three catch-up logic ticks
between renders. Handheld input feel, peak frame pacing and piezo balance
still need a physical playtest.

These are deliberately simplified arcade rules, documented in each game's
README. They are single-player against the established rivals; the existing
bowling hotseat mode remains available. No new shared ball-physics changes
were needed, and unrelated in-progress game edits were preserved.

## Design and sizzle pass (2026-10-10)

Rules and presentation changed in `libraries/CHSports` (see its README and
each game's `DESIGN.md`). Release images after the pass:

| Game | Before (bytes) | After (bytes) |
|---|---:|---:|
| BLSoccer | 39,272 | 42,680 |
| BLBasket | 39,268 | 42,680 |
| BLBaseball | 39,272 | 42,684 |
| BLFootball | 39,272 | 42,684 |

`chgame test` passes in all four (UBSan): the earlier suite plus
`policies()` (simple play loses at skill 165 and 245, a newcomer's play
beats skill 80 and loses to 245; all four sports). All four
`look.txt`, `newcomer.txt` and `sizzle.txt` runs complete and their frames
were read; the four README GIFs were re-recorded (301-485 KB). Football's simple-play exploit was
diagnosed and fixed in a second pass (BLFootball/DESIGN.md); its GIF was
re-recorded after it. Still no hardware upload.

## Gameplay art pass (2026-10-10)

All 18 games received gameplay art changes informed by CHProcGen's pixel-art
rules, material sampling and layered scenery. The team sports now frame the
selected player and ball, widen for passes and retain a full-field SELECT view
plus radar. Dodgeball is 20% closer with offscreen team markers; Pool's cue and
follow cameras are 10% closer. Existing precision/overview views remain available.

Materials, outlines, ball shading and venue depth changed across the collection.
Shared Sphere now snaps disk bounds, derives its inner contour from the same
geometry and limits checker transitions to narrow shading seams. A compact Q8
normal lookup recovers flash for these changes. Shared Stage provides stable
horizon dithering, recessed venue bays and animated light fixtures. Playing
surfaces use coherent planks, turf bands, reflections and contact shadows.

Final release measurements after the art pass:

| Game | Release image (bytes) | Static RAM (bytes) |
|---|---:|---:|
| BLAirHockey | 43,000 | 15,860 |
| BLBaseball | 45,496 | 15,596 |
| BLBasket | 45,496 | 15,596 |
| BLBeerPong | 46,152 | 15,804 |
| BLBowl | 50,316 | 16,652 |
| BLDodge | 50,416 | 16,448 |
| BLFoos | 48,536 | 16,500 |
| BLFootball | 45,496 | 15,596 |
| BLGolf | 50,428 | 16,364 |
| BLLawn | 50,208 | 16,920 |
| BLMarble | 50,300 | 17,180 |
| BLMiniGolf | 49,884 | 17,692 |
| BLPachinko | 48,548 | 17,312 |
| BLPinball | 50,432 | 16,068 |
| BLPong | 44,520 | 15,896 |
| BLPool | 50,428 | 16,616 |
| BLSkee | 47,668 | 16,100 |
| BLSoccer | 45,492 | 15,596 |

All images preserve both save pages (50,432 B limit). Pinball exactly meets the
limit; Pool and Golf each have 4 B spare. Static RAM stays within 18,416 B,
with the board package's separate stack reservation.

Validation completed:

- All 18 existing native gameplay regression suites pass under the simulator's
  UBSan host build. This pass changes presentation, not rules or ball physics.
- All 18 `look.txt` runs complete; both views were visually inspected at native
  size and integer enlargement. The four sports also have a lockstep football
  READY-to-LIVE capture verifying that the held ball and camera do not jump.
- `python tools/tests/spheres.py` passes 640 radius/subpixel silhouette checks
  and verifies that framebuffer writes respect a restricted clip rectangle.
- Every final device release build fits. All 18 README gameplay GIFs were
  regenerated and are below 1,000,000 bytes. Dodge's opening iso clip samples
  every four frames to keep its richer scene within the GIF budget.
- `tools/kit.py check`, `tools/sports.py check` and whitespace checks of the
  edited rendering sources pass.

Representative calibrated render averages: team sports close views 10.8–15.0 ms;
Foos 15.5–23.4 ms; Pachinko 18.0–22.6 ms; Mini Golf aiming 29.1 ms, rolling
21.5 ms. Some effects-heavy samples peak at 34–45 ms. These are host-calibrated
estimates, not measured handheld timing; no hardware was uploaded or played.

Review artifacts are `out/gameplay-art-review.png` (all games),
`out/basketball-art-comparison.png`, per-game `out/art-*` screenshots and
`out/art-qa/final-metrics.json`. Covers and the packaged cart were not rebuilt.

## Depth and impact pass (2026-10-10)

The second pass adds volume and venue structure across all 18 games. The
shared arcade hall now has visible finite walls, shaded columns, lintels and
dithered light pools. Its wall layer paints after the perspective grid so
far floor lines do not run through the architecture. Indicators animate at
a slow pace; surface textures stay attached to their geometry.

Team sports gain lower courtside framing, spectator terraces, ad boards,
foreground benches, distinct numbered kits and sport-specific structures.
Hoops and nets react to scoring; flight ribbons, floor impacts and short
camera pushes give big plays more weight. The full map and radar remain.
Baseball celebrations finish on a player instead of the departed home-run ball.

Table games gain solid rail and goal housings, sculpted foosball figures,
rod shadows, paddle mass and lighting, cabinet faces, bumper contact rings
and pivot hardware. Pool moves closer again. Lanes gain recessed gutters,
raised pinsetter/ring machinery, table legs and molded cup ribs. Marble,
Mini Golf and Lawn have thicker structural foundations. Golf adds mountain
layers, mixed woodland, contact shadows, rough grass and mowing masses;
Dodge adds bleacher treads, risers and support columns.

Shared rainbow impacts now have a brief expanding light front and rays.
Per-game shader masks remove unused ball textures without changing enabled
materials, freeing flash and RAM for art. Foosball's safe panel fast path
skips unnecessary general clipping, with a fallback for near-plane and large
coordinates; every look snapshot matched the general path pixel for pixel.
Pinball's accidentally commented-out sound and close-camera defaults are
restored for fresh saves. Existing saved preferences are retained.

Final device builds:

| Game | Release image (bytes) | Static RAM (bytes) |
|---|---:|---:|
| BLAirHockey | 43,012 | 15,116 |
| BLBaseball | 47,040 | 15,072 |
| BLBasket | 47,032 | 15,072 |
| BLBeerPong | 46,024 | 15,092 |
| BLBowl | 50,252 | 16,052 |
| BLDodge | 49,888 | 15,752 |
| BLFoos | 48,452 | 15,796 |
| BLFootball | 47,032 | 15,072 |
| BLGolf | 50,328 | 15,676 |
| BLLawn | 49,756 | 16,320 |
| BLMarble | 49,860 | 16,508 |
| BLMiniGolf | 49,100 | 17,004 |
| BLPachinko | 48,348 | 16,664 |
| BLPinball | 50,132 | 15,324 |
| BLPong | 44,776 | 15,272 |
| BLPool | 50,292 | 16,248 |
| BLSkee | 47,360 | 15,452 |
| BLSoccer | 47,028 | 15,072 |

All 18 images fit the 50,432-byte limit with both save pages available, and
all remain within 18,416 bytes of static RAM. The largest image is Golf at
50,328 bytes. No rules or ball physics were changed in this pass.

Validation:

- All 18 existing native gameplay regression suites pass under UBSan.
- All 18 look scripts complete and both views were visually inspected.
- The sphere craft probe passes silhouette/clipping checks; `--features`
  verifies all 11 current shader presets against the full renderer's pixels.
- All 18 gameplay GIFs were regenerated, each below 1,000,000 bytes. Pool's
  capture now toggles the camera after placement; Pinball's labels match its
  corrected initial camera. Pool's perf script now actually enters play.
- Shared kit/sports copies and texture-feature references pass their checks.
- Independent review caught and corrected a pixel/Q4 unit mismatch in the
  new light-pool triangles; the follow-up polygon audit found no other mismatch.

Representative isolated calibrated averages: sports 12.5-16.5 ms; Pool cue
13.6 ms, top 9.9 ms and follow 27.1 ms; Pinball close 21-29 ms and top 11-13 ms;
Foos normal play 19-30 ms, a shot sample 32.8 ms and a brief goal sample 39 ms.
Bowling's isolated near-camera recheck is 19.4 ms average / 20.4 ms maximum,
with perspective averages 14.9-26.4 ms. Some heavier effects still exceed a
33 ms frame; these are host-calibrated estimates, not handheld measurements.
No hardware upload or hardware timing validation was performed.

A supplemental full-render UBSan probe of Foosball stops in the existing
CHGame `CHGfx_draw.cpp:185`: `gfx_line` shifts a negative Bresenham error
(`err << 1`, observed `err = -8`). Both the general polygon path and the
optimized path reproduce it on the title before play. With only the shift
sanitizer disabled, the complete look run passes; the normal simulator was
then rebuilt and checked again. No sibling CHGame source was changed. This
is separate from the passing gameplay regression suites above.

Review: `out/gameplay-depth-review.png`, `out/depth-sports/before-after-3x.png`,
`out/depth-table/final-2x.png`, `out/depth-lanes/after.png`, per-game
`out/depth-*` captures, and `out/art-qa/depth-metrics.json`.

## Pixel-line experiment (2026-10-10)

The shared `Stroke` renderer adds stable dotted lines, screen-depth density
and optional integer-run slopes. Mini Golf and Dodge use an exact 2:1 ground
basis for their fixed angled cameras. Geometry and actors share the new
projection. Mini Golf's aiming dots keep four-pixel dominant-axis spacing
through bank and terrain segments, without an animated phase. Aim direction,
collision queries and sloped terrain remain accurate rather than snapped.
Basketball, Soccer, Football and Baseball use sparse-to-dense field markings;
important boundaries, bases and play indicators remain strong. Perspective
cameras keep their original geometry. Marble already has a 24x12 pixel basis.

All 18 device builds pass the 50,432-byte image and 18,416-byte static RAM
limits. The twelve unaffected games retain the preceding pass's sizes.
Changed images:

| Game | Release image (bytes) | Static RAM (bytes) |
|---|---:|---:|
| BLBaseball | 47,380 | 15,072 |
| BLBasket | 47,372 | 15,072 |
| BLDodge | 50,428 | 15,752 |
| BLFootball | 47,372 | 15,072 |
| BLMiniGolf | 49,568 | 16,996 |
| BLSoccer | 47,368 | 15,072 |

Dodge has only four bytes of image headroom. Dots do not save framebuffer
space: the packed 128x128 buffer remains 8,192 bytes and the usual flush
transfers the whole screen. The line renderer uses no extra persistent buffer.

`tools/tests/strokes.py --sanitize` passes endpoint-reversal, clipped-phase,
regular stair-step, split-polyline spacing and large offscreen-span checks
against CHGame's native framebuffer and an isolated UBSan build. The latter
avoids the pre-existing CHGfx signed-shift issue described above. The actual
CHGfx native microbenchmark (40,000 calls per case) measured:

| 105-pixel span | Host ns/line |
|---|---:|
| CHGfx solid diagonal | 184.2 |
| Stroke solid diagonal | 267.9 |
| Stroke dotted diagonal | 152.9 |
| Stroke depth-density diagonal | 167.5 |
| CHGfx solid horizontal | 7.9 |
| Stroke dotted horizontal | 154.8 |

These numbers compare this host's implementations, not MCU speed. Skipping
pixel writes helps diagonals here; it cannot compete with CHGfx's packed
horizontal spans. Dots are a style choice, not a general performance fix.

The six gameplay regression suites pass. Their look and calibrated perf
scripts complete, both views were inspected, and all nine Mini Golf layouts
were captured in both views using `tools/scripts/lines.txt`. Updated gameplay
GIFs are all below 1,000,000 bytes. Shared kit/sports consistency checks and
whitespace checks of this pass's edited rendering sources pass.

Calibrated averages: team sports close views 13.6–17.4 ms, Mini Golf aiming
31.1 ms and rolling 22.4 ms. Some heavy samples still peak near 40 ms. These
remain simulator estimates; there was no handheld upload or timing test.

Review: `out/pixel-line-review.png`, `out/lines-qa/holes.png`,
`out/lines-qa/metrics.json`, `out/lines-qa/benchmark.txt` and each changed
game's `out/lines-look` and `out/lines-perf`.


## Isometric geometry, orbit and stadium pass (2026-10-10)

Mini Golf keeps its per-hole camera heading while panning and zooming.
Its filled faces and wall segments now share a world-anchored isometric
vertex lattice. This removes the rounding restart at wall-piece joints;
ball positions and aiming still use the smooth projection. The native
line probe compares whole and split lines and floor faces at three zooms
and all four diagonal headings. Those pixels match exactly.

Dodgeball now has one perspective follow camera. Its old overhead renderer,
landing predictions, aim rays and view controls were removed to fund an
automatic two-second orbit on catches, close dodges, super throws, decisive
hits and last-player threats. World logic advances at quarter speed, with
input edges latched. The camera returns automatically and a cooldown stops
repeated events from trapping play in slow motion. Impact sparks use world
positions, and players/balls scale with perspective depth. The legacy saved
view byte is reserved; existing saved records remain compatible.

`orbit-check.txt` verifies that 40 cinematic ticks advance the READY timer
by exactly ten and that the orbit ends. `orbit.txt` captures an automatic
trigger, both sides of the sweep, return and pause/resume. All 18 gameplay
regression suites and look scripts pass. All 18 gameplay GIFs were refreshed
and are animated, below 1,000,000 bytes each. The gallery generator is
`python tools/gameplay_gallery.py`; it creates a self-contained HTML review
with every GIF and an optional stills view.

Field paint is uniformly dotted throughout. The four sports' corner
minimaps are removed; SELECT still opens their full-field view. Crowd
spacing, heights and occupied seats vary deterministically, with occasional
score reactions. Football's diagonal end-zone stripes are replaced by dark
panels, team-colour trim and simple central emblems.

Air Hockey, Beer Pong, Foosball, Mini Golf, Pachinko, Pong and Skee Ball
fade their background grid into fixed stipple toward the edges and wall
junction. The fade leaves the centre solid and restores the backdrop under
removed pixels. It adds no persistent buffer. Its optimized pass skips the
centre and non-grid packed pixel pairs; 101 screenshots matched the first
implementation exactly. Games with very little flash headroom keep their
existing background grid.

Final release sizes (both save pages preserved):

| Game | Image bytes | Static RAM bytes |
|---|---:|---:|
| BLAirHockey | 43,268 | 15,116 |
| BLBaseball | 47,056 | 15,072 |
| BLBasket | 47,048 | 15,072 |
| BLBeerPong | 46,284 | 15,092 |
| BLBowl | 50,252 | 16,052 |
| BLDodge | 50,100 | 15,752 |
| BLFoos | 48,708 | 15,796 |
| BLFootball | 47,048 | 15,072 |
| BLGolf | 50,328 | 15,676 |
| BLLawn | 49,756 | 16,320 |
| BLMarble | 49,860 | 16,508 |
| BLMiniGolf | 50,040 | 16,996 |
| BLPachinko | 48,600 | 16,664 |
| BLPinball | 50,132 | 15,324 |
| BLPong | 45,032 | 15,272 |
| BLPool | 50,292 | 16,248 |
| BLSkee | 47,616 | 15,452 |
| BLSoccer | 47,048 | 15,072 |

All images fit 50,432 bytes, and static RAM fits 18,416 bytes. Dodgeball has
332 bytes of image headroom after adding its orbit; Mini Golf has 392.
The shared kit and sports copies pass consistency checks.

Representative calibrated averages: Dodgeball orbit 20.0–20.2 ms, Mini
Golf aiming 30.7 ms and rolling 26.7 ms. Foosball's heavier close views still
exceed a 33 ms frame (36–52 ms averages in these samples); occasional other
peaks also exceed budget. These are host-calibrated estimates, not handheld
measurements. No hardware upload or playtest was performed.

Artifacts: `out/gameplay-gallery.html`, `out/finish-qa/metrics.json`, each
game's `out/finish-look` and changed games' `out/finish-perf`, Mini Golf's
`out/finish-holes`, and Dodgeball's `out/orbit-art` / `out/orbit-check`.

## Golf real courses (2026-10-11)

Golf v0.3 replaces the four fictional venues with all 25 supplied real
courses: 450 holes, irregular mapped surfaces, multiple doglegs, shared
greens, coastal water and sampled elevation. No course was excluded.
Final image: **50,152 B**; static RAM: **18,200 B**; course/art pack:
**1,149,440 B**. Both save pages remain free. The exported game also retains
the dataset attribution in `GOLF.TXT`.

All 450 holes passed actual FAT/Card loading with requested-index checks;
40 SD error/recovery cases, native tests, all 75 save records and 125 full
UBSan AI rounds passed. Every course was visually captured, with close
checks of concave hazards, coasts, shared greens and near-plane clipping.
The updated gameplay GIF is 336,870 B. Detailed evidence, performance
estimates and model limits are in
[Golf real-course validation](../games/BLGolf/docs/real-courses-validation.md).

## Golf SD World Tour (2026-10-10, superseded by real courses)

Golf now requires `GOLF.DAT`. Its four venues contain 72 finished holes,
all six rivals and expressions, title/arrival bitmaps, panoramas and themed
trees. The original 18 holes retain identical geometry. The card supplies
content; physics, full AI, swing meter, maps, effects and scoring stay in
firmware. Version 1 saves migrate to venue 0; version 2 stores 24 best scores.

Final Golf image: **48,476 bytes**, static RAM: **18,204 bytes**, SD pack:
**91,136 bytes**. Both save pages and the separate 2 KB stack remain reserved.
The bounded cache holds one rival, panorama and scenery set; no card reads
are required by the flight physics or regular scene drawing.

Validation: original physics/AI tests and actual flash-save migration pass;
360 holes played at five AI skills under UBSan; 35 real-FAT simulator cases
pass (fragmentation, removal/retry, malformed and truncated content). The
production cart packaging/preparation path preserves the required root
asset. Full screen/round walkthrough and all four venues visually reviewed.
The refreshed gameplay GIF has 239 frames and 636,144 bytes.

Host-calibrated 3D render averages are roughly 23–33 ms, with larger
transition/host outliers. These are not real-card timing measurements;
handheld performance remains unverified. No hardware was flashed.

Evidence: `games/BLGolf/out/sd-test/results.json`, `out/sd-look`,
`out/sd-worlds`, `out/sd-perf`, `docs/gameplay.gif`, and the distributable
`games/BLGolf/build/BLGolf.chgame` (relative paths after the first are under
`games/BLGolf/`).


## Golf v0.4 — illustrated real layouts (2026-10-11)

All 450 holes now use composed landscapes: perspective mowing, sculpted
hazards, clear rough, grass tufts, authored groves and 25 distinct course art
banks. Real route points remain; mown approaches and softened relief take
deliberate artistic license. SD format v4 reuses the same RAM art caches.

Release image **50,112 B**, static RAM **18,192 B**, SD pack **1,181,696 B**;
both save pages remain. Native checks, six content tests, 125 UBSan rounds
and all 40 FAT/Card cases pass. Reviewed all 450 tee/map pairs and final
gameplay motion. GIF: **679,435 B**, 28.9 seconds. See
`games/BLGolf/docs/real-courses-validation.md` for final evidence and limits.

## Golf v0.5 — scenery detail and vertical swing meter (2026-10-11)

All 25 scenery banks gain sculpted foliage, detailed miniature landmarks and
separate drifting sky/land layers. Masked water wavelets, dithered sand lips
and subtle canopy sway add motion. A tall segmented swing gauge shows power
percentage, reach/lock marks, an accuracy target, gloss and impact feedback.
Timing and physics are unchanged. A shared polygon rasterizer and packed-pixel
work recover space: release image **49,812 B**, static RAM **18,200 B**, with
both save pages and the reserved 2 KB stack intact. SD pack remains **1,181,696 B**.

Native physics/geometry/save checks, six content tests and all 40 FAT/Card
cases pass. All 450 tee/map pairs were recaptured and visually reviewed;
real-button meter cases and camera wrap were checked. Gameplay GIF: **690,284 B**,
280 frames, 28.7 seconds. Package: **491,373 B**. Simulator render estimates
remain provisional; physical-device timing has not been measured.

## Golf v0.6 — camera-aware water and embossed meter (2026-10-11)

Water now uses a local inverse-projected plane for perspective wavelets,
wind-driven density/length/speed, and an animated shoreline highlight band.
The swing gauge has a raised chrome surround and recessed well; PERFECT
non-putt contact shakes, with stronger feedback on big perfect hits.

Release image **50,404 B** (28 B free), static RAM **18,200 B** (216 B free),
both save pages and a separate 2 KB stack retained. SD content is unchanged
at **1,181,696 B**. Native physics/geometry/save checks, six content tests
and all 40 FAT/Card cases pass. All 900 tee/map views were recaptured;
selected compositions and complete water/meter motion were reviewed.
Additional render UBSan checks pass with shift-base excluded: unrestricted
checking finds a pre-existing negative left shift in the shared platform's
`gfx_line`. See Golf's validation document for the exact limitation.

Gameplay GIF: **683,283 B**, 280 frames, 28.7 seconds. Water comparison:
**231,628 B**. Exported package: **491,862 B**. Hardware timing remains
unmeasured; no handheld was flashed.

## Golf v0.7 — detailed SD title (2026-10-11)

The new title retains the sunset, coastal green, foreground golf ball and
GOLF lettering. Built-in ImageGen supplied the painting; explicit reduction
and pixel corrections produce the 128x128 indexed asset. Twenty-three gold
highlights use the existing palette cycle for shimmer. No animation frames,
extra card reads or new runtime code are required.

Image/RAM remain **50,404 B / 18,200 B**; the title remains **8,192 B** inside
the unchanged-size **1,181,696 B** pack. All non-title sectors match v0.6.
Six content tests, 40 FAT/Card cases, package payload checks and title/menu/
course-palette/card-recovery captures pass. Gameplay GIF: **688,017 B**;
title GIF: **30,707 B**; package: **492,974 B**. Hardware was not flashed.
