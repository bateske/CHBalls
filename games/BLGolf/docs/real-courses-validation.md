# Golf v0.7 — detailed SD title and palette shimmer — 2026-10-11

Golf v0.7 retains all 25 supplied courses and all 450 holes. The original
GeoPackage and archives are unchanged. This pass deliberately interprets the
layouts as readable cartoon landscapes rather than literal GIS surfaces.

## What changed

v0.7 replaces only the SD title bitmap: a generated sunset/coast painting,
explicit 128x128 reduction to the existing palette, final-pixel corrections
and 23 deliberately assigned FX_B highlights. Existing palette animation
gives the sun/water/ball gentle glints without extra firmware or RAM. The
image remains 8,192 bytes; the prompt and source painting are retained.

v0.6 replaces screen-space water wavelets with scanline inverse projection
onto a local horizontal plane. Waves rotate, shrink and thin with the
camera; wind controls their length, density and speed. Calm water gets sparse
sparkles. An animated, camera-scaled neighborhood of the water mask traces
a highlight band toward the shoreline. No extra persistent RAM is needed.
The gauge gains a raised chrome surround, recessed well and shaded flank.
Non-putt PERFECT shots now always shake; big perfect hits shake harder.
The flag-line path and cup drawing were simplified to make flash room.

The v0.5 presentation pass adds a large vertical swing gauge: segmented
charge, moving glass sheen, a 0–110% readout, gold reach/locked-power marks,
white accuracy target, red overswing cap and contact feedback. The existing
three-press timing, difficulty windows, putt scaling and shot physics remain.
Extreme AI powers are clamped only for drawing so they cannot cover the HUD.

All 25 scenery banks gain sculpted boughs, visible branches, shaped clouds,
faceted land and detailed miniature architecture. Sky rows 0–5 and land rows
6–15 scroll independently; a wrapped heading accumulator prevents a jump
when the camera crosses north. Foreground tree canopies sway while their
roots stay fixed. Sand lips have a narrow dither seam. The v0.5 water trains
are superseded by v0.6's perspective pass. No additional art cache is needed.

The runtime shares one clipped parity filler for terrain, surfaces and flag,
removing the generic polygon/convex-fill code. Ground already covered by the
rough clear is skipped. Mowing writes masked packed nibbles; enlarged trees
decode source rows once and paint their scaled bands. These changes recover
enough flash for the effects and meter: the v0.5 image was 300 bytes smaller
than v0.4. Continuous cloud-heading state added eight bytes of aligned RAM.

The v0.4 landscape treatment below remains unchanged in v0.6:

- Real route points, doglegs and selected scorecards remain. Fairways gain
  mown approach ribbons; small neighboring fragments and unrelated greens
  are removed. Bunkers are rounded, greens have collars, and tee pads are
  standardized. Water and sand still interrupt the playable route.
- Woodland polygons no longer paint near-black voids. Trees form composed
  groves with varied sizes and silhouettes. Rough uses a clear base color
  and world-anchored grass clumps; terrain slope cells no longer turn black.
- Mowing bands are baked polygons, so their direction and spacing follow
  the landscape in both views. Decorative materials 17/18 never affect lies.
- Each course has its own nine-color palette, panorama and pair of tree
  sprites, including different sand and water colors. All 25 art banks stay
  on SD; the existing selected-course caches are reused.
- Elevation relief is compressed to 28–42% for readability. Physics and
  rendered vertices still sample the same 9×9 ground field. Moving green
  slope dots were removed to make flash room for the new material renderer;
  green slopes, shot prediction and putting physics remain.

## Footprint

| Resource | Used | Limit |
|---|---:|---:|
| Release image | 50,404 B | 50,432 B |
| Static RAM | 18,200 B | 18,416 B |
| Reserved stack | 2,048 B | 2,048 B |
| Required SD pack | 1,181,696 B | SD capacity |
| Exported `.chgame` | 492,974 B | — |
| Gameplay GIF | 688,017 B | 1,000,000 B |
| Water comparison GIF | 231,628 B | 1,000,000 B |
| Title GIF | 30,707 B | 1,000,000 B |

There are 28 bytes of release flash and 216 bytes of static RAM headroom.
Both flash save pages remain available. SD format v4 must be installed with
the v0.7 executable; only title sectors changed from v0.6. Save format
stays v3, preserving the 25 course indices.
The active record remains 1,890 bytes / four sectors, with 512 vertices,
64 rings, 32 trees and an 81-sample terrain field. Ball physics and shot
planning do not read the SD card.

## Validation

- v0.7: all six content tests and 40 FAT/Card cases pass. Exported v0.7 SD
  files match the local pack byte for byte. Comparing against v0.6 confirms
  only title sectors 5..20 changed; gameplay content is identical. Authoring
  reproduces both PNGs and the packed asset exactly. Title load/return after
  menu, a different course palette and missing-card recovery were captured
  with `tools/scripts/title-review.txt`; all restore the artwork and shimmer.
  Gameplay GIF now has 284 frames / 28.7 seconds. Firmware remains 50,404 B
  and static RAM remains 18,200 B. No physics or rendering logic changed.

