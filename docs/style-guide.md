# CHBalls style guide

CHBalls is the sequel to the CHGame casino: a collection of ball games with
the same punch and sizzle, a new neon look and a cast of rivals. This page
is the shared design language. Pool (`games/BLPool`) is the reference
game: when in doubt, do what Pool does.

## Action views and maps

- **The strategy view.** The playing field from straight above
  (`view::Cam::top`), orthographic, so every angle is true. Aim lines,
  ghost balls and predicted paths live here. Placing (ball in hand, a tee,
  a bocce jack) always happens here.
- **The exciting view.** A 3D camera (`view::Cam::orbit`) in the action:
  behind the cue, down the lane, over the shoulder. The camera follows the
  play after the shot and swoops back for the next one (`view::blend`).
  Some games stay isometric for their exciting view (the marble game, mini
  golf, lawn games, foosball). Dodgeball uses a side-on perspective camera
  that slides along the court (as the NES's did), with a slow-motion orbit
  for the last knock-out; it has no map.
- **SELECT toggles the view** in games with a map, when it makes sense.
  The choice is saved.

The close view should spend its pixels on the action. The four team sports
frame the selected player and ball, ease toward that position, and widen for
long passes. SELECT restores the whole field; there is no corner minimap.
Dodgeball slows to quarter speed for a short camera sweep on the last
knock-out and on catching a special. Keep both paddles visible in Pong and the aiming context visible
in precision games: zoom must earn its crop.

## The palette: Neon

Sixteen slots with the CHGame library's roles, re-dyed (`libraries/CHBalls/src/Neon.h`):

| slot | name | RGB444 | use |
|---|---|---|---|
| 0 | INK | 000 | outlines, text, the void |
| 1 | WHITE | FFF | glints, the cue ball |
| 2-4 | SURF_DK / SURF / SURF_LT | theme | the playing surface (teal felt, violet felt, lane, grass, ice, arena) |
| 5 | CHROME | BBE | metal, cool highlights |
| 6 | HOT | F37 | hot pink-red (red, shifted) |
| 7 | PLUM | 625 | the shadow of HOT and VIOLET |
| 8 | GOLD | FD2 | gold |
| 9 | ORANGE | F81 | orange |
| 10 | VIOLET | 95F | neon violet |
| 11 | NIGHT | 213 | backgrounds, shadows |
| 12 | PEACH | FB8 | skin, warm light |
| 13 | AQUA | 3FC | aqua-mint neon |
| 14 | FX_A | cycles | purple -> teal -> orange sweep (`neon::SWEEP`), strobe on big moments |
| 15 | FX_B | cycles | gold glow |

Rules:
- **Full value.** The panel crushes darks, so depth comes from hue
  (HOT -> PLUM -> NIGHT, AQUA -> VIOLET), never from a dimmed grey.
  `neon::ramp(c)` gives each colour's dark, mid and light step.
- **Backgrounds are NIGHT and INK**, with PLUM floor seams and lower-contrast
  architecture behind the action. `stage::backdrop` supplies layered floor
  tones and returns the finite wall's base. Draw the world's perspective grid,
  then call `stage::walls` with that row before drawing the game scene. The
  columns and lintels hide far grid lines; broad dithered light pools and slow
  fixture indicators give the hall depth even when infinity is offscreen.
  Outdoor games and crowded cabinet views keep their own scenery.
- Games with `CHBALLS_GRID_FADE` thin PLUM floor-grid pixels into fixed
  stipple within 24 pixels of the edges and wall junction. `stage::fadeGrid`
  runs before scenery on the full framebuffer, visiting only the fading
  bands and restoring the backdrop. The centre stays solid. Enable it only
  where the measured flash and render budget can accommodate it.
- Crowds use irregular groups, empty seats, varied heights and restrained
  colours. Anchor those variations to the venue; only occasional raised
  arms respond to a score. Avoid an identical person at every grid point.
- **FX_A is the neon tube**: the rim of a table, the outline of a title,
  the line under the shooter's name plate.

## Balls are real spheres

`sphere::draw` lights and textures every pixel from its surface normal, and
`fix::roll` turns the ball as it travels, so stripes, numbers, seams and
finger holes roll. The final disk bounds snap to the device grid to preserve
round silhouettes while moving. Larger balls derive a one-pixel inner contour
from the same disk; narrow checker seams join solid light/shadow clusters.
White has a violet/chrome/white ramp, and black keeps a readable violet sheen.
Use it for every ball. Textures: SOLID, STRIPE, CUE,
PLAIN, BOWLING, SOCCER, GOLF, MARBLE, BEACH, SEAM. Tiny balls (under 4 px
across) shade in three flat steps. Shadows are dithered ellipses
(`sphere::shadow`, `view::ball`).

Each game's `config.h` names the textures it uses in `CHBALLS_TEXTURE_MASK`
(one bit per `sphere::Kind`) and whether it needs pool-ball numbers. The
compiler removes unused shaders; standalone kit users retain every texture.
Update the mask when adding a new kind. `tools/kit.py check` catches disabled
kind references, and `tools/tests/spheres.py --features` compares every current
preset's active materials to the full renderer's pixels.

## Material and scenery craft

These rules transfer CHProcGen's `docs/PIXEL_ART_RULES.md`, `src/raster.js`,
`src/materials.js` and layered scenery into a real-time renderer:

- Fix the silhouette and framing before adding detail. An outline is one
  final pixel, not a second enlarged object with fat corners.
- Use broad colour masses for lighting, narrow checker transitions for
  tone, and sparse attached marks for material. Keep texture phase fixed;
  animate lamps, spectators and gameplay effects instead of sparkling floors.
- Tie boards, seams and mowing stripes to world coordinates so the camera
  moves over a surface. Keep direction, spacing and staggered joints coherent.
- Reserve strong contrast for the ball, players, targets and controls.
  Recessed pockets, rail lips, cabinet faces and contact shadows establish
  depth before decorative detail. Preserve a calm central playing area.
- Build actual volume: raised cabinet shoulders, recessed faces, thick course
  foundations, supporting ribs, goal housings and machinery. Give distant
  stands and scenery their own depth tiers. Zoom around the current action;
  retain the full map and cues to offscreen play.
- Inspect both views at native size and integer enlargement. Run the sphere
  craft check with `python tools/tests/spheres.py`
  and each game's `look.txt`; the craft checks test symmetry and clipping,
  not artistic quality. Rebuild each game against the device budgets.

## Pixel rhythm and painted markings

Fixed angled views should use a rational pixel basis. `Cam::pixelIso` uses
two pixels across for one up/down on both ground axes (diagonal yaw only).
Mini Golf enables `CHBALLS_PIXEL_ISO`: filled faces and lines quantize their
ground-axis contributions onto the same world-anchored lattice. Splitting a
wall into pieces must not restart rounding and create a hitch. Smooth ball
positions and precise aiming keep the normal projection. Marble already
uses a 24x12 tile diamond. Perspective views retain their real projection.

An arbitrary line cannot always retain both exact endpoints and identical
integer stair steps. `REGULAR` deliberately quantizes its slope; use it only
with matching architecture. Do not apply it to aiming, flight paths, curves,
sloped terrain or a moving perspective camera.

`stroke::line` provides solid and dotted styles with stable phase under
clipping and endpoint reversal. Field markings now use uniform `DOTS` over
their whole length. The experimental `DEPTH` style remains available but is
not used for field paint. Important boundaries and gameplay indicators stay strong.
`stroke::mark` projects orthographic painted lines; it does not near-clip a
perspective segment. Keep surface patterns still rather than cycling them.

Mini Golf uses `stroke::Dots` to carry spacing through projected terrain and
bank segments. Dots are four pixels apart on the dominant screen axis, giving
an exact 4x2 lattice on a 2:1 diagonal. Other aim angles stay physically true.

The 128x128 4bpp framebuffer remains 8,192 bytes and the normal flush still
sends the whole screen. Stipple is an art choice, not a memory optimization.
CHGfx's solid horizontal/vertical spans are much faster than per-pixel dots;
dotted diagonals can save pixel writes but still walk the line. Run
`python tools/tests/strokes.py --sanitize` for pixel invariants, a native
CHGfx comparison and isolated arithmetic checks. Host timings are not MCU
measurements. Inspect Mini Golf's `lines.txt` for every hole in both views.

## Sizzle

The CHGame library's Sizzle (banners, floats, shake) in the Neon colours
(each game's `Fx.h`), plus:
- **Pops, the signature particle** (`pop::` in the kit, `Pop.h`): round
  dots that come in 3-4 px across with a one-tick white flash and shrink
  to a speck. Major moments (a goal, a strike, a pot, a jackpot, the win)
  get **rainbow** pops (`pop::rainbow`, `pop::fountain`): each dot cycles
  hot, orange, gold, aqua, violet. Minor moments get single-colour pops
  sized to their weight. Pops replace Sizzle's particles
  (`SIZZLE_NO_PARTICLES 1`). `pop::rainbow` adds a short expanding light front
  and impact rays; only the latest front persists so rapid scores stay clear.
- **Reactive scenery**: ball-height ribbons, world-floor impact rings,
  flexing hoops/nets, bumper rings and venue lamps responding to the play.
  Keep the moving ball legible through the effect and let scenery settle.
- **Hitstop**: freeze 3-5 frames on the biggest hit of a shot (the break).
- **Shake and flash**: `fx::shake`, `pal::flash(NIGHT, violet)` on big hits.
- **Slow motion and the pocket cam**: when the deciding ball creeps toward
  its target, the physics runs at a third and the camera drops in close;
  FX_A strobes.
- **Speed trails** behind fast balls in the strategy view.
- **Banners** for the moments (COMBO!, BANK SHOT!, STRIKE!, FOUL!).

## The rivals

No host, no mascot: six regulars of the neon hall
(`libraries/CHBalls/src/Rivals.h`), each best at one kind of game and
playing in their own style everywhere. (The 8 ball with the gold tooth,
`tools/sdcard/art/src/boss.py`, belongs to the menu and the README's banner;
he never turns up in a game.)

| | home | style |
|---|---|---|
| VEX | cue games | cool, precise, safe |
| BLAZE | lanes | all power, big hook |
| CHIP | golf | patient, reads slopes |
| LIAM | arcade | fast, reckless |
| NANA | lawn games | soft touch, never short |
| CHAZ | gym games | throws hard |

Portraits are painted in code (`tools/art/rivals.py`), 24x24, with shared
eye and mouth patches for CALM, HAPPY and CROSS. Every game against a
rival opens with the versus card and ends with their reaction and a bark.

## Screens

Title: the cover's own lettering (`hud::logo`, from the game's `Logo.h`) over
the game itself, playing: the table breaks, the lane strikes, the puck flies.
PRESS A blinks under it (`hud::pressA`). A name of two words sits on two
lines (`LOGO`, `LOGO2`), its letters big enough to read across a room; the
menu's rows start under it, at y 46 or lower. The big words inside a game (VS,
YOU WIN!, GO!, SCORES) are small signboards (`hud::neonTitle`): the 3x5 font in
the same fade from white to aqua to violet, on an ink plate in a neon frame like
the one round a folder's name. Golf's and Silver Circuit's titles are pictures
on the SD card with the cover's lettering painted in (`logos.draw`). Then a
one-page menu
(game, rival, level, surface, sound, PLAY!), the versus card, play, a pause
menu (resume, view, restart, quit), the result with the rival's face.
START pauses; holding START 3 s leaves for the menu (the platform's).

## Covers and the game menu

The pictures the bootloader's menu shows: one idea each, drawn on the pixel
grid with a dark line, then lit like a thing you could pick up. The method is
CHGame's `docs/cover-art.md` (a lit stage, ramps, dither in the seams); what
follows is this collection's hand. Recipes: each game's `tools/cart.py` and,
for the cart's own pictures, `tools/sdcard/art/src/`:

| | |
|---|---|
| `toon.py` | shapes, the family's colours, the line, the lettering, `check()` |
| `light.py` | the lamp: `ball`, `tube`, `lathe`, `inflate` give a form; `tone` paints it on a ramp, `step` and `cast` move painted ground along its ramp |
| `props.py` | what covers share: every ball, pins, fire trails, hits, the crowd, `face` |
| `solid.py`, `pieces.py` | things with corners, traced for their light (never their colour); the table football man, the mallet, the puck |
| `boss.py`, `letters.py` | the 8 ball with the gold tooth; the hall's block lettering |

1. **One idea, told at 1x.** Someone who has never seen the game says what it
   is from the 128x128 picture at real size. One big subject fills the middle;
   whatever does not help it goes. Show the whole thing, not a part.
2. **One lamp, top left**, on everything. A thing has a ramp of three to five
   colours, its shades leaning to plum and violet, its highlight cream, and a
   thin violet light from the hall on the far rim. It throws a solid shadow to
   the lower right, one step down the ground's ramp.
3. **Dither only in the seams**: a checker where one colour of a ramp gives way
   to the next, at least three pixels wide, with flat colour each side of it.
   Never a lone dotted row beside a solid one, never over a small shape, never
   across a face. Ground fades into the dark round the edge in quarter steps.
   Dents, stitches and grain are few and even: if it looks crunchy, take some
   out. The lettering's fade (10) is the one other dither: several rows, each
   one's dots between those of the row above.
4. **A dark line** round what stands in front, one pixel; two on the menu's own
   small pictures. No line where the light already parts two things.
5. **Materials.** Lacquer has a hard glint, leather a soft one, steel a dark
   horizon with a bright line over it and what stands round it bent into it,
   wood its grain, cloth its lamp. One telling detail each (a taped grip, a
   diamond on the rail) beats ten. A golf ball's dents are round, on a real
   ball's net but a third as many, thinner towards the edge, none in the glare.
6. **A ball is round.** `props.disc` and `props.fit` put it true on the grid and
   pick the staircase with the shortest flat sides; an ellipse of any radius
   squares some sizes off.
7. **Speed is one fat trail** that cools and tears into strands towards its
   tail (`props.comet`): hot, gold, cream, or violet, mint, white where the
   thing it flies at is warm already. A hit is one uneven burst (`props.hit`)
   or light out of the spot where two things touch (`props.spray`). Paint the
   ball first and hand it over (`over=`): the trail's own strands run on over
   the ball's edge, cooling and thinning out within a few pixels. It is one
   body of fire that the ball sits in, never licks added on top.
8. **A little character.** Some things have a face: small, painted on, the same
   few strokes for the whole cast (`props.face`), never stretching the thing it
   is on. Not every cover needs one.
9. **Quiet grounds.** Night and plum behind the lettering, the bright colours
   kept for the subject.
10. **One lettering.** `a.title()`: white running into mint into violet, a
    quarter more of the next colour every other row (letters lower than 16 px:
    a half), a hot pink side, plum underneath, a black line; the same steps
    `hud::logo` draws on the title screen. Folders hang it on `a.sign()`'s
    solid neon tube.
11. **Eleven colours**: the family's five (night, plum, violet, hot, gold), the
    lettering's two mints, four of the picture's own (one of them the lilac
    white shades with); cream, grey, black and red come free. Index 15 (the
    rainbow) is for the folders' tube and the one line under a list's name.
12. The menu draws a bar over x 8-119, y 110-119 while it installs: nothing
    that matters goes there. The outermost pixel stays black (`a.frame()`).

`a.check()` finds lone pixels and dotted rows outside the seams: read what it
lists and look at those places. Then look at the picture at 1x, at 6x, and
beside the others (`python tools/menu_shots.py`, then `docs/covers.png`) and
the casino's. For a new cover, cut the title off and ask someone who has not
seen it which game it is.

## Budgets

- Flash <= 50,432 B per game (both save pages), RAM 18,416 B.
- Strategy views at 60 fps; 3D views at 30 fps or better (logic always 60 Hz).
- Estimate in the simulator (`cal` then `perf` in a script) and profile
  (`chgame run -D CHGAME_PROFILE=1`, `dbg::prof` slots); confirm on the board.
- Clip anything projected: a line from near the camera can run thousands of
  pixels off screen (`view::line` clips to the screen).
