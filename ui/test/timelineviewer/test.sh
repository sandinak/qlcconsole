#!/bin/bash
# WIP repeat harness (not for merge): pastItsEndThenALittleOn many times, under load.
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
export LD_LIBRARY_PATH=../../src:../../../engine/src
export DYLD_FALLBACK_LIBRARY_PATH=../../src:../../../engine/src
if [ -x ./timelineviewer_test.app/Contents/MacOS/timelineviewer_test ]; then
    BIN=./timelineviewer_test.app/Contents/MacOS/timelineviewer_test
else
    BIN=./timelineviewer_test
fi
RUNS=${REPEAT_RUNS:-240}
PAR=$(sysctl -n hw.perflevel0.logicalcpu 2>/dev/null || nproc 2>/dev/null || echo 4)
PAR=$(( (PAR + 1) / 2 ))
OUT=$(mktemp -d)
# Load beside it: the whole timelineviewer test and the workbench test, over and over.
LOADERS=""
for l in 1 2; do
    ( while [ ! -f "$OUT/stop" ]; do $BIN >/dev/null 2>&1; done ) &
    LOADERS="$LOADERS $!"
done
if [ -d ../workbench ]; then
    ( cd ../workbench; while [ ! -f "$OUT/stop" ]; do ./test.sh >/dev/null 2>&1; done ) &
    LOADERS="$LOADERS $!"
fi
one() {
    i=$1
    $BIN pastItsEndThenALittleOn > "$OUT/run$i.log" 2>&1
    echo $? > "$OUT/run$i.rc"
}
i=0
while [ $i -lt $RUNS ]; do
    j=0; PIDS=""
    while [ $j -lt $PAR ] && [ $i -lt $RUNS ]; do
        one $i &
        PIDS="$PIDS $!"
        i=$((i + 1)); j=$((j + 1))
    done
    wait $PIDS
done
touch "$OUT/stop"
wait
FAILS=0; SKIPS=0; NEAREND=0; OTHER=0; INIT=0
for f in "$OUT"/run*.rc; do
    rc=$(cat "$f")
    n=${f%.rc}
    if [ "$rc" != 0 ]; then
        FAILS=$((FAILS + 1))
        if grep -q "initTestCase()" "$n.log"; then INIT=$((INIT + 1))
        elif grep -q "pastItsEndThenALittleOn() 'frame at\|FAIL.*pastItsEndThenALittleOn() frame at" "$n.log"; then NEAREND=$((NEAREND + 1))
        else OTHER=$((OTHER + 1)); fi
        grep -h "FAIL!" "$n.log" | head -2
    fi
    grep -q "^SKIP" "$n.log" && SKIPS=$((SKIPS + 1))
done
echo "REPEAT host=$(hostname -s) runs=$RUNS par=$PAR fails=$FAILS nearend=$NEAREND other=$OTHER init=$INIT skips=$SKIPS"
rm -rf "$OUT"
# Fails the run either way so the log comes back with the count.
exit 1
