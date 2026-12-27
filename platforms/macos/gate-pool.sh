#!/bin/bash
# The gate pool: run ./check-all.sh for one commit on whichever Mac is idle
# (or the one you name), in a throwaway copy there.
#
#   platforms/macos/gate-pool.sh [--host NAME|auto] [--rev REV] [-- ARGS...]
#   platforms/macos/gate-pool.sh --status      what auto would see, and pick
#   platforms/macos/gate-pool.sh --self-test   the run script and the shot
#                                              fetch-back, on a scratch ~/gates
#   ./check-all.sh --remote NAME|auto [--rev REV] [--leg ... | --quick | --strict]
#
# Screenshots: --shots DIR (check-all.sh --shots DIR) gives the tests
# QLC_SHOT_DIR=~/gates/<id>.shots on the host, and when the gate ends --
# passed or failed -- copies what they wrote into DIR here and removes it
# there. (The tests' HOME is private and the copy is deleted, so a path in
# the test, a dot-file in the host's home or an scp afterwards is never
# needed.) GATE_ENV="NAME ..." sends those variables' values along too (e.g.
# COURSE_RIG=1), for the tests that run only with them; not PATH, HOME or
# the gate's own.
#
# REV (default HEAD) must be committed: the copy is `git archive REV`, so
# what is gated is exactly that SHA -- push it with `git push origin
# <sha>:main`, never the branch name. ARGS go to that copy's check-all.sh.
#
# Hosts: gate-hosts.conf beside this script. auto asks every host at once
# (5 s to answer) for its load average over its performance cores and
# whether a gate is already running there (a check-all.sh process, or
# another gate's lock or claim in ~/gates), skips busy and unreachable ones
# and those without their Qt, and picks the smallest
#     minutes * (1 + load / performance cores)
# -- an idle fast Mac first, a loaded one only when it still beats an idle
# slow one. Nothing free: this Mac ("local" in the file).
#
# One gate per host: before it copies anything there, the pool takes the
# host's lock (~/gates/.gatelock; gate-lock.sh beside this script). While
# another gate holds the host -- that lock, a gate's ~/gates/*.running, or
# an agent's ~/gates/.vallock -- it WAITS, polling every GATE_POOL_POLL
# seconds (default 30) and saying so: "waiting for val: gate 3c423d721a5f
# running since 11:51". A holder whose gate is dead (or never started), or
# that is over 2 h old, is stale and cleared. The gate drops the lock when
# it ends, even with this end gone.
#
# The copy runs detached on the host (nohup), so an ssh drop -- dink's VPN
# blips -- doesn't kill it; this script polls it every 20 s, prints its
# progress, and waits out an unreachable stretch of up to GATE_POOL_PATIENCE
# seconds (default 1800). Ctrl-C stops the gate there and removes the copy.
#
# The Linux leg (platforms/macos/gate-linux.sh): next to the Mac's gate, from
# here, the pool compiles and tests the same commit on the Linux build host
# (GCC 14, Qt 6.8 -- what CI's Linux job breaks on). The hosts are listed in
# gate-linux-hosts.conf (GATE_LINUX_HOST=user@ip overrides it with one): the
# leg takes the first one that is up, has the toolchain and no gate running,
# else waits for whichever frees first, longest-waiting gate first
# (gate-linux.sh; --status says which it would pick). It has the host's lock
# like any gate, runs while the Mac gate does, and its result joins the
# summary: gate=0 needs it green.
# Host unreachable: gate=1, "linux=99", unless ALLOW_SKIP=1 (then
# "linux=skipped", like a skipped Mac leg). Not run for --quick or --leg
# (partial runs, not gates), or with GATE_LINUX=off.
#
# --remote auto never parks on one busy host: with nothing free it waits and,
# every GATE_POOL_POLL seconds, looks at all hosts again and takes the first
# that frees up ("moved from X to Y (Y freed up)"). Waiting runs queue in
# ~/gates-queue/ (a ticket per run, <start epoch>-<pid>): a freed host goes
# to the oldest live ticket whose run can use that host, so the run that
# waited longest wins, and one that waits for a busy host never keeps the
# others from a free one; a dead run's ticket is ignored. --remote NAME still waits for that host.
# A host with the conf flag "nice" (someone's own Mac) runs the gate at
# nice 20, the whole tree.
#
# Linux and the Pi as targets (--quick / --strict only; not gates): --remote
# linux runs the selected tests on the Linux build host, --remote pi on the
# Raspberry Pi, --remote NAME on any host of gate-linux-hosts.conf. The run is
# gate-linux.sh in a partial mode: Ninja, GCC (-Werror, its own set; the
# clang-only classes of the Mac Werror leg don't exist there), Debug for
# --quick (Release on the Pi) and Debug + Release for --strict, the host's
# lock (waits like a Mac), and the same result line. --remote auto takes the
# Linux host for --quick/--strict only when every Mac is busy or down; the Pi
# never (it is slow: --remote pi). --status lists the Macs, the Linux host and
# the Pi. Hosts are probed by the address in the conf files, never an mDNS
# name. A conf host with the flag "bench" (dink) is only ever picked by name.
#
# The last block is the gate's summary; its first line is the result:
#     gate=0 host=newaudio qt=6.12.0 rev=3c423d721a5f linux=0 linux_qt=6.8.2
# (gate=99: the host couldn't be reached or the copy failed; 98: lost
# touch with it mid-gate.) The exit status is N. Kept on the host, small:
# ~/gates/<id>.log (check-all's output) and ~/gates/<id>.summary.txt, plus
# ~/gates/<id>.logs/ (every leg's full log) when the gate failed; this Mac
# keeps a copy of the summary as build-gate-logs/pool-<id>.txt.
set -u

# Run from a private copy of the pool scripts (this one, gate-linux.sh,
# gate-lock.sh, the conf files): bash reads a script as it runs, so editing or
# checking out the clone mid-run would break a running gate. GATE_POOL_REPO is
# the real clone (what is archived); the copy is removed when the run ends.
if [ -z "${GATE_POOL_SNAP:-}" ] && [ "${GATE_POOL_NOSNAP:-0}" != 1 ]; then
    SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    SNAP=$(mktemp -d "${TMPDIR:-/tmp}/gate-pool-snap.XXXXXX") || exit 2
    mkdir -p "$SNAP/platforms/macos" && cp "$SRC"/gate-*.sh "$SRC"/gate-*.conf "$SNAP/platforms/macos/" \
        || { echo >&2 "gate-pool.sh: cannot copy the scripts to $SNAP"; rm -rf "$SNAP"; exit 2; }
    export GATE_POOL_SNAP="$SNAP" GATE_POOL_REPO="$(cd "$SRC/../.." && pwd)"
    # This Mac stays awake for the whole run, its wait for a host included: the
    # host's gate keeps only the host awake, and a Mac that sleeps while it
    # waits starts nothing (ender, 2026-12-18: asleep from 22:42 to 08:30 with
    # runs queued). -w: it ends with this script, however that ends.
    if command -v caffeinate >/dev/null 2>&1; then
        caffeinate -ims -w $$ </dev/null >/dev/null 2>&1 &
    fi
    # The child handles Ctrl-C itself; this shell only waits and cleans up.
    trap : INT TERM
    bash "$SNAP/platforms/macos/gate-pool.sh" "$@"; rc=$?
    rm -rf "$SNAP"
    exit "$rc"
