# CHSports

Shared source for BLSoccer (Soccer) and BLBaseball (Baseball). Hoops
(BLBasket) and Gridiron (BLFootball) started here and now have engines of
their own; Hoops still takes the shared art, sounds and Sizzle setup from
`tools/sports.py`. The history below describes all four as they were then.
Each game remains a standalone Arduino sketch with its own save magic, debug
handshake and config prefix: BLSC and BLBB here.

`Sports.cpp` is a graphics-free, fixed-integer rules engine. Each sport has
its own rules, but both use the same player state, movement, ball rotation,
possession and event interface. `Arena.cpp` renders those events using the
existing CHBalls palette, sphere renderer, six rivals and BLDodge poses.
All live-action timers use 60 Hz logic; celebrations pause the match clock.

Edit these source files, then run `python tools/sports.py sync` from the
repository root. It copies this source, the BLDodge generated player art,
and BLDodge's sound/Sizzle modules into each game's `src/sports`. Do not edit
those generated copies. `python tools/sports.py check` verifies parity.
The independent ball kit still uses `python tools/kit.py sync`. `Arena.cpp`
includes `Logo.h` from the game's own folder: the cover's lettering, written
by `python tools/logos.py`.

The title is the game itself: the computer plays both sides (`titleStart`,
`titleUpdate`) on a seed of its own, chosen so that it opens with a goal or a
home run, through the same `scene()` a match is drawn with. It is silent and
starts from `sports::start`, so nothing carries into a real match.

The copied `tools/tests/test_sports.cpp` is generated from `test_sports.cpp`
here. `chgame test` in either sport runs both rules suites: scoring
boundaries, keepers and turnovers, strikeouts, grand slams, innings (the third
out, the last inning, a walk-off), 48 complete CPU matches with both sides
able to score, and what simple play wins. The built test executable accepts
`trace` or `baseball` for a deterministic event log.

