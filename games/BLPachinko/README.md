# Pachinko

Neon pachinko for the CHGame handheld, a game of CHBalls.

![Pachinko](docs/gameplay.gif)

**[▶ Play it in your browser](https://play.chgame.website/games/pachinko)**

- **SD machine library.** Choose MACHINE in the menu. The original NEON HALL
  ships on the SD card; the framework supports up to 32 layouts with their own
  nails, pockets, deflectors, payouts, tuning, colours and best scores.
  [Machine authoring and format](docs/sd-machines.md).
- **A real board of nails, and the knob is your aim.** 142 nails, a left
  road that rolls balls to the start pocket, a right road down to the big
  tulip, side and low pockets, a gate. Weak drops the balls on the left,
  strong carries them over the top to the right; the mark on the rim shows
  where they will come down. A stream of silver balls, every one a lit
  sphere.
- **Reels and FEVER.** The start pocket spins the three reels in the
  centre display (up to four spins held). Two alike: REACH, the last reel
  crawls. Three alike: FEVER, the tulip opens for two rounds: AIM RIGHT
  and pour the balls in. 7-7-7 is SUPER FEVER, five rounds. Hit the gate
  on the far right and the start pocket's wings open for ten seconds:
  swing back left and fill them.
- **Two views.** SELECT switches between the flat front view of the whole
  board and the machine view, looking up the tilted playfield like a real
  player, nails standing out of the board. It leans in on the reels in a
  REACH, on the tulip in FEVER, and drops into slow motion when a ball
  wobbles over the start pocket.
- **Solo score chasing.** HIGH SCORE: start with 100 balls and cash out
  whenever you like, or keep playing until you run out. TIME ATTACK: 120
  seconds to bank your best score. Each machine saves a personal best for
  each mode. The first spin of every game comes good: beginner's luck.
- **The title plays itself.** Leave it running: balls pour through the
  nails, the reels turn, and every fourth spin comes up 7-7-7.

## Controls

| | |
|---|---|
| A (hold) | fire balls (100 a minute) |
| LEFT / RIGHT | turn the knob, finely (held, faster): where the balls come down, weak = left, strong = over the top to the right |
| UP / DOWN | swing the knob fast (from the start pocket's side to the tulip's in a third of a second) |
| B (hold) | cash out (HIGH SCORE, anytime) |
| SELECT | front view / machine view |
| START | pause (resume, view, cash out, restart, quit) |

## Payouts

Start pocket 2 (and a spin), side pockets and the bottom pocket 2, the
far-left low pocket 6, the open tulip 4 a ball (six balls a round). The
power gauge shows the zones: gold feeds the start pocket, red the tulip.
The gate on the far right opens the start pocket's wings for ten seconds.
The result shows how well you aimed: one start per so many balls.

## The SD card, and what is saved

The machines are in `PACHINKO.DAT`, in the root of a FAT16/FAT32 SD card
(the `.chgame` file brings it along). Without it the title still runs, and
PRESS A says what is wrong: no card, no file on it, or a damaged file. Put
it right and press A again.

Saved in the handheld itself: the game mode, the machine, the sound, the
view, the knob, and the best HIGH SCORE and TIME ATTACK of the 32 machines
you chose last. Nothing is written to the card.

## Building

After editing `content/machines.json`, rebuild the pack with
`python tools/build_sd.py`.

From this folder, with CHGame's tools: `chgame sim`, `chgame run
tools/scripts/look.txt out/look`, `chgame test`, `chgame build`. The kit in
`src/kit/` is generated (`python ../../tools/kit.py sync`).
