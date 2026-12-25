# Credits and third-party terms

CHBalls' code, documentation and art are under the [MIT licence](LICENSE).
The parts below come from, or follow, other people's work and keep their own
terms.

## The platform

The games build against [CHGame](https://github.com/bateske/CHGame) (its
board package, its CHGame, CHGfx and CHSd libraries, its simulator and
tools), which is not part of this repository. Its licences and credits are
in its [README](https://github.com/bateske/CHGame#-licences).

## Golf's courses

Golf's 25 courses are simplified, illustrated versions of real ones, made
from open geographic data:

| Source | Terms |
|---|---|
| [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors | Open Database Licence (ODbL) 1.0 |
| USGS 3DEP elevation; USDA NAIP and NOAA imagery | public domain |
| Toitū Te Whenua Land Information New Zealand | CC BY 4.0 |
| the other elevation and imagery providers | as listed, course by course |

The full list, with each provider's attribution, is in
[LICENSES_AND_ATTRIBUTION.md](games/BLGolf/content/courses/LICENSES_AND_ATTRIBUTION.md)
and travels on the card as `GOLF.TXT`. The data derived from OpenStreetMap
(`games/BLGolf/content/courses`, `GOLF.DAT`) stays under the ODbL. No course
or data provider endorses the game.

## Games these games learned from

- **Golf**'s swing meter and overhead reticle follow
  [Golf Sunday](https://johanpeitz.itch.io/golf-sunday) by Johan Peitz,
  redrawn for this screen.
- **Marble Rush**, **Dodgeball** and **Hoops** are tributes to the arcade and
  console games of the eighties and nineties. Their code, art, sound and
  names are their own.

## Lettering

Air Hockey, Beer Pong, Dodgeball, Gridiron, Lawn Games, Marble Rush, Mini
Golf, Pong, Silver Circuit and Skee-Ball are set in the collection's own block
lettering (`tools/sdcard/art/src/letters.py`). The other names, the menu's
words and its small text are set in other people's bitmap fonts, exported as
letter masks (`tools/art/title.txt` in each game, `tools/sdcard/art/src/*.txt`)
and coloured here:

| Font | Where | Terms |
|---|---|---|
| TWENTY TWO | Pool, Golf | bmf collection, freeware |
| TWO HUNDRED AND SEVENTEEN | Foosball, Bowling | bmf collection, freeware |
| ONE HUNDRED AND FIFTY TWO, by Daniel Guldkrantz | Hoops | bmf collection, freeware |
| OSDM_FNT32X32_CARBONBLOCK | Pachinko | bmf collection, freeware |
| NOSTK | Soccer | bmf collection, freeware |
| 004.BMF-XENON | Baseball | bmf collection, freeware |
| TWO HUNDRED AND FOURTY SEVEN and ...EIGHT | the menu, its folders and screens | bmf collection, freeware |
| Round9x13, by heraldod | the menu's HOW TO ROLL | SIL Open Font License |
| Bitrimus, by ggbot; Pizel, by surrealember | the menu's small text | CC0 |
| Thintel, by Skeddles; Gamer, by memesbruh03; RotorCap Neue | the menu's small text | 100% free |

