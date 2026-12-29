#!/bin/sh
# passes.sh: a player changes keys at random for half a minute in levels 1, 3, 5 and 7. The passes
# on the Next must be those of the rules here, and there must be a picture for every frame.
# LEVELS="0 3" takes other levels, from 0. With ONE=1 one emulator runs at a time.
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root" || exit 2
tape=original/IMPOSBAL.TAP; out=build/test; mkdir -p $out
${CC:-cc} -O2 -Wall -o $out/replay test/rules/replay.c src/rules/rules.c src/rules/shared.c test/sim/z80.c test/sim/original.c || exit 2
state="input:3 ball:4 vel_along:1 vel_depth:1 events:1 clock:2 score:3 cylinders:1 dying:1 won:1"
bad=0
for level in ${LEVELS:-0 2 4 6}; do
    test/next/stage.sh passes$level "15 poke first_level $level;16.5 down m;17.2 up m;+0 pass 30 $state;+0 player 28 $((level + 1));+1 speed 25" 50 &
    [ "$ONE" ] && wait
done
wait
for level in ${LEVELS:-0 2 4 6}; do
    grep 'speed:' $out/passes$level.txt
    $out/replay $tape $level $out/passes$level.txt || bad=1
done
exit $bad
