# BLMarble (MARBLE RUSH): notes

IDs: config prefix `BLMB`, save magic "BLMB" (save version 4), debug id
"BLMB".

## What this is

A clean-room reconstruction of an entertainment system
classic, built from the reconstruction guide in `out/game guides/` (a
written description of the original's rules, numbers and order of events,
plus its terrain grids and object tables as data). Nothing of the
original's pictures, music, names or code is used: the six courses follow
its layouts at reduced resolution in the game's own vocabulary
(`tools/levels.py`), the hazards behave as the guide describes them, and
everything is drawn and named anew. "The guide" below is that document;
§ numbers are its sections.

Decided with the user (2026-10-11): as faithful as the guide allows to
the rules, hazards and layouts; solo against the clock (no rival marble,
no versus card: the original's one-player game, and the flash it saved
paid for the six courses); isometric only.

## The courses (tools/levels.py -> Levels.cpp)

| # | name | the original's | hazards and features |
|---|---|---|---|
| 1 | WARM UP | first race | undulating field, banked zigzag troughs |
| 2 | INK ALLEY | second | INKY, three coils, raised panels, two pipes, the slick net bowl |
| 3 | GOO GARDEN | third | two coils, six goo pools, a pipe, the wave |
| 4 | SKY WIRES | fourth | slick start chutes, six vacuums, the catapult, 36 pistons, four hammers |
| 5 | TOPSY TURVY | fifth | climbs upward, slopes pull uphill, birds, little hazards, the chute |
| 6 | LAST ROLL | sixth | sticky / grooved / drifting floors, two goo pools, INKY, a launch gap, the retracting floor |

- The script reads the guide's per-cell terrain (surface primitive, base
  height, traction, phase group, specials) for the band the screen shows
  (|x - y| < 128: 32 cells across), turns each cell into a plane (height
  at its corner in 2-unit steps, a rise per cell of 0, ±2, ±4, ±8 or -16
  along x and y) and a material, merges coplanar neighbours one step
  apart, and covers the cells with as few rectangles as it can find
  (greedy, both orders; off screen a rectangle may run over anything, so
  the band's diagonal edge does not cut flat floors into staircases).
  939 slabs for six courses, 5 bytes each, sorted for painting (a
  topological order: a slab before every slab it can hide behind).
- Heights are contact heights (where a marble resting there is); the
  guide's objects use the same, so spawn heights match the floor.
- The route (rival-free now, but it drives respawns and the autopilot):
  Dijkstra over the cells through the original's catch-up checkpoint chain
  (anchors the goal cannot be reached from are dropped), preferring the
  middle of the way (clearance), refusing steps up of more than 4, full
  climbs, and (expensively) drops of more than 10; pipes, the catapult's
  measured arc and launch edges are jumps. Then simplified to waypoints
  where a straight roll, with ±3 units of wobble, never crosses a wall, a
  drop or a steep bank sideways. Each waypoint has a speed class (room
  around it) or marks a jump.
- Hand hints where a path-finder cannot see what a rolling marble needs:
  TOPSY TURVY's last steep descent needs a straight run-up (`VIA`, `FAST`);
  the launch edges (`LAUNCHES`) are placed by hand because the guide does
  not give the original's A-sensitive windows' coordinates: SKY WIRES' two
  start chutes (otherwise their 24-unit drop would break every marble) and
  LAST ROLL's first gap (from the end of the raised ridge to the pipe's
  platform).
- Railings: WARM UP's two pits near the start have a one-cell strip 24 up
  along their backs in the guide's collision, where the original draws a
  railing sprite in front of the marble. They are drawn solid, like any
  other wall.

## The marble (Course.cpp, guide §5)

Native units, Q8: a cell is 8 x 8; x down-right on screen, y down-left,
height up. Each axis: a 16-bit magnitude and a sign kept at zero.

