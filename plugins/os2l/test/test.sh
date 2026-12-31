#!/bin/sh
# Never on the real screen; QLC_TEST_REAL_SCREEN=1 to watch (platforms/linux/check-test-guard.sh).
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
# The test links the os2l plugin library, built flat into build/plugins/
export LD_LIBRARY_PATH=../..
export DYLD_FALLBACK_LIBRARY_PATH=../..
# Plugin executables build flat into build/plugins/ (see plugins/CMakeLists.txt),
# not alongside this test.sh, so look one level up from the plugin source dir.
if [ -x ../../os2l_test.app/Contents/MacOS/os2l_test ]; then
    exec ../../os2l_test.app/Contents/MacOS/os2l_test
else
    exec ../../os2l_test
fi