fi

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="${GATE_POOL_REPO:-$(cd "$HERE/../.." && pwd)}"
CONF="${GATE_HOSTS:-$HERE/gate-hosts.conf}"
PATIENCE="${GATE_POOL_PATIENCE:-1800}"
POLL="${GATE_POOL_POLL:-30}"
LOCKLIB="$HERE/gate-lock.sh"
. "$HERE/gate-mem.sh"
SSHOPT=(-o BatchMode=yes -o ConnectTimeout=5 -o ServerAliveInterval=15 -o ServerAliveCountMax=4)

SNAPPROBE=""
WANT=auto
REV=HEAD
STATUS=0
SHOTS=""
SELFTEST=0
while [ $# -gt 0 ]; do
    case "$1" in
        --host)   shift; WANT="${1:?--host needs a name or auto}" ;;
        --rev)    shift; REV="${1:?--rev needs a commit}" ;;
        --status) STATUS=1 ;;
        --shots)  shift; SHOTS="${1:?--shots needs a directory}" ;;
        --self-test) SELFTEST=1 ;;
        --snap-probe) shift; SNAPPROBE="${1:?}" ;;
        --)       shift; break ;;
        -h|--help) sed -n '2,70p' "$0"; exit 0 ;;
        *) echo >&2 "gate-pool.sh: unknown option '$1' (try --help)"; exit 2 ;;
    esac
    shift
done
ARGS=("$@")
# (self-test only) hold until FILE exists, then finish: proves the run is on its copy
if [ -n "$SNAPPROBE" ]; then
    echo "snap-probe: started from $HERE repo $REPO"
    while [ ! -e "$SNAPPROBE" ]; do sleep 0.2; done
    echo "snap-probe: finished"
    exit 0
fi

# Run a script (stdin) on host i: through ssh, or here for "local".
on() { # <i> [ssh options...]
    local i=$1; shift
    if [ "${DEST[i]}" = local ]; then bash -s; else ssh "${SSHOPT[@]}" "$@" "${DEST[i]}" bash -s; fi
}
# A path from the conf as that host's shell sees it: ~ is its $HOME.
hostpath() { case "$1" in '~'|'~/'*) echo "\$HOME${1#\~}" ;; *) echo "$1" ;; esac; }

# The variables GATE_ENV names, as export lines for the run script.
gate_env_lines() {
    local v
    for v in ${GATE_ENV:-}; do
        case "$v" in
            PATH|HOME|TMPDIR|QT6_PREFIX|GATE_*|QLC_SHOT_DIR|QUICK_*) echo >&2 "gate-pool.sh: GATE_ENV may not set $v"; return 1 ;;
            [A-Za-z_]*) ;;
            *) echo >&2 "gate-pool.sh: GATE_ENV: '$v' is not a variable name"; return 1 ;;
        esac
        case "$v" in *[!A-Za-z0-9_]*) echo >&2 "gate-pool.sh: GATE_ENV: '$v' is not a variable name"; return 1 ;; esac
        [ -n "${!v+x}" ] || { echo >&2 "gate-pool.sh: GATE_ENV names $v, which is not set here"; return 1; }
        printf 'export %s=%q\n' "$v" "${!v}"
    done
}

# The run script for gate <id> on the host (stdout): check-all.sh in the
# copy, then the small logs kept and the copy removed, whatever this end
# does meanwhile. Uses SHA, ARGS, SHOTS.
write_run() { # <id> <host name> <qt> <path prefix> <extra export, or "">
    local id=$1 name=$2 qt=$3 xp=$4 qenv=$5 a
    echo 'G="$HOME/gates"'
    echo "cd \"\$G/$id\" || exit 1"
    echo "export PATH=\"$xp\$PATH\" QT6_PREFIX=\"$qt\" GATE_HOST=$name GATE_REV=$SHA"
    [ -z "$qenv" ] || echo "export $qenv"
    gate_env_lines || return 1
    # Screenshots: kept beside the copy (not in it: the copy goes at the
    # end), fetched and removed by the pool.
    [ -z "$SHOTS" ] || echo "mkdir -p \"\$G/$id.shots\" && export QLC_SHOT_DIR=\"\$G/$id.shots\""
    printf './check-all.sh'; for a in ${ARGS[@]+"${ARGS[@]}"}; do printf ' %q' "$a"; done
    echo " > \"\$G/$id.log\" 2>&1"
    echo 'rc=$?'
    echo "cp build-gate-logs/summary.txt \"\$G/$id.summary.txt\" 2>/dev/null"
    echo "[ \$rc -eq 0 ] || cp -R build-gate-logs \"\$G/$id.logs\" 2>/dev/null"
    echo "cd \"\$G\" && rm -rf \"./$id\" \"./$id.sh\""
    echo "echo \$rc > \"$id.rc\"; rm -f \"$id.running\""
    # The host's lock, dropped by the gate itself: this end may be gone.
    echo "[ \"\$(sed -n 's/^id=//p' .gatelock/info 2>/dev/null)\" = \"$id\" ] && rm -rf .gatelock"
}

# The screenshots of gate <id> from host i into <dir> here; removed there.
# Prints how many files came back.
fetch_shots() { # <i> <id> <dir>
    local i=$1 id=$2 dir=$3 rc
    mkdir -p "$dir" || return 1
    if [ "${DEST[i]}" = local ]; then
        ( mkdir -p "$HOME/gates/$id.shots" && cd "$HOME/gates/$id.shots" && tar -cf - . ) | tar -xf - -C "$dir"
    else
        ssh "${SSHOPT[@]}" "${DEST[i]}" "mkdir -p \"\$HOME/gates/$id.shots\" && cd \"\$HOME/gates/$id.shots\" && tar -cf - ." | tar -xf - -C "$dir"
    fi
    rc=$?
    [ "$rc" -eq 0 ] && on "$i" <<<"rm -rf \"\$HOME/gates/$id.shots\"" >/dev/null 2>&1
    find "$dir" -type f | wc -l | tr -d ' '
    return "$rc"
}

