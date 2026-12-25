# Golf v0.8 — deliberate shot flow — 2026-10-11

Design reference: [Golf Sunday by Johan Peitz](https://johanpeitz.itch.io/golf-sunday),
using the requested overhead target, ramp meter, putting and scorecard ideas.
The implementation and artwork are game-local. In the later polish pass
(below) the meters and reticle were brought much closer to Golf Sunday's:
the meter's stepped shape follows its putting-bar sprite (redrawn in code at
this resolution and palette, not copied pixel for pixel), at the user's
request and pending the author's permission.

## Playable changes

Each hole flies from tee to green, then fades through a 4x4 ordered dither
into overhead aiming. LEFT/RIGHT changes heading and UP/DOWN changes target
distance; B cycles legal clubs. Confirm with A to fade into the 3D meter.
SELECT toggles either view, including during the meter; timing pauses for
the 24-tick transition. B cancels to overhead aiming without spending a stroke.
The overhead camera reframes after a large direction change.

The top view has a center point and a ring, with no trajectory. Its radius
in world units grows with distance, club curvature, lie penalties, wind
strength and difficulty. This is a heuristic uncertainty cue, not a measured
confidence interval, bound or simulated landing zone. The 3D path preview
remains and uses the selected target power; overhead aiming skips that
simulation entirely.

One dithered ramp with a one-pixel light/shadow edge is transposed for the
two meters. Full shots retain power plus accuracy timing; the power scanner
bounces continuously until pressed. Green putts only need the power press.
The target is `160 + d*750/(d+120)` in 0..1000 meter units, where d is dm.
The perfect half-window is `18 + 900/(d+30) - level*3`; its minimum spans
at least half a scanner step, so a perfect press is always reachable.
Perfect sinks with certainty. Beyond it, chance starts below 90% and falls
by about two percentage points per meter unit to zero. A seeded draw picks
the result once, and a 60-tick ease animates the ball without physics.
Short/long misses leave another putt on the green. Wind and slope do not
change this result. Full shots, approach rolls and off-green putts still use
physics. Rivals use this same green-putt model with their skill scatter.

Arrival cards, contact feedback, first touchdown, tree/lip/hazard events,
penalties, new lies, hole celebrations, scorecards and final results remain
readable until a fresh A press. A rival waits for A before starting its
swing. Holding A can speed up motion but cannot dismiss its next result.
The flyover automatically reaches the aiming screen, which waits for input.
Intermediate bounces remain animation; first touchdown is acknowledged.
The scorecard highlights the finished hole, shows its result and preserves
the existing stroke totals and round records. Final win/loss text persists.

## What paid for it

Removed/replaced the seven-line physical green-putt planner, transient
floating callouts, near-cup slow-motion detection, cosmetic rival aim
interpolation, and the perspective landing ellipse (now a small marker).
The old B-held overview is replaced by direct overhead target control;
SELECT still provides both views. A single fringe preview replaces the
old difficulty-specific short line. No courses, scenery, SD artwork, rival
roster, save slots or full-shot physics were removed. No shared kit files
were edited. A walking golfer remains outside this change: feasible, but
animation, navigation and camera work would consume a separate budget.

## Validation

- Native C++17/UBSan: geometry, flight, hazards, aiming-spread behavior,
  guaranteed perfect putts, reachable timing windows at all three levels,
  miss endpoints, probabilistic near-perfect outcomes, save migration,
  and full rounds across all 25 courses pass. The default round suite plays
  45 rounds / 810 holes, including skill ladders at five venues.
- Six course/content tests pass; the required FAT/card suite and packaging
  checks pass. Course data and artwork are unchanged.
- `tools/scripts/flow-check.txt` uses real button presses and asserts
  flyover-to-overhead, meter-paused fade, SELECT during a swing, cancel,
  perfect putting, held-button protection, persistent scorecards, exactly
  one hazard penalty, and rival acknowledgement.
- `tools/scripts/match.txt` completes a nine-hole rival round through all
  acknowledgements. The driver explicitly presses A at notices for its
  automation; the game itself has no timeout on these notices.
- `flow-review.txt` / `meter-review.txt` capture targeting, both meters,
  dither and persistent results; reviewed at native scale and enlargement.
  `docs/gameplay.gif`: 219 frames, 20.6 seconds, 410,677 bytes.

| Resource | Before | v0.8 | Limit |
|---|---:|---:|---:|
| Release image | 50,404 B | 50,260 B | 50,432 B |
| Static RAM | 18,200 B | 18,220 B | 18,416 B |

172 B flash and 196 B RAM remain. The 2,048-byte stack reservation and both
save pages remain intact. Dither masks the existing packed framebuffer;
there is no second frame buffer (eight bytes of local mask scratch only).

## Timing and remaining tuning

The simulator's calibrated render estimates are noisy and exceed the
33 ms target in this scenery-heavy game. Two runs measured roughly
34–44 ms for the 3D swing, 34–42 ms for putting, and 58–81 ms during
overhead targeting. Flyover/overhead samples include changing camera views.
Short fade samples were 74–96 ms with substantial host outliers; these are
not controlled device benchmarks. The meter freezes during the fade so no
timing opportunity is lost. Actual handheld frame time, sound and play feel
remain unverified; no board was uploaded or used.

