# BLDodge notes

IDs: config prefix `BLDG`, save magic "BLDG", debug id "BLDG". Rival field
`rivals::GYM`, surface `neon::ARENA`.

## The Super Dodge Ball rework (2026-10-13)

The game was rebuilt on the user's clean-room recreation spec
(`Super_Dodge_Ball_Recreation_Spec.docx`, "Game Guides" on the user's
desktop; not in the repository). The earlier design (multiple balls,
one-hit outs, a catch putting the thrower out and bringing a teammate
back, sidesteps, a team super meter, best of three rounds) is in git
history. Target, in the spec's terms: **broad play style**, not source-unit
or replay equivalence. The spec's priorities P0 (feel) and P1 (tactical
structure) are in; P2 (identity) in part; P3 (campaign, Shadow, Bean Ball)
not.

### What the spec asked for, and where it is

| Spec | Here |
|---|---|
| 3 inner + 3 outer per team, outfield round the *other* half (2.1) | actors `team * 6 + k`, `zone()` |
| one ball; ownership, target, receiver kept apart (2.1, 11.2) | `Ball::holder / from / to`, `Actor::aim / mate` |
| HP attrition; outfielders exempt (2.1, 8.4) | `hit()` only for inner players; outfielders deflect |
| B throw / catch, A pass / duck, A+B jump, double tap runs (3.1) | `humanIn()`, `control()` |
| control follows the play: the carrier, else the threatened defender (3.2) | `select()` |
| discrete actions with start-up, release, recovery (3.3) | `Act`, `move()`: release `RELEASE` = 8 ticks after B (two actor updates, 133 ms) |
| duck as a held stance that only beats high balls (3.4) | `DUCK_H`, `touching()` |
| ground X, Y separate from height Z (5.1) | `Actor::z`, `Ball::z`, shadows |
| a run that steers up / down and brakes at the line (5.3) | `RUN` |
| airborne movement may cross the centre; a visible return (5.5) | the walk back in `move()` |
| ground special by run age **at release** (6.2) | `qualify()` at the release tick |
| aerial special near the apex of a running jump (6.3) | `qualify()`: `|vz| <= APEXV` |
| per-character ground / air specials, a numeric catalogue (6.4-6.6) | `KINDS`, `SPOW / SPEED / AIMZ` |
| the first four special families (6.7) | BLAST (penetrating), WAVE / ZIGZAG (changing path), BURST (speed change), METEOR / UPPERCUT (strong aerial / launching) |
| aftertouch on standard shots only (6.1) | ordinary shots by the human: up / down nudge for 24 ticks |
| passes: own state, no damage, interceptable in the air (7.1) | `LOB`, `lob()`, the AI's jump-intercept |
| catch at contact, before the hit, facing the ball (7.2) | `contacts()`: catch first; `facing()` = within 112 degrees (0x50) |
| CPU catch can fail visibly (7.3) | the AI decides catch / duck / take it once per throw, with a timing error |
| damage = max(1, (power x def + 15) / 16), HP saturates (8.1) | `hit()`, `test_dodge testDamage` |
| -2 power per qualifying contact (8.2) | `hit()`; the blast's 16 / 14 / 12 in the tests |
| victim and ball responses separate; hurt / fly / land / recover / removal (8.3) | `HURT`, `FLY` (one bounce), `DOWN`, `KO`; `popOff()` |
| target = smallest max(|dx|, |dy|), stable order (9.2) | `aimTarget()` |
| intention -> behaviour -> the same physical actions (9.1) | `brain()` / `attack()` produce an `In`, as the pad does |
| the alive-count decides once; nothing reopens it (2.3) | `E_END`, `DONE`, `testFinish` |

### Units and the clock

The original updates actors and the ball about 15 times a second (four
display refreshes). Here everything runs at 60 ticks a second, and the
original's actor-update counts are multiplied by four where they are used:
the release at 8 ticks (2 updates). Distances are mm, kept as Q4 (1/16 mm)
with Q4 velocities.

### Modernizations (the spec asks that each be named)

