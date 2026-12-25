# BLBaseball notes

Config prefix, save magic and debug handshake: BLBB.

Source ownership, rules tests, screen scripts and hardware limitations are
in [CHSports](../../libraries/CHSports/README.md). Generated source lives
in src/sports; edit libraries/CHSports/src and run tools/sports.py sync.

The game has its own CHGame cart metadata and code-generated box art.
Build: chgame build. Verify: chgame test; chgame run tools/scripts/look.txt
out/look. Record preview: chgame gif. Measure: chgame run
tools/scripts/perf.txt out/perf (prof.txt with -D CHGAME_PROFILE=1 for the
slots). The title: chgame run tools/scripts/title.txt out/title. No hardware
upload has been performed.

Design review and sizzle pass: [DESIGN.md](DESIGN.md). Save version 2
(adds the learned-prompt byte; older saves reset). First-time player and
feedback frames: chgame run tools/scripts/newcomer.txt out/newcomer;
chgame run tools/scripts/sizzle.txt out/sizzle.
