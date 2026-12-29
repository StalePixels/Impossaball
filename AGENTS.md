# Impossaball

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
- `make` builds `build/debug/Impossaball.nex`. `make release` builds `build/release/Impossaball.nex`,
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
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How this game works

`docs/map.md` has the original: its data, its rules, its times. Read it first. The engine is written from it.

| File | What |
|---|---|
| `src/main.c` | start-up, the load, the order of the screens. Main memory |
| `src/hw.c`, `src/hw.h` | the page plan, the interrupt, the copper list, keys. Main memory |
| `src/rules/` | the rules and the scene. No drawing. Also compiles on another computer |
| `src/play/` | bank 16, with `rules/`: one life, sprites, scroll, level colours, the notes of the play |
| `src/front/` | bank 17: the load, the text screens, the panel, the beeper |
| `tools/map/` | reads the tape, the list of its items, and the check of it |
| `tools/art/` | paints the pictures and makes `data/art.bin` |
| `test/` | the tests ([test/README.md](test/README.md)) |

### Pages

`src/hw.h` has the table. `src/rules/orig.h` has the plan of page 11, which stays at 0x6000: the levels at their own address, and the original's tables lower. `front_load` fills it. MMU2 (0x4000) is the window for data. Whoever needs a page there maps it, and does not put it back. The interrupt does put it back.

### Time

The original does its work in passes of 4 to 7 frames. `play_life` runs `rules_pass` once for each, and `pass_frames` says how long the original takes for it. Between two passes the picture shows the way from the old state to the new one, so it is one pass late at the start of a pass and right at its end. At 60 Hz a frame counts for five sixths. In the busiest place, a frame with a pass in it has little time left at 60 Hz: after a change in `src/rules/` or `src/play/`, run `test/next/busiest.sh`, and use the step `cost` of `test/next/stage.lua` to see where the time goes.

`scene_take` keeps the state before a pass, `scene_passed` takes the new places, and `scene_make` gives the shapes for a moment between them.

### Picture

- **Layer 2**, 320x256, has the panel, the floor, the ceiling and the wall. It is drawn once, in the load. Nothing draws on it later. Row n of the floor, 0 at the wall, repeats after 32 + n pixels. The copper writes a new X scroll before each line. The play area is 240 pixels wide and the picture of a row 304, so a row has room for its whole period.
- **The tilemap** is on top of all. It has the sides of the frame, the text and the digits. It also hides what the scroll brings outside the play area, and closes the play area between lives. Its tiles and its map fill page 14: tile 174 is the last one that fits.
- **Sprites** have everything that moves, in 4-bit tiles. The nearest shape takes the lowest numbers. Pattern memory is a cache of 128 tiles (`slot_for`). `view_send` sends new tiles, then all attributes, after the interrupt.
- **The interrupt** comes at video line 152, right under the play area. All that changes the picture happens after it, before line 8 of the next frame.
- **Colours** of the level are indexes 80 to 244 of Layer 2. The second palette has ink and paper exchanged, for the flash when the ball is lost.

### Pictures and masks

The original's pictures are piles of repeated lines, or packed. `gfx/pictures.json` cannot describe those, so they have a loader of their own: `src/front/load.c` makes each one plain and XORs its mask from `data/art.bin`. `tools/art/paint.py` has the same rules and writes the masks. When you change a rule in one, change it in both.

- `python3 tools/art/paint.py` writes `data/art.bin`, `src/front/art.h`, `src/play/pictures.h`, and sheets in `build/art/`.
- `python3 tools/art/loading.py` paints the loading screen. Then run `tools/masks.py palette loading art/loading/screen.png` and `tools/masks.py make loading`.

`data/art.bin` goes in the NEX in front of SPO/OGE's own data, and `front_load` counts back from there. That data must exist, and the mask of the loading screen makes sure of it.

### Sound

- **The screens with text** stop for a note, as the original does. `src/front/beeper.c` plays it on the beeper, at 3.5 MHz with interrupts off, with the original's T-states.
- **The play** goes on during a note. `clips_make` makes each note of the play once into page 24, one DAC sample for each video line. `clip_play` asks for one. The interrupt writes it into the copper's list for the first 110 lines of the next frame, and the rest level a frame later. The DAC is at its middle at rest.

`test/next/sound.py` records what comes out of the machine. A comparison of samples in memory does not show a bad sound.

### Rules for a change

- The rules follow the original in every pass. After a change in `src/rules/`, run `test/rules/run.sh`.
- Keep the faults that `docs/map.md` lists.
- `src/rules/` uses the original's data only through `orig.h`, so that it runs on another computer.
- An array in a bank needs `src/bank.h`.