- Native geometry, flight, putting, hazard, swing and save checks pass.
  New checks verify that mowing polygons, their interiors and grass point
  clouds do not replace underlying water, fairway or green lies.
- Six course/content tests pass: every record, checksums and bounds, source
  route transforms, all course art recipes, palettes, maps and pack offsets.
- Retained v0.4 geometry evidence: UBSan ran 125 full rounds / 2,250 holes,
  five skill levels on every course. Geometry and physics are unchanged.
  Every strongest-AI round completes without a pickup. Lower-skill golfers
  can still reach the game's pickup limit on difficult holes.
- Real FAT/Card checks: 40/40 pass, including all 450 hole loads, malformed
  geometry, checksum corruption, fragmented FAT16/FAT32 and card removal.
- Tee and whole-hole views captured for all 450 holes (900 screenshots),
  reviewed through 25 course sheets. A second pass refined oversized tee
  strips, crowded grove arrangements and sand-heavy Tara Iti/Friars Head
  compositions. The v0.5 pass recaptured and reviewed all 900 views with the
  new rasterizer/scenery. Motion samples from the final 280-frame, 28.7-second
  GIF were inspected, including a complete three-tap human swing.
- Two trees on quantized bunker edges were caught by native tests; the
  compiler now checks a 5 dm clearance before accepting a trunk position.
- Real-button meter captures cover charging, locked power, PERFECT contact,
  automatic overswing/late limits, cancellation, overhead view and putting.
- v0.6 native geometry/physics/swing/save and six content checks pass, as do
  all 40 FAT/Card cases against the final exported package. The 900 tee/map
  views were recaptured, with all first tees and selected coasts reviewed.
  Complete calm/windy shoreline cycles, ascent/descent and the final
  280-frame gameplay recording were inspected. Updated meter captures cover
  the real-button cases above with the embossed surround.
- Additional render UBSan checks completed the 900-view sweep and water
  motion script with `-fsanitize=undefined -fno-sanitize=shift-base
  -fno-sanitize-recover=all`. Unrestricted UBSan stops during flight on the
  pre-existing shared platform `CHGfx_draw.cpp` / `gfx_line` expression
  `err << 1` when `err` is negative. That external library was not modified;
  shift-base checking is the explicit exclusion, not a full UBSan pass.
- Source-row scaling was exhaustively compared to the old sampler at all
  heights 1–240. Packed mowing matched all 16,770 clipped span combinations
  and preserved the neighboring nibble. The camera wrap was captured in
  both directions after fixing a half-panorama cloud jump.

Evidence: repository `out/golf-art-native-validation.txt`,
`out/golf-art-rounds-validation.txt`, `out/golf-art-sd-validation.txt`, and
game `out/sd-test/results.json`, `out/landscapes`, `out/art-prof`.
The v0.5 visual evidence also includes `out/scenery-detail`, `out/meter-review`,
`out/sky-wrap`, `out/demoscene-courses` and `out/demoscene-prof`.
v0.6 evidence is in `out/water`, `out/water-landscapes`, `out/meter-depth`
and `out/water-prof`. `tools/scripts/water.txt` reproduces the wind and
camera comparison; `docs/water.gif` presents calm, windy and flight panels.
Reproduce interaction checks with `tools/scripts/meter-review.txt` and
`tools/scripts/sky-wrap.txt`.
`tools/review_landscapes.py` creates the reproducible 450-hole script and
review sheets. `docs/illustrated-courses.png` is a compact style sampler.

## Performance and limits

Calibrated v0.5 simulator sample averages: Pine Valley 3D 44.7 ms, Pine Valley
overhead 28.0 ms, St Andrews overhead 18.4 ms. Host scheduling produces large
outliers; these samples are not a controlled hardware comparison. Actual
handheld timing and play feel remain unverified. This is not a 60 fps claim.

The v0.6 calibrated simulator samples average 51.9 ms at the windy Pebble
coast and 42.4 ms in flight (96.0/77.5 ms maxima). These host estimates are
not hardware benchmarks. Water uses the terrain height under the camera
target as a plane, so it does not exactly conform to uneven water polygons.
Very distant water drops its subpixel detail rather than drawing dense noise.

The artwork is an arcade interpretation. Mown approaches change playable
lies; vegetation and landmarks are composed, not surveyed. Tiny hazards can
be removed by simplification. Green slopes are bounded approximations,
tees/cups representative, and the loaded boundary is a recovery edge rather
than official out-of-bounds. Course-wide arrival maps remain source-derived
orientation charts; gameplay uses the illustrated geometry.
