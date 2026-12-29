#!/bin/sh
# busiest.sh: the ball held where the most sprites are (test/rules/busiest.c finds it), at 50 and
# at 60 Hz. There must be a picture for every frame, and no tile without a sprite.
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root" || exit 2
hold="15 poke first_level 7;16.5 down m;17.2 up m;+1.2 hold 9 ball 0x84 0x03 0x39 0x1e;+1.2 hold 9 dying 0;+1.2 hold 9 events 0;+2 speed 7"
test/next/stage.sh busy50 "$hold" 28 24 &
test/next/stage.sh busy60 "8 sixty;$hold;+3 print is_60hz 1" 28 24 &
wait
grep -h 'speed\|60hz' build/test/busy50.txt build/test/busy60.txt
