# Tests

They need the original at `original/BRUCELEE.TAP`, a C compiler, Pillow, and [Pinesy](https://github.com/StalePixels/pinesy) or another MAME with Lua. A test stops and names the variable that is missing.

| Variable | What it is |
|---|---|
| `BRUCELEE_ROMS` | a folder with MAME's ROM set `spectrum`, for `rules/` |
| `PINESY` | the emulator for `rules/`. It has a default |
| `PINESY_HARNESS` | the folder of pinesy-harness, for `next/` |
| `PINESY_HARNESS_IMAGES` | a folder for the clones of the SD card |
| `BUILD_TYPE` | `debug` or `release`. It is `release` when it is not set |

| Test | What it checks |
|---|---|
| `rules/run.py` | `src/rules/`, compiled for this computer, against the original in a 48K Spectrum: the whole state at each pass, from each room, with random inputs. The runs with mode 8 go from lamp to lamp, to the wizard and the end. `-k` uses the logs of the original that are there |
| `rules/time.py` | how long a pass of the original takes at its real speed |
| `next/lockstep.py` | the program on the Next against the same rules on this computer, the pixels of each room against the painted ones, and the frames that came late |
| `next/figures.py` | the sprites: each is at the place of the rules or on its way, moves in small steps, and has the pixels that were painted |
| `next/whole.py` | the program as a player gets it: title, menu, each control, pause, sound, a lamp, the wizard, the end, the last fall, and a new game |

`tools/map/check.py` checks the map of the tape, and `tools/masks.py check` the mask of the loading screen.

`next/next.py NAME SECONDS CODE.lua [LINE ...]` runs any code in each frame. `next.lua` says what it can use, and `tour.lua` goes through the rooms. The log and the snapshots are in `build/test/next/NAME`.
