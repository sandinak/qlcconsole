#!/bin/bash
# Install a bench build (docs/dev/BENCH_APP.md) BESIDE the real app:
#
#   install-bench-app.sh [--app "<path>/qlcconsole X-Touch bench.app"] [HOST ...]
#   install-bench-app.sh --selftest
#
# The bench app goes to APPS_DIR (default /Applications) under its own name
# (from package-local.sh BENCH_SUFFIX=..., default "~/qlcconsole X-Touch
# bench.app"). It never touches qlcconsole.app: it refuses an app named
# qlcconsole.app, one whose bundle id is the real app's, or one built without
# its own settings, and it never moves, replaces or deletes anything but an
# older copy of the same bench app (kept in "<name>-prev.noindex/", named by
# build, where Spotlight doesn't offer it; one generation). No HOST: this Mac.
# HOST: a name from gate-hosts.conf or an ssh destination.
set -euo pipefail
SCRIPTDIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CONF="${GATE_HOSTS:-$SCRIPTDIR/gate-hosts.conf}"
REAL_ID=com.bransonmatheson.qlcconsole
APP="$HOME/qlcconsole X-Touch bench.app"
SSHOPT=(-o BatchMode=yes -o ConnectTimeout=10)

# The checks, on the app as built: no install starts without them.
check_app() { # <app>
    local app="$1" base id pb=/usr/libexec/PlistBuddy
    base=$(basename "$app")
    [ -d "$app/Contents" ] || { echo "ERROR: no app at $app"; return 1; }
    [ "$base" = qlcconsole.app ] && { echo "ERROR: $base is the real app's name; a bench app has its own"; return 1; }
    case "$base" in *.app) ;; *) echo "ERROR: $base is not an .app"; return 1 ;; esac
    id=$($pb -c "Print :CFBundleIdentifier" "$app/Contents/Info.plist" 2>/dev/null || true)
    case "$id" in
        "$REAL_ID"|"") echo "ERROR: $base has the real app's bundle id ($id): not a bench build"; return 1 ;;
        "$REAL_ID".*) ;;
        *) echo "ERROR: $base: unexpected bundle id $id"; return 1 ;;
    esac
    # Built with its own settings: the binary names "qlcconsole-<suffix>".
    if [ -f "$app/Contents/MacOS/qlcconsole" ] && [ "${CHECK_SETTINGS:-1}" = 1 ]; then
        grep -q -a -l "qlcconsole-${id#$REAL_ID.}" "$app/Contents/MacOS/qlcconsole" "$app/Contents/Frameworks/"lib*.dylib 2>/dev/null \
            || { echo "ERROR: $base was not built with QLC_BENCH_SUFFIX=${id#$REAL_ID.} (its settings would be the real app's)"; return 1; }
    fi
}

