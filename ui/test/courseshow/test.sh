#!/bin/sh
# Never on the real screen; QLC_TEST_REAL_SCREEN=1 to watch (platforms/linux/check-test-guard.sh).
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
export LD_LIBRARY_PATH=../../src:../../../engine/src
export DYLD_FALLBACK_LIBRARY_PATH=../../src:../../../engine/src
bin=./courseshow_test
[ -x ./courseshow_test.app/Contents/MacOS/courseshow_test ] && bin=./courseshow_test.app/Contents/MacOS/courseshow_test
# COURSE_TESTS="lessonTypingTheShow ...": only those test functions (the
# pool forwards it with GATE_ENV="COURSE_TESTS"), pictures too with --shots.
if [ -n "${COURSE_TESTS:-}" ]; then
    [ -n "${QLC_SHOT_DIR:-}" ] && export COURSE_SHOTS="$QLC_SHOT_DIR"
    prog=./courseshowlevels_test
    [ -x ./courseshowlevels_test.app/Contents/MacOS/courseshowlevels_test ] && prog=./courseshowlevels_test.app/Contents/MacOS/courseshowlevels_test
    # shellcheck disable=SC2086
    exec "$prog" -maxwarnings 0 $COURSE_TESTS
fi
# The pool's --shots gives QLC_SHOT_DIR: take the course's pictures into it,
# each picture test in a process of its own (nothing an earlier test did shows).
if [ -n "${QLC_SHOT_DIR:-}" ]; then
    export COURSE_SHOTS="$QLC_SHOT_DIR"
    rc=0
    for t in lessonPictures levelTwoPictures lessonTwoSixFiresAHit lessonTwoSevenPlaysTheStomps \
             lessonFocusAndCalibration levelThreeMorePictures levelThreePictures lessonTypingTheShow; do
        "$bin" "$t" || rc=1
    done
    exit $rc
fi
# The course in two programs, each half of it (CMakeLists.txt): both run.
rc=0
for name in courseshow_test courseshowlevels_test; do
    prog=./$name
    [ -x ./$name.app/Contents/MacOS/$name ] && prog=./$name.app/Contents/MacOS/$name
    "$prog"
    r=$?
    # the first failure's status, as an exec would give it (a crash's 128+n)
    [ $r -ne 0 ] && [ $rc -eq 0 ] && rc=$r
done
exit $rc
