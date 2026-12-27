#!/bin/bash
# Fails when C++ code names something after a macro that <windows.h> defines.
#
# MinGW's <windows.h> (pulled in by Qt and the plugins) does
#   #define near
#   #define far
# so a variable, lambda or parameter called `near` or `far` compiles on macOS
# and Linux and then breaks only the Windows build in CI ("expected
# unqualified-id before '=' token"). It happened in 0.4.0 and twice more in
# 0.4.1 (a lambda in showtreecommand.cpp, a QString in monitor.cpp). The gate
# never builds with MinGW, so check-all.sh runs this before anything builds.
#
#   platforms/linux/check-win-macros.sh [--source <repo>]
#   platforms/linux/check-win-macros.sh --self-test
#
# Looks at code, not comments or strings: any identifier `near` or `far`.
# Exit 1 lists each place; exit 2: no C++ files found, so nothing was checked.

set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
[ "${1:-}" = "--source" ] && [ -n "${2:-}" ] && REPO="$2"

if [ "${1:-}" = "--self-test" ]; then
    T=$(mktemp -d) || exit 2
    trap 'rm -rf "${T:?}"' EXIT
    mkdir -p "$T/ui/src" "$T/build-x"; bad=0
    ok() { if [ "$2" = "$3" ]; then echo "ok - $1"; else echo "NOT OK - $1 (exit $2, expected $3)"; bad=1; fi; }
    run() { bash "$0" --source "$T" >/dev/null 2>&1; echo $?; }
    ok "no C++ files at all is an error, not a pass" "$(run)" 2
    printf '%s\n' 'int a = 1; // so near)' '/* heard' '   so far ("x") */' 'const char *s = "near = 1";' > "$T/ui/src/a.cpp"; echo 'int near = 1;' > "$T/build-x/moc.cpp"
    ok "the words in comments and strings are fine, in a copy with no git" "$(run)" 0
    echo 'auto near = [](int x) { return x; };' > "$T/ui/src/b.cpp"
    ok "a lambda called near is found in a copy with no git" "$(run)" 1
    ok "with its place" "$(bash "$0" --source "$T" | grep -c '^ui/src/b.cpp:1:')" 1
    git -C "$T" init -q && git -C "$T" add ui
    ok "and in a checkout" "$(run)" 1
    exit "$bad"
fi

# The pool builds a `git archive` copy, which has no .git: there `git ls-files`
# lists nothing, and until 2026-12-19 this check passed every pool gate unread.
sources() {
    if [ "$(git rev-parse --show-toplevel 2>/dev/null)" = "$(pwd -P)" ]; then
        git ls-files -- '*.cpp' '*.h' '*.hpp' '*.cc'
    else
        find . \( -name 'build*' -o -name .git \) -type d -prune -o -type f \
            \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' -o -name '*.cc' \) -print | sed 's|^\./||'
    fi
}
if [ -z "$(cd "$REPO" && sources | head -1)" ]; then
    echo "check-win-macros: found no C++ files in $REPO, so nothing was checked"
    exit 2
fi

# Strings and comments are blanked first (their newlines stay, for the line
# numbers), so what is left is code and any use of the two words breaks there.
hits=$(cd "$REPO" && sources \
    | grep -v -E '^(qmlui|hotplugmonitor/src/win32|plugins/.*/win32)/' \
    | tr '\n' '\0' | xargs -0 perl -0777 -ne '
        my @raw = split /\n/, $_, -1;
        s{R"([^()\s\\]{0,16})\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Za-z_])\x27(?:\\.|[^\x27\\\n])*\x27|//[^\n]*|/\*.*?\*/}
         {(my $t = $&) =~ s/[^\n]//g; $t || " "}gesx;
        my $n = 0;
        for my $l (split /\n/, $_, -1) { print "$ARGV:", $n + 1, ":$raw[$n]\n" if $l =~ /\b(?:near|far)\b/; $n++ }')

if [ -n "$hits" ]; then
    echo "check-win-macros: <windows.h> defines 'near' and 'far' as empty macros;"
    echo "these names break the Windows (MinGW) build. Rename them:"
    echo "$hits"
    exit 1
fi
exit 0
