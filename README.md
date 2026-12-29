# Impossaball

Impossaball, Hewson, 1986, on the ZX Spectrum Next. This is an enhancer: an engine that plays your own copy of the game, with 256-colour pictures and hardware sprites. The original moves about 10 times a second. This moves 50 or 60 times, at the same speed. The levels, the rules, the points, the texts and the tune are those of the original.

Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/spikes.png" width="256" height="192" alt="A white ball over a floor of black and cyan squares, between spikes on stalks and a blue cylinder, before a gold wall"> <img src="docs/screenshots/cylinders.png" width="256" height="192" alt="The ball flies towards rows of spikes and cylinders, with a floor of red and yellow squares"> <img src="docs/screenshots/flames.png" width="256" height="192" alt="Flames over two towers of spikes in a dark blue corridor">

## Get the game

The game is on SPUN, the Next's package manager: [Impossaball Enhancer](https://spun.nextbestnetwork.com/catalogue/m7fk4b). On a Next with SPUN:

```
.spun get m7fk4b
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/m7fk4b/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/impossaball](https://www.stalepixels.com/dev/spooge/impossaball/).

The game needs the original as `IMPOSBAL.TAP`, the 48K tape. The program reads its levels, pictures, texts and tune from that file, and has none of them itself.

## Play

Put `Impossaball.nex` in a folder on the SD card and start it from the NextZXOS Browser. If `IMPOSBAL.TAP` is not in the same folder, the program downloads it once, over WiFi.

You have a ball that never stops bouncing, in a corridor with a floor and a ceiling. Take it to the end of each of eight levels before the clock is at 0.

- Bounce on the end of every cylinder, to push it into the floor or the ceiling. The gate at the end stays closed while a cylinder is left.
- Hold fire while the ball touches the floor, and each bounce is higher. From the highest bounce it reaches the ceiling, and the cylinders there.
- The side of a cylinder and a pole push the ball away.
- Spikes, flames and hoops burst it.
- A disc that blinks gives 20 more on the clock, once. After that it does not blink, and it bursts the ball.

You start with 4 lives, and get one more at 5000 points, 15000 and so on.

At the title, choose the controls with their fire key:

| Fire | Left | Right | To the front | To the wall |
|---|---|---|---|---|
| X | Q | W | L | P |
| M | O | P | S | Q |
| 5 | 1 | 2 | 3 | 4 |
| 0 | 5 | 8 | 6 | 7 |
| joystick button, as Kempston | left | right | down | up |

ENTER is pause, and fire goes on. CAPS SHIFT and SPACE go back to the title.

## Build

You need Docker, git, make and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

```
make            build/debug/Impossaball.nex
make release    build/release/Impossaball.nex
```

The build does not need the original. The tools for the pictures and the tests do: put `IMPOSBAL.TAP` in `original/`.

- [AGENTS.md](AGENTS.md): how the program works.
- [docs/map.md](docs/map.md): where everything is in the original, and its rules.
- [test/README.md](test/README.md): the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
