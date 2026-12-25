# BLBaseball: design review

A compact pass of [docs/design-method.md](../../docs/design-method.md).
Shared findings, the harness and its policies are in
[CHSports](../../libraries/CHSports/README.md#design-and-sizzle-pass-shared-findings).
Harness columns are the rival's skill: 80/110/150 (EASY), 130/165/205
(CLUB), 185/215/245 (PRO); cells are wins of 20.

## 1. Classification

| | |
|---|---|
| Core verb | time the swing (A) as the pitch reaches the ring; pitch and place it |
| Structure | alternating halves; three innings (extra innings to six), three outs, automatic runners |
| Skill vs chance | skill: swing timing, steering the hit, pitch choice; chance: the computer's swing, fielding |
| Head vs hands | hands at bat; head on the mound (type and lane) |
| Competition | symmetric |
| Play type | agon, arcade sport |
| Key moments | the crack of a clean hit; the home run; striking out the side |

**Intent.** Wait for it, wait for it, CRACK: watch it fly over the wall.

## 2. Findings (before the changes)

| Question | Answer | Evidence |
|---|---|---|
| Simple play loses | yes | idle, mash A, right + A, mash B: 0 of 20 everywhere |
| Can a newcomer score at all | **no** | "react" (swing as the pitch arrives) won 0 of 20 even at EASY: 0-1 runs |
| Every failure readable | **no** | your hits without a direction flew straight at the pitcher and were caught (`spray = dx * 38`); the screen never says that left / right steers |
| Feedback honest | **no** | contact showed "BASE HIT!" even when the ball was then caught for an out |
| The ring cue (Transparency) | partly | the contact ring turns gold in the window; nothing says "now" |

## 3. Revision log

1. **No direction, the ball finds a gap**: without left / right your hit
   sprays like the computer's (+-35). *After:* "react" wins 10 of 20 at
   EASY falling to 1-2 at PRO-home; simple play still 0. Kept.
2. **Contact is its own event**: "CRACK!" (float, gold pops, hitstop 3);
   BASE HIT / HOME RUN / OUT come when the play is decided. Kept.
3. **EASY**: your swing window +100 mm (`Game::assist`) and a flickering
   "NOW!" over the batter while the pitch is in the window. The harness
   runs without it.

## Sizzle pass

| Event | Pops | Other feedback |
|---|---|---|
| Your home run | RAINBOW burst + ring (14 + 3 a streak), "FIRST HOMER!" + fountain the first time | rainbow banner, hitstop 8, shake, flash, ROUND, LED |
| Rival home run | small RAINBOW (8) | red banner, hitstop 4 |
| Win | RAINBOW fountain | strobe, WIN, LED party |
| Contact | gold burst of 10, gold trail in flight | "CRACK!", hitstop 3, shake 8/2, HIT |
| Base hit | gold burst of 7 | gold banner, CATCH |
| Out | aqua (yours) / hot (theirs) burst of 9 | gold banner, hitstop 3, shake |
| Strike / foul | chrome burst of 7 | gold banner |
| Pitch | 3 white dots | THROW |

Newcomer findings (`tools/scripts/newcomer.txt`): about 27 ticks from the
title press to the plate; "A SWING" over the batter until the first
contact; "NOW!" at EASY every pitch; "A PITCH" on the mound until the
first pitch. A fresh save starts EASY against NANA.

Unresolved: scoring is low (computer against computer about four runs a
match; a newcomer about one). Playtest: is NOW! a crutch or a teacher (it
stays on at EASY)? Do runs come often enough to keep three innings tense?
