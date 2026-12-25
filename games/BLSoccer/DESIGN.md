# BLSoccer: design review

A compact pass of [docs/design-method.md](../../docs/design-method.md).
Soccer shares its rules engine and presentation with Baseball (and, when
this was written, with Basketball and Football); the shared findings, the
harness and its policies are in
[CHSports](../../libraries/CHSports/README.md#design-and-sizzle-pass-shared-findings).
Harness columns are the rival's skill: 80/110/150 (EASY), 130/165/205
(CLUB), 185/215/245 (PRO); cells are wins of 20.

## 1. Classification

| | |
|---|---|
| Core verb | run the marked player; shoot (tap or hold A) or pass (B); tackle |
| Structure | simultaneous real time, 4 on 4; 90 s of live play, then next goal wins (a minute, then a draw) |
| Skill vs chance | skill: where you shoot from, when you pass, chasing; chance: the shot's height in the goal mouth, tackles |
| Head vs hands | mostly hands; when to pass |
| Competition | symmetric; the rival's team is a real opponent |
| Play type | agon, arcade sport |
| Key moments | the goal; a steal; the keeper's save; beating the keeper late |

**Intent.** Grab the ball, burst past a defender and smash it past the
keeper; the stadium erupts when it goes in.

## 2. Findings (before the changes)

| Question | Answer | Evidence |
|---|---|---|
| Simple play loses | yes | idle, mash A, right + A, mash B: 0-8 of 20 at every level |
| Rivals form a ladder | **no** | the computer playing for you won 20 of 20 at every level (47-0 against PRO); "chase" won 3 of 20 at EASY but 18 at PRO (inverted) |
| Is the first touch fair (Accessibility) | **no** | at the kick-off the carrier is tackled within a few ticks; an A pressed in the first 15 ticks of "GET READY!" was dropped |
| Knowing what to do | partly | the bar under the pitch lists the buttons; nothing near the player; the "you" marker was a 5-pixel dash |
| Strongest feedback on the goal | partly | rainbow banner, Sizzle stars at a fixed point (64,65), not at the ball; a rival goal got the same |
| Every failure readable | partly | a saved shot showed "DENIED!", the same word as your keeper's save |
| No dead time | yes | GET READY 80 ticks (A after 15), celebrations skippable after 45 |

Causes for the ladder: team order won every contested ball, and every
tackle in reach succeeded (CHSports shared changes 1-3).

## 3. Revision log

1. Shared changes 1-5 (nearest player takes the ball, tackles can miss,
   passes in lanes, free kick-off, sudden-death draw). *After:* the
   computer for you wins 19 of 20 at EASY falling to 0 of 20 at PRO;
   "chase" wins 11 of 20 against EASY-far and 0-1 from CLUB up; every
   simple policy still loses (0-4 of 20). Kept.
2. Goals per match (the host test's 24 computer matches) fell from about
   41 to about 26; kept, a goal still comes every few seconds of live play.

Unresolved: the default "chase" newcomer loses to EASY-home (BRICK, skill
150): 0 of 20. A fresh save therefore starts against NANA (skill 80).

## Sizzle pass

Particles are the kit's pops (Sizzle's are off). Events, as `Arena.cpp`
shows them:

| Event | Pops | Other feedback |
|---|---|---|
| Your goal | RAINBOW burst + ring at the ball (14 + 3 a streak goal, up to 26 dots); first goal ever: "FIRST GOAL!" and a rainbow fountain | rainbow banner, hitstop 8, shake 18/4, flash, ROUND pitched up a streak, LED triple (party on the first), "x2 STREAK" float |
| Rival goal | small RAINBOW (8) | red banner, hitstop 4, shake |
| Win (result) | RAINBOW fountain (30) | strobe, WIN, LED party |
| Your shot saved / wide | white burst (8) | "SO CLOSE!" cyan banner, short (36), CATCH |
| Steal / tackle; a pass knocked away ("BLOCKED!") | aqua (yours) or hot (theirs) burst of 9 | gold banner (red for theirs), hitstop 3, shake 8/2, HIT |
| Keeper save (yours) | white burst | gold banner |
| Time up in open play | | "FULL TIME!", whistle, 75 ticks before the result |
| Shot | orange burst, 4 + charge/8 dots; trail of orange dots in flight | POWER pitched by the charge; a held shot shakes |
| Pass | 3 white dots | THROW |
| Lunge misses | 4 chrome dots, "WHIFF" (yours); 6 gold, "JUKED!" (theirs) | DENY / DODGE |

Newcomer findings (simulator, `tools/scripts/newcomer.txt`, frames in
`out/newcomer`):

- **Time to the first action**: before, A,A,A,A with the versus card
  holding 21 ticks and an early A at the kick-off dropped (then 80 ticks of
  GET READY); the first touch was usually stolen. After: the versus card
  takes A after 8 ticks, an early A waits for the kick-off (16 ticks), and
  nobody may tackle for 45 ticks: about 27 ticks from the title press to
  running with the ball.
- **Prompts**: "A SHOOT" over your player until your first shot; "CHASE!"
  when the rival has the ball far away, "A TACKLE" near it, until your
  first steal. A bobbing arrow marks your player.
- **Forgiving start**: fresh save EASY against NANA (was CLUB against
  BRICK, skill 205 against 80).
- **Losing**: the result says "SO CLOSE!" for a one-goal defeat; A replays
  after 30 ticks (was 40).

Kept and reverted: none of the presentation was reverted. The rule work
that was reverted is in the football and CHSports notes.

Playtest: is the kick-off grace (45 ticks) long enough to feel, short
enough not to be exploited? Does "WHIFF" read as your fault?
