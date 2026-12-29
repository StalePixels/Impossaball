#!/bin/sh
# run.sh [PASSES] [SEED]: the rules and the scene on all levels, beside the original.
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root" || exit 2
passes=${1:-4000}; seed=${2:-1}; tape=original/IMPOSBAL.TAP; out=build/test
mkdir -p $out
sources="src/rules/rules.c src/rules/shared.c test/sim/z80.c test/sim/original.c"
${CC:-cc} -O2 -Wall -o $out/compare test/rules/compare.c $sources || exit 2
${CC:-cc} -O2 -Wall -o $out/scene test/rules/scene.c src/rules/scene.c $sources || exit 2
bad=0
for level in 0 1 2 3 4 5 6 7; do
    $out/compare $tape $level "$passes" "$seed" || bad=1
    $out/scene $tape $level "$passes" "$seed" || bad=1
done
[ $bad = 0 ] && echo "all the same" || echo "NOT THE SAME"
exit $bad
