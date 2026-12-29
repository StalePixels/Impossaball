# Tests

They need Python 3 and `original/IMPOSBAL.TAP`.

| Test | What it does | What it needs |
|---|---|---|
| `rules/run.sh [PASSES] [SEED]` | plays all levels here, beside the original in a simulated 48K Spectrum, with the same random keys. The state must be the same after each pass, every picture and every line of the floor must be where the original draws it, and it counts the passes with the original's length | a C compiler |
| `../tools/map/check.py` | decodes every item of the map from the tape | Pillow |
| `next/passes.sh` | plays on the Next, does the same passes with the rules here, and compares. Also counts pictures and frames | a C compiler, Pinesy |
| `rules/busiest.c` | counts the sprites and tiles for every place in every level. Its first lines say how to run it | a C compiler |
| `next/busiest.sh` | holds the busiest place on the Next, at 50 and at 60 Hz, and counts pictures and frames | Pinesy |
| `next/whole.sh` | goes through all levels on the Next, to a new high score and the title, and through the end of a game | Pinesy |
| `next/sound.py` | records the output of the Next, and compares the title tune and the notes of a short play with the original's speaker | a C compiler, numpy, Pinesy |
| `next/stage.sh NAME "STEPS" SECONDS TIMES` | does any steps on the Next and saves pictures. The first lines of `next/stage.lua` list the steps | Pinesy |
| `leaks.py` | looks for texts and bytes of the original in the NEX and in the files that git takes | the release |

`sim/` is the simulated Spectrum.

The tests of `next/` run `build/release`, or `build/debug` with `BALL_BUILD=debug`. They need two variables of the shell: `PINESY_HARNESS`, the folder of pinesy-harness, and `PINESY_HARNESS_IMAGES`, a folder for the copies of the SD card.
