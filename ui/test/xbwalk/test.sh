#!/bin/sh
# Never on the real screen; QLC_TEST_REAL_SCREEN=1 to watch (platforms/linux/check-test-guard.sh).
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
export LD_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src
export DYLD_FALLBACK_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src
export QT_LOGGING_RULES="default.debug=false"
# QLC_XBWALK_SLOTS="a b;c": each group (";") in a process of its own, a fresh
# App each, with only those slots; its shots in a folder of its own (g1, g2...).
if [ -n "${QLC_XBWALK_SLOTS:-}" ] && [ -x ./xbwalk_test.app/Contents/MacOS/xbwalk_test ]; then
    rc=0; n=0; base="${QLC_SHOT_DIR:-}"
    IFS=';'; set -f
    for group in $QLC_XBWALK_SLOTS; do
        n=$((n + 1))
        [ -n "$base" ] && export QLC_SHOT_DIR="$base/g$n"
        echo "xbwalk group $n: $group"
        IFS=' '
        # shellcheck disable=SC2086
        ./xbwalk_test.app/Contents/MacOS/xbwalk_test -maxwarnings 0 $group || rc=1
        IFS=';'
    done
    exit $rc
fi
if [ -x ./xbwalk_test.app/Contents/MacOS/xbwalk_test ]; then
    exec ./xbwalk_test.app/Contents/MacOS/xbwalk_test -maxwarnings 0
elif [ -x ./xbwalk_test ]; then
    exec ./xbwalk_test -maxwarnings 0
else
    # CoreMIDI only: not built off macOS (ui/test/CMakeLists.txt).
    echo "Nothing to test here (the X-Touch walk is macOS only)."
fi