# --self-test: write_run's lines and fetch_shots, with a "local" host on a
# scratch HOME. Nothing is built.
gp_selftest() {
    local tmp fails=0 out
    tmp=$(mktemp -d "${TMPDIR:-/tmp}/gate-pool-test.XXXXXX") || return 1
    ok() { echo "ok - $1"; }
    no() { echo "not ok - $1"; fails=$((fails + 1)); }
    SHA=0123456789abcdef0123456789abcdef01234567; ARGS=(--quick --strict)
    SHOTS=""; GATE_ENV=""
    out=$(write_run id1 dink /q /x: "QLC_TEST_ONLY=ui/test/a")
    case "$out" in *QLC_SHOT_DIR*) no "no --shots: no QLC_SHOT_DIR" ;; *) ok "no --shots: no QLC_SHOT_DIR" ;; esac
    printf '%s\n' "$out" | grep -qx "./check-all.sh --quick --strict > \"\$G/id1.log\" 2>&1" \
        && ok "the arguments reach check-all.sh" || no "the arguments reach check-all.sh"
    printf '%s\n' "$out" | grep -qx 'export QLC_TEST_ONLY=ui/test/a' && ok "the quick selection rides" || no "the quick selection rides"
    SHOTS="$tmp/out"
    out=$(write_run id1 dink /q /x: "")
    printf '%s\n' "$out" | grep -qx 'mkdir -p "$G/id1.shots" && export QLC_SHOT_DIR="$G/id1.shots"' \
        && ok "--shots: QLC_SHOT_DIR beside the copy" || no "--shots: QLC_SHOT_DIR beside the copy"
    COURSE_RIG="a b"; export COURSE_RIG; GATE_ENV="COURSE_RIG"
    out=$(write_run id1 dink /q /x: "")
    printf '%s\n' "$out" | grep -qx 'export COURSE_RIG=a\\ b' && ok "GATE_ENV sends a value, quoted" || no "GATE_ENV sends a value, quoted"
    GATE_ENV="HOME"
    write_run id1 dink /q /x: "" >/dev/null 2>&1 && no "GATE_ENV refuses HOME" || ok "GATE_ENV refuses HOME"
    GATE_ENV="NOT_SET_ANYWHERE_X"
    write_run id1 dink /q /x: "" >/dev/null 2>&1 && no "GATE_ENV refuses an unset name" || ok "GATE_ENV refuses an unset name"
    GATE_ENV=""
    # The run script itself, on a fake copy whose check-all.sh writes a shot.
    local H="$tmp/home"
    mkdir -p "$H/gates/id2/build-gate-logs"
    printf '#!/bin/bash\n[ -d "$QLC_SHOT_DIR" ] && echo png > "$QLC_SHOT_DIR/a.png"; echo gate=0 > build-gate-logs/summary.txt; exit 0\n' > "$H/gates/id2/check-all.sh"
    chmod +x "$H/gates/id2/check-all.sh"
    write_run id2 local /q "" "" > "$H/gates/id2.sh" && HOME="$H" bash "$H/gates/id2.sh"
    [ "$(cat "$H/gates/id2.rc" 2>/dev/null)" = 0 ] && [ ! -d "$H/gates/id2" ] && ok "the run script runs, keeps rc, removes the copy" \
        || no "the run script runs, keeps rc, removes the copy"
    [ -f "$H/gates/id2.shots/a.png" ] && ok "a test's shot lands beside the copy" || no "a test's shot lands beside the copy"
    DEST=(local)
    out=$(HOME="$H" fetch_shots 0 id2 "$tmp/out")
    [ "$out" = 1 ] && [ -f "$tmp/out/a.png" ] && ok "fetch_shots brings it back" || no "fetch_shots brings it back ($out)"
    [ ! -d "$H/gates/id2.shots" ] && ok "and removes it on the host" || no "and removes it on the host"
    out=$(HOME="$H" fetch_shots 0 nosuch "$tmp/out2")
    [ "$out" = 0 ] && ok "no shots: nothing, no error" || no "no shots: nothing, no error ($out)"
    printf '# c\nbrm2 # x\n' > "$tmp/maint.txt"
    GATE_MAINT="$tmp/maint.txt"
    in_maint brm2 && ! in_maint brm && ok "maintenance list: brm2 yes, brm no" || no "maintenance list: brm2 yes, brm no"
    # Nothing else usable: the fallback to this Mac keeps maint.txt, bench and LOW MEMORY.
    probe() { case "${N[$1]}" in far) echo down ;; *) echo "8 0.5 0 0 yes 0 32768 0 0" ;; esac; }
    N=(here far); DEST=(local far.example); QTP=(/q /q); XPATH=(- -); MINS=(30 30); FLAGS=("" "")
    survey 1
    [ "$LOCAL" = 0 ] && [ -z "$(local_block)" ] && ok "fallback: a plain local Mac may run" || no "fallback: a plain local Mac may run ($(local_block))"
    printf 'here\n' > "$tmp/maint.txt"; GATE_MAINT="$tmp/maint.txt"
    survey 1
    [ ${#ALL_LIST[@]} = 0 ] && [ "$(local_block)" = "this Mac is in maintenance (maint.txt)" ] \
        && ok "fallback: not to a local Mac in maint.txt" || no "fallback: not to a local Mac in maint.txt ($(local_block))"
    : > "$tmp/maint.txt"; FLAGS=("bench" "")
    survey 1
    [ ${#ALL_LIST[@]} = 0 ] && [ "$(local_block)" = "this Mac is a bench Mac" ] \
        && ok "fallback: not to a local bench Mac" || no "fallback: not to a local bench Mac ($(local_block))"
    GATE_AUTO_BENCH=1 survey 1
    [ -z "$(local_block)" ] && ok "...unless GATE_AUTO_BENCH=1" || no "...unless GATE_AUTO_BENCH=1"
    FLAGS=("" ""); probe() { case "${N[$1]}" in far) echo down ;; *) echo "8 0.5 0 0 yes 30000 32768 0 0" ;; esac; }
    survey 1
    [ "$(local_block)" = "this Mac is LOW MEMORY" ] && ok "fallback: not to a local Mac LOW MEMORY" || no "fallback: not to a local Mac LOW MEMORY"
    GATE_MAINT=/nonexistent
    # Editing the clone mid-run must not break a run: it runs on its copy.
    mkdir -p "$tmp/clone/platforms/macos"
    cp "$HERE"/gate-*.sh "$HERE"/gate-*.conf "$tmp/clone/platforms/macos/"
    mkdir -p "$tmp/awake"
    printf '#!/bin/sh\necho "$@" > "%s/awake/args"\n' "$tmp" > "$tmp/awake/caffeinate"; chmod +x "$tmp/awake/caffeinate"
    ( unset GATE_POOL_SNAP GATE_POOL_REPO; PATH="$tmp/awake:$PATH" TMPDIR="$tmp" bash "$tmp/clone/platforms/macos/gate-pool.sh" --snap-probe "$tmp/go" > "$tmp/probe.out" 2>&1 ) &
    local pp=$! k
    for k in $(seq 50); do grep -q started "$tmp/probe.out" 2>/dev/null && break; sleep 0.2; done
    printf 'echo broken (\n' > "$tmp/clone/platforms/macos/gate-pool.sh"; touch "$tmp/go"
    wait "$pp"
    grep -q 'snap-probe: finished' "$tmp/probe.out" && ok "a run finishes after its script was overwritten" || no "a run finishes after its script was overwritten"
    grep -q "snap-probe: started from .*/gate-pool-snap.*repo .*/clone\$" "$tmp/probe.out" && ok "it ran on a copy, repo = the clone" || no "it ran on a copy, repo = the clone ($(head -1 "$tmp/probe.out"))"
    # caffeinate starts in the background: on a slow Mac it may not have run yet.
    for k in $(seq 50); do [ -s "$tmp/awake/args" ] && break; sleep 0.2; done
    grep -qE '^-ims -w [0-9]+$' "$tmp/awake/args" 2>/dev/null && ok "this Mac is kept awake while the run lasts" || no "this Mac is kept awake while the run lasts"
    ls -d "$tmp"/gate-pool-snap.* >/dev/null 2>&1 && no "the copy is removed after" || ok "the copy is removed after"
    # The queue: two fake waiters (live sleepers), the older one goes first.
    QDIR="$tmp/queue"; QTICKET=""
    sleep 60 & local pa=$!; sleep 60 & local pb=$!
    q_enter "$pb" 2000; local tb=$QTICKET
    q_enter "$pa" 1000; local ta=$QTICKET      # older, entered second
    QTICKET=$tb; q_my_turn && no "newer waiter must wait while an older one lives" || ok "newer waiter must wait while an older one lives"
    QTICKET=$ta; q_my_turn && ok "the older waiter has the turn" || no "the older waiter has the turn"
    # one host frees: the older takes it and leaves; the newer then has the next
    q_leave
    QTICKET=$tb; q_my_turn && ok "after the older took a host, the newer takes the next" || no "after the older took a host, the newer takes the next"
    q_leave
    # a dead ticket is skipped (and removed)
    q_enter "$pa" 500; local tdead=$QTICKET
    kill "$pa" 2>/dev/null; wait "$pa" 2>/dev/null
    q_enter "$pb" 3000
    q_my_turn && ok "a dead ticket is skipped" || no "a dead ticket is skipped"
    [ ! -e "$tdead" ] && ok "and removed" || no "and removed"
    q_leave
    # runs that can't use the same hosts: oldest "a" (only h1), then b (h1 h2),
    # then c (h1 h2). h2 goes to b, not c; h1 still to a.
    sleep 60 & pa=$!; sleep 60 & local pc=$!
    q_enter "$pa" 1000; ta=$QTICKET; q_accept h1
    q_enter "$pb" 2000; tb=$QTICKET; q_accept h1 h2
    q_enter "$pc" 3000; local tc=$QTICKET; q_accept h1 h2
    turn() { QTICKET=$1; q_my_turn "$2"; }
    turn "$tb" h2 && ok "a host the oldest run can't use goes to the next that can" || no "a host the oldest run can't use goes to the next that can"
    turn "$tc" h2 && no "...and not to a newer one" || ok "...and not to a newer one"
    turn "$ta" h1 && ! turn "$tb" h1 && ok "a host they all can use goes to the oldest" || no "a host they all can use goes to the oldest"
    turn "$ta" h2 && no "the oldest has no turn for a host it can't use" || ok "the oldest has no turn for a host it can't use"
    QTICKET=$ta; q_accept h1 h2
    turn "$ta" h2 && ok "once it can use it, it is first again" || no "once it can use it, it is first again"
    rm -f "$(q_hosts "$ta")"
    turn "$tb" h2 && no "an older pool's ticket (no hosts) counts for every host" || ok "an older pool's ticket (no hosts) counts for every host"
    [ "$(cat "$ta")" = "$pa" ] && ok "a ticket is still a bare pid" || no "a ticket is still a bare pid"
    QTICKET=$ta; q_accept h1; kill "$pa" 2>/dev/null; wait "$pa" 2>/dev/null
    turn "$tb" h1 && [ ! -e "$(q_hosts "$ta")" ] && ok "a dead run's hosts go with its ticket" || no "a dead run's hosts go with its ticket"
    QTICKET=$tc; q_leave; QTICKET=$tb; q_leave; kill "$pc" 2>/dev/null; wait "$pc" 2>/dev/null
    [ -z "$(ls "$tmp/queue.hosts")" ] && ok "host lists are gone on leave" || no "host lists are gone on leave"
    kill "$pb" 2>/dev/null; wait "$pb" 2>/dev/null
    [ -z "$(ls "$tmp/queue")" ] && ok "tickets are gone on leave" || no "tickets are gone on leave"
    # memory lost to macOS: over the limit out, a restarted Mac back in
    GM_LEAK_PCT=75
    gm_over 28000 0 36864 && ! gm_over 27000 0 36864 && ok "ender stops at 27 GB lost" || no "ender stops at 27 GB lost"
    gm_over 900 25600 24576 && ! gm_over 5000 400 32768 && ok "Universal Control's leak counts, a healthy Mac is fine" || no "Universal Control's leak counts, a healthy Mac is fine"
    ! GM_LEAK_PCT=0 gm_over 99999 0 1024 && ok "0 turns it off" || no "0 turns it off"
    out=$(gm_measure)
    case "$out" in *[!0-9\ ]*|'') no "this Mac is measured ($out)" ;; *) [ "$(echo "$out" | wc -w | tr -d ' ')" = 4 ] && ok "this Mac is measured" || no "this Mac is measured ($out)" ;; esac
    # the nice flag: nice -n 20 for flagged hosts only
    N=(a b); FLAGS=("bench,nice" "tmux")
    [ "$(nice_prefix 0)" = "nice -n 20 " ] && [ -z "$(nice_prefix 1)" ] && ok "nice -n 20 for flagged hosts only" || no "nice -n 20 for flagged hosts only"
    local cf="$HERE/gate-hosts.conf" h
    for h in dink val brm brm2; do
        awk -v h="$h" '$1 == h && $NF ~ /nice/ { f = 1 } END { exit !f }' "$cf" && ok "$h is nice in gate-hosts.conf" || no "$h is nice in gate-hosts.conf"
    done
    awk '$1 == "ender" || $1 == "newaudio" || $1 == "evoms" { if ($NF ~ /nice/) bad = 1 } END { exit bad }' "$cf" && ok "ender, newaudio, evoms are not" || no "ender, newaudio, evoms are not"
    out=$(bash "$HERE/gate-mem.sh" --self-test) && ok "gate-mem.sh's own self-test" || no "gate-mem.sh's own self-test: $out"
    rm -rf "$tmp"
    if [ "$fails" -eq 0 ]; then echo "gate-pool.sh self-test: ok"; return 0; fi
    echo "gate-pool.sh self-test: $fails failed"; return 1
}

