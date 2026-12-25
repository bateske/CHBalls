# BLMiniGolf notes

IDs: config prefix `BLMG`, save magic "BLMG", debug id "BLMG". Rival field
`rivals::GOLF`, surface `neon::GRASS`.

## Design decisions

- Holes are 256 mm tile grids (max 14x11) authored as text in
  `tools/holes.py`; walls are generated where tile edge codes differ
  (floor/void, plateau/flat, ramp sides), merged into runs. 391 B for 9 holes.
- Ball R 56 mm, cup R 100. Capture speed 1000..2200 (edge..centre); a ball
  past the centre that is still too quick lips out (turned, slowed); above
  ~3500 it hops (kit z/gravity).
- Ramps add a constant pull (SLOPE_A 64 vs friction 20); a ball pinned on
  a slope is force-stopped after 45 slow ticks; `rolling()` counts a ball
  stopped on a ramp as still rolling.
- Windmill blades are kit segments rebuilt every tick from the hole clock;
  the swat is game-local (moving-wall impulse), since the kit treats
  segments as fixed. Bumpers are heavy kit balls placed kinematically.
- Obstacles run on `Game::clock`, which also ticks while aiming. On a hole
  where something moves (`Hole::moving`: a windmill or a sliding bumper)
  the AI picks a fire time 170 ticks ahead and simulates its probes at that
  clock; on a still hole it putts as soon as it has lined up (48 ticks plus
  the meter), which took the rival's turn from ~3.5 s to ~1.8 s.
- AI: aim at the cup if a clear line exists (walls, water, posts), else at
  the visible tile nearest the cup on a BFS path field (a tunnel mouth when
  the start area is cut off); power from distance plus a slope/sand
  "effort" read in proportion to skill; then up to 12 full probe putts
  (40 sim ticks per frame) and a triangular wobble by skill: angle up to
  `clamp(miss * 24 - 200, 60, 4000)` units, power `20 + miss * 3` per mille
  (miss = 255 - skill). Measured (`test_golf.exe stats`, 24 rounds, par 25):
  skill 80 32.2, 110 30.1, 150 27.8, 205 23.5, 245 20.3, so CHIP's EASY /
  CLUB / PRO is +3 / -1.5 / -5. `chgame test` checks the ladder (2+ strokes
  a step) and that full power at the cup loses. See DESIGN.md.
- Play: hold A while a ball rolls to run it at three times the speed (never
  during the slow-motion creep to the cup); slow motion only starts when the
  ball can still reach the cup (stopping distance v^2 / 2a). The aim guide
  runs as far as the cup (at least 700 mm), banks included; while charging
  it shows how far the putt rolls on the flat. UP/DOWN fine aim is 16 units.
- Particles are the kit's pops (Fx.h sets SIZZLE_NO_PARTICLES): rainbow for
  the cup at par or better, the hole in one's fireworks and the round won;
  single colours for the rest (DESIGN.md section 7).
- EASY (a fresh save's level) helps the human's ball only: `golf::assist`
  widens and strengthens the cup's pull, and the meter swings at 3 a tick.
  Until the first real putt after power-on, a tap of A is not a stroke.
- The rival's ball and name never use the human's aqua (CHIP's neon is
  aqua: his accent, gold, is used instead).
- Hole 2's cup is at (3.9, 5.6): at (4.5, 5.5) the corner walls fed any
  putt of power 205+ aimed at the cup into it (B + full power aced it).
- Iso view uses `view::Cam::pixelIso`, with an exact 2:1 ground basis;
  yaw is the diagonal of the tee->cup quadrant. Flat axis edges have regular
  pixel runs. Filled faces and wall pieces now use the same world-anchored
  vertex lattice; the angle is fixed per hole while the camera pans/zooms.
  Balls and aim geometry retain smooth projection. The aim guide uses stable four-pixel dominant-axis spacing,
  carried through terrain and bank joints without quantizing the real aim.
  Low tiles are drawn as merged row runs first, raised ones far to near;
  walls (split into 384 mm pieces), balls, bumpers, blades and the flag are
  depth-sorted.

- The title is the windmill hole playing itself: one fixed putt
  (`titleUpdate`: angle 10634, power 150, 38 ticks in) banks round the sails
  and drops; at 361 ticks, when the sails stand as they did at the start (six
  quarter turns), the hole is set up again and the camera sweeps back to the
  tee. If the physics, the hole or the sails' speed change, look for a new
  putt (`title.txt` snaps the loop).
- Drawing (`Green.cpp`): both cameras are orthographic, so the course has its
  own `at` / `corners` / `fill` instead of `view::poly` (no camera-space
  clipping, off-screen pieces skipped, ground and dither in one pass) and
  `gridLine` draws the hall's grid already faded (no `stage::fadeGrid` pass
  over the screen). Same pixels; the iso view while aiming went from an
  estimated 31 ms average (42 max) to 17 (23), and the image lost 900 B.

## Flash

Release image 49,532 B (rev1) after the release pass (the course renderer above
paid for the title). 49,532 B after the sizzle pass (900 B spare: 64-bit
divisions removed from Golf.cpp, which dropped libgcc's `__divdi3`; keep
Golf.cpp free of `int64_t` division). 50,348 B after the design pass
(50,120 B before it). Cut to fit: floating
texts (Sizzle floats off), B_WHITE banner style, title flag, menu bark,
card standing line, per-player result lines, speed trails, power meter
ticks. 18 holes do not fit.

## Debug

`H` replies `STATE scr phase turn rolling hole strokes0 strokes1 total0
total1 slowframes` (the last: frames spent in slow motion since boot).
`tools/tests/build/test_golf.exe stats` prints the balance study (AI rounds
by skill, simple policies, hole-in-one maps from each tee).

## Open items

- Only 9 holes (the round code and the save support 18 if space appears; the
  menu's COURSE row, which had one choice, is gone).
- No decorative windmill tower; tunnel mouths are flat rings.
- AI planning cost on the device is estimated, not measured (40 probe
  ticks per logic tick during AI_THINK).

## Kit proposals

- `phys`: moving segments (a per-segment velocity used in the collision
  response) would replace `golf::blades()`; kinematic balls (infinite
  mass, position driven) would replace the bumper re-placing in `place()`.
- `phys`: a per-ball external acceleration hook (slopes, pads) and a
  "closest point on segment" helper (`golf::nearest`).
- `view`: ellipse drawing for ortho tilted views (`view::disc` assumes a
  circle when ortho); the camera helper is now `Cam::pixelIso`.
- `phys::cast` that returns the segment index (the aim line's bank).
- `savegame::store()` must `gfx_wait()` first: `save::store` borrows the
  flush's chunk scratch (the simulator reports a BUG otherwise). BLPool's
  Save.cpp has the same latent issue.
