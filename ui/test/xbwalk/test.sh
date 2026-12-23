#!/bin/sh
# Never on the real screen; QLC_TEST_REAL_SCREEN=1 to watch (platforms/linux/check-test-guard.sh).
[ "${QLC_TEST_REAL_SCREEN:-}" = 1 ] || export QT_QPA_PLATFORM=offscreen
export LD_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src
export DYLD_FALLBACK_LIBRARY_PATH=../../src:../../../engine/src:../../../webaccess/src
export QT_LOGGING_RULES="default.debug=false"
# QLC_XBWALK_SLOTS="a b;c": each group (";") in a process of its own, a fresh
# App each, with only those slots; its shots in a folder of its own (g1, g2...).
# WALK-ONLY (QLC_WALK_BENCH_APP=1): the account's own qlcconsole preferences,
# byte for byte, before and after; the bench app bundle this build made.
prefs_check() {
    real_home=$(dscl . -read "/Users/$(id -un)" NFSHomeDirectory 2>/dev/null | awk '{print $2}')
    [ -n "$real_home" ] || return 0
    out="${QLC_SHOT_DIR:-.}/prefs-check.txt"
    mkdir -p "$(dirname "$out")"
    for f in org.qlcplus.qlcconsole.plist org.qlcplus.qlcconsole-xtbench.plist; do
        p="$real_home/Library/Preferences/$f"
        if [ -f "$p" ]; then
            echo "$1 $f: $(shasum -a 256 "$p" | cut -c1-64) $(stat -f '%z bytes, modified %Sm' "$p")" >> "$out"
        else
            echo "$1 $f: not there" >> "$out"
        fi
    done
    if [ "$1" = after ]; then
        app=$(find ../../.. -maxdepth 4 -name 'qlcconsole X-Touch bench.app' -type d 2>/dev/null | head -1)
        if [ -n "$app" ]; then
            pl="$app/Contents/Info.plist"
            echo "built: $app: CFBundleIdentifier $(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$pl" 2>&1), CFBundleName $(/usr/libexec/PlistBuddy -c 'Print :CFBundleName' "$pl" 2>&1)" >> "$out"
        else
            echo "built: no 'qlcconsole X-Touch bench.app' under the build" >> "$out"
        fi
    fi
}
if [ -n "${QLC_WALK_BENCH_APP:-}" ]; then
    base0="${QLC_SHOT_DIR:-}"
    prefs_check before
fi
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
    if [ -n "${QLC_WALK_BENCH_APP:-}" ]; then
        sleep 3     # cfprefsd writes a little later
        QLC_SHOT_DIR="$base0" prefs_check after
    fi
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
