# BLBasket notes

Config prefix, save magic and debug handshake: BLBK. Save version 3 (the Jam
engine; one view; older saves reset).

BLBasket left the shared CHSports engine: its rules are `Jam.cpp` and its
presentation `Arena.cpp`, both in this folder. `python tools/sports.py sync`
still copies the shared player art, sounds and Sizzle setup into `src/sports`
(generated; do not edit), and the CHBalls kit into `src/kit`.

Verify: `chgame test` (the guide's replay scenarios plus 216 complete
matches: simple policies lose at every level, the computer-for-you ladder is
EASY > CLUB > PRO; `report` prints each level's event mix); `chgame run
tools/scripts/look.txt out/look`; `dunk.txt` (a turbo dunk), `newcomer.txt`
(the prompts), `sizzle.txt` (each event's feedback), `title.txt` (the title's
own game), `perf.txt` (estimated device render ~12 ms average in play, ~20 on
the title) and `prof.txt` (the slots, with `-D CHGAME_PROFILE=1`). `python tools/tests/sports_camera.py` still
exercises this camera. Record the README GIF with `chgame gif`.

Debug commands: `H` state (screen phase score score clock quarter shotclock
owner ball p0.x p0.act p1.x p2.x), `I` camera, `C 1/0` autoplay for you,
`E n [who]` an event's feedback, `JP[seed]` a match (a chosen one), `JG` play,
`JM` menu, `JT` title, `JD` you with the ball at the top of the key, `JL<q>`
the last seconds of quarter q, `JR<a><b>` the result of an a-b match.

Size: 50,320 B (rev1) of the 50,432 B two-save-page limit: no room is
left. `Arena.cpp` draws with its own `line`, `poly` and `box`, not the kit's
`view::line` and `view::poly`: this camera has no perspective, and the kit's
clipping for one costs over 1 KB. The full-field view was removed to make room
(and SELECT is turbo).
No hardware upload has been performed: button feel, the double-tap turbo
window (14 ticks) and piezo balance need a handheld playtest.
