<a id="readme-top"></a>

<div align="center">

<a href="https://github.com/bateske/CHBalls">
  <img src="docs/banner.gif" alt="The CHBALLS sign, its letters hopping, over a grinning 8 ball with a gold tooth; bowling balls, basketballs and soccer balls roll and bounce past" width="100%">
</a>

<h3>Eighteen ball games for the CHGame handheld, on one SD card</h3>

<p>
  Pool, pinball, bowling, golf, dodgeball and thirteen more, with real rolling spheres.<br>
  Every ball lit pixel by pixel on a 48 MHz RISC-V with 20 KB of RAM.
</p>

[![Release][release-shield]][release-url] [![Stars][stars-shield]][stars-url] [![Forks][forks-shield]][forks-url] [![Issues][issues-shield]][issues-url] [![MIT License][license-shield]][license-url]

[![Platform][platform-shield]][chgame-url] [![Games][games-shield]](#the-games) [![Boards][boards-shield]](#getting-started) [![Flash][flash-shield]](#how-it-works) [![RAM][ram-shield]](#how-it-works)

<p>
  <a href="https://play.chgame.website/games/balls"><strong>▶ Play it in your browser</strong></a>
  ·
  <a href="https://github.com/bateske/CHBalls/releases/latest"><strong>Download the cart »</strong></a>
  <br>
  <br>
  <a href="#the-games">The games</a>
  ·
  <a href="#getting-started">Put it on a card</a>
  ·
  <a href="BUILDING.md">Building it</a>
  ·
  <a href="https://github.com/bateske/CHBalls/issues/new?labels=bug">Report a bug</a>
</p>

</div>

<details>
  <summary><strong>Table of contents</strong></summary>
  <ol>
    <li><a href="#about-the-collection">About the collection</a>
      <ul>
        <li><a href="#features">Features</a></li>
        <li><a href="#highlights">Highlights</a></li>
        <li><a href="#built-with">Built with</a></li>
      </ul>
    </li>
    <li><a href="#the-games">The games</a>
      <ul>
        <li><a href="#sports">Sports</a></li>
        <li><a href="#table">Table</a></li>
        <li><a href="#arcade">Arcade</a></li>
        <li><a href="#lanes">Lanes</a></li>
        <li><a href="#golf">Golf</a></li>
      </ul>
    </li>
    <li><a href="#controls">Controls</a></li>
    <li><a href="#getting-started">Getting started</a></li>
    <li><a href="#the-menu">The menu</a></li>
    <li><a href="#how-it-works">How it works</a></li>
    <li><a href="#license">License</a></li>
    <li><a href="#acknowledgments">Acknowledgments</a></li>
  </ol>
</details>

<div align="center">
  <a href="https://youtu.be/pEY_2cCReog"><img src="docs/trailer.jpg" alt="Watch the CHBalls trailer on YouTube: the handheld with a bowling game on its screen, balls flying out of it, and a grinning 8 ball" width="640"></a>
  <br>
  <a href="https://youtu.be/pEY_2cCReog"><strong>Watch the trailer »</strong></a>
</div>

## About the collection

CHBalls is the sequel to [CHGame][chgame-url]'s casino cart: a neon hall
full of ball games. Each one is a full game with its own title screen,
rules, sounds and cover, and most of them play from two sides: a clear
strategy view from above, and a 3D view down in the action. SELECT switches
between them whenever you like.

<div align="center">
  <img src="docs/covers.png" alt="The eighteen covers: Soccer, Hoops, Baseball, Gridiron, Pool, Air Hockey, Foosball, Pong, Silver Circuit, Pachinko, Skee-Ball, Marble Rush, Bowling, Lawn Games, Beer Pong, Dodgeball, Golf and Mini Golf" width="796">
</div>

### Features

- **Balls that really roll.** Stripes, seams, dimples and finger holes turn
  with the ball, on spheres lit pixel by pixel, over one shared physics kit.
- **Two views of most games**: plan the shot from above, then watch it from
  behind the cue, down the lane or over the rink.
- **A cast of rivals.** Six regulars with faces, moods and habits, each at
  home in a different game, at three levels from gentle to pro.
- **Two players on one handheld** in nine of the games.
- **Three games with worlds on the card**: 19 pinball tables, 450 holes of
  golf on 25 courses, and pachinko machines.
- **Records are saved** on the handheld, game by game.
- **Its own menu.** The game menu in the bootloader wears the cart's
  covers, folders, lists and even its error screens.

### Highlights

<table>
  <tr>
    <td width="33%" valign="top" align="center">
      <a href="games/BLPinball/README.md#the-tables"><img src="games/BLPinball/docs/gameplay.gif" alt="Silver Circuit gameplay" width="240"></a><br>
      <strong><a href="games/BLPinball/README.md#the-tables">19 pinball tables</a></strong><br>
      <em>Silver Circuit.</em> Every table has its own painted art, layout and goals, and a three-ball multiball to earn.
    </td>
    <td width="33%" valign="top" align="center">
      <a href="games/BLGolf/README.md#the-courses"><img src="games/BLGolf/docs/gameplay.gif" alt="Golf gameplay" width="240"></a><br>
      <strong><a href="games/BLGolf/README.md#the-courses">25 golf courses</a></strong><br>
      <em>Golf.</em> 450 holes laid out after the real ones, each course with its own colours, trees and horizon.
    </td>
    <td width="33%" valign="top" align="center">
      <a href="games/BLMarble/README.md#the-courses"><img src="games/BLMarble/docs/gameplay.gif" alt="Marble Rush gameplay" width="240"></a><br>
      <strong><a href="games/BLMarble/README.md#the-courses">An entertainment system classic</a></strong><br>
      <em>Marble Rush.</em> A faithful implementation: all six courses, the same hazards, the same momentum and the same unforgiving clock.
    </td>
  </tr>
</table>

### Built with

[![C++][cpp-shield]][cpp-url] [![Arduino][arduino-shield]][arduino-url] [![RISC-V][riscv-shield]][riscv-url] [![Python][python-shield]][python-url] [![Zig][zig-shield]][zig-url]

The [CHGame][chgame-url] library with its CHGfx and CHSd, Python, NumPy and
Pillow for the art and card tools, and CHGame's simulator.

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## The games

Each name leads to that game's own page, with its rules and every control.

### Sports

<table>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLSoccer/README.md"><img src="games/BLSoccer/docs/gameplay.gif" alt="Soccer gameplay" width="256"></a><br>
      <strong><a href="games/BLSoccer/README.md">Soccer</a></strong><br>
      Four on four with a real keeper: work the pass round a defender, then beat him low to the corner.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLBasket/README.md"><img src="games/BLBasket/docs/gameplay.gif" alt="Hoops gameplay" width="256"></a><br>
      <strong><a href="games/BLBasket/README.md">Hoops</a></strong><br>
      Two on two, arcade rules. Fake, drive, dunk from far out, shove, catch fire, and order your teammate about.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLBaseball/README.md"><img src="games/BLBaseball/docs/gameplay.gif" alt="Baseball gameplay" width="256"></a><br>
      <strong><a href="games/BLBaseball/README.md">Baseball</a></strong><br>
      Three innings of one-button batting, three pitches, live fielding and home runs that light the park.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLFootball/README.md"><img src="games/BLFootball/docs/gameplay.gif" alt="Gridiron gameplay" width="256"></a><br>
      <strong><a href="games/BLFootball/README.md">Gridiron</a></strong><br>
      Five a side with players who roll like heavy balls. Call the play, win the duel, tap B and slam into the wall.
    </td>
  </tr>
</table>

### Table

<table>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLPool/README.md"><img src="games/BLPool/docs/gameplay.gif" alt="Pool gameplay" width="256"></a><br>
      <strong><a href="games/BLPool/README.md">Pool</a></strong><br>
      8-ball, 9-ball and practice, with spin, a ghost ball and a slow-motion pocket cam. Two players.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLAirHockey/README.md"><img src="games/BLAirHockey/docs/gameplay.gif" alt="Air Hockey gameplay" width="256"></a><br>
      <strong><a href="games/BLAirHockey/README.md">Air Hockey</a></strong><br>
      First to seven on near frictionless ice, from above or low behind your mallet.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLFoos/README.md"><img src="games/BLFoos/docs/gameplay.gif" alt="Foosball gameplay" width="256"></a><br>
      <strong><a href="games/BLFoos/README.md">Foosball</a></strong><br>
      Eight rods, twenty-two men, and feet that strike the ball with their own speed. Two players.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLPong/README.md"><img src="games/BLPong/docs/gameplay.gif" alt="Pong gameplay" width="256"></a><br>
      <strong><a href="games/BLPong/README.md">Pong</a></strong><br>
      CLASSIC, or REMIX: the ball hops, curls and can be smashed, and power-ups land on the court. Two players.
    </td>
  </tr>
</table>

### Arcade

<table>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLPinball/README.md"><img src="games/BLPinball/docs/gameplay.gif" alt="Silver Circuit gameplay" width="256"></a><br>
      <strong><a href="games/BLPinball/README.md">Silver Circuit</a></strong><br>
      Pinball on 19 painted tables from the card. Light two goals, hit the scoop, keep three balls alive.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLPachinko/README.md"><img src="games/BLPachinko/docs/gameplay.gif" alt="Pachinko gameplay" width="256"></a><br>
      <strong><a href="games/BLPachinko/README.md">Pachinko</a></strong><br>
      142 nails, a stream of silver balls, three reels and FEVER. The knob is your aim.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLSkee/README.md"><img src="games/BLSkee/docs/gameplay.gif" alt="Skee-Ball gameplay" width="256"></a><br>
      <strong><a href="games/BLSkee/README.md">Skee-Ball</a></strong><br>
      Nine balls up the lane and over the hump: the safe 40, or the 100s in the corners. Two players.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLMarble/README.md"><img src="games/BLMarble/docs/gameplay.gif" alt="Marble Rush gameplay" width="256"></a><br>
      <strong><a href="games/BLMarble/README.md">Marble Rush</a></strong><br>
      Six isometric courses of slopes, slime, pipes and brooms against an unforgiving clock.
    </td>
  </tr>
</table>

### Lanes

<table>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLBowl/README.md"><img src="games/BLBowl/docs/gameplay.gif" alt="Bowling gameplay" width="256"></a><br>
      <strong><a href="games/BLBowl/README.md">Bowling</a></strong><br>
      Ten frames with hook, oil and pins that wobble, fly and take their neighbours down. Two players.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLLawn/README.md"><img src="games/BLLawn/docs/gameplay.gif" alt="Lawn Games gameplay" width="256"></a><br>
      <strong><a href="games/BLLawn/README.md">Lawn Games</a></strong><br>
      Four games in one: bocce, shuffleboard, curling and croquet. Two players.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLBeerPong/README.md"><img src="games/BLBeerPong/docs/gameplay.gif" alt="Beer Pong gameplay" width="256"></a><br>
      <strong><a href="games/BLBeerPong/README.md">Beer Pong</a></strong><br>
      Ten cups of neon soda, a ball in real 3D flight and a rim cam for the rattlers. Two players.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLDodge/README.md"><img src="games/BLDodge/docs/gameplay.gif" alt="Dodgeball gameplay" width="256"></a><br>
      <strong><a href="games/BLDodge/README.md">Dodgeball</a></strong><br>
      Three on three with an outfield behind you: catch it, duck it, or earn a special throw with a run-up.
    </td>
  </tr>
</table>

### Golf

<table>
  <tr>
    <td width="50%" valign="top" align="center">
      <a href="games/BLGolf/README.md"><img src="games/BLGolf/docs/gameplay.gif" alt="Golf gameplay" width="256"></a><br>
      <strong><a href="games/BLGolf/README.md">Golf</a></strong><br>
      450 holes on 25 real-world courses, with wind, elevation, flyovers and a flight cam. Two players.
    </td>
    <td width="50%" valign="top" align="center">
      <a href="games/BLMiniGolf/README.md"><img src="games/BLMiniGolf/docs/gameplay.gif" alt="Mini Golf gameplay" width="256"></a><br>
      <strong><a href="games/BLMiniGolf/README.md">Mini Golf</a></strong><br>
      Nine holes of ramps, sand, water, a windmill, a tunnel and a cup that lips out. Two players.
    </td>
  </tr>
</table>

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## Controls

Every game explains its buttons as you play, and its page lists them all.
These hold nearly everywhere:

| Button | Action |
|---|---|
| D-pad | Aim, steer or move |
| A | Shoot, throw, kick; hold it to charge the shot where there is one |
| B | The game's second move: spin, pass, bunt, back |
| SELECT | Switch between the strategy view and the 3D view |
| START | Pause, resume or quit |
| START, held 3 seconds | Back to the game menu |

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## Getting started

No handheld at hand? [Play the whole cart in your browser](https://play.chgame.website/games/balls).
To put it on a CHGame:

1. Download the latest release from the
   [Releases](https://github.com/bateske/CHBalls/releases/latest) page. Take
   the zip for your board:

   | Your board | Download |
   |---|---|
   | CHGame **Rev 1** or **Rev 1.5** | [CHGame-Balls-sdcard-1.0.0-rev1.zip](https://github.com/bateske/CHBalls/releases/download/v1.0.0/CHGame-Balls-sdcard-1.0.0-rev1.zip) |
   | CHGame **Rev 0** | [CHGame-Balls-sdcard-1.0.0-rev0.zip](https://github.com/bateske/CHBalls/releases/download/v1.0.0/CHGame-Balls-sdcard-1.0.0-rev0.zip) |

2. Unzip it onto the root of a FAT32 microSD card.
3. Put the card in the handheld, switch it on and pick a game.

> [!NOTE]
> A card is for one board: the two have their pins in different places, so
> the menu refuses a game made for the other one (error 5) and erases
> nothing. [CHGame-Balls-1.0.0.chgame](https://github.com/bateske/CHBalls/releases/download/v1.0.0/CHGame-Balls-1.0.0.chgame) holds the games for both:
> CHGame's tools write a card from it with
> `chgame cart deploy <file> --card E:\ --device rev1`.

To build the games yourself, see [BUILDING.md](BUILDING.md).

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## The menu

The [game menu][menu-url] built into CHGame's bootloader takes a cart's own
pictures. CHBalls replaces all of them: LEFT and RIGHT go through the
folders, UP and DOWN through their games, and A plays.

<div align="center">
  <img src="docs/menu.gif" alt="The game menu paging through the splash, the folders and the covers" width="256">
  <br><br>
  <img src="docs/screens.png" alt="The menu's own screens: how to roll, installed, no picture, no cover and two of the error screens" width="796">
</div>

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## How it works

The menu copies the game you pick from the card into flash and starts it, so
every game is a complete program with the whole machine to itself:

| At a glance | |
|---|---|
| Processor | CH32X035: a 48 MHz RISC-V with no floating point |
| Screen | 128x128, 16 colours at a time from 4,096 |
| Flash | 42,676 to 50,396 B of the 50,432 B a game may fill |
| RAM | up to 18,416 B, plus a 2 KB stack |
| Pinball | 19 painted tables in `PNSILVER.DAT` |
| Golf | 25 courses, maps, horizons and portraits in `GOLF.DAT` |
| Pachinko | machines written as JSON, compiled into `PACHINKO.DAT` |

The games share one [kit](libraries/CHBalls/src): fixed-point maths, a sphere
renderer that rolls a texture with the ball's own rotation, ball physics,
cameras, the palette and the rivals. The team sports share a
[second one](libraries/CHSports). Each game's `NOTES.md` explains how it
works inside, and the [style guide](docs/style-guide.md) how they stay a
family.

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## License

The code, documentation and art of CHBalls are under the MIT licence: see
[LICENSE](LICENSE). Golf's course data and the third-party lettering keep
their own terms, listed in [CREDITS.md](CREDITS.md). CHGame, which the games
build against, has its own licences.

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## Acknowledgments

- Golf's courses contain data © [OpenStreetMap](https://www.openstreetmap.org/copyright)
  contributors (ODbL), elevation and imagery from the USGS, USDA and NOAA,
  and data from Toitū Te Whenua Land Information New Zealand (CC BY 4.0).
- Golf's swing meter and reticle follow
  [Golf Sunday](https://johanpeitz.itch.io/golf-sunday) by Johan Peitz.
- Half of the names on the covers are set in bitmap fonts, credited in
  [CREDITS.md](CREDITS.md); the rest is the collection's own lettering.

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- MARKDOWN LINKS & IMAGES -->
[release-shield]: https://img.shields.io/github/v/release/bateske/CHBalls?style=for-the-badge&labelColor=221133&color=44ffcc
[release-url]: https://github.com/bateske/CHBalls/releases/latest
[stars-shield]: https://img.shields.io/github/stars/bateske/CHBalls?style=for-the-badge&labelColor=221133&color=9955ff
[stars-url]: https://github.com/bateske/CHBalls/stargazers
[forks-shield]: https://img.shields.io/github/forks/bateske/CHBalls?style=for-the-badge&labelColor=221133&color=9955ff
[forks-url]: https://github.com/bateske/CHBalls/network/members
[issues-shield]: https://img.shields.io/github/issues/bateske/CHBalls?style=for-the-badge&labelColor=221133&color=9955ff
[issues-url]: https://github.com/bateske/CHBalls/issues
[license-shield]: https://img.shields.io/badge/license-MIT-ff3377?style=for-the-badge&labelColor=221133
[license-url]: https://github.com/bateske/CHBalls/blob/main/LICENSE
[platform-shield]: https://img.shields.io/badge/platform-CHGame%20handheld-66225a?style=for-the-badge&labelColor=221133
[games-shield]: https://img.shields.io/badge/games-18-66225a?style=for-the-badge&labelColor=221133
[boards-shield]: https://img.shields.io/badge/boards-Rev%200%20%2B%20Rev%201-66225a?style=for-the-badge&labelColor=221133
[flash-shield]: https://img.shields.io/badge/flash-under%2050%20KB-ff8811?style=for-the-badge&labelColor=221133
[ram-shield]: https://img.shields.io/badge/RAM-20%20KB-ff8811?style=for-the-badge&labelColor=221133
[chgame-url]: https://github.com/bateske/CHGame
[menu-url]: https://github.com/bateske/CHGame/blob/main/docs/visual-menu.md
[cpp-shield]: https://img.shields.io/badge/C++-00599C?style=for-the-badge&logo=cplusplus&logoColor=white
[cpp-url]: https://isocpp.org/
[arduino-shield]: https://img.shields.io/badge/Arduino-00878F?style=for-the-badge&logo=arduino&logoColor=white
[arduino-url]: https://arduino.github.io/arduino-cli/
[riscv-shield]: https://img.shields.io/badge/RISC--V-283272?style=for-the-badge&logo=riscv&logoColor=white
[riscv-url]: https://riscv.org/
[python-shield]: https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white
[python-url]: https://www.python.org/
[zig-shield]: https://img.shields.io/badge/Zig%20cc-F7A41D?style=for-the-badge&logo=zig&logoColor=black
[zig-url]: https://ziglang.org/