# Runs where the app goes: $1 the zip, $2 the app's name.
remote_install() {
    cat <<'REMOTE'
set -u
z="$1"; n="$2"; d="${APPS_DIR:-/Applications}"
trap 'rm -f "$z"; rm -rf "$d/.bench-new.$$"' EXIT
case "$n" in qlcconsole.app|""|*/*) echo "  refused: $n"; exit 1 ;; esac
if pgrep -f "^$d/$n/Contents/MacOS/" >/dev/null; then echo "  $n is running: quit it first"; exit 1; fi
before=""; [ -e "$d/qlcconsole.app" ] && before=$(stat -f '%i %m' "$d/qlcconsole.app")
mkdir "$d/.bench-new.$$" && ditto -x -k "$z" "$d/.bench-new.$$" || { echo "  could not unpack into $d"; exit 1; }
[ -d "$d/.bench-new.$$/$n" ] || { echo "  the zip holds no $n"; exit 1; }
s="${n%.app}"; k="$d/$s-prev.noindex"; o=""
if [ -d "$d/$n" ]; then
    b=$(/usr/libexec/PlistBuddy -c "Print :CFBundleVersion" "$d/$n/Contents/Info.plist" 2>/dev/null)
    case "$b" in ''|*[!0-9A-Za-z.-]*) b=unknown ;; esac
    o="$k/$s-$b.app.prev"
    mkdir -p "$k" && rm -rf "$o" && mv "$d/$n" "$o" || { echo "  could not keep the previous bench app in $k"; exit 1; }
fi
mv "$d/.bench-new.$$/$n" "$d/$n" || { echo "  could not move it into $d"; [ -n "$o" ] && mv "$o" "$d/$n"; exit 1; }
if [ -n "$o" ]; then
    for p in "$k/$s"-*.app.prev; do [ "$p" = "$o" ] || rm -rf "$p"; done
    echo "  kept the previous bench app as $o"
fi
if [ "${VERIFY:-1}" = 1 ]; then codesign --verify --deep --strict "$d/$n" || { echo "  codesign verify FAILED"; exit 1; }; fi
after=""; [ -e "$d/qlcconsole.app" ] && after=$(stat -f '%i %m' "$d/qlcconsole.app")
[ "$before" = "$after" ] || { echo "  ERROR: qlcconsole.app changed"; exit 1; }
v=$(/usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$d/$n/Contents/Info.plist" 2>/dev/null)
b=$(/usr/libexec/PlistBuddy -c "Print :CFBundleVersion" "$d/$n/Contents/Info.plist" 2>/dev/null)
echo "  installed $d/$n $v ($b); qlcconsole.app untouched"
REMOTE
}

dest_of() {
    local name dest
    [ -f "$CONF" ] && while read -r name dest _; do
        case "$name" in ''|'#'*) continue ;; esac
        [ "$name" = "$1" ] && { echo "$dest"; return; }
    done < "$CONF"
    echo "$1"
}

install_on() { # <host|local> <zip> <name>
    local d; d=$(dest_of "$1")
    echo "== $1${d:+ ($d)}"
    if [ "$d" = local ]; then
        local z; z=$(mktemp "${TMPDIR:-/tmp}/qlc-bench.XXXXXX") && cp "$2" "$z" \
            && remote_install | bash -s "$z" "$3"
    else
        local where
        where=$(ssh "${SSHOPT[@]}" "$d" 'z=$(mktemp "${TMPDIR:-/tmp}/qlc-bench.XXXXXX") && cat > "$z" && echo "$z"' < "$2") \
            || { echo "  could not copy to $d"; return 1; }
        remote_install | ssh "${SSHOPT[@]}" "$d" bash -s "$where" "'$3'"
    fi
}

selftest() {
    local tmp fails=0 out
    tmp=$(mktemp -d "${TMPDIR:-/tmp}/install-bench.XXXXXX") || return 1
    ok() { echo "ok - $1"; }
    no() { echo "not ok - $1"; fails=$((fails + 1)); }
    mkapp() { # <dir> <name> <id>
        mkdir -p "$1/$2/Contents/MacOS"
        /usr/libexec/PlistBuddy -c "Add CFBundleIdentifier string $3" -c "Add CFBundleShortVersionString string 9.9.9" \
            -c "Add CFBundleVersion string 4242" "$1/$2/Contents/Info.plist" >/dev/null
    }
    mkapp "$tmp/src" "qlcconsole X-Touch bench.app" "$REAL_ID.xtbench"
    mkapp "$tmp/src" "qlcconsole.app" "$REAL_ID"
    mkapp "$tmp/src" "qlcconsole fake bench.app" "$REAL_ID"
    mkdir -p "$tmp/Apps/qlcconsole.app/Contents"; echo design > "$tmp/Apps/qlcconsole.app/Contents/design"
    local snap; snap=$(cd "$tmp/Apps" && find qlcconsole.app -type f -exec shasum {} + | sort; stat -f '%i %m' qlcconsole.app)
    out=$(APPS_DIR="$tmp/Apps" VERIFY=0 "$0" --app "$tmp/src/qlcconsole X-Touch bench.app" local 2>&1)
    printf '%s' "$out" | grep -q "9.9.9 (4242); qlcconsole.app untouched" && ok "installs beside, says the version" || no "installs beside: $out"
    [ -f "$tmp/Apps/qlcconsole X-Touch bench.app/Contents/Info.plist" ] && ok "the bench app is in place" || no "the bench app is in place"
    out=$(APPS_DIR="$tmp/Apps" VERIFY=0 "$0" --app "$tmp/src/qlcconsole X-Touch bench.app" local 2>&1)
    [ -d "$tmp/Apps/qlcconsole X-Touch bench-prev.noindex/qlcconsole X-Touch bench-4242.app.prev" ] && [ ! -e "$tmp/Apps/qlcconsole X-Touch bench.app.prev" ] \
        && ok "a second install keeps the first, named by build, where Spotlight doesn't look" || no "keeps the first: $out"
    out=$(APPS_DIR="$tmp/Apps" VERIFY=0 "$0" --app "$tmp/src/qlcconsole.app" local 2>&1) && no "refuses qlcconsole.app" \
        || { printf '%s' "$out" | grep -q "real app's name" && ok "refuses an app named qlcconsole.app" || no "refuses qlcconsole.app: $out"; }
    out=$(APPS_DIR="$tmp/Apps" VERIFY=0 "$0" --app "$tmp/src/qlcconsole fake bench.app" local 2>&1) && no "refuses the real id" \
        || { printf '%s' "$out" | grep -q "real app's bundle id" && ok "refuses the real app's bundle id" || no "refuses the real id: $out"; }
    [ "$snap" = "$(cd "$tmp/Apps" && find qlcconsole.app -type f -exec shasum {} + | sort; stat -f '%i %m' qlcconsole.app)" ] \
        && ok "qlcconsole.app is byte-identical, same inode and time" || no "qlcconsole.app changed"
    [ ! -e "$tmp/Apps/qlcconsole.app.prev" ] && [ ! -e "$tmp/Apps/qlcconsole-prev.noindex" ] && ok "no copy of qlcconsole.app was made" || no "a copy of qlcconsole.app appeared"
    rm -rf "$tmp"
    [ $fails = 0 ] && echo "selftest: all passed" || echo "selftest: $fails failed"
    return $fails
}

HOSTS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --app) shift; APP="${1:?--app needs a path}" ;;
        --selftest) CHECK_SETTINGS=0 selftest; exit $? ;;
        -h|--help) sed -n '2,15p' "$0"; exit 0 ;;
        *) HOSTS+=("$1") ;;
    esac
    shift
done
[ ${#HOSTS[@]} = 0 ] && HOSTS=(local)
APP="${APP%/}"
check_app "$APP"
NAME=$(basename "$APP")
ZIP=$(mktemp "${TMPDIR:-/tmp}/qlc-bench-zip.XXXXXX")
trap 'rm -f "$ZIP"' EXIT
rm -f "$ZIP"; ditto -c -k --keepParent "$APP" "$ZIP.zip" && mv "$ZIP.zip" "$ZIP"
rc=0
for h in "${HOSTS[@]}"; do install_on "$h" "$ZIP" "$NAME" || rc=1; done
exit $rc