- **Shorter, wider power windows**: run age at release EASY 14-46, CLUB
  20-38, PRO 24-34 ticks (the original: 44-64 ticks, 11-16 updates). The
  court is smaller than the original's, and the loop should stay short.
- **The window is shown**: the runner's jersey burns gold while a press of
  B now would release in the window (any actor: you see theirs coming),
  the speaker ticks (`Snd::READY`), and your prompt says B NOW!.
- **Catch window** 8 ticks (5 against a special), +3 for your team on EASY.
- **Turning to the ball**: a player standing still for 12 ticks turns to
  face the ball (you still have to turn yourself for a quick one from behind).
- **A+B chord grace**: the two presses within 3 ticks; the chord cancels a
  start-up it catches in its first 3 ticks.
- **Hitstop, shake and flash** by the damage (4 ticks; 8 flying; 12 a
  knock-out; 18 the last one), which the spec says the original does not have.
- **The bullet time** (the last knock-out, forced even during the cooldown;
  a caught special): the camera starts at the play view, swings round
  behind the thrower (the catcher), goes once round the moment slowly and
  pushed in (168 frames, the rules at quarter speed), then whips back in 12
  frames at full speed (`court::actionCam`, `ORBIT_SLOW` / `ORBIT_T`). The
  ball is drawn at most 5 px across the radius, so a ball near the lens stays
  in scale with the 1:1 bodies. Bodies and the ball are sorted by their
  distance from the camera, so the turn keeps them in front of each other
  the right way. A last knock-out during a running turn (after a caught
  special) is shown by that turn rather than restarting it. Banners, floats
  and the shake keep real time through the hitstop and the turn; the debris
  keeps the world's; the pause freezes both.
- **The neon lines hold still in play**: the far floor edge, the reticle
  and the centre line while the ball is loose are FX_A, which the kit's SWEEP cycles
  for ever; in play BLDodge sets it to a quiet lilac (0xCBF) after each
  `neon::tick()` (the kit's STILL would be AQUA, your team's colour). It
  cycles only in the bullet time (STROBE) and when you have won (the last
  knock-out playing out, the result); never behind the pause menu. The
  rainbow banners' outline and a special ball's glow are FX_A too, so they
  hold still in play as well.
- **AROUND THE WORLD**: a body flying fast past the screen's edge wraps to
  the other edge (`dodge::shift`, called by the display, which knows the
  view), as the user remembers the NES's 8-bit sprite X wrapping. It lands
  where it comes down; an inner player who lands past the line walks back.
- No clock and no shot clock, as the original. Standing still with the
  ball stalls the match (the policy test counts that as a loss).

### Cut, against the old game

The 3 / 5 ball setting (the save byte stays, `Settings::balls`, unused),
rounds (one match), the team super meter and SUPER CANNON, sidesteps, the
bench and coming back in. The catch-orbit on every catch and near miss
became the last knock-out's and a caught special's only.

### Not done (the spec's later milestones)

Character movement tables (the eight-direction scalars), the four-phase
scheduler, the CPU's 50 threshold matrices and offensive shot mix (a
skill-scaled probability stands in), court effects (Iceland, Kenya), the
campaign, Shadow, Bean Ball, and every special's exact trajectory.

## The close camera and the quiet gym (2026-10-13, an experiment)

`config.h` `BLDG_CLOSE_CAM` (default 1) pushes the camera in 1.26x and a
little more side on (24 degrees down, was 28.6): the play area, the top
outfielders' heads to the bottom ones' feet, fills the screen under the HUD
(solved numerically, then checked in the simulator). 0 restores the first
side-on framing (`chgame run -D BLDG_CLOSE_CAM=0 ...`). The bodies stay
1:1 at either zoom, so the ball is drawn at 203/256 of its world size in
the close view to keep its size beside them; the rules are unchanged.