# The hosts, in file order.
N=(); DEST=(); QTP=(); XPATH=(); MINS=(); FLAGS=()
while read -r name dest qt xpath mins flags _; do
    case "$name" in ''|'#'*) continue ;; esac
    N+=("$name"); DEST+=("$dest"); QTP+=("$qt"); XPATH+=("$xpath"); MINS+=("${mins:-30}"); FLAGS+=("${flags:-}")
done < "$CONF"
[ ${#N[@]} -gt 0 ] || { echo >&2 "gate-pool.sh: no hosts in $CONF"; exit 2; }
flag() { [[ ",${FLAGS[$1]}," == *",$2,"* ]]; }
# Flag "nice": someone's own Mac, whose work wins: the whole gate (configure,
# build, tests) runs at nice 20 there (children inherit it).
nice_prefix() { if flag "$1" nice; then printf 'nice -n 20 '; fi; }

# The Linux hosts (gate-linux-hosts.conf): --remote linux or a name from it.
LXCONF="${GATE_LINUX_HOSTS:-$HERE/gate-linux-hosts.conf}"
lx_is_target() { # <word>: linux, or a host name of that file
    [ "$1" = linux ] && return 0
    [ -r "$LXCONF" ] && awk -v w="$1" '$1 !~ /^#/ && $1 == w { f = 1 } END { exit !f }' "$LXCONF"
}
LXT=""
quick_asked() { case " ${ARGS[*]-} " in *" --quick "*|*" --strict "*) return 0 ;; esac; return 1; }


#############################################################################
# Pick the host
#############################################################################

PROBES="${TMPDIR:-/tmp}/gate-pool-$$"
mkdir -p "$PROBES"
trap 'rm -rf "${PROBES:?}"' EXIT

# Host i runs the lock's functions (gate-lock.sh), then the script (stdin).
onlock() { # <i> [ssh options...]
    local i=$1; shift
    { cat "$LOCKLIB"; cat; } | on "$i" "$@"
}

probe() { # <i>: "perfcores load1 gates claims qt-ok swapusedMB ramMB lostMB universalcontrolMB"
    { cat "$HERE/gate-mem.sh"; cat <<EOF
gl_reap >/dev/null 2>&1
p=\$(sysctl -n hw.perflevel0.logicalcpu 2>/dev/null || sysctl -n hw.ncpu)
l=\$(sysctl -n vm.loadavg | awk '{ print \$2 }')
# Only processes RUNNING the script (it is argv 0 or 1), never a --remote
# client and never a shell whose command text merely mentions it (an agent's
# zsh -c waiting on a remote run kept ender "busy" with no gate on it).
g=\$(ps -axo command= | awk '(\$1 ~ /check-all\.sh\$/ || \$2 ~ /check-all\.sh\$/) && !/--remote/' | wc -l | tr -d ' ')
c=\$(GL_CLEAN=0 gl_holder | grep -vc '^note:')
q=no; [ -f "$(hostpath "${QTP[$1]}")/lib/cmake/Qt6/Qt6Config.cmake" ] && q=yes
echo "\$p \$l \$g \$c \$q \$(gm_measure)"
EOF
    } | onlock "$1"
}

# A Mac whose swap holds more than half its RAM is skipped (2026-11-30: on macOS 27 the
# swap a gate's compilers push out is not given back after they exit; ender reached
# 85 GB of swap on 36 GB of RAM and locked up twice). GATE_POOL_SWAP_PCT sets the limit
# (percent of RAM); 0 turns the check off. Rebooting that Mac clears it.
# Before it comes to that, a Mac that lost too much memory to macOS's leaks is
# skipped too: gate-mem.sh (GATE_POOL_LEAK_PCT).
SWAPPCT="${GATE_POOL_SWAP_PCT:-50}"
lowmem() { # <swapMB> <ramMB>: true when swap is over the limit
    [ "$SWAPPCT" -gt 0 ] && [ "${2:-0}" -gt 0 ] && [ "${1:-0}" -gt $(( $2 * SWAPPCT / 100 )) ]
}


# One survey of every host: probes them at once, then sets FREE_LIST (hosts
# that can take a gate now, best score first), ALL_LIST (every host auto may
# use, busy or not, best score first) and LOCAL. <quiet> 1 prints no table.
# Hosts in maintenance (names, one a line, in ${GATE_MAINT:-~/qlcconsole-tools/
# maint.txt} when it exists) are out of rotation for auto -- whichever conf is
# used -- and only picked by name.
in_maint() { # <name>
    local f="${GATE_MAINT:-$HOME/qlcconsole-tools/maint.txt}"
    [ -r "$f" ] && grep -qxF "$1" <(sed -e 's/[[:space:]]*#.*//' -e 's/[[:space:]]*$//' "$f")
}
survey() { # <quiet>
    local i p l g c q s r lost uc score state sc=() lines pids=()
    for ((i = 0; i < ${#N[@]}; i++)); do
        ( probe $i > "$PROBES/$i" 2>/dev/null || echo "down" > "$PROBES/$i" ) &
        pids+=($!)
    done
    # Only the probes: a bare `wait` also waits for the full gate's Linux leg
    # (started in the background before the auto queue), which froze a queued
    # run until its Linux leg finished (2026-12-02: 8 min with val idle).
    wait "${pids[@]}"
    FREE_LIST=(); ALL_LIST=(); LOCAL=-1; LOCALLOW=0; LOCALOFF=""
    [ "$1" = 1 ] || printf '%-10s %-24s %s\n' host ssh state >&2
    local freel="" alll=""
    for ((i = 0; i < ${#N[@]}; i++)); do
        [ "${DEST[i]}" = local ] && LOCAL=$i
        read -r p l g c q s r lost uc < "$PROBES/$i"
        if [ "$p" = down ] || [ -z "${q:-}" ]; then
            state="unreachable"
        elif [ "$q" != yes ]; then
            state="no Qt at ${QTP[i]}"
        elif lowmem "${s:-0}" "${r:-0}"; then
            state="LOW MEMORY: swap $(( ${s:-0} / 1024 )) GB on $(( ${r:-0} / 1024 )) GB of RAM (over ${SWAPPCT}%); reboot it to clear"
            [ "${DEST[i]}" = local ] && LOCALLOW=1
        elif gm_over "${lost:-0}" "${uc:-0}" "${r:-0}"; then
            state="LOW MEMORY: macOS has lost $(( (lost + uc) / 1024 )) GB of $(( r / 1024 )) GB of RAM (over ${GM_LEAK_PCT}%); reboot it to clear"
            [ "${DEST[i]}" = local ] && LOCALLOW=1
        else
            score=$(awk -v m="${MINS[i]}" -v l="$l" -v p="$p" 'BEGIN { printf "%.1f", m * (1 + l / p) }')
            state="load $l on $p perf cores, score $score"
            if in_maint "${N[i]}"; then
                state="in maintenance (maint.txt), only by name (--remote ${N[i]}); $state"
                [ "${DEST[i]}" = local ] && LOCALOFF="in maintenance (maint.txt)"
            elif flag "$i" bench && [ "${GATE_AUTO_BENCH:-0}" != 1 ]; then
                state="bench Mac, only by name (--remote ${N[i]}); $state"
                [ "${DEST[i]}" = local ] && LOCALOFF="a bench Mac"
            else
                alll="$alll$score $i
"
                if [ "$g" -gt 0 ] || [ "$c" -gt 0 ]; then
                    state="BUSY: a gate is running ($g check-all, $c gate locks/claims); $state"
                else
                    freel="$freel$score $i
"
                fi
            fi
        fi
        [ "$1" = 1 ] || printf '%-10s %-24s %s\n' "${N[i]}" "${DEST[i]}" "$state" >&2
    done
    # bash 3.2 (macOS): no mapfile
    while read -r score i; do [ -n "$i" ] && FREE_LIST+=("$i"); done < <(printf '%s' "$freel" | sort -n -k1,1 -s)
    while read -r score i; do [ -n "$i" ] && ALL_LIST+=("$i"); done < <(printf '%s' "$alll" | sort -n -k1,1 -s)
    return 0
}
# Why this Mac may not take a gate when nothing else can (empty: it may). The
# fallback to "local" keeps the rules auto keeps for every other host: a Mac
# that is LOW MEMORY, in maint.txt or a bench Mac is not picked by default
# just because the network dropped (2026-12-24: on dink, the lead Mac, a blip
# would have started a full gate there).
local_block() {
    if [ "${LOCALLOW:-0}" = 1 ]; then echo "this Mac is LOW MEMORY"
    elif [ -n "${LOCALOFF:-}" ]; then echo "this Mac is $LOCALOFF"; fi
}

# The auto queue: every waiting auto run has a ticket in ~/gates-queue (this
# Mac), named <start epoch>-<pid>. A host that freed up goes to the OLDEST live
# ticket among the runs that can use it, so a run that has waited longer wins
# over a newer one for the same host. The hosts a run can use are in
# ~/gates-queue.hosts/<ticket> (2026-12-18: a run limited to newaudio headed the
# queue for 88 min while evoms stood free and three runs waited behind it); a
# ticket without that file -- an older clone's pool -- counts for every host.
# They are beside the tickets, not in them: an older pool reads a ticket as a
# bare pid. A ticket whose pid is dead is stale and ignored (and removed).
QDIR="${GATE_QUEUE:-$HOME/gates-queue}"
QTICKET=""
q_enter() { # <pid> [<epoch>]: makes the ticket, sets QTICKET
    mkdir -p "$QDIR" || return 1
    QTICKET="$QDIR/$(printf '%012d' "${2:-$(date +%s)}")-$1"
    echo "$1" > "$QTICKET"
}
q_hosts() { echo "$QDIR.hosts/${1##*/}"; } # <ticket>: the file with its hosts
q_accept() { # <host>...: the hosts this run can use now
    local f
    [ -n "$QTICKET" ] || return 0
    mkdir -p "$QDIR.hosts" && f=$(q_hosts "$QTICKET") || return 0
    printf '%s\n' "$@" > "$f.tmp" && mv "$f.tmp" "$f"
}
q_leave() { [ -z "$QTICKET" ] || rm -f "$QTICKET" "$(q_hosts "$QTICKET")"; QTICKET=""; return 0; }
q_oldest() { # [<host>]: the oldest live ticket's path, of the runs that can use that host (stale ones removed)
    local t pid f
    for t in $(ls "$QDIR" 2>/dev/null | sort); do
        pid=$(cat "$QDIR/$t" 2>/dev/null)
        f=$(q_hosts "$t")
        if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
            [ -z "${1:-}" ] || [ ! -e "$f" ] || grep -qxF -- "$1" "$f" 2>/dev/null || continue
            echo "$QDIR/$t"; return 0
        fi
        rm -f "$QDIR/$t" "$f"
    done
    return 1
}
q_my_turn() { [ -n "$QTICKET" ] && [ "$(q_oldest "${1:-}")" = "$QTICKET" ]; } # [<host>]

if [ "$SELFTEST" = 1 ]; then gp_selftest; exit $?; fi

if [ "$WANT" = auto ] || [ "$STATUS" = 1 ]; then
    survey 0
    BEST=-1; [ ${#FREE_LIST[@]} -gt 0 ] && BEST=${FREE_LIST[0]}
    AUTOWAIT=0
    if [ "$BEST" -lt 0 ] && quick_asked && [ "$STATUS" != 1 ] && [ "${GATE_LINUX:-on}" != off ] \
        && "$HERE/gate-linux.sh" --mode quick --dry-run 2>&1 | grep -q 'would pick'; then
        LXT=linux
        echo >&2 "nothing free among the Macs: the Linux build host is free, quick/strict goes there"
    elif [ "$BEST" -lt 0 ] && [ ${#ALL_LIST[@]} -gt 0 ] && [ "$STATUS" != 1 ]; then
        # Everything busy: wait in the queue for whichever frees first.
        AUTOWAIT=1
    elif [ "$BEST" -lt 0 ]; then
        [ "$LOCAL" -ge 0 ] || { echo >&2 "gate-pool.sh: nothing free and no local host in $CONF"; exit 2; }
        why=$(local_block)
        [ -z "$why" ] || { echo >&2 "gate-pool.sh: nothing free, and $why (above): not running here"; exit 2; }
        BEST=$LOCAL
        [ "$STATUS" = 1 ] && echo >&2 "nothing free (a run would wait for the first host to free up)" \
            || echo >&2 "nothing usable: falling back to ${N[BEST]} (this Mac)"
    fi
    [ -n "$LXT" ] || [ "$AUTOWAIT" = 1 ] || echo >&2 "auto: ${N[BEST]}"
    if [ "$STATUS" = 1 ]; then
        echo >&2
        echo >&2 "Linux build host and the Pi (gate-linux-hosts.conf; --remote linux | pi):"
        [ "${GATE_LINUX:-on}" = off ] || "$HERE/gate-linux.sh" --list 2>&1 | sed 's/^/  /' >&2
        [ "${GATE_LINUX:-on}" = off ] || "$HERE/gate-linux.sh" --dry-run 2>&1 | sed 's/^/  /' >&2
        echo >&2 "  (--quick/--strict: auto takes the Linux host only when every Mac is busy; the Pi only by name)"
        exit 0
    fi
    H=$BEST; [ -n "$LXT" ] && H=0
    # Auto always goes through the queue: free hosts are tried best first.
    if [ -z "$LXT" ]; then AUTOWAIT=1; H=-1; fi
else
    H=-1
    for ((i = 0; i < ${#N[@]}; i++)); do [ "${N[i]}" = "$WANT" ] && H=$i; done
    if [ "$H" -lt 0 ] && lx_is_target "$WANT"; then
        LXT=$WANT; H=0
    fi
    [ "$H" -ge 0 ] || { echo >&2 "gate-pool.sh: no host '$WANT' in $CONF (${N[*]}, linux, pi, or auto)"; exit 2; }
fi

#############################################################################
# Copy, start, follow
#############################################################################

SHA=$(git -C "$REPO" rev-parse --verify "$REV^{commit}" 2>/dev/null) \
    || { echo >&2 "gate-pool.sh: '$REV' is not a commit here"; exit 2; }
ID="${SHA:0:12}-$(date +%Y%m%d-%H%M%S)-$$"

# A Linux host / the Pi: gate-linux.sh in a partial mode, then the same result
# line as a Mac's.
if [ -n "$LXT" ]; then
    quick_asked || { echo >&2 "gate-pool.sh: $LXT runs --quick or --strict only (the full gate is a Mac plus the Linux leg: --remote auto)"; exit 2; }
    case " ${ARGS[*]-} " in *" --leg "*) echo >&2 "gate-pool.sh: --leg is not for a Linux host"; exit 2 ;; esac
    [ -z "$SHOTS" ] || echo "gate pool: --shots does nothing on a Linux host (no screenshots come back)"
    MODE=quick; case " ${ARGS[*]-} " in *" --strict "*) MODE=strict ;; esac
    T0=$(date +%s)
    LXARGS=(--rev "$SHA" --out "$PROBES/lx.txt" --mode "$MODE")
    [ "$LXT" = linux ] || LXARGS+=(--name "$LXT")
    if [ -n "${QLC_TEST_ONLY:-}" ]; then
        LXARGS+=(--tests "$QLC_TEST_ONLY")
    elif QMB=$(git -C "$REPO" merge-base "${QUICK_BASE:-origin/$(cd "$REPO" && bash tools/release-line.sh "$SHA" 2>/dev/null || echo main)}" "$SHA" 2>/dev/null); then
        git -C "$REPO" diff --name-only "$QMB" "$SHA" > "$PROBES/quick-changed"
        LXARGS+=(--changed "$PROBES/quick-changed")
    fi
    "$HERE/gate-linux.sh" "${LXARGS[@]}"
    HEAD1=$(head -n 1 "$PROBES/lx.txt" 2>/dev/null)
    LXRC=$(printf '%s\n' "$HEAD1" | sed -n 's/^linux=\([0-9]*\) .*/\1/p')
    LXQT=$(printf '%s\n' "$HEAD1" | sed -n 's/.* linux_qt=\([^ ]*\).*/\1/p')
    LXHOST=$(printf '%s\n' "$HEAD1" | sed -n 's/.* linux_host=\([^ ]*\).*/\1/p')
    if [ -z "$LXRC" ]; then LXRC=98; LXQT=?; LXHOST=${LXT}; set -- "(no result from the Linux host)"; REST="$1"; else REST=$(tail -n +2 "$PROBES/lx.txt"); fi
    SUMMARY="gate=$LXRC host=$LXHOST qt=$LXQT rev=${SHA:0:12}
$REST
QUICK: $([ "$MODE" = strict ] && echo "Debug + Release (--strict)" || echo "one Debug/GCC build (--quick)") on $LXHOST -- not the gate."
    mkdir -p "$REPO/build-gate-logs"; printf '%s\n' "$SUMMARY" > "$REPO/build-gate-logs/pool-$ID.txt"
    echo
    echo "gate pool: $LXHOST, $(( $(date +%s) - T0 ))s from start to result"
    printf '%s\n' "$SUMMARY"
    exit "$LXRC"
fi

NAME="auto"
sethost() { # <i>: the variables of the host the gate runs on
    H=$1; NAME="${N[H]}"
    QT="$(hostpath "${QTP[H]}")"
    XP=""; [ "${XPATH[H]}" != - ] && XP="$(hostpath "${XPATH[H]}"):"
}
[ "$H" -lt 0 ] || sethost "$H"
T0=$(date +%s)
mkdir -p "$REPO/build-gate-logs"

fail() { # <code> <why>
    echo "gate=$1 host=$NAME qt=? rev=${SHA:0:12} ($2)"
    exit "$1"
}

# The Linux leg, beside the Mac's gate (gate-linux.sh): started now, it waits
# for its own host's lock. Only for a whole gate.
LXPID=""; LXOUT="$PROBES/linux.txt"; LXWANT=0
case " ${ARGS[*]-} " in *" --quick "*|*" --leg "*) ;; *) [ "${GATE_LINUX:-on}" = off ] || LXWANT=1 ;; esac
lxstop() { [ -n "$LXPID" ] && kill -TERM "$LXPID" 2>/dev/null; return 0; }
if [ "$LXWANT" = 1 ]; then
    "$HERE/gate-linux.sh" --rev "$SHA" --out "$LXOUT" > >(sed -u 's/^/  /') 2>&1 &
    LXPID=$!
fi

# The host's lock: taken, or waited for (gate-lock.sh).
WAITED=0; DOWN=0; SAID=""
trap 'echo; lxstop; q_leave; fail 130 "stopped while waiting for $NAME"' INT TERM
trap 'q_leave; rm -rf "${PROBES:?}"' EXIT
if [ "${AUTOWAIT:-0}" = 1 ] && [ -z "$LXT" ]; then
    # --remote auto: every poll, look at all hosts again and take the first
    # free one (lock taken atomically); the oldest waiting run goes first.
    q_enter $$ || { echo >&2 "gate-pool.sh: cannot make a ticket in $QDIR"; fail 99 "no queue"; }
    FIRST=-1; FIRSTSAID=""; ROUND=0
    while :; do
        if [ "$ROUND" -gt 0 ]; then survey 1; fi
        ROUND=$((ROUND + 1))
        if [ ${#ALL_LIST[@]} -eq 0 ]; then
            [ "$LOCAL" -ge 0 ] || fail 99 "no host to run on"
            why=$(local_block)
            if [ -n "$why" ]; then       # not even here: wait for a host to come back
                [ "$WAITED" -lt "$PATIENCE" ] || fail 99 "no host to run on for ${WAITED}s, and $why"
                [ $((WAITED % 300)) -lt "$POLL" ] && echo "waiting for any host: none can be used, and $why (${WAITED}s so far)"
                sleep "$POLL"; WAITED=$((WAITED + POLL)); continue
            fi
            ALL_LIST=("$LOCAL"); FREE_LIST=("$LOCAL")
        fi
        [ "$FIRST" -ge 0 ] || FIRST=${ALL_LIST[0]}
        CAN=(); for i in "${ALL_LIST[@]}"; do CAN+=("${N[i]}"); done
        q_accept "${CAN[@]}"
        for i in ${FREE_LIST[@]+"${FREE_LIST[@]}"}; do
            q_my_turn "${N[i]}" || continue
            out=$(onlock "$i" <<<"gl_try '$ID' '$SHA' '$(hostname -s)'" 2>/dev/null)
            if [ "$(printf '%s\n' "$out" | tail -n 1)" = "@@ok" ]; then
                printf '%s\n' "$out" | sed -n "s/^note: /gate pool: ${N[i]}: /p"
                q_leave; sethost "$i"; break 2
            fi
        done
        if [ "$WAITED" -eq 0 ] || [ $((WAITED % 300)) -lt "$POLL" ]; then
            mine=""; for i in "${CAN[@]}"; do q_my_turn "$i" && mine="$mine $i"; done
            if [ -n "$mine" ]; then mine="my turn for:$mine"; else mine="queued behind an older run"; fi
            echo "waiting for the first free host of: ${CAN[*]} (${WAITED}s so far, $mine)"
        fi
        sleep "$POLL"
        WAITED=$((WAITED + POLL))
    done
    if [ "$H" != "$FIRST" ] && [ "$WAITED" -gt 0 ]; then
        echo "gate pool: moved from ${N[FIRST]} to $NAME ($NAME freed up)"
    fi
else
while :; do
    out=$(onlock $H <<<"gl_try '$ID' '$SHA' '$(hostname -s)'" 2>/dev/null)
    last=$(printf '%s\n' "$out" | tail -n 1)
    if [ "${last#@@}" != "$last" ]; then
        DOWN=0
        printf '%s\n' "$out" | sed -n "s/^note: /gate pool: $NAME: /p"
        [ "$last" = "@@ok" ] && break
        held=${last#@@busy }
        # When the holder changes, and every 5 min while it doesn't.
        if [ "$held" != "$SAID" ] || [ $((WAITED % 300)) -lt "$POLL" ]; then
            echo "waiting for $NAME: $held (${WAITED}s so far)"
            SAID=$held
        fi
    else
        [ "$WAITED" -eq 0 ] && fail 99 "unreachable"
        DOWN=$((DOWN + POLL))
        [ "$DOWN" -ge "$PATIENCE" ] && fail 99 "unreachable for ${DOWN}s while waiting for its lock"
    fi
    sleep "$POLL"
    WAITED=$((WAITED + POLL))
done
fi
trap - INT TERM
# Dropped on the way out, whatever happens here -- unless the gate is still
# running there (lost touch): it keeps it, and drops it itself when done.
trap 'lxstop; q_leave; onlock $H <<<"gl_release $ID" >/dev/null 2>&1; rm -rf "${PROBES:?}"' EXIT
[ "$WAITED" -gt 0 ] && echo "gate pool: $NAME is free after ${WAITED}s"

echo "gate pool: ${SHA:0:12} on $NAME (${DEST[H]}), ~/gates/$ID"
on $H <<EOF || fail 99 "unreachable"
mkdir -p "\$HOME/gates/$ID" && touch "\$HOME/gates/$ID.running"
EOF
if [ "${DEST[H]}" = local ]; then
    git -C "$REPO" archive "$SHA" | tar -x -C "$HOME/gates/$ID"
else
    # gzip: brm2 takes about 170 KB/s (the raw 172 MB archive took 17 min there)
    git -C "$REPO" archive "$SHA" | gzip -1 | ssh "${SSHOPT[@]}" "${DEST[H]}" "tar -xz -C \"\$HOME/gates/$ID\""
fi || { on $H <<<"rm -rf \"\$HOME/gates/$ID\" \"\$HOME/gates/$ID.running\"" >/dev/null 2>&1; fail 99 "copy failed"; }

# --quick picks its tests from what changed since QUICK_BASE (origin/main, or
# origin/next for a SHA on next: tools/release-line.sh), but the copy
# has no .git: work the list out here and send it along (without it every
# remote quick ran ALL of the Qt6 leg's tests). QLC_TEST_ONLY rides too.
QENV=""
case " ${ARGS[*]-} " in *" --quick "*)
    if [ -n "${QLC_TEST_ONLY:-}" ]; then
        QENV="QLC_TEST_ONLY=$(printf '%q' "$QLC_TEST_ONLY")"
    elif QMB=$(git -C "$REPO" merge-base "${QUICK_BASE:-origin/$(cd "$REPO" && bash tools/release-line.sh "$SHA" 2>/dev/null || echo main)}" "$SHA" 2>/dev/null); then
        git -C "$REPO" diff --name-only "$QMB" "$SHA" > "$PROBES/quick-changed"
        if [ "${DEST[H]}" = local ]; then
            cp "$PROBES/quick-changed" "$HOME/gates/$ID/.quick-changed"
        else
            ssh "${SSHOPT[@]}" "${DEST[H]}" "cat > \"\$HOME/gates/$ID/.quick-changed\"" < "$PROBES/quick-changed"
        fi || fail 99 "copy failed"
        QENV="QUICK_CHANGED_FILE=.quick-changed"
    fi ;;
esac

# The run script, with this end's values written in (write_run).
RUN="$PROBES/run.sh"
write_run "$ID" "$NAME" "$QT" "$XP" "$QENV" > "$RUN" || fail 99 "could not write the run script"
if [ "${DEST[H]}" = local ]; then
    cp "$RUN" "$HOME/gates/$ID.sh"
else
    ssh "${SSHOPT[@]}" "${DEST[H]}" "cat > \"\$HOME/gates/$ID.sh\"" < "$RUN"
fi || fail 99 "could not start"
# Detached (nohup: an ssh drop doesn't end it) in its own process group
# (set -m), so Ctrl-C here stops all of it and nothing else.
# A host named in GATE_TMUX_HOSTS (space-separated) ends every process an
# ssh session left behind when it closes -- nohup, screen and launchctl
# submit alike (a managed laptop, brm2, 2026-11-24) -- so the gate runs in a
# tmux session there instead: `tmux attach -t gate-<id>` on that host
# watches it. Its pid file is the session's shell, a process-group leader,
# so stop() and the reaper work the same.
if [[ " ${GATE_TMUX_HOSTS:-} " == *" $NAME "* ]] || flag "$H" tmux; then
    printf '%s\n' 'echo $$ > "$HOME/gates/'"$ID"'.pid"; rm -f "$0"' \
        'exec '"$(nice_prefix "$H")"'bash "$HOME/gates/'"$ID"'.sh" > /dev/null 2>&1 < /dev/null' > "$PROBES/start.sh"
    if [ "${DEST[H]}" = local ]; then
        cp "$PROBES/start.sh" "$HOME/gates/$ID.start"
    else
        ssh "${SSHOPT[@]}" "${DEST[H]}" "cat > \"\$HOME/gates/$ID.start\"" < "$PROBES/start.sh"
    fi || fail 99 "could not start"
    on $H <<EOF || fail 99 "could not start"
export PATH="$XP\$PATH"
tmux new-session -d -s "gate-$ID" "bash \$HOME/gates/$ID.start" || exit 1
for i in 1 2 3 4 5 6 7 8 9 10; do [ -s "\$HOME/gates/$ID.pid" ] && exit 0; sleep 1; done
exit 1
EOF
else
on $H <<EOF || fail 99 "could not start"
set -m
nohup $(nice_prefix "$H")bash "\$HOME/gates/$ID.sh" > /dev/null 2>&1 < /dev/null &
echo \$! > "\$HOME/gates/$ID.pid"
EOF
fi

stop() {
    trap - INT TERM
    echo; echo "gate pool: stopping the gate on $NAME"
    lxstop
    on $H <<EOF
G="\$HOME/gates"
p=\$(cat "\$G/$ID.pid" 2>/dev/null) && [ -n "\$p" ] && kill -TERM -- "-\$p" 2>/dev/null
sleep 2; rm -rf "\$G/$ID" "\$G/$ID.sh" "\$G/$ID.running" "\$G/$ID.pid" "\$G/$ID.shots"
EOF
    fail 130 "stopped"
}
trap stop INT TERM

SHOWN=0; LOST=0
while :; do
    sleep 20
    # New lines of its progress; then whether it's done.
    if out=$(on $H <<EOF 2>/dev/null
G="\$HOME/gates"
# Whole lines only: a line still being written waits for the next poll.
if [ -f "\$G/$ID.log" ]; then
    n=\$(wc -l < "\$G/$ID.log"); tail -n +$((SHOWN + 1)) "\$G/$ID.log" | head -n \$((n - $SHOWN))
fi
if [ -e "\$G/$ID.rc" ]; then echo "@@done \$(cat "\$G/$ID.rc")"
elif [ -e "\$G/$ID.running" ]; then echo "@@running"
else echo "@@gone"; fi
EOF
    ); then
        LOST=0
        body=$(printf '%s\n' "$out" | sed '$d')
        last=$(printf '%s\n' "$out" | tail -n 1)
        if [ -n "$body" ]; then
            printf '%s\n' "$body"
            SHOWN=$((SHOWN + $(printf '%s\n' "$body" | wc -l)))
        fi
        case "$last" in
            "@@done "*) RC=${last#@@done }; break ;;
            @@running) ;;
            *) fail 98 "the gate's copy on $NAME went away" ;;
        esac
    else
        LOST=$((LOST + 20))
        [ $LOST -le 20 ] && echo "gate pool: $NAME not answering; waiting up to ${PATIENCE}s"
        [ $LOST -ge "$PATIENCE" ] && fail 98 "lost touch with $NAME for ${LOST}s; the gate may still finish there: ~/gates/$ID.summary.txt"
    fi
done
trap - INT TERM

# The screenshots, passed or failed: they are what a review needs.
SHOTLINE=""
if [ -n "$SHOTS" ]; then
    if NSHOTS=$(fetch_shots "$H" "$ID" "$SHOTS"); then
        SHOTLINE="shots: $NSHOTS file(s) in $SHOTS"
    else
        SHOTLINE="shots: could not copy them back from $NAME:~/gates/$ID.shots (left there)"
    fi
    echo "gate pool: $SHOTLINE"
fi

SUMMARY=$(on $H <<<"cat \"\$HOME/gates/$ID.summary.txt\"; rm -f \"\$HOME/gates/$ID.rc\" \"\$HOME/gates/$ID.pid\"" 2>/dev/null)
[ -n "$SUMMARY" ] || fail "${RC:-98}" "no summary; see ~/gates/$ID.log on $NAME"

# The Linux leg's result joins the summary: gate=0 needs it green too.
if [ -n "$LXPID" ]; then
    if kill -0 "$LXPID" 2>/dev/null; then echo "gate pool: $NAME is done; waiting for the Linux leg"; fi
    wait "$LXPID" 2>/dev/null
    LXPID=""
    LXHEAD=$(head -n 1 "$LXOUT" 2>/dev/null)
    LXRC=$(printf '%s\n' "$LXHEAD" | sed -n 's/^linux=\([0-9]*\) .*/\1/p')
    [ -n "$LXRC" ] || { LXRC=98; LXHEAD="linux=98 linux_qt=? (no result from the Linux leg)"; }
    LXTAIL=$(tail -n +2 "$LXOUT" 2>/dev/null)
    LXFIRST=$(printf '%s\n' "$SUMMARY" | head -n 1)
    LXREST=$(printf '%s\n' "$SUMMARY" | tail -n +2)
    if [ "$LXRC" = 99 ] && [ -n "${ALLOW_SKIP:-}" ]; then
        LXHEAD="linux=skipped"
        LXTAIL="SKIPPED: Linux -- ${LXTAIL:-the Linux host is unreachable} -- allowed by ALLOW_SKIP"
        LXRC=0
    elif [ "$LXRC" -ne 0 ]; then
        LXTAIL="$LXTAIL
Linux leg did not pass: the gate fails.$([ "$LXRC" = 99 ] && echo " (Host unreachable: ALLOW_SKIP=1 accepts that.)")"
    fi
    if [ "$LXRC" -ne 0 ] && [ "$RC" -eq 0 ]; then
        RC=1
        LXFIRST=$(printf '%s\n' "$LXFIRST" | sed 's/^gate=0/gate=1/')
    fi
    SUMMARY="$LXFIRST ${LXHEAD}
$LXREST
$LXTAIL"
fi
[ -n "$SHOTLINE" ] && SUMMARY="$SUMMARY
$SHOTLINE"
printf '%s\n' "$SUMMARY" > "$REPO/build-gate-logs/pool-$ID.txt"
echo
echo "gate pool: $NAME, $(( $(date +%s) - T0 ))s from copy to result$([ "$RC" -ne 0 ] && echo "; full logs on $NAME: ~/gates/$ID.logs/")"
printf '%s\n' "$SUMMARY"
exit "$RC"
