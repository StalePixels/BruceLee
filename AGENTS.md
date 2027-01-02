# BruceLee

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/BruceLee.nex`. `make release` builds `build/release/BruceLee.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `gfx/own/` has data of our own, for `own_load`. `make` writes the numbers of its files in
  `src/disk/own.h`.
- `spooge.py lib add` of SPO/OGE adds library functions: the original's memory, `own_load`,
  file calls without the ROM, the original's time, a menu before the game and a text reader. SPO/OGE's `docs/library.md` describes
  them, and the tools `dis.py`, `z80.h` and `leaks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h`, `src/disk/regions.h` or `src/disk/own.h`:
`make` writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How this game works

It is an engine for the player's file, and not the original's code in C. Read `docs/map.md` first: it has the rules of the original, and the names in the code are those of the map.

| Path | What it is |
|---|---|
| `src/main.c` | the order of the scenes, the time, and the keys that are not for a figure |
| `src/game/sys.c` | main memory: the interrupt, the sound, the controls, the bytes of the original |
| `src/game/game.h` | the pages above 17, and the calls between the parts |
| `src/game/data.h` | where things are in `data/game.bin`. `tools/art/data.py` writes it |
| `src/rules/` | the rules, bank `rules` (16). `state.c` has their state, in main memory |
| `src/view/` | bank `view` (17): `load.c` the unpacker and the masks, `view.c` Layer 2, `figures.c` the sprites, `text.c` letters, score line and menu, `cells.asm` the copies |
| `data/game.bin` | our own data: masks, palettes, and the packed backdrops |
| `tools/map/` | the map: `items.py` writes `map.json`, `check.py` decodes it, `dis.py` lists the original's code to `build/map/`, `orig.py` has the original's memory |
| `tools/art/` | the programs that paint |

### The original's data

The tape is packed, so `gfx/pictures.json` cannot describe anything in it, and only the loading screen uses SPO/OGE's masks. `view_load` reads the block with `orig_read` and unpacks it to pages 60 to 64. `orig8`, `orig16` and `orig_set` take an address of the original, from 0x6000 up. The rules change bytes there as the original does: the lamps that are taken, and the rooms that were seen.

`data/game.bin` stays in the NEX after the program, and `view_load` reads it to pages 65 to 78. A mask there is our picture XOR the plain form of the original's: 0x00 or 0xFF for a pixel of a cell, and 0 or 15 in 4 bits for a pixel of a figure. `load.c` and `tools/art/data.py` make the same plain form. Change both together.

### The rules

`src/rules/` is portable C. It never draws and calls only what `rules.h` lists. The records have the bytes of the original in the same order, so `test/rules/` can compare the two at each pass. Keep that order. Tables of the original come from `orig8`, never from a copy in the source.

Take care with `size_get`: a routine can change the state and look at the cells of the new shape.

### Time

A pass of the rules is one frame of 50 Hz. At 60 Hz every sixth frame has no pass. In a frame, `view_show` runs right after the interrupt: sprites, moving colours, cells that changed, streams, score. Then the keys, the pass, and `view_next`, which works out the sprites of the next frame.

`view_show` must be ready before the beam comes to what it changes, and all work of a frame must fit in it. The streams are drawn in parts of `STREAM_PART` cells for this.

### The picture

- Layer 2 is 256 x 192, in two screens: bank 9 and bank 24. A room is drawn on the one that is not shown. After that, changes go to the screen that shows.
- `backdrop_load` unpacks what is behind the room to pages 54 to 59, and it stays there. `cell_draw` puts it back before it draws a cell again. Index 227 in a cell is open: the backdrop shows.
- Indexes 0 to 127 are the materials of the cells, 128 to 191 the backdrop of the room, and 192 to 223 move: streams, sparks, gold, and letters, which stand still. The lamps are 120 to 127, and move too.
- Index 104 in a cell is the sky. `cell_draw` makes it lighter from row to row.
- The figures are 4-bit sprites, 4 for each, with a group of 16 colours for each figure. A figure has 8 patterns: a new shape goes to the 4 that do not show.
- The rules move a figure by cells. `figures.c` moves its body there over the passes to its next step. The shapes of states 2, 5, 7, 10 and 15 have the body 4 pixels further on, and `half_step` knows them.

### The sound

The original switches its speaker with counted loops. `hold` adds up the same times to a level for each video line, in a ring. The frame interrupt writes a frame of levels into the copper's list, and the copper writes one to the DAC at each line. `tune_more` keeps the ring full, once in each frame.

### Memory windows

After `view_load`, MMU0 to MMU3 are windows of 8K. So there is no ROM, and no file call is possible. A function maps the window that it uses and does not put it back. The interrupt uses none.

### Arrays in the banks

An array in a 16K bank stands behind a pointer, with `BANK_ARRAY` of `src/view/inside.h`, which says why.

### The art

```
python3 tools/art/loading.py      art/loading/screen.png, then tools/masks.py palette and make
python3 tools/art/data.py         data/game.bin and src/game/data.h
python3 tools/art/mock.py [ROOM]  build/art/: rooms as the program draws them
python3 tools/art/figures.py      build/art/figures.png
```

`common.py` has the palette, `cells.py` the material of each cell, `figures.py` the parts of each pose, and `backdrops.py` the scenery, which has nothing of the original. `data.py` needs Docker for zx7, and Pillow is needed for all of them.

### Where it is not the original

- A sound does not stop the game, but for the death of Bruce.
- The figures move between the cells. Their places in the rules are those of the original.
- The menu shows a choice by its colour alone, and dims nothing.
