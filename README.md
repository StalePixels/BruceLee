# Bruce Lee

The Datasoft game of 1984, in its Spectrum version, as a program of its own for the ZX Spectrum Next. It is the same game, with the same 20 rooms, rules, speed and controls. The rooms are in 256 colours with scenery behind them, and Bruce, the ninja and Yamo are hardware sprites that move smoothly.

Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/rooftops.png" width="256" height="192" alt="Bruce kicks Yamo on the roofs of the first room, with a pagoda behind"> <img src="docs/screenshots/streams.png" width="256" height="192" alt="Bruce climbs in a stream in the caves"> <img src="docs/screenshots/wizard.png" width="256" height="192" alt="A flying kick at the ninja, under the wizard who throws fire">

You need the original game as `BRUCELEE.TAP`. The program reads its rooms, figures, texts and sounds from that file, and has none of them itself. You must own the original or be allowed to use it.

## Get the game

The game is on SPUN, the Next's package manager: [Bruce Lee Enhancer](https://spun.nextbestnetwork.com/catalogue/ylmpvw). On a Next with SPUN:

```
.spun get ylmpvw
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/ylmpvw/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/bruce_lee](https://www.stalepixels.com/dev/spooge/bruce_lee/).

## Play

Put `BruceLee.nex` in a folder on the SD card and start it from the NextZXOS Browser. If `BRUCELEE.TAP` is not in the same folder, the program downloads it once, over WiFi.

Take the lamps. They open the ways to the next rooms, down through the caves and up through the palace, to the wizard and his treasure. The ninja and Yamo are after you. They can fall, and they can hit each other.

A key ends the first page and its tune. The menu:

| Key | |
|---|---|
| A | one player, or two players in turn |
| B | who leads Yamo: the computer, or a second player |
| C, D | the controls of player 1 and of player 2 |
| ENTER | start |

The controls:

| | Left | Right | Up | Down | Fire |
|---|---|---|---|---|---|
| Keyboard | O | P | Q | A | Z X C V B N M |
| Protek | 5 | 8 | 7 | 6 | 0 |
| Kempston | joystick | joystick | joystick | joystick | button |
| Interface 2 | 6 or 1 | 7 or 2 | 9 or 4 | 8 or 3 | 0 or 5 |

- Up jumps, and takes a ladder. Up with a side jumps to that side while you run.
- Fire is a punch. After two steps of a run, fire with the same side is a flying kick.
- Down lies flat, and swords go over you.

| Key during play | |
|---|---|
| ENTER | stops the game, and starts it again |
| SYMBOL SHIFT | sound on or off |
| CAPS SHIFT and SPACE | back to the title |

## Build

You need Docker, git, make and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

```
make            build/debug/BruceLee.nex
make release    build/release/BruceLee.nex
```

The build does not need the original. The tools for the pictures and the tests do: put `BRUCELEE.TAP` in `original/`.

- [AGENTS.md](AGENTS.md): how the program works.
- [docs/map.md](docs/map.md): where everything is in the original, and its rules.
- [gfx/README.md](gfx/README.md): the loading screen and its mask.
- [test/README.md](test/README.md): the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