- The pad adds 9 per named axis in the order +y, +x, -y, -x (bits OR-ed,
  never normalised); a reversal discards the remainder and flips the sign;
  growth stops at 256 (383 without grip); a magnitude past 511 set by a
  pipe or a throw is left alone. SCREEN mapping (the original's default):
  RIGHT +x -y, LEFT +y -x, DOWN +x +y, UP -x -y; GRID: one axis each.
- Order each tick: the pad (grounded, with grip, daze below 80), the
  depth probe (4 down) or gravity (rising -25, the apex snaps to falling
  240, falling +10 up to 768), save x/y, move, turbo (a second x/y move
  on even ticks, with grip, grounded or during a launch), the screen edge
  (|x - y| > 120: undone, speeds swapped and halved, turned back in), the
  floor, then the surface.
- Grounded, a floor from 4 above to 3 below is taken; higher is a wall (the
  move undone; the axis whose cell boundary was crossed reverses, a corner
  the faster axis; magnitudes kept); lower, it flies (up 3, falling 128).
  Airborne it lands on crossing a floor within 3; deeper is a wall.
- Landing: 24 ticks or more in the air breaks it, less dazes it 70 + air
  (the pad is dead while 80 or more). A launch (piston, catapult, launch
  edge) spares the landing (daze 95).
- Surfaces: flat drag 2 per axis after the move (sticky 4, grooved 4 on
  y, drift nudges a stopped axis to 8, slick none and no steering or
  turbo); slopes push downhill by 2 x their rise per cell, a quarter of it
  once the marble already rolls their way (full braking uphill), and rub
  the other axis 1; TOPSY TURVY reverses the push; SKY WIRES' slick chutes
  push four times harder downhill. The new floor's grip counts after the
  pad and turbo have used the old one.
- Consequence of the arithmetic (worth knowing when designing): a marble
  at rest on any slope cannot start up it (the pad's +9 flips the zero
  sign, the slope's push flips it back): climbs need momentum.
- States: play, shatter (40) -> sweep (60) -> reform (48 + rnd 31 + 8 at
  the last route point passed that is safe: not on the wave's strip, not
  on a retracting segment), fall (40), eaten (40, pulled into the pool),
  sucked (96), pecked (35-67), pipe (the record's hold), thrown, done.

## The hazards (guide §7)

Contact is the guide's box (|dx| < 8, |dy| < 4 or 8 for a vacuum's
mouth, |dz| < 12), checked for the player on ticks 1 mod 4. The knock is
its 64-entry direction table split into x/y weights.

| | behaviour |
|---|---|
| INKY | the guide's black marble: steers every 8 ticks at the player when within 48 of its anchor and at its height, else home; never rolls off an edge unless knocked in the last 16 ticks; hits twice as hard; knocked off: gone, +1,000 |
| coil | patrols its script a unit every 4 ticks; touching it zeroes the marble's speed and dazes it 120; charges 24, hops 64 ticks at where the marble was, lands 23, walks home twice as fast; near a marble it may attack on its own (RNG & $30 == 0) |
| goo | slides its script 8 units every 12 ticks; touching it dissolves the marble (pulled to the pool, 40 ticks); waits until the marble is gone |
| vacuum | wakes for a grounded marble within 28 (every 4 ticks), opens 1-19, sucks 20-27 while one stays near, closes 28-47 after 16 empty ticks; pulls within 16 along y toward it and along x by the original's slip (it compares the x of the player slot named by the old y sign: itself, so +x, or the idle second player's start); its mouth's middle swallows (96 ticks) |
| hammer | starts when the frame clock's low 7 bits meet its slot in a pattern shifting every 256 ticks, while on screen; 55 ticks; strikes its foot, and 8 back during 20-35: a knock and daze 30 |
| bird | appears 24, flies -x at 256 or 496 (may switch every 32nd tick), turns at its end 32, vanishes 24, comes again; touching it is the end |
| minis | six in a walled yard (the guide's 16 x 16 mask), running from a marble within 24; every other one never moves; catching one: +3 s |
| pistons | 36 cells in 3 groups, run by their programs while the marble is in the group's rectangle (only the first active group in [0,1,2] or [2,1,2]); a phase rises 0..24 and back over 32 ticks; a rising piston (phase 1) throws the marble up at 832 |
| catapult | its cells, idle, take a grounded marble: three poses, then thrown at (-384, 0, +896); busy, they stand 8 up (a wall) |
| wave | crest(s) on the strip x 552-727, y 600-631: lifts the marble's drawing, shoves 4 x the lift along x (back face back, front face forward) every 16 ticks, a little -y; its ridge carries 1 unit a step |
| retracting floor | 23 phases, holding at 5, 11, 16, 22 to the 32-tick boundary; a segment in its interval is down: its lower plane (height -84) catches what falls, from above or from under a segment that came back up |
| pipes | the record's exit, speed, hold; on the last two courses the player's slot picks the record |
| panels | +8 while the frame clock's 256-tick bit is set |
| time star | courses 2-5, once a course, three a game: each tick RNG == $52 and clock & 31 == 13: the marble and the clock freeze 127 ticks, then +10 s |

## The race (Screens.cpp, guide §3)

- The clock: 60 (set), 65 (set), +35, +30, +20, +20, capped at 99; EASY
  adds 10 a course (there was a PRO level: it was CLUB under another name,
  and a saved PRO loads as CLUB). A "second" is 70 updates, and a second only passes on
  a tick where clock & 7 == 0 (the guide's gate). The intro, the goal and
  the time star do not count.
- Score: 100 a second left at every goal (counted up); the end of the
  sixth: 20,000 + 1,000 a second left - 1,000 a marble lost (lost marbles
  count to 20); INKY knocked off 1,000. The hi-score is saved; so is each
  course's best time.
- PRACTICE plays one course on its own allocation.
- The intro pans from the goal up the course to the start, then 3-2-1-GO;
  A skips the pan.

## Drawing (Iso.cpp)

- Two views, SELECT (saved; the user asked for the closer one,
  2026-10-12). In 1/16 px, screen x = (x - y) K + 1024 - viewX, y = (x +
  y) K / 2 - h K - viewY: K 8 is half the original's scale (the original's
  framing: the whole band on screen, the camera only scrolls), K 16 the
  original's own scale (a cell 16 x 8 px, the marble about 14 px; the
  camera follows across too, clamped to the band's edges, which at K 8
  clamps it to 0; a first try at K 12 was not close enough). The marble
  sits a little above the middle (lower on a course that climbs). Hazard
  sprites are drawn 1x far and 2x close (`Z`). The hammers wake on the
  engine's own camera (`g.cam`), the same in both views.
- Still between moves: the camera follows smoothly, but the view it is
  drawn from moves a whole pixel at a time (with 12/16 px of slack, so it
  never twitches). Every slab corner lands on a whole pixel (cells of 8,
  even heights), so the course moves rigidly and its fills and lines,
  computed from the same points, never part (consecutive frames match
  after a whole-pixel shift but for the marble and its particles). No
  dithering anywhere it would crawl: tops are three solid tones, shadows
  solid ellipses.
- Slabs painted in their order: two near walls (to the lowest neighbour,
  a retracting segment's lowered plane, or 24 deep over the void; plus a
  raised panel's or the catapult's lift; a retracting segment's own walls
  reach the lowered plane and vanish while it is down), the top (three
  tones by slope, materials in their own colours, a cell-by-cell chequer
  on the goal), then the play grid: every cell's border, a step darker
  than its top (the original is built of these tiles), corner pixel to
  corner pixel, so the lines of every slab meet on one lattice. Such a line
  runs through the centres of its corner pixels, half a pixel down and
  right of the corners themselves; the fills are moved by that half pixel
  (`FILL_SHIFT`), onto the lines. Cut at the corners, a fill left slivers of
  a top outside its border on some edges (most on ramps: 504 of 882 tile
  shapes in an emulation of the fill and line routines) and its border
  hanging off it on others; shifted, none (`chgame run -D FILL_SHIFT=0`
  draws the old way, for comparison: only edge pixels differ). Two other
  tries were worse: borders as filled bands (heavy, doubled lines) and
  borders traced on each tile's own pixels (the lattice broke apart,
  worst in the original's framing).
  Walls reach a neighbour's lowest point along the edge, measured at the
  edge (a ramp's centre is not its edge). The neon rim over
  the void only round the start and the goal (slabs within 4 cells of the
  route's ends): elsewhere it was a distraction. Pistons and the hammers'
  heads are boxes (`box`). The order holds whatever the heights (for
  footprints that do not overlap, the slab further along x or y is nearer
  on every view ray); a ray-cast of the solid cells agrees with it.
- The disco floor (`ART_GLOW` 0: off): the tiles the player's marble has
  just rolled over light up as a flame - red on the one it just left, then
  orange, gold, then the floor's light tone - seven at most, each gone 48
  frames after the marble left it (the tile under it stays as it is); only
  near full speed (an axis past 244 of 256, `GLOW_SPEED`), so it marks a
  flat-out run. (Room made on screens off
  the course: the title's hi-score panel - the menu shows it - and the
  menu's stripes and arrows.)
  The last 8 tiles (cell, slab, frame) in RAM, `lit` of them glowing; each
  slab paints its own lit cells after its top and before its grid, so
  whatever stands in front still hides them. A new course clears them.
- Behind it all a star field: a dim far layer and a brighter near one
  drifting faster (parallax, across too in the closer view), a few near
  stars twinkling, the brightest small crosses (`ART_STARS` 0: the old
  single layer).
- Sprites far to near; after each marble, the slabs in front of it that
  hide it are redrawn inside its box (a marble behind a step, one falling
  past an edge). A slab hides it only if, at its point nearest the marble,
  it stands more than 5 units over the line of sight, which climbs a unit
  for each unit nearer on both axes. Testing its highest point instead let
  a ramp cut a piece off a marble rolling onto it or past it, plain to see
  on the title (the closer view). Once one slab hides it, every nearer one
  taller than its foot is redrawn too, or the first shows through them.
  The particles are drawn just after the
  player's marble and that box grows to cover them, so a ledge in front
  hides them; they move with the view (`pop::scroll`, `pop::scrollX`).
- Hazards: hoppers are a glossy ball on a spring; hammers a hot block and
  its shadow; vacuums are drawn where they swallow, the middle
  of their three probes (16 units off the anchor, which hangs over the
  void beside the way: drawn at the anchor, they swallowed from two cells
  away), a little smaller than the capture square. Near a pipe's mouth
  (64 units) a gold arrow bobs over it, drawn last, since walls in front
  can hide the mouth.
- The cull takes the top's four corners (on a steep rise toward the
  viewer the near corner is the highest) and the walls' real depths; a
  guess from two corners and a 24-unit cap made slabs at the screen's top
  pop in and out. Every frame of a run matches drawing without the cull.
- Frame time estimates (`perf.txt`): 17-30 ms average in the original's
  framing, 14-25 ms closer, spikes higher (host noise moves them). The
  title is in the closer view's range, plus the lettering.
- The grid has its own routine, `line()`: gfx_line's pixels exactly, but
  clipped once, to the screen or to the box of the marble a slab is redrawn
  in front of. It runs from RAM, as does the kit's `view::fill`, which
  draws the tops and walls: together they halved the heaviest views in the
  RV32 emulator (48 ms to 25), with the same pixels.
- The title: the cover's lettering (`Logo.h`, made by `tools/logos.py`:
  MARBLE over RUSH, also the menu's header) over a real marble rolling the
  whole first course, in the closer view and without a sound. It is the
  engine (`course::tick`) with a pad that only pushes toward the route's
  next point (`titlePad`); at the goal it starts again. `toTitle()` and
  `startCourse()` each load the course and set the view, so nothing of it
  reaches a race.

## Debug commands

`H` state (`STATE scr course clock marble-state route-point course-ticks
score lost x y h`), `J T|M|R<n>|Q<n>|P<n>` (title, menu, a race from course n's
intro, straight into course n, practice course n), `C1`/`C0` the autopilot,
`W` near the goal, `G x y` put the marble at a point, `T <s>` set the clock,
`X` drop the marble from high up, `R C|A <hex>|G|S` (simulator only) load
and play a run of engine pads, one a tick (bit 32 switches the view). The driver adds `until SCR [MAX]` and
`state`. Scripts: `look.txt`, `hazards.txt`, `gameplay.txt` (the GIF),
`perf.txt` (both views), `prof.txt`, `zoom.txt` (both views on several courses).

The autopilot (debug builds and host tests only; not in the release
image) follows the route by pure pursuit, slows for sharp turns, waits for
hazards and for retracting segments (it runs the floor's controller ahead),
holds A at launch edges, and is moved on by the original's catch-up rule
(6 s without progress, or lost three times on one point).

## Numbers (2026-10-12)

- Release image 50,340 / 50,396 B (rev0 / rev1) of 50,432; static RAM 16,644 B of 18,416.
- `event()` in Course.cpp must stay out of line: inlined at its many
  callers it costs 600 B.
- Host tests: the guide's verified first two updates of RIGHT from rest
  (x +9 then +16; speeds 7, then 14 and 7; y's sign turns at zero), turbo
  about 1.5x at the same speed, drops (8 units dazes, 30 breaks, comes
  back), slopes, and the autopilot finishing all six courses.
- Course flat-out times along the route (no turbo): 11, 23, 19, 26, 26,
  21 seconds; the allocations carried over leave a skilled run little to
  spare, as in the original. The autopilot takes about twice that.

## The TAS test (2026-10-12)

How close is this to the original? The published tool-assisted run (Aglar &
LeKukie, 2:42.07, tasvideos.org/4349M: an FCEUX input movie, not in this
repository; put it in `out/tas/fm2/`) was replayed through the engine.
`python tools/tas/runs.py` does it all: converts the movie, builds
`tools/tas/tasfix.cpp` and `tasplay.cpp` (host, zig as the tests),
repairs each course's slice and writes `out/tas/runs.txt`, the driver
script for the six run-through GIFs (`chgame run out/tas/runs.txt
out/runs`; the camera switches views, about half the time each).

- Each race's first frame in the movie was found by search: 426, 1488,
  2839, 4960, 6332, 8100. The original scrolls the course for about 340
  frames before input counts (WARM UP: input from frame 86, the marble
  moves from 426). GOO GARDEN's repaired run ends on frame 4165; the movie
  lets go of the pad at 4167, a good check of the alignment.
- `tasfix` replays the inputs; where the marble is lost or stalls it tries
  nudges a little before (moving a switch between inputs by up to 24
  ticks, holding one input up to 40) and keeps the one that carries on
  furthest; when no nudge does, the autopilot drives for 1-8 s and the
  TAS's inputs resume, re-aligned. Progress is cells to the goal.
- Result: every course finished, no marble lost; 72% of the 14,521 ticks
  are the TAS's own input for that moment. WARM UP 94% (2 nudges), INK
  ALLEY 87% (7), GOO GARDEN 96% (4), SKY WIRES 58% (27, 17 s of
  autopilot), TOPSY TURVY 88% (15), LAST ROLL 60% (74, 37 s of autopilot).
  The unrepaired TAS lasts 1-5 s on each course before it is lost.
- Found and fixed: high-bit surfaces are not all void. Only 0x83 (the flat
  around a course) is; the others (0x80-0x93: WARM UP's marked landing
  squares, ramps on four courses) stop the common snap and go to their own
  handlers, but are floor. The TAS rolls straight across WARM UP's.
  (`HIBIT_FLOOR` in tools/levels.py.)
- Found and fixed: the hammers woke on the renderer's camera, so their
  timing depended on the view; the engine now follows the player itself
  (`g.cam`), the same in both views and in the host tools.
- Where it parts from the original (what the nudges stand in for): the
  banked troughs (curved profiles flattened to planes; WARM UP's TAS slides
  out of one), the slope handlers' exact amounts (the guide's 81-entry
  table is not in our copy; ours are 2x the rise per cell), SKY WIRES' start
  chutes (the original's A-sensitive launch can force a lateral velocity:
  ours lands too fast to turn into the crossing, the biggest single gap),
  LAST ROLL's retracting walkway (the TAS uses a pause-buffer trick on its
  cycle; ours has no pause effect), the unsupported counter (ours counts
  the tick it leaves the floor; the guide is ambiguous), and the original
  being off screen: the TAS steers "blind" with the camera behind and the
  level only ends when the goal is on screen.

## Deviations and open questions

- Courses are at cell resolution but simplified: planes merged, slopes
  snapped to the set above, curved profiles flattened, two primitives'
  dynamic offsets reduced to their stated effect (panels, catapult).
- No marble-marble contact (one player). The vacuum's slip reads the idle
  second player's start.
- Launch edges are placed by hand (see above). The wave's shove timing
  and the ridge's nudge are interpretations (the guide gives the effect,
  not the cadence); tuned so a marble can still turn off the strip.
- Not done: the first course's marked landing bonuses (the guide gives no
  values), pipe score selectors (no values), the original's RNG and object
  slot pool (hazards are always active; hammers start only on screen).
- Nothing has run on the board; frame times are simulator estimates.
- A human playtest is needed for the clock: is CLUB fair with the
  original's allocations, and is EASY's +10 a course enough?
