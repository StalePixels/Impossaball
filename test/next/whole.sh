#!/bin/sh
# whole.sh: through all levels, each near its end with no cylinder left, then level 1 again, where the
# clock runs out. Then the bonus for lives, a name for the high score, and the title.
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root" || exit 2
out=build/test
test/next/stage.sh whole "16.5 down m;17.2 up m;*0.8 poke cylinders 0;*0.8 poke clock 0x05 0;*0.8 poke ball 0xe0 0x03;*0.7 down p;*2 up p;*4 tap m;*4.6 tap m;85 print level 1" "${1:-100}" 20 30 60 85 90 95 99
grep life $out/whole.txt
levels=$(grep -o 'life at .* level [0-9]' $out/whole.txt | grep -o '[0-9]$' | uniq | head -9 | tr -d '\n')
[ "$levels" = 012345670 ] && echo "all levels, and the first again" || { echo "NOT ALL LEVELS: $levels"; exit 1; }
