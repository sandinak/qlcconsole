#!/bin/sh
# Never on the real screen; QLC_TEST_REAL_SCREEN=1 to watch (platforms/linux/check-test-guard.sh).
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
export LD_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src
export DYLD_FALLBACK_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src
export QT_LOGGING_RULES="default.debug=false"
if [ -x ./xbwalk_test.app/Contents/MacOS/xbwalk_test ]; then
    exec ./xbwalk_test.app/Contents/MacOS/xbwalk_test -maxwarnings 0
elif [ -x ./xbwalk_test ]; then
    exec ./xbwalk_test -maxwarnings 0
else
    # CoreMIDI only: not built off macOS (ui/test/CMakeLists.txt).
    echo "Nothing to test here (the X-Touch walk is macOS only)."
fi
