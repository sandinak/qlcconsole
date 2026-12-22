#!/bin/bash
# The performance guard (make perf) on another Mac of the pool, for a commit:
#
#   platforms/macos/perf-remote.sh HOST [REV]      (make perf-remote HOST=newaudio)
#
# HOST is a name in gate-hosts.conf. The commit (default HEAD) is copied there
# with git archive, under the pool's lock (gate-lock.sh: no gate shares the
# Mac while it measures), and tools/perf/guard.py runs on it against that
# Mac's own baseline in docs/perf-data (baseline-<host class>.csv). The
# result line comes back as build-perf/guard-result-<HOST>.txt, with the
# full SHA, which publish.sh accepts as it does ender's own
# build-perf/guard-result.txt.
#
# Why (2026-12-20): ender failed 0.6.0's guard three times while 0.6.0 was
# faster than the baseline's own commit side by side; macOS kept the light
# real-time loads on ender's efficiency cores at ~1.5 GHz (powermetrics),
# at any priority. A release should not wait on one Mac: any quiet pool Mac
# with a baseline recorded from the same commit as ender's can answer.
#
# A Mac with no baseline yet: record one from the commit ender's baseline
# names (its "# rev:" line) with PERF_ARGS=--record on that commit, and
# commit the file with the reason (docs/dev/RELEASE.md, step 0).
#
# Env: PERF_ARGS (more guard.py arguments), GATE_HOSTS (the conf).
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
CONF="${GATE_HOSTS:-$HERE/gate-hosts.conf}"
H="${1:-}"; REV="${2:-HEAD}"
[ -n "$H" ] || { echo "usage: perf-remote.sh HOST [REV] (a gate-hosts.conf name)"; exit 2; }

read -r _ DEST QT XPATH _ < <(awk -v h="$H" '$1 == h' "$CONF") || true
[ -n "${DEST:-}" ] || { echo "perf-remote: no host '$H' in $CONF"; exit 2; }
[ "$DEST" != local ] || { echo "perf-remote: $H is this Mac: run make perf"; exit 2; }
SHA=$(git -C "$REPO" rev-parse --verify "$REV^{commit}") || exit 2
ID=perf-${SHA:0:12}-$(date +%Y%m%d-%H%M%S)-$$
S=(ssh -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=30 "$DEST")
P='export PATH='"$([ "$XPATH" != - ] && echo "$XPATH:")"'/opt/homebrew/bin:$PATH;'
lock() { { cat "$HERE/gate-lock.sh"; echo "$1"; } | "${S[@]}" bash -s 2>/dev/null | tail -1; }

echo "perf-remote: ${SHA:0:12} on $H ($DEST); waiting for its lock"
until [ "$(lock "gl_try '$ID' '$SHA' '$(hostname -s)'")" = "@@ok" ]; do sleep 15; done
trap 'lock "gl_release $ID" >/dev/null; "${S[@]}" "rm -rf ~/gates/$ID ~/gates/$ID.running ~/gates/$ID.pid" 2>/dev/null' EXIT
"${S[@]}" "mkdir -p ~/gates/$ID && touch ~/gates/$ID.running" &&
  git -C "$REPO" archive "$SHA" | gzip -1 | "${S[@]}" "tar -xz -C ~/gates/$ID" || { echo "perf-remote: copy failed"; exit 1; }
mkdir -p "$REPO/build-perf"
echo "perf-remote: measuring ($(date +%T); about 10 minutes, longer at nice 19 in working hours)"
# One connection that waits there; caffeinate keeps the Mac awake for it.
# Its shell's pid is the lock's sign of life: gate-lock.sh counts a holder
# with no live <id>.pid as gone after 15 minutes (GL_GRACE), and a guard at
# nice 19 in working hours can take longer than that.
"${S[@]}" "$P echo \$\$ > ~/gates/$ID.pid; cd ~/gates/$ID && caffeinate -ims python3 tools/perf/guard.py --qt $QT --rev $SHA ${PERF_ARGS:-}" \
  > "$REPO/build-perf/perf-remote-$H.log" 2>&1
rc=$?
if "${S[@]}" "cat ~/gates/$ID/build-perf/guard-result.txt" > "$REPO/build-perf/guard-result-$H.txt" 2>/dev/null &&
   [ -s "$REPO/build-perf/guard-result-$H.txt" ]; then
  tail -4 "$REPO/build-perf/perf-remote-$H.log"
  echo "perf-remote: $(cat "$REPO/build-perf/guard-result-$H.txt") -> build-perf/guard-result-$H.txt"
else
  rm -f "$REPO/build-perf/guard-result-$H.txt"
  tail -20 "$REPO/build-perf/perf-remote-$H.log"; echo "perf-remote: no result from $H (rc $rc)"; [ $rc -ne 0 ] || rc=1
fi
exit $rc
