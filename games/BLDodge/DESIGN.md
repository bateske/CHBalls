# BLDodge: design review

The design method of `docs/design-method.md` (Schell's lenses, abagames'
refinement loop) applied to the Super Dodge Ball rework of 2026-10-13
(NOTES.md has the spec mapping). The review of the earlier design (outs,
five balls, sidesteps) is in git history. Evidence comes from the host
tests (`tools/tests/test_dodge.cpp`: AI-vs-AI matches, the spec's
scenarios, fixed human policies) and the simulator scripts.

## 1. Classification

| | |
|---|---|
| Core verb | catch the throw coming at you (B as it arrives, facing it); second: earn a special with a run-up and let go on the flash |
| Moment-to-moment intent | **Turn to the ball, time the catch, and send it straight back, harder.** |
| Structure | simultaneous real time; 3 inner players with hit points + 3 outfielders a side, one ball; knock out all three to win (~50-70 s a match, an exchange every ~2.5 s) |
| Skill vs chance | skill: catch timing and facing, run-up timing, target and pass choice. Chance: the AI's decisions and timing errors |
| Head vs hands | hands (timing) with some head: quick ordinary throw or a run-up; throw or pass to the outfield for a flank |
| Play type | agon, physical sport, arcade |
| Key moments | the catch that turns the ball round; the run-up flash; a BLAST through a line of bodies; a body blasted off the screen and back (AROUND THE WORLD); the last knock-out's slow orbit |

## 2. Lens findings

| Question | Answer | Evidence |
|---|---|---|
| Simple play loses? | yes | standing still 0/8, mashing B 1/8, holding A 0/8, throwing at once 0/8 on EASY |
| Is the ladder real? | yes | attentive (+-4 ticks): 9 / 3 / 0 of 16 on EASY / CLUB / PRO; with specials 14 / 11 / 4 |
| Is the catch the skill? | yes | +-2 ticks and facing wins 16/16 at every level; +-4 loses most at CLUB |
| Do specials pay? | yes | the same player wins 14 / 11 / 4 with run-ups against 9 / 3 / 0 without |
| Does a quick ordinary throw still have a job? | yes | ~3 of 4 throws are ordinary in AI matches; a run-up costs ~1.5 s and shows the defender the flash |
| Does the outfield matter? | yes | 7-12 passes a match; misses go to the far outfielder, who attacks from behind; a ball from behind can't be caught |
| Is the cue honest? | yes | the ring is gold exactly while B catches (`catchWindow`, `facing`), hot while you look away; the jersey flash is `powerShot()`, the rule itself |
| Strongest feedback on the biggest event? | yes | hitstop 4 / 8 / 12 / 18 ticks for a hit / a flying body / a knock-out / the last one; the last gets the orbit |
| Readable when crowded? | partly | one ball, a shadow, a marker over your player; bodies overlap in the side view (positions are spread by depth and lane) |
| Dead time? | little | no rounds; READY 70 ticks; the end plays the last blast out (170 ticks) |
| Input immediate? | mostly | B and A act on the press; the release is 8 ticks after B (the original's two updates); the chord waits nothing |

## 3. Revision log

1. **Stall: an outfielder's standing jump drifted into the court** and its
   throw was blocked as "outside its zone" while airborne; it landed, walked
   back and jumped again forever. Air actions are no longer blocked; the AI
   jumps straight up. Matches stuck at 6 min: 25 of 90 -> 7.
2. **Stall: a run-up plan at the centre line** started a run into the line
   every tick. The walk-back now has time, and with no room to run the AI
   throws. 7 -> 0 stuck.
3. **The release saw last tick's run age** (one tick early against the
   prediction the cue uses). The act timers now run after the move. The
   window test (19 / 20 / 38 / 39) passes at its edges.
4. **Passes went to the wrong teammate**: the receiver shared the throw
   target's field and the targeting overwrote it. `Actor::mate`.
5. **Bodies stacked**: the side view squashes depth, and three teammates
   with lane spacing alone overlapped. Each inner player now keeps its own
   depth as well as its lane.
6. **Interceptions: none in 90 matches.** The AI pressed B at the top of its
   jump, after the pass had arrived (a block). It now jumps 13-17 ticks
   ahead and presses 5 ahead: 0.1-0.4 a match on CLUB / PRO.
7. **The last knock-out's orbit was lost** to the cooldown of an earlier
   catch cinematic; it is now forced.
8. **The tumble**: four flipped frames of two drawings, then a real spin
   (`spriteRot`, +656 B), kept for the payoff.

## 4. Unresolved

- The AI's ladder against your AI teammates is steep (the rival's team
  wins 7 / 28 / 29 of 30). The human matters more than the teammates, but
  a better teammate AI on CLUB would make the team feel less like passengers.
- A player who stands with the ball forever stalls the match (as the
  original). A shot clock would be a modernization; none yet.
- The power windows are shorter than the original's, by choice (NOTES.md).

## 5. Questions for a human playtest

- Can you see the run-up flash and the catch ring at speed on the real
  screen? Is the 8-tick catch window (5 against a special) fair?
- Does the side view's overlap ever hide the ball or your player?
- Is AROUND THE WORLD readable, or does it look like a glitch?
- Is the double tap to run comfortable on the handheld's D-pad?