The bleachers, pillars and scoreboard are gone (they were decoration, with
no crowd), and the walls with them: where the far wall was, a dithered
gradient (INK, SURF_DK, NIGHT, SURF in 3-row checker steps) rises to a glow
at the floor's far edge, found along the camera's heading so it follows the
orbit round. The outfield grid is SURF_DK and the outfielders' lines plain
SURF lines (the kit's dotted `stroke::mark` was their only user: 270 B), so
every bright colour on the court is a player, the ball or a cue.

The ball's roll angle was 256 times too small (it hardly turned); it is now
distance / radius, so the kit's sphere rolls on the floor and spins in flight.

## The title (2026-10-14)

The big bouncing title ball gave way to the rivals: each turn (256 ticks) one
slides in grinning, our thrower (2x) winds up and lets fly, and the rival
takes the ball in the face (a white flash, a rainbow burst, the CROSS face,
a shudder, a sore line from its MISS barks) or ducks it and pops up gloating
(a GOOD bark). The outcome alternates lap by lap; the six take turns.

Since 2026-12-23 the gag plays on the game's own court (`court::gym`, the
play camera with its centre 52 px lower: the far edge at row 85) under the
cover's lettering (`Logo.h`, `hud::logo`). The rival stands behind the
court's far edge (a clip rectangle), so a duck drops out of sight behind it;
the ball starts in the thrower's hand, comes back to it off a face, and is
sent over from off the screen after a miss. It makes no sound. The menu uses
the same lettering.

## The HUD and the centre line (2026-10-14)

The HUD (names, a hit-point bar per inner player) is drawn straight over
the play, with no black bar, divider or bullet-time stripe; `config.h`
`BLDG_HUD_BAR 1` puts the bar back. The centre line is a solid 90 mm strip
with a line down its middle (two 1 px lines parted in perspective), in the
colour of the team with the ball: the holder's, the thrower's while it
flies, the quiet neon (FX_A) while it is loose.

## The portraits (2026-10-13)

The six 40 x 40 faces were repainted (the first ones had flat split faces
and hollow box eyes): light from the upper left modelled on the forms, eyes
with whites, an iris, a pupil, a catchlight, lids and expressive brows, a
1 px rim in each rival's accent colour, and HAPPY / CROSS as small patches
over the CALM base. One module per rival in `tools/art/portraits/` (the
brief, `BRIEF.md`, has the palette, the budget and the identities);
`python tools/art/portraits.py --sheet PNG` previews all six, `--one NAME
PNG` one rival in the versus, menu and result contexts. Each rival is held
to 460 B (base and patches): 2,750 B for the six, against 1,912 B before.
Painted by six agents, each critiqued, revised, reviewed as a set and
polished; VEX, NANA and CHAZ set the bar, BLAZE, LIAM and CHIP had a second
round.

## Files

- `Dodge.*` rules and AI, graphics-free and host-tested. No kit physics:
  one ball, integrated here (the kit's `Phys` is compiled but not linked).
- `Court.*` the gym through the side-on camera (`actionCam`), the bodies
  1:1 with their poses, the spin of a blasted body (`spriteRot`, 656 B of
  flash, 144 B of RAM), the KO ghost, the catch ring (gold: a press now
  catches; hot: you are looking away), the aim reticle.
- `Bodies.*` GENERATED by `tools/art/bodies.py`: 10 poses at 16 x 24,
  1.7 KB (flat out is HURT turned a quarter at draw time; spriteRot cannot
  mirror, so every body lies head left, face up). The shading is a rule pass
  (`shade()`): the back and underside of the jersey a step darker, a light
  step on the front shoulder and the hair, the limbs' back edges in skin
  shade, soles on the shoes. Three otherwise unused slots carry per-player
  shading colours through the remap (`buildLooks`): SURF_LT the jersey's
  light step, SURF the hair's, SURF_DK the shorts' dark step.
- `Portraits.*` GENERATED by `tools/art/portraits.py` from one module per
  rival in `tools/art/portraits/` (brief: `BRIEF.md`): the 40 x 40 CALM face
  and up to two patches each for HAPPY and CROSS, 460 B a rival at most.
  They replace `Art`'s big portraits (still in `Art.cpp` for the sports
  games; not linked here).
