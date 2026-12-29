#!/bin/sh
# stage.sh NAME "STEPS" SECONDS [TIME ...]: runs the NEX on an emulated Next with the steps of
# stage.lua, and saves pictures at each TIME to build/test/NAME.png. What the steps print goes to
# build/test/NAME.txt.
# PINESY_HARNESS is the folder of pinesy-harness, PINESY_HARNESS_IMAGES a folder for the copies of
# the SD card, BALL_BUILD the build: release (the default) or debug. With BALL_TAPE=no the card
# does not have the original. BALL_WAV is a file for what comes out of the machine.
: "${PINESY_HARNESS:?the folder of pinesy-harness}" "${PINESY_HARNESS_IMAGES:?a folder for the copies of the SD card}"
root=$(cd "$(dirname "$0")/../.." && pwd); build=${BALL_BUILD:-release}; name=$1; steps=$2; seconds=$3; shift 3
mkdir -p "$root/build/test"; scn="$root/build/test/$name.scn"
cat > "$scn" <<EOF
put $root/build/$build/Impossaball.nex /ball/Impossaball.nex
$([ "$BALL_TAPE" = no ] || echo "put $root/original/IMPOSBAL.TAP /ball/IMPOSBAL.TAP")
autostart .cd "/ball"
autostart .nexload Impossaball.nex
no-network
mame -nothrottle$([ "$BALL_WAV" ] && echo " -wavwrite $BALL_WAV")
$([ $# = 0 ] || echo "snap $*")
seconds $seconds
timeout 900
EOF
BALL_MAP="$root/build/$build/tmp/Impossaball.map" BALL_STAGE="$steps" PINESY_HARNESS_PROBE="$root/test/next/stage.lua" \
PINESY_HARNESS_RUNS="$root/build/test/runs" python3 "$PINESY_HARNESS/run.py" "$scn" > "$root/build/test/$name.log" 2>&1
grep '^exit\|FAIL\|rror' "$root/build/test/$name.log"
run="$root/build/test/runs/$name/latest"
grep 'harness: stage\|harness: log' "$run/mame.log" | sed 's/harness: //' > "$root/build/test/$name.txt"
cp "$run/montage.png" "$root/build/test/$name.png" 2>/dev/null
[ -L "$run/sd.img" ] && rm -f "$(readlink "$run/sd.img")"
exit 0
