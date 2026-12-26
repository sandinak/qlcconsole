#!/bin/bash
# Which test dirs a change touches (the --quick selection).
#
#   platforms/linux/quick-tests.sh REPO < changed-files    (one path a line)
#
# Prints ALL (the build or the test runner changed) or the test dirs, space
# separated, or nothing (no test dir touched). Used by the gate script and by
# the pool's Linux/Pi targets (platforms/macos/gate-linux.sh), so both pick
# the same tests: a test's own files; a test that #includes a changed
# source's header, with its folder or without; a plugin's test for its sources; everything when CMake
# files or the runner changed.
#
#   platforms/linux/quick-tests.sh --self-test    on a made-up tree
if [ "${1:-}" = --self-test ]; then
    T=$(mktemp -d) || exit 1; trap 'rm -rf "$T"' EXIT
    mkdir -p "$T/ui/test/plain" "$T/ui/test/folder" "$T/ui/test/other" "$T/engine/test/angle"
    echo '#include "layerspanel.h"' > "$T/ui/test/plain/plain_test.cpp"
    echo '#include "monitor/layerspanel.h"' > "$T/ui/test/folder/folder_test.cpp"
    echo '#include <layerspanel.h>' > "$T/engine/test/angle/angle_test.cpp"
    echo '#include "monitor/oldlayerspanel.h"' > "$T/ui/test/other/other_test.cpp"
    bad=0
    want() {    # changed file, the picks it must give
        got=$(echo "$1" | bash "$0" "$T"); got=$(echo $got)
        [ "$got" = "$2" ] || { echo "quick-tests.sh self-test: $1 picked [$got], not [$2]"; bad=1; }
    }
    want ui/src/monitor/layerspanel.cpp "engine/test/angle ui/test/folder ui/test/plain"
    want ui/src/monitor/oldlayerspanel.h "ui/test/other"
    want ui/test/other/other_test.cpp "ui/test/other"
    want CMakeLists.txt ALL
    want docs/index.md ""
    [ $bad = 0 ] && echo "quick-tests.sh self-test: ok"
    exit $bad
fi
REPO="${1:?usage: quick-tests.sh REPO < changed-files}"
CHANGED=$(cat)
QUICK_TESTS=""
for f in $CHANGED; do
    case "$f" in
        CMakeLists.txt|*.cmake|unittest.sh|platforms/linux/unittest*|*/test/CMakeLists.txt|engine/test/common/*|ui/test/common/*)
            QUICK_TESTS=ALL ;;
        engine/test/*/*|ui/test/*/*|ai/test/*/*)
            QUICK_TESTS="$QUICK_TESTS $(echo "$f" | cut -d/ -f1-3)" ;;
        plugins/*/test/*)
            QUICK_TESTS="$QUICK_TESTS $(echo "$f" | cut -d/ -f1-3)" ;;
    esac
    case "$f" in
        plugins/*/test/*) ;;
        plugins/*)
            p=$(echo "$f" | cut -d/ -f2)
            [ -f "$REPO/plugins/$p/test/test.sh" ] && QUICK_TESTS="$QUICK_TESTS plugins/$p/test" ;;
    esac
    case "$f" in
        *.h|*.cpp)
            stem=$(basename "$f"); stem="${stem%.*}"
            for d in $(cd "$REPO" && grep -rlE "#include [\"<]([^\">]*/)?$stem\.h[\">]" engine/test ui/test ai/test plugins/*/test 2>/dev/null \
                       | cut -d/ -f1-3 | sort -u); do
                case "$d" in engine/test/common|ui/test/common) continue ;; esac
                QUICK_TESTS="$QUICK_TESTS $d"
            done ;;
    esac
done
case " $QUICK_TESTS " in *" ALL "*) QUICK_TESTS=ALL ;; esac
[ "$QUICK_TESTS" = ALL ] || QUICK_TESTS=$(printf '%s\n' $QUICK_TESTS | sort -u | tr '\n' ' ')
printf '%s\n' "$QUICK_TESTS"