- `Noises.*` the dodgeball's sounds.
- `Screens.*` screens, the follow camera (a little ahead of the ball), the
  event feedback, AROUND THE WORLD, the prompts, the HUD (a hit-point bar per
  inner player).
- **Frozen for the sports games**: `Art.*`, `Sounds.*`, `Fx.*` and
  `tools/art/players.py` are what `tools/sports.py` copies into BLSoccer,
  BLBasket and BLBaseball (and `tools/sports_cover.py`,
  `tools/sports_sprites.py` read). BLDodge links only `Fx` from them (its
  portraits are `Portraits.*`, its players `Bodies.*`, its sounds
  `Noises.*`). Change them only for the sports games.

## Tests (`chgame test`)

- Scenarios after the spec's 13.3: a timed catch facing the ball turns
  possession with no damage; the same catch looking away is a hit; a blast
  through three bodies does 16, 14, 12 x defence / 16; the power window's
  edges (run age 19 / 20 / 38 / 39 on CLUB); a pass reaches an outfielder
  and hurts nobody; the last knock-out ends the match once.
- 90 AI-vs-AI matches stay legal and finish: EASY / CLUB / PRO average
  48 / 61 / 70 s (longest 114 s), 21-31 throws, 4-8 specials, 7-12 passes,
  5-13 catches, ~16 hits a match.
- Human policies against CHAZ: standing still, mashing B, holding A and
  throwing at once all lose on EASY (0-1 of 8). An attentive player (sees
  a throw 12 ticks after release, turns, presses +-4 ticks) wins 9 / 3 / 0
  of 16 on EASY / CLUB / PRO throwing ordinary shots, 14 / 11 / 4 with run-up
  specials. A +-2 player wins everything: the catch is the skill.

## Size and speed

Image 49,980 / 50,128 B (rev0 / rev1) of 50,432, static RAM 16,696 B (the optimizer
flags on `Dodge.cpp` and its `noinline`s were measured one by one: 640 B). The old game
was 50,044 B; dropping the kit physics and the five balls paid for twelve
actors, the bigger sprites and the spin; the bleachers' removal paid for the
sprites' shading and part of the portraits. The first title gag, the gradient and
the new orbit were paid for by the dotted lines (270 B), the lying-down
sprite (HURT turned by `spriteRot` instead: 170 B) and a `memset` in
`dodge::newMatch` (130 B). Host-calibrated device estimates
(`tools/scripts/perf.txt`), the close camera, each frame's least host time
over five runs: title 17 ms, play 11 ms (at most 19), a special 13 (19), the
whole last knock-out 12 (22), the orbit 16 (18). The far higher maxima a
single run prints are the PC's own hiccups. Not measured on hardware.

If more room is needed: the centre circle (~70 B), AROUND THE WORLD (~120
B), the menu's record line (~80 B), or the portraits held to 420 B each
(~240 B) are the next candidates.

## Debug commands

`H` state: `STATE scr phase alive0 alive1 sel holder ballstate orbit t
hp0 hp1 hp2 hp6 hp7 hp8`. `J T|M|P<rival>|V|G` title / menu / a match /
the cinematic / play. `C 1|0` autopilot. `R` skips READY. `O n` actor n to
1 hit point. `X [n]` actor n (default yours) throws its ground special at
once (`S` is the library's screenshot). Driver ops (`tools/chsim/chdrive.py`):
`until`, `decided`, `holding`, `cinema`, `orbitcheck`.

## Remaining items

- Not played by a person, not run on the board.
- The rival ladder is steep: AI-vs-AI, the rival's team wins 7 / 28 / 29 of
  30 on EASY / CLUB / PRO against your AI teammates.
- AI interceptions are rare (0-0.4 a match).
- Saving pages through the flush's chunk scratch: `savegame::store()` calls
  `gfx_wait()` first.

## Kit proposals

- `court::screenOf` (a projected point in whole pixels) could live in View.
- `savegame`/`save::store` should wait for the flush (or document it).
