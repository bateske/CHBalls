# GRIDIRON (BLFootball): design

The third football, titled GRIDIRON since step a (the folder, the ID BLFT,
the save magic and the debug id are unchanged). The first was a side-on arcade game on the shared
CHSports engine. The second, BLGridiron, was a full simulation from the SD
card that ran out of flash. This one keeps what Gridiron taught us (the
vertical field, the camera, data-driven plays, real downs) and makes every
play a ten-second minigame. The zoom pass turned it a little into a ball
rolling game: every man is a heavy ball, B taps are the gas with no meter,
and a breakaway rolls through the end zone into the wall behind it.

## The loop

Call (2 s), then the snap, the action (4-6 s), the whistle and the
aftermath (about 1 s), then the result splash (1-2 s).

1. **The call: rock, paper, scissors with hidden information.**
   - Offense: PASS, HANDOFF or QB RUN. Defense: CLOSE, DEEP or RUSH.
   - The reveal shows both calls and who read whom.
   - The matchup tilts the play; it does not decide it. It sets:
     - how fast the defense reads the play (`react`);
     - how quick the coverage is;
     - the sack clock;
     - whether a blitzer is already in the backfield;
     - how often a CPU carrier jukes (more when his call won).
2. **The pass.**
   - No strip and no words at the bottom: the cues on the field are the
     selector. A small D-pad at the bottom centre flashes its DOWN key
     (white and chrome) to say the back is a pick too; gold while he is.
   - The D-pad picks him and A throws. The pick is the most
     obvious thing on the screen: he is drawn on a gold outline and strobes
     white, four lock-on corners breathe round him, a 2x arrow bobs over
     him (an inked triangle at his side when he is close to the passer or
     under the score bar) and the aim arc marches to him from the
     passer's hands: the throw's parabola, lifted as the ball would fly
     (6.4 px a whole 5 yd of the throw), its dots 3 px and white near
     the top (nearer us), 2 px gold, 1 px orange at the ends, its shadow
     dotted on the turf under it; the others' key boxes go CHROME. Off screen, his edge box
     strobes white.
   - The ball grows with its height (1.6x off the hand, up to 3x at a
     bomb's peak); from 2x up (near the top, nearest us) it is the big
     ball, twice the art (laces and stitches) at half the scale, so it
     zooms at us and away again with no jump (a high kick too, tumbling
     square on and end on). It spirals end on or side on, and trails its last 16
     places along its arc with depth: 3 px thick and white hot where it
     flew highest, 2 then 1 px and a shade dimmer toward the ends of the
     flight, fading to plum down the tail; its shadow dotted on the turf
     under it (a kick's trail the same). The
     camera leads it by a quarter of its height. Our long pass (30 ticks or
     more) plays its last 10 ticks at half speed into his hands.
   - The sack clock runs along the bottom edge (a bar under the D-pad); B tucks it.
3. **The run: the ball and the dive duel** (below). Every man rolls like a
   heavy ball with momentum. Steering bends your path; tapping B is how you
   GO (free, unlimited, to a very high VMAX). Press B on a diver's click to
   juke him, roll a long arc for the drift and its boost. A does nothing
   while you carry. The camera cuts to whoever has the ball.
4. **Defense.**
   - You are the man the call features (the linebacker on CLOSE and RUSH,
     the safety on DEEP and kicks), from the snap.
   - Tap B to close. A yellow triangle stands over the carrier within 5
     yards; dive (A) when it flashes white with an "A" (1 to 2.2 yards) for
     a perfect hit. A miss leaves you on the turf, and you take over the
     next man.
   - Mash A to get out of a block. There is no swat.
5. **Kicks.** One meter. Stop the sweeping needle with A; the top notch is
   the perfect kick (the meter goes rainbow and KICKP rings: no banner).
6. **The hit and the pile** (below): every tackle is staged in four beats,
   and the tackling side piles on.

A masher still plays. If you don't touch the D-pad, your man runs his job.
A throws to whoever is open and dives at the carrier.

## The dive duel

The old tackle was a proximity check: every defender within 2.5 yards
lunged on the same tick and a hit inside that range was close to certain.
Now each dive is a duel the runner can read and win.

1. **SET (the wind-up).** The defender plants in the LOAD crouch (under a
   "!" when he is coming for your carrier) and aims where the carrier will
   be when they meet (a rookie under-leads). The wind-up lasts
   `setT = 22 - skill x 2/3` ticks: 19 against the Rookie BOLTS (skill 5),
   16 on Pro (9), 14 on All-Pro (13). For its last 6 ticks the aim is **locked**: on
   your carrier, the click (LOCK), the diver strobes white, the "!" is
   outlined white and a gold B button over your man rings down the window.
2. **AIR.** 20 ticks off the turf, lifted up to 5 px over his shadow,
   gliding out (fast at the launch, slow at the end). His hands are live
   on air ticks 2 to 17, a step ahead of him (1.25 yards for the CPU's
   divers, 1 yard for yours). No steering once he is in the air.
3. **SKID, GROUND, GETUP.** A miss lands him on his belly: 10 ticks of
   skid, `46 - skill` ticks on the turf, 10 to get up. About a second out
   of the play, which is the price of a miss.

**The token.** Dives do not all come at once. The best-placed free
defender gets the next SET; the next waits `24 - skill` ticks (at least 10,
longer than the 8-tick window, so two of a side's windows never overlap).
At most one diver comes at a time from a Rookie side, two from Pro and
All-Pro (three of those in the red zone, 20 yards from the goal). The rest
circle as **sharks**, 2.5 yards off his flank, coiled for their turn; a man
behind the carrier keeps running him down. A man running into a coiled defender makes him go at once (point
blank, with no window), and nobody runs through a man standing in his way
(an arm tackle within 0.7 yards). No SET for 6 ticks after a catch or a
handoff.

**The CPU's carriers** juke too: on a wind-up a CPU runner sometimes plans
a juke around the lock (a good one in the window, a rookie early or late),
more often when his call won the matchup. (The QB's hot read is gone: with
the human really the linebacker, it never fired in a human game.)

## The ball, B and the drift

Stolen from BLMarble: every man (yours and the CPU's) is one velocity
vector that the turf grips, so he keeps his momentum.

- **The law** (`move()`, every man not in an act). T is the velocity he
  wants (toward his goal at his top speed, eased inside ARRIVE, 1.5 yards).
  Each tick he takes 1/GRIP of the gap to it (GRIP 20 for you, 12 for the
  CPU: both heavy; the last bit under GRIP at once), at most CAP a tick:
  the friction circle. Your CAP is 12 + speed rating + |v| / 40 (it grows
  with speed, so a run at 2,000 still turns, on a radius of about 14
  yards); the CPU's is 20 + speed, and its men burst from a standstill (the
  cap up to x2, none at top speed). A juke's cut digs in (GRIP 4, CAP x3,
  top x5/4 for 12 ticks). Steering alone takes you to 90 % of top speed in
  about 50 ticks.
- **The keep** (your man only, not while downed, stunned, engaged or
  held). What he has he keeps, the pad's way, less 1/DRAG (96) a tick, up
  to VMAX (2,048: 3.6x a QB's run, half a yard a tick). With the pad
  within 90 degrees of his run the turn keeps his speed (the turf turns
  him, it does not brake him); against it he brakes at CAP (2,000 to 0 in
  about 28 ticks). So the pad mostly bends his direction, and taps are
  what make him GO.
- **Facing** is the intent leaning into the turn (`faceTo(2T - v)`, with an
  eighth of hysteresis): pressing across your run shows the side pose while
  you slide on. Presentation only.
- **The tap: the gas.** B is a kick of TAP_V (256, 45 % of a run) the way
  he faces (the pad; let go, his run), at most one every TAP_CD (10)
  ticks, and free: no meter, the infinite mushroom (the meter was cut).
  Tapping every 10 ticks from a standstill: 748 at 30 ticks, 1,500 at 90,
  1,849 from 150 on (peaks of 2,027 after each tap): about 60 yards in
  three seconds. The zoom rises with his speed (BOOST under 900, ZOOM2 to 1,400,
  ZOOM3 above) and so does the sizzle at his hip, in tiers from 560 and
  every 400 after: sparks every other tick; every tick, gold; a dot thrown
  back; rainbow; at VMAX bigger dots that last longer. Standing still a
  press does nothing.
- **The juke: B on the click**, with a diver coming at your carrier. It is
  a cut along the pad (or square away from where his dive lands) of
  JUKE_V (560). What it does depends on when it lands:

  | B lands | Result | Next juke after |
  |---|---|---|
  | In the window: his locked wind-up (the click), or his first 2 air ticks | He is beaten for sure (the ANKLES sound): a 3-tick freeze, then 16 ticks of slow motion while he flies past | 10 ticks |
  | Late (later in the air) | Only the cut: he may still get a hand on you | 20 ticks |
  | Early (before the lock) | **Nothing but a tap**: no cut, and the juke waits | 30 ticks |

  The rule to teach: tap to GO, stop at the "!", B on the click. A
  masher pressing B every 4 ticks at a diver is tackled every time (50 of
  50 in the test) and never gets ANKLES: free taps changed nothing there.
- **The drift** (yours only). Your slip is your speed across the way you
  want to go. At DRIFT_SP (320 a tick) or more, an arc 25 to 104 degrees
  off the pad's way charges, a tick at a time to CH_CAP 48: the shoes
  screech (every 8 ticks), a clod flies off each shoe every tick, thrown
  far out to the outside of the slide, cartoon style, and left behind: on
  along his run at only 1/12 to 1/3 of his speed, from 4 px behind his
  shoes, out sideways at 1.25-3.2 px a tick, kicked up on an arc that lands
  as it dies (AQUA and SURF_LT). Nothing is ever drawn ahead of him, at any
  speed (the old throw, 3-6 px a tick along his run, outran him from about
  1,900 and fanned out in front of him like a shockwave cone). And the
  braced pose. At
  CH_MIN 24 the ting, a rainbow puff, the dust turns rainbow and the pose
  judders. Lining up (under 15 degrees), letting go, a cutback (the arc
  swapping sides) or a B tap fires it: the boost, a push of CH_V (4) x the
  charge the way you want to go and top x5/4 for as many ticks, with a
  rainbow burst and trail. Past 104 degrees (a brake) the charge is
  lost. A held 90-degree snap only reaches 23 (no boost); a U-turn rolled
  a step every 12 ticks reaches the cap, 48, and comes out at about 126 %
  of top. A tap fires a charged drift (it no longer zeroes a charging
  one). So a cut costs a third of your speed for a moment, and a long smooth
  arc round a man pays it back with interest. A CPU carrier on a hard cut
  (slip 40 and up) shows green dust too; the CPU never boosts. The green
  is a skid (step a): only on a tick his run itself turns, its velocity
  pushed sideways by 1/32 of his speed (about 2 degrees) or 12 a tick,
  the less (a fix: the heavy breakaway turns under 2 degrees a tick, so
  an angle alone missed his hardest cuts), so every cut or arc throws it
  from its first tick at any speed, and speeding up or braking along his
  line or a tap's kick never do (the sizzle and the boost's rainbow are
  unchanged). The charge itself is unchanged.
- In the pocket, B tucks the ball (the QB becomes a runner).

## The hit

A dive that reaches the carrier is a tackle of one of four tiers, set by
how hard they met (the closing speed):

| Tier | When | CPU v CPU share | Pile | Sound (no words) |
|---|---|---|---|---|
| 1 wrap | slow closing, or an arm tackle | about 70 % | 1 | TACKLE |
| 2 big hit | closing speed from 926 (units a tick) | about 25 % | 2 | BIGHIT: a crack and two thuds |
| 3 crush | closing speed from 996 | about 6 % | 3 | CRUSH: a crackle and two booms |
| 4 perfect | your dive from the white triangle | | 3 | PERFECT: the crush, then a chime climbing C-E-G-C |

**The flight.** How far the victim flies is set by the closing speed
alone (`hit()`, deterministic: no roll), so a head-on hit at full tilt
sends him flying and one from behind at matched speed barely moves him.
The knock is `closing x 9/16`, at least 420 / 560 / 720 for tiers 2 / 3 /
4 (a sack, a forced tier and the perfect hit always fly), at most 880 (1.4
px a tick), along 3 x the hitter's momentum + the victim's own (a sacked
QB goes straight back). He is in the air `knock / 48 + 6` ticks (at most
20), up `knock / 80` px, with no friction; from a knock of 256 he turns
head over heels a quarter every 3 ticks and lands on a lying quarter (a
thump, a groove in the turf); after 9 or more air ticks he hops once (6
ticks, half speed, a quarter of the lift), then skids at 13/16 to his rest
point, which `hit()` stores (the pile's spot and the camera's aim).
Measured (`flightTest`, px; a man is 12 wide):

| Closing speed | 150 | 600 | 920 | 1250 | 1650 |
|---|---|---|---|---|---|
| tier 1 | 1 (the tackler rides him) | 8 | 16 | 25 | 35 |
| tier 2 | 13 | 13 | 16 | 25 | 35 |
| tier 3 | 20 | 20 | 20 | 25 | 35 |
| tier 4 (perfect) | 29 | 29 | 29 | 29 | 35 |

Under a knock of 256 the tackler rides him down, glued a third of a yard
behind; above it he goes down where they met. A body stops at most 3 yards
past the sideline (on the track, on screen).

- A sack is at least a big hit, one tier harder from the passer's blind
  side, and gets a pile of 3.
- A strong runner sometimes bounces off a wrap or a big hit (an arm
  tackle often): the BREAK sound (a boing up) when it is you, BOUNCED (a
  boing sagging down) when your hitter is the one on his back. No words
  float over the play: every such event has its own sound (NOTES, "The
  sounds").
- Fumbles only on big hits and up: about 1 % of tackles.
- **The four beats.** Anticipation (the wind-up, the lock, the dive in the
  air), contact (hitstop 3 / 5 / 8 / 10 ticks by tier, 2 more on a sack;
  the victim flashes white, the hitter too on the harder hits; a
  star-shaped spark that breaks outward; a smash frame, the field turned to
  a silhouette, on crushes, perfect hits and sacks when you are in it),
  reaction (the flight above; turf and dust fly and stay on the grass),
  and the aftermath
  (the pile, the scuffs on the turf, everyone else pulling up to look).
- Your side made the hit: gold sparks (and on the harder hits a light
  pulse of the grass). Your man was hit: hot sparks, he flashes hot, a dark
  pulse. A hit between two CPU men is held to tier 2's show (no smash
  or shake, the BIGHIT sound at most, at most 4 ticks of hitstop).
- The camera aims at the victim's rest point from contact and moves onto
  him once he lies; it kicks along the knock (a thud and a wobble back);
  the screen shakes only on crushes, perfect hits, sacks and fumbles.
- The result never moves: the spot is fixed at contact (`end`, `endX`,
  `endY`), and everything after the whistle (`settle()`) is cosmetic and
  deterministic.

## After the whistle: the dogpile

- The tackling side piles on: up to the tier's pile (above), one man
  every 8 ticks from 6 ticks after the hit. The pilers are chosen by their
  distance to the victim's rest point (where he will lie, not where he was
  hit): the nearest free man of that side close enough to land in time (6,
  4.5 and 3 yards for the first, second and third); never your man, never
  a man still blocked.
- A piler runs in (a ball, like everyone), loads 2.5 yards from the rest
  point (the same crouch as a dive's tell), and dives onto his slot beside
  or behind the victim, a layer higher than the last (a thump, and the
  camera nods). A victim who flew away from the tacklers gets no pile.
- The whistle waits while the victim is in the air and for the pile to
  land: at the earliest 18 ticks after a tackle, at the latest 56. With
  nobody down (an incompletion, a touchdown, out of bounds) it goes at
  once.
- **The late hit.** When you are the one tackled, the last man of the pile
  comes 18 ticks late one time in two. He lands after the whistle: the LATE
  sound (a thud and a low two-note referee's buzzer) and a nod of the
  camera, no words. No flags in Blitz Night.
- Slow motion: a perfect hit settles at half speed for its first 56 ticks
  (to S28: the flight and the hop), a sack of your QB for 32, a perfect
  juke for 16 after its freeze, a touchdown glides over the line for 36,
  our long pass's last 10 ticks. Presses during slow motion are kept for the next tick
  that steps.
- A skips the aftermath from 24 ticks into the whistle.

## The end zone and the wall

The touchdown is scored when he crosses (the rules: `end`, `endX`, `endY`
fixed there); everything after it is `settle()`, cosmetic and
deterministic, and never moves the spot or the score.

- **The roll.** The scorer keeps his momentum: above ROLL_SLOW (300) he
  loses only 1/64 a tick, under it 1/16. The pad does nothing after the
  whistle. A scorer at a run's top speed (566) rolls about 5 yards deep
  and stops by S65; the spike waits until he stands still, where he stops.
- **The wall**, 3 yards past each end line (where a body is clamped
  anyway): a padded HOT wall with a white edge on the field side, the
  width of the field and the tracks. The camera may go 8 yards past the
  end lines, so it is in view as he rolls in.
- **BLAMMO.** Into the wall at WALL_V (300) or more he bounces off (a
  quarter of his speed back, plus a kick) on the hit's flight: head over
  heels, the thump, the hop, and he lies there (no spike). That takes about
  1,150 or more at the goal line: twice a run's top speed, so only a tapped
  breakaway slams. On top of the normal TOUCHDOWN!: a 6-tick freeze on the
  smash frames, a gold star at the wall, a big shake, the wall strobing
  white, the kick away from it, sparks, a rainbow burst and a fountain, the
  BLAMMO sound (a crackle, three booms, a whoosh, a fanfare: the word is
  gone, TOUCHDOWN! keeps the banner). RESULT holds while he moves and for
  the slam's 60 ticks. Slower, he stops at the wall softly.
- The CPU never taps, so it never slams: a CPU return or pick-six rolls
  deep and stops.
- **The art.** Each end zone is its team's dark step (PLUM for the BOLTS,
  VIOLET for the NEON) with the team's name once, huge: the 3x5 font with
  each pixel a block about 17-22 px wide and 10 tall, so the name is 50 px
  tall and about 330 wide, nearly the whole zone. It is a 50 % checker of
  NIGHT, no shadow, the checker anchored to the turf's pixels so it rides
  with the field; drawn after the turn, so it reads upright on defense too.
  At 6.4 px a yard you only ever see a letter or two of it: big and quiet,
  part of the ground. The goalpost on each end line: the post from its
  base on the line to the crossbar 7 px out, the uprights 16 px on from
  its ends leaning away from us, drawn three times for depth (an ink
  shadow 2 px down-right, the orange side 1 px, the gold face).

## Sounds, not words

No words float over the play. The callouts (TOSS!, JUKE!, ANKLES!, BOOM!,
CRUSH!, PERFECT!, BROKE!, BOUNCED, MISS, LATE HIT!, SWAT!, the BLAMMO!
banner and the kick meter's PERFECT!) were for the developer; on the
device each event is its own sound instead, distinct enough to name with
your eyes shut: the throw's rising whirr, a juke's zip, the perfect
juke's double zip and ta-DING, the big hit's crack-thud, the crush's
crackle and booms, the perfect hit's crush and climbing chime, a broken
tackle's boing up (a boing sagging down when it is your hitter who
bounced), the late hit's referee's buzzer, a missed dive's slide whistle
and plop, the wall slam's crackle, three booms, whoosh and fanfare, the
perfect kick's thoomp, zing and three dings, the drift's launch whoosh
(NOTES, "The sounds", has the notes and the ids). The banners that say
what happened to the game stay: TOUCHDOWN!, SACK!, FUMBLE!, PICKED!, 1ST
DOWN!, IT'S GOOD!, NO GOOD, GOOD!, SAFETY!, ON DOWNS, and so do the
prompts (A: HIKE, KICKOFF: A!; the CPU's HUT... HUT... and the pass
strip's words are gone).

## The world

- **The field.** A full 120 x 53 1/3-yard field. Your side is always at
  the bottom: on offense (and kicking off) you attack up the screen; on
  defense, and receiving a kick, the view turns 180 degrees about the
  camera (step c, Field.h `flip`), so the offense comes down the screen at
  you and your return runs up it. Everything turns with it (the turf, the
  men's facing, the ball's trail, the cues, the pops, the edge arrows); the
  end zones' names still read upright, the HUD and the prompts never move,
  and the D-pad is mirrored with it (up is up the screen). A turn between
  plays comes in behind the wipe. The camera shows 20 yards across (6.4 px a
  yard), always: the wide view is gone (the dust, the flights and the
  triangles are drawn for this view). The line of scrimmage (white / aqua)
  and the line to gain (white / gold) blink in phase during SET and LIVE.
  An off-screen receiver gets an edge arrow, and so does your own man.
- **One picture** (step j). Every layer (the turf's flecks, the yard lines,
  the hashes, the numbers, the sidelines, the men, the ball, the cues and
  the pops) is its own world pixel less one whole-pixel camera, turned
  from the true one once a frame, so when the camera steps a pixel they
  all step together (before, each layer rounded on its own and crossed its
  pixel on a different frame). The whole-pixel camera keeps the man it
  rides steady against the screen. The follow camera glides only on the
  ticks the play steps, so in slow motion the turf and the men move on the
  same frames. tools/jitter.py checks it frame by
  frame (NOTES).
- **The teams.** Five a side:
  - Offense: center, QB, back, two receivers.
  - Defense: lineman, linebacker, two corners, safety.
- **The players.** Big-helmet chibis, 12x16, built from parts (helmets,
  bodies, overlays) placed per pose in `tools/sprites.py`, flipped for the
  left-facing and tumbling poses and recoloured per team.
- **You vs the BOLTS.** You are the NEON (aqua and violet), the CPU the
  BOLTS (hot and night); the HUD reads YOU and CPU. No rivals: the level
  alone sets the BOLTS' side, {speed 7 + 2L, power 6, skill 5 + 4L}
  (Rookie, Pro, All-Pro: L 0-2; yours is {9, 8, 10}), and with it how
  sharply they read you, how quickly they wind up and how many come at
  once. They learn your habits and call against them.
- **The title** is a live game of the CPU against itself (PASS v CLOSE, QB
  RUN v RUSH, HANDOFF v DEEP, PASS v RUSH in turn, silent) under a dimmed
  band with the cover's lettering (`Logo.h`) and PRESS A: the
  play's own drawing, the drift dust, the boosts and the hits, for almost
  no code, in 7-12 ms a frame (the spinning ball it replaced took 45-60).
  The menu is LEVEL / QUARTERS / SOUND / PLAY!, and PLAY! goes straight to
  the opening kickoff behind the wipe.

## Budgets

- Flash: 50,356 B of 50,432 B (76 B spare) after step u (the strip and
  the CPU's HUT plate out, the D-pad's DOWN key and the big ball in: +184;
  the big ball's code and art about 190, the pad about 130, the strip's
  removal gave back about 130). 50,172 B at the end of the GRIDIRON
  pass. Step a removed the perspective experiment (-864 B), made the green
  dust a skid and titled it GRIDIRON (49,276 after its fix); step b's arcs
  took 220, step c's turned defense 420 (+32 in its fix), step d's end
  zones 224. The pass's own gate was 50,182: 10 B were left, so the post
  collision (about 120-160 B) is not built. The zoom pass ended at 49,564
  (the rivals, the title ball and VERSUS cut, -3,320 B, paid for the
  cinematic pass, the heavy ball, the wall and BLAMMO); a review took 52,
  the jitter fix 112, the words' removal gave back 508; the perspective
  took 912 (step p) and went in step a (the user: not worth a kilobyte
  against gameplay).
- RAM: 15,308 B of 18,416 B (the pop pool holds 80 dots; the ball's trail
  and the board's scaled sprite path).
- Frame time (estimated): every view averages under 16.7 ms; the slam's
  first 30 frames are the heaviest at about 12 ms (14-19 on a busy host;
  NOTES, "Frame times").
- No SD card.

## Cut, and why

Cut in the zoom pass (NOTES.md has the bytes each saved):

- **The rivals**: the portraits, the barks (the trash talk), the roster,
  the menu's rival item, `Save.rival` (save VERSION 3). The user asked for
  it to buy the cinematic passes; the CPU is the BOLTS, its strength the
  level alone.
- **The VERSUS screen**: with no portrait it was a hint and a wipe; the
  HUD's 1&30 says the hint.
- **The spinning title ball** (TitleBall.inc and its leather palette):
  45-60 ms a frame; the live title replaced it.
- **The tap meter** (`turbo`, the bar under your man): taps are free.

Cut in the tweaks pass (step t, -508 B):

- **The words over the play**: every floating callout, the BLAMMO! banner
  (and the second TOUCHDOWN! under it) and the kick meter's PERFECT!.
  The user's call: they were for the developer; the sounds above replace
  them.

Cut in the trims-and-the-ball pass:

- **A while carrying**: the carrier's own dive and the lateral. A masher
  tackled himself 30-37 times a game, and sideways + A fought the drift.
  A now does nothing while you carry.
- **The swat** (A near a ball in the air) and **the CPU QB's hot read**:
  both only worked because of the snap bug (you were the lineman); with
  it fixed the swat became an exploit at the release.
- **The wide view** (SELECT, the pause menu's VIEW): the pause menu is
  RESUME / QUIT (SELECT does nothing).
- **Hold-B turbo**: replaced by the taps (now free).
- Dead data: wins and losses per rival, dead events, `E_KICK_DEAD`,
  `Game.plays/tds`.
- The stands' fans and `field::crowd()` (fallback F1, to fit the drift).

Cut in step a:

- **The faux perspective** (step p: the rows bunched toward the top, the
  lengthwise lines converging; SELECT toggled it): -864 B. The user liked
  it, but it was barely perceptible (the point) and a kilobyte is worth
  more to gameplay now. The step j fix (one whole-pixel camera a frame,
  the follow camera frozen with the play) stays; tools/jitter.py: 0
  mismatches.

Cut, or left out, in steps b-d:

- **The end zones' repeated names** (three, with an ink shadow) and the
  PLUM diagonal stripes: one huge dithered name took their place (the
  stripes were invisible on the BOLTS' PLUM). The library's dither
  (gfx_dither) was tried for it: +724 B and 296 B of RAM, so the name
  writes its checker into the framebuffer itself.
- **Front poses for the turned view** (a throw and a kick facing us): the
  pose table is full; turned, the throw draws as the catch and the kick as
  the run toward us.
- **The post collision** (a scorer rolling into the goalpost's base is
  knocked down, the post blinks rainbow, its own sound): wanted, low
  priority, about 120-160 B; the pass ended 10 B under its gate.