Every game has `tools/scripts/look.txt` (every screen), `title.txt` (twelve
moments of the title), `gameplay.txt` (the README GIF), `perf.txt`,
`prof.txt`, `newcomer.txt` (a first-time player pressing through to the first
action, with the prompts) and `sizzle.txt` (each kind of event's feedback).
A script's driver fails rather than silently accepting a screen timeout.

Debug: `H` state (screen, phase, score, score, clock, inning, half, owner,
event, possession, players 0, 2 and 3's x), `I` camera, `JP[seed]` a match (a
chosen one), `JG` play, `JM` menu, `JT[seed]` title, `JV` view, `JL` the last
second of a 1-0 match, `JO` two out and two strikes in the last inning,
`JR<a><b>` the result of an a-b match, `C 1/0` autopilot, `E n [1]` event n's
feedback (for you, or with 1 for the rival). These hooks do not exist in
release builds.

No hardware upload was performed. Device performance is estimated by the
simulator; real button feel, piezo balance and display timing need a handheld
playtest. The games intentionally simplify sport rules as documented in
their own READMEs.

## Release pass

Hoops' and Gridiron's rules and drawing are gone from this source (about
4 KB of each game's flash). Rules fixed, each with a host test:

- The third out changes sides only after it has been seen; before, the
  fielders vanished during the celebration, and the last out of a match cut
  straight to the result.
- A decided match ends: a rival ahead in the last inning does not bat on, and
  a rival who takes the lead in it wins on the spot.
- A runner who reaches home stops there instead of setting off again from
  third.
- A pass knocked away is BLOCK and a keeper picking up a loose ball is STEAL;
  both were SAVE, so a knocked-away pass read "SO CLOSE!".
- The catcher stands beside the plate, no longer drawn over the batter.

The stands are skipped when the camera is down the pitch, spectators and turf
off to the side are culled, and floor panels are filled as the rectangles they
are: the action view renders in about 12 to 14 ms on average (17 to 21 before),
the same pixels.

## Design and sizzle pass (shared findings)

The four games were put through [docs/design-method.md](../../docs/design-method.md)
and the sizzle pass together, because they share every rule and every
effect; each game's `DESIGN.md` has its own classification, findings and
event table. Evidence is a scratch harness that plays 20 seeded matches per
cell of the real `Sports.cpp` (the "human" is a simple policy, the rival
runs at the kit's skill for each level: 80/110/150 EASY, 130/165/205 CLUB,
185/215/245 PRO) plus the simulator scripts above. The policies: idle, mash
A, hold right + mash A, mash B, the computer's own play ("cpu", an
attentive proxy), "chase" (run at the ball, or at goal with it, mash A) and
"react" (baseball: swing as the pitch arrives, +-150 mm of error).

Shared rule changes (in `Sports.cpp`), each measured before and after:

1. **The ball goes to the nearest player.** Loose balls and passes were
   handed to the first player in reach in team order, so team 0 (yours,
   and the computer playing for you) won every tie: computer against
   computer, basketball finished 60-0 at every level. Now the nearest
   player takes it. After all the shared changes, the same harness: 56-6
   against skill 80 down to 14-57 against 245.
2. **Tackles and steals can miss.** A press within reach always took the
   ball, so mashing A while running at the carrier beat every rival
   (basketball "chase" 80-0 even at PRO). Now a lunge succeeds by the
   rival's skill (yours: 330 - skill out of 256; theirs: skill + 30), and a
   miss leaves the tackler down for 18 ticks ("WHIFF" / "JUKED!"). In
   football only your own presses can miss: the computer's tackles keep
   their old rate, because making them miss doubled the scoring (below).
3. **Passes in flight**: a defender cuts one out only standing in its lane
   (170 mm) as it drops (below 500 mm), and a covered receiver (a defender
   within 420 mm) can have it knocked away by skill. Football keeps its
   old interceptions (reach 330, any height), which hold its scoring down.
4. **Kick-off is free** for 45 ticks (soccer, basketball): no tackles, so
   a first-time player is not robbed on the first touch.
5. **Sudden death ends**: one minute of live play after the clock without
   a score is a draw (football could run 0-0 forever: six of 24 computer
   matches stalled once tackles could miss).
6. Sport-specific changes are in each `DESIGN.md`.

Simple play after the pass (wins out of 20, CLUB and PRO columns): soccer,
basketball and baseball lose to every simple policy (at most 2 of 20);
the host test `policies()` keeps that (12 seeds; at most 2 of 12 at skill
165 and 245) and checks that a newcomer's play beats EASY (skill 80) and
loses to PRO. Football needed its own pass (its `DESIGN.md`): the pick-up
cooldown had shielded every catch and snap for 20 ticks; it now covers all
four sports.

The shared presentation (`Arena.cpp`): the kit's pops replace Sizzle's
particles (`SIZZLE_NO_PARTICLES` comes with BLDodge's `Fx.h`); a prompt over
your player's head says what A or B does now, until you have done it once
(saved per game in the `tips` byte, save version 2); a bobbing arrow marks
your player; scores burst into rainbow pops at the ball with hitstop, shake
and a flash, with more for a streak and the most for your first score; a
shot of yours the rival stops is "SO CLOSE!" (cyan, short, white dots);
small events get one colour and no banner. A fresh save starts at EASY
against NANA.

The courtside art pass adds world-anchored terraces, lit aisles and roof
beams, advertising boards and foreground scorer benches. A lower action
camera looks ahead during possession and briefly moves in for scores;
long passes still widen it, SELECT still exposes the whole field, and the
corner minimap has been removed. Baseball resolutions finish on a player
instead of following a departed home-run ball. Sport details include a
lightning court inlay, flexing dunk rims, goal-net recoil, raised football
uprights and calm clay basepaths. Flight ribbons, floor impacts and crowd
reactions are tied to the current play. No simulation rules changed.

Final simulator evidence for this pass: each game's
`out/depth-sports/final/sheet.png`, `out/depth-sports/sizzle/sheet.png` and
`out/depth-sports/perf`; the README gameplay GIFs use the same build.
After the pixel-line pass, the four release images are 47,368–47,380 bytes, with 15,072 bytes of static
RAM and both save pages preserved. Rendering is measured in the simulator;
the handheld still needs a visual and timing check.

Secondary field markings use uniform `stroke::DOTS` across their whole
length. Crowds have uneven spacing, empty seats and varied silhouettes;
football end zones use clean team-colour trim instead of diagonal stripes.
The corner minimap is removed; SELECT still opens the full-field view.
The live geometry, bases and key play indicators stay accurate. See
`out/finish-look` and `out/finish-perf` in each game for current captures.

## Closer action camera and sprite export

The action view now uses a 3000 base scale (previously 2050, about 46%
closer) and a 45-degree pitch. The field extends beyond the viewport in
both directions. Vertical tracking can follow the near sideline as well
as the far field, and includes ball height when framing airborne plays.
Long passes widen the lens; scoring pushes to 3250. Baseball retains its
pitcher/batter setup and returns to the runner after a home run. SELECT
still opens the unchanged full-field view.

`python tools/tests/sports_camera.py` runs 2,160 simulator ticks per game,
checks meaningful vertical travel and close framing, and checks that
redrawing cannot advance camera smoothing. Debug `I` reports camera x, y
and scale. Captures and measured ranges are in each game's
`out/camera-tracking/`; screen-flow captures are in `out/camera-close/`.
The shared rules suite passes with zero failures. Release images measure
47,052 B (soccer), 47,056 B (basketball and football), and 47,064 B
(baseball), with 15,072 B static RAM each. The four README GIFs have been
refreshed. Simulator checks do not replace handheld timing/playtesting.

`python tools/sports_sprites.py` exports the actual packed sprite bytes:

- [Labeled sprite sheet](../../docs/sports-sprites/sprite-sheet.png)
- [Transparent native-resolution atlas](../../docs/sports-sprites/atlas.png)
- [Asset rectangles, sources and sharing inventory](../../docs/sports-sprites/manifest.json)

The 21 used sprites come from shared source: nine 13x18 player poses
from Dodgeball, six 24x24 rival portraits from the CHBalls kit, three eye
patches and three mouth patches. Seven poses and all portraits/patches are
used by every sport; `WIND` is used by basketball/soccer and `DODGE` by
football. Player jerseys, shorts and hair are
recoloured at runtime; opponents are mirrored. The `HIT` art is the sports
engine's `HURT` pose. Football helmets, baseball caps/bats, soccer kick
legs, balls, crowd members, field furniture and effects are procedural
drawing, not separate stored sprites. The unused `SIT` pose, copied 40x40
portraits and two unused small mouth patches are excluded from the atlas.

To apply pixel edits to `docs/sports-sprites/atlas.png`, run
`python tools/sports_sprites.py --import-atlas`. This validates the palette
and transparency, saves indexed overrides in `tools/art/sprite_edits.json`,
regenerates the original art recipes, checks the packed pixels against the
edited PNG, and syncs both shared libraries. The atlas itself is preserved.
Normal export refreshes the labeled sheet and manifest without replacing
an existing atlas; `--export-atlas` explicitly recreates it from packed art.

The current edits change THROW (restored to its 13x18 frame), HIT,
CHEER and all six small portraits. Player poses reach Dodgeball and the
four team sports. Small portraits are displayed by 15 games; all 18 carry
the shared kit source. Golf uses separate art, Pinball bakes the kit art
into its SD pack, and Dodgeball keeps its separate 40x40 portraits.
Painted eyes are preserved using the existing
baked-eye mask, while mouth expressions remain animated. Sports cover
recipes also use the edited poses.

Atlas-edit validation: all 18 release builds fit the 50,432-byte image
limit and their RAM budgets (largest image: Pool, 50,352 B). The 16 games
that display these resources pass their `look.txt` screen checks and have
refreshed gameplay GIFs. The import verifies every opaque pixel and alpha
value against the packed sprites; the original edited atlas remains
byte-for-byte unchanged. Logs and results are in `out/atlas-validation/`,
with captures in each affected game's `out/atlas-edit/`.

The replacement throw and corrected Blaze eyebrow are imported into the
same indexed overrides. The 13x17 throw attachment gets one transparent
top row to keep its feet anchored in the 13x18 frame; edge-connected white
clipboard backgrounds become transparent while white shoes/collars remain.
The current roster names are Vex, Blaze, Chip, Liam, Nana and Chaz. Stable
numeric IDs and historical asset symbols/filenames preserve saved rivals.
Golf's SD roster and Air Hockey's watch-mode labels use the new names too;
the golf score term "BIRDIE!" remains unchanged.