This first pass deliberately retains many acknowledgement stops, including
first touchdown. Those are the obvious candidates for the user's next
pacing revision. Putting chance/window tuning and visual smoothness also
need hands-on feedback. The human-model harness now uses the green minigame;
its historical score averages in DESIGN.md are not current balance evidence.

Kit proposals: none required. The meter and framebuffer fade remain local
until another game needs the same behavior.

## Polish after v0.8: Golf Sunday's meter and reticle

The user asked for Golf Sunday's power meter in place of the v0.8 ramps,
the same asset for both meters, rotated for the swing, and its up-and-down
motion; and for the overhead targeting to be spruced up the same way.
Reference read from the BBS cart (`golfsunday-0`): the putting bar is a
37 x 8 sprite at 64 x 64, three height steps (3, 4, 5 px inside), seven
dithered colour bands, a white rim and a dark drop line; the ball rides it
on `1 - |cos t|`; the reticle is a dashed circle turning once in ~250
frames over a 1 px dark shadow, eased toward its target, red at the limit;
an icon at the view's edge points to the flag.

- **The meter** (`meterBar`): one asset in (u along, v across) drawn flat
  for green putts (x 20..107 above the HUD) and standing for full swings
  (y 103..16 at the right edge). Tiers 3/5/7/9 px inside step at the
  swing's mark (0) and at full power (1000), so the tallest tier is the
  overswing. Five bands lean one pixel per two rows with a 3 px checker
  seam; the row under the rim is the band's shade. The ramp is built from
  slots each venue dyes in a fixed role: NIGHT (sky), VIOLET (water),
  SURF (fairway), GOLD, HOT (the flag); shades INK, NIGHT, SURF_DK, ORANGE,
  PLUM. Pale slots (AQUA, SURF_LT) washed out against the white rim and
  the grass and were rejected (`X 1`; `X 2` and `X 3` are the other two
  candidates, simulator only: `meter-looks.txt`). The scanner is the
  dimpled ball (`sphere::draw`, r 3 px, NIGHT outline); a gold arrow marks
  the target, the putt's window lights the rim gold, a white line marks
  the swing's mark and the locked power. A PERFECT turns the rim gold.
  The bar slides in from the right as the fade clears and out after the
  shot (the putt's by 120 px, off the screen, not over the HUD).
- **The motion** (`golf::scanMeter`): `top * (1 - |cos phase|)`, the phase
  advancing `SCAN_STEP` = 190 / 230 / 270 a tick (round trips 172 / 142 /
  121 ticks). The fastest putt step is about 26 units at PRO, inside the
  narrowest window (27 at 60 m): `testPutts` checks every distance
  against the eased stops. The return still runs `METER_SPEED * 5 / 4`,
  now from a multiple of that step (the scanner drops up to one step at
  the press), so it always lands on the mark: PERFECT is 3 ticks on EASY,
  1 on CLUB and PRO (`testMeter`).
- **Balance** (`test_golf.exe human`, attentive / 1-tick hand, old linear
  -> eased): EASY -9.8 -> -10.0, CLUB -7.2 -> -8.5, PRO -6.8 -> -7.8 per 18.
  2-tick hand: EASY -4.0 -> -4.8, CLUB +1.2 -> +0.5, PRO +6.8 -> +3.2
  (putts per 18 at PRO 28.0 -> 24.2: the scanner is slow at the short
  end). PERFECT rate EASY 77% -> 92% (always 3 ticks now), CLUB/PRO
  unchanged. Rivals are unchanged.
- **The reticle** (`links::overlay`): eight dashes turning once in ~410
  frames over an INK shadow, a centre dot, radius 6..24 px (3 px read as a
  square). It glides out from the ball after the fade (`>> 2` a tick) and
  its radius grows from nothing; it turns HOT for 8 ticks when UP/DOWN
  meets a distance stop. An off-screen flag is drawn at the view's edge,
  blinking (`links::flag`).
- **UI fixes found in review**: the persistent notice was a full-width band
  at y 42..64, drawn over the hole-out, SPLASH and TIMBER banners and over
  the ball in 3D; it is now a card in the lower third (y 76..101, the
  arrival card's place) with a blinking prompt. The result screen's banner
  printed over the SCORECARD title (`UNDER:CPAR!`); the title now waits
  for the banner.
- **Paid for by**: the flagstick's near-plane/Liang-Barsky clipper (`wline`,
  384 B) became two `screenOf` projections and a clamped `gfx_line`: no
  camera stands at the pin. Image 50,260 -> 50,364 B (68 B free), static
  RAM 18,220 -> 18,256 B.
- **3D effect candidates** (simulator only, `E <mask>`; not in the release
  image): 1 a TV-style shot tracer (the flight so far, white -> gold -> hot,
  2 px near the ball), ~+400 B; 2 a dithered haze round the horizon,
  ~+108 B; 4 wind streaks drifting with the breeze, more and longer with
  speed, ~+284 B. `effects-gif.txt` records the same 12 mph approach with each.
- `look.txt` was rewritten for the v0.8 flow (it held B for the removed
  hole map and snapped mid-fade); `gameplay.txt` is re-timed for the eased
  scanner (a PERFECT drive, a sunk putt).
