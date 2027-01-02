#!/bin/sh
# Never on the real screen; QLC_TEST_REAL_SCREEN=1 to watch (platforms/linux/check-test-guard.sh).
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
export LD_LIBRARY_PATH=../src
export DYLD_FALLBACK_LIBRARY_PATH=../src
# Plugin executables build flat into build/plugins/ (see plugins/CMakeLists.txt),
# not alongside this test.sh, so look one level up from the plugin source dir.
if [ -x ../../midi_test.app/Contents/MacOS/midi_test ]; then
    exec ../../midi_test.app/Contents/MacOS/midi_test
else
    ../../midi_test || exit $?
fi

# The Linux reader, over an ALSA that is the test itself (built on Linux only).
if [ -x ../../alsamidi_test ]; then
    exec ../../alsamidi_test
fi
