#!/bin/sh
# Never on the real screen; QLC_TEST_REAL_SCREEN=1 to watch (platforms/linux/check-test-guard.sh).
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
export LD_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src:../../../engine/test/iopluginstub
export DYLD_FALLBACK_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src:../../../engine/test/iopluginstub
# A whole walk is one test function: longer than QtTest's five minutes on a slow Mac.
export QTEST_FUNCTION_TIMEOUT=1800000
export QT_LOGGING_RULES="default.debug=false"
if [ -x ./boardbenchwalk_test.app/Contents/MacOS/boardbenchwalk_test ]; then
    exec ./boardbenchwalk_test.app/Contents/MacOS/boardbenchwalk_test -maxwarnings 0
fi
exec ./boardbenchwalk_test -maxwarnings 0
