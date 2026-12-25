# The rivals' portraits: the brief

BLDodge is the one game in the collection that gives its rivals 40 x 40
portraits (the others use 24 x 24). The first ones "look weird and creepy
with their hollow eyes" (the user): flat faces split into a lit half and an
orange half, eyes drawn as 3 x 3 black boxes with one white pixel. Replace
them with portraits that deliver: appealing, characterful, well-lit
neon-arcade faces that read at once on a 128 x 128 screen. Think a polished
16-bit fighting-game or sports-game portrait reduced to 40 x 40: clear forms,
clean pixel clusters, deliberate colour.

## Where they are seen

- The versus card: right half, on diagonal stripes of PLUM / NIGHT, CALM and
  then HAPPY (at 1x: the simulator and the README show the screen 3x).
- The menu: CALM, mid-screen, on NIGHT with INK lines.
- The result panel: HAPPY when the rival won, CROSS when you won, on NIGHT.

## Format (tools/art/portraits.py)

- 40 x 40, head and shoulders, transparent background. The generator adds a
  1 px INK outline round the silhouette, so keep the silhouette at least 1 px
  inside the top and side edges; the shoulders run off the bottom edge.
- Only these 14 colours exist (a 16-colour screen; letters for `stamp`):

  | letter | slot | colour | | letter | slot | colour |
  |---|---|---|---|---|---|---|
  | K | INK | #000 | | H | HOT | #f37 hot pink-red |
  | W | WHITE | #fff | | P | PLUM | #625 dark plum |
  | D | SURF_DK | #102 near-black purple | | G | GOLD | #fd2 |
  | U | SURF | #325 deep purple | | O | ORANGE | #f81 |
  | L | SURF_LT | #649 dusty purple | | V | VIOLET | #95f |
  | C | CHROME | #bbe pale lilac-grey | | N | NIGHT | #213 very dark blue-purple |
  | S | PEACH | #fb8 skin | | A | AQUA | #3fc |

- **Budget: at most 460 bytes per rival, the base and its expression
  patches together.** The tool prints the count. Bytes are colour runs:
  every change of colour along a row costs a byte (and a row of at most 16
  of one colour is one byte). Broad flat tone shapes are cheap; checkerboard
  dithering costs a byte a pixel, so use texture only in small accents.

## The look

- A front-facing bust (a slight 3/4 turn is fine). Head about 20-24 px wide;
  hair from y 1-4; eyes around y 15-19; mouth around y 24-26; chin around
  y 28-30; neck; shoulders and clothes fill the bottom ~9 rows to the edge.
- **Light from the upper left.** Skin: S PEACH lit; O ORANGE the shadow side
  and under the brows, nose and chin; H HOT a warm deep shadow line (jaw,
  under the chin) used sparingly; P PLUM the deepest (neck under the jaw,
  hair's shadow on the forehead); W a 1-2 px highlight (forehead, nose tip)
  at most. Model the forms (forehead, cheekbone, nose, jaw); do not split
  the face down the middle.
- **A neon rim light**: a 1 px rim in the rival's accent colour on the right
  (shadow) edge of the hair, face and shoulder, just inside the outline. The
  collection's neon-hall look.
- **The eyes are the main fix.** Never boxes or black rings. Each eye: an
  upper lid / lash line (K, or a dark ramp colour) 3-4 px wide; under it the
  white W (2-3 px) and an iris 2 px wide x 2 tall (the rival's colour, or a
  dark natural N / U / P) with a K pupil and a 1 px W catchlight on the
  iris's upper left; the lower lid hinted in O. Brows 3-4 px in a dark hair
  tone, shaped to express. The eyes look at the viewer, about one eye's width
  apart: friendly confidence, never a stare.
- Nose: shadow (O) on its right side and under it, maybe a lit tip; no
  outline. Mouth: lips in H / P; teeth W for a grin; the corners give the
  character.
- Hair and clothes: big readable shapes, 2-3 tones each and a highlight; the
  clothes say who they are. Interior lines in dark ramp colours rather than
  black where possible.
- At 1x each must read at once as that rival: silhouette and colour first.
  Check the context strip of the preview, not only the 6x faces. No orphan
  pixels, no jaggy staircases on curves, no mushy clusters.

## Expressions

- `base` is CALM: relaxed, confident.
- `happy`: smiling eyes (lower lids pushed up, or closed curves) and a big
  open grin with teeth.
- `cross`: brows down hard, eyes narrowed, a frown or gritted teeth.
- Patches: `(x, y, rows)`, at most two per expression (one over the eyes and
  brows, one over the mouth). Letters paint, `.` leaves the base pixel. A
  patch must overwrite everything that changes (paint skin where the base's
  eye pixels should vanish). Keep them small: they cost bytes too.

## The six (keep them recognisable; tools/art/out/rivals.png is the kit's 24 x 24 set)

Rival colour / accent from the kit's roster.

- **VEX** `vex.py` (VIOLET / AQUA), the pool shark: cool, precise, plays the
  safe shot. Sleek violet swept hair with a lilac highlight; dark wraparound
  shades with aqua glints (his eyes stay hidden: he expresses through the
  brows above the shades and the mouth); a dark high-collared jacket with
  violet lapels. A smug half-smile.
- **BLAZE** `blaze.py` (ORANGE / HOT), the bowler: all power, a big hook, a
  big ego. Flame-spiked hair in hot / orange / gold; an orange bowling shirt
  with hot stripes and a white collar; cocky.
- **CHIP** `chip.py` (AQUA / GOLD), the golfer: patient, reads every slope.
  A golf cap or visor (plum crown, aqua band, gold brim); an aqua polo with a
  white collar; a calm, friendly face.
- **LIAM** `liam.py` (HOT / VIOLET), the arcade kid: fast hands, reckless. A
  young face with big bright eyes; a violet bandana or backwards cap; aqua
  headphones over the ears; a hot hoodie; mischievous.
- **NANA** `nana.py` (PEACH / CHROME), the lawn-games grandma: a deadly soft
  touch. Curly white / chrome hair in a bun; round glasses with her eyes
  visible behind them; rosy cheeks (a little H); a plum cardigan with a
  white lace collar; a warm, kind smile; gentle wrinkles.
- **CHAZ** `chaz.py` (GOLD / ORANGE), the gym-class jock and this game's home
  rival: throws hard, thinks later. Short dark hair; a hot headband with a
  white stripe; a square jaw and a thick neck; a gold tank top with orange
  shading over big shoulders; a big confident grin.

## Working

- Your module `tools/art/portraits/<name>.py` defines `paint()` returning
  `{"base": Canvas, "happy": [...], "cross": [...]}`. Import the helpers:

      import sys
      from pathlib import Path
      sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
      import portraits as P        # P.Canvas, P.KEYS, slot constants

  `Canvas.stamp(x, y, rows)` with 40 rows of 40 letters gives full control
  and is recommended for the face; `rect`, `ellipse`, `line`, `recolour` and
  `bevel` help with big shapes. The stand-in there now wraps `_old.py`;
  replace it completely.
- Preview: `python tools/art/portraits.py --one <name> <png in your scratch
  folder>`, then Read the PNG and look hard; it prints the bytes and the
  colours used. Iterate. Never run the generator without `--one` or
  `--sheet` (it writes source files), and edit no other file.
