#!/bin/bash
# The gate's Linux leg: compile and test one commit on the Linux build host,
# beside the Mac gate (platforms/macos/gate-pool.sh starts this next to the
# Mac's check-all.sh, so the legs overlap and Linux adds nothing to the
# gate's time unless it is the slower side).
#
#   platforms/macos/gate-linux.sh --rev SHA --out FILE [--host user@ip]
#
# Why: GCC 14 / Qt 6.8 on Linux broke things the Mac-only gate never saw (a
# missing <climits>, a QPointer of a forward-declared type) and went red in
# CI. This is that compiler and Qt, before the push.
#
# Like a Mac host: the host's lock first (~/gates/.gatelock, gate-lock.sh --
# one gate per host; it WAITS for another), `git archive SHA` into
# ~/gates/<id> there (its own checkout, ~/qlcconsole, is never touched), runs
# detached (survives an ssh drop), removes the copy, keeps
# ~/gates/<id>.summary.txt (+ .logs/ on a failure). Configure and build as
# CI's Linux job does (Ninja, Release, ccache; Linux always builds -Werror),
# then unittest.sh ui, offscreen, both phases, and the same "every test
# program ran" count as the Mac legs.
#
# FILE gets the result, first line
#     linux=N linux_qt=6.8.2 linux_host=ADDR
# (N: 0 passed; 1 failed -- configure, build, tests or count; 99 the host is
# unreachable or the copy failed; 98 lost touch), then its timings and, on a
# failure, what failed. The exit status is N.
#
# Hosts: gate-linux-hosts.conf beside this script (name, ssh destination, use,
# jobs, quicktype, timed -- see that file;
# GATE_LINUX_HOSTS names another file). The leg takes the FIRST host in the
# file that is reachable, has the toolchain (cmake ninja ccache g++
# qtpaths6|qmake6) and a free lock; if every one is busy it waits, and the
# gates that wait are served first come, first served: a ticket in
# ${GATE_LINUX_QUEUE:-~/gates/.linux-queue} (on this Mac) keeps the
# longest-waiting gate at the head, and only the head tries the hosts. The
# queue is for "any Linux host" only: a run that names its host (--name, i.e.
# --remote pi) takes no ticket and waits for that host's own lock alone.
# GATE_LINUX_HOST=user@ip uses that one host and nothing else. linux_host= in
# the result line is the host's name from the file.
#
# Partial runs (gate-pool.sh --remote linux|pi with --quick/--strict; not a
# gate): --mode quick builds one Debug tree (Linux always builds -Werror, GCC's
# own set; the clang-only -Werror= classes of the Mac's Werror leg don't exist
# there) and runs the selected tests only (--tests "dir dir", else what
# --changed FILE -- the names a change touched -- selects, platforms/linux/
# quick-tests.sh); --mode strict adds a Release tree and runs the same tests in
# both. --name NAME picks that host from the file (even one marked "explicit")
# instead of the first free "gate" host. The result's first line is the same.
#
#   gate-linux.sh --list        every host in the file: address, load, toolchain,
#                               lock (what `make pool-status` shows)
#   gate-linux.sh --dry-run     say which host it would pick (or "would wait"),
#                               take nothing; GATE_DRYRUN=1 does the same
#   gate-linux.sh --self-test   the host choice and the queue, on fake hosts
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="${GATE_POOL_REPO:-$(cd "$HERE/../.." && pwd)}"
LOCKLIB="$HERE/gate-lock.sh"
EC2="${GATE_EC2:-$HERE/gate-ec2.sh}"
CONF="${GATE_LINUX_HOSTS:-$HERE/gate-linux-hosts.conf}"
QDIR="${GATE_LINUX_QUEUE:-$HOME/gates/.linux-queue}"
NEED="${GATE_LINUX_NEED:-cmake ninja ccache g++ qtpaths6|qmake6}"
HOST=""; NAME=""
MODE=full; TESTS=""; CHANGED=""; PICK=""; LIST=""
PATIENCE="${GATE_POOL_PATIENCE:-1800}"
EC2_AFTER="${GATE_EC2_AFTER:-2700}"    # start a stopped ec2: host after this long waiting for a busy one
EC2_DOWN="${GATE_EC2_DOWN:-300}"       # ... or after this long with no other host usable
POLL="${GATE_POOL_POLL:-30}"
SSHOPT=(-o BatchMode=yes -o ConnectTimeout=5 -o ServerAliveInterval=15 -o ServerAliveCountMax=4)
SSHBASE=("${SSHOPT[@]}")

on() { ssh "${SSHOPT[@]}" "$@" "$HOST" bash -s; }
onlock() { { cat "$LOCKLIB"; echo "GL_NEED='$(need_for)'"; cat; } | on "$@"; }
say() { echo "linux: $*"; }
# Partial runs need no ccache (the Pi has none); a full gate keeps requiring it.
need_for() { if [ "$MODE" = full ]; then echo "$NEED"; else echo "${GATE_LINUX_NEED_PARTIAL:-cmake ninja g++ qtpaths6|qmake6}"; fi; }

# The hosts, in the order they are tried: HN[] names, HA[] ssh destinations
# (a comma list is tried in turn: the first that answers is used), HU[] use
# (gate = the full gate's Linux leg and auto may take it; explicit = only when
# named), HJ[] build jobs (- = the build tool's own), HQ[] the Build type of a
# quick run (- = Debug), HT[] "no" when the tests that run alone (timing,
# unittest-serial.txt) are not run there: the result line says so.
# Hosts in maintenance (one name a line in ${GATE_MAINT:-~/qlcconsole-tools/maint.txt}
# when that file exists) are out of rotation: never picked unless named.
in_maint() { # <name>
    local f="${GATE_MAINT:-$HOME/qlcconsole-tools/maint.txt}"
    [ -r "$f" ] && grep -qxF "$1" <(sed -e 's/[[:space:]]*#.*//' -e 's/[[:space:]]*$//' "$f")
}
HN=(); HA=(); HU=(); HJ=(); HQ=(); HT=()
lx_hosts() {
    HN=(); HA=(); HU=(); HJ=(); HQ=(); HT=()
    if [ -n "${GATE_LINUX_HOST:-}" ]; then
        HN=("${GATE_LINUX_HOST#*@}"); HA=("$GATE_LINUX_HOST"); HU=(gate); HJ=(-); HQ=(-); HT=(-)
        return 0
    fi
    [ -r "$CONF" ] || { echo >&2 "gate-linux.sh: no host list $CONF (or set GATE_LINUX_HOST)"; return 1; }
    local n a u j q t
    while read -r n a u j q t _; do
        case "$n" in ''|'#'*) continue ;; esac
        [ -n "$a" ] || continue
        u=${u:-gate}
        if [ -n "$PICK" ]; then [ "$n" = "$PICK" ] || continue
        elif [ "$u" = explicit ]; then continue
        elif in_maint "$n"; then continue; fi
        HN+=("$n"); HA+=("$a"); HU+=("$u"); HJ+=("${j:--}"); HQ+=("${q:--}"); HT+=("${t:--}")
    done < "$CONF"
    [ ${#HN[@]} -gt 0 ] || { echo >&2 "gate-linux.sh: $CONF lists no host${PICK:+ named $PICK}"; return 1; }
}

# The first address of a comma list that answers ssh (or the first one; for a
# jump host, "jump": none, so ssh goes straight there).
lx_resolve() { # <list> [jump]
    local a
    [ "${2:-}" != jump ] || set -- "$1,"
    case "$1" in
        *,*) for a in $(printf '%s' "$1" | tr ',' ' '); do
                 if ssh "${SSHOPT[@]}" "$a" true >/dev/null 2>&1; then echo "$a"; return 0; fi
             done
             case "$1" in *,) ;; *) echo "${1%%,*}" ;; esac ;;
        *) echo "$1" ;;
    esac
}

# The host's address into HOST, and the ssh options for it. An ec2: host
# (gate-ec2.sh) is asked for its address now; one that is not running leaves
# HOST empty, its state in LX_EC2, and fails. Its key is known by the
# instance id: the address changes with every start.
LX_EC2=""
lx_address() { # <ssh column>
    local id rest
    SSHOPT=("${SSHBASE[@]}"); LX_EC2=""
    case "$1" in ec2:*) ;; *) HOST=$(lx_resolve "$1"); return 0 ;; esac
    LX_EC2=$("$EC2" state "$1" 2>/dev/null); HOST=""
    case "$LX_EC2" in running\ *) ;; *) return 1 ;; esac
    rest=${1#ec2:*:}; id=${rest%%:*}; rest=${rest#*:}
    case "$rest" in *:*) rest=$(lx_resolve "${rest#*:}" jump); [ -z "$rest" ] || SSHOPT+=(-o "ProxyJump=$rest") ;; esac
    SSHOPT+=(-o "HostKeyAlias=$id" -o StrictHostKeyChecking=accept-new)
    HOST=${1#ec2:}; HOST="${HOST%%:*}@${LX_EC2#running }"
}

# A started instance answers ssh before it has finished booting (and its sshd
# can restart once more on the way up), so a copy made then fails: an ec2:
# host is used only once its boot is done (systemd running or degraded;
# GATE_EC2_READY replaces the check). Until then it counts as up and the
# gate waits for it like a busy host.
LX_READY="${GATE_EC2_READY:-command -v systemctl >/dev/null || exit 0; s=\$(timeout 60 systemctl is-system-running --wait 2>/dev/null); case \$s in running|degraded) exit 0 ;; esac; exit 1}"
lx_ec2_ready() { ssh "${SSHOPT[@]}" "$HOST" "$LX_READY" >/dev/null 2>&1; }

# Whether to pay for a stopped ec2: host now (owner's rule, 2026-12-24: only
# when the home hosts are down or well behind): no other host was usable for
# EC2_DOWN seconds, or this gate has waited EC2_AFTER. A run that names it
# (--name) starts it at once. LX_LEFT: why not yet, for the wait message.
LX_NODOWN=""; LX_LEFT=""
lx_ec2_due() { # <other hosts that answered>
    local now; now=$(date +%s)
    LX_LEFT=""
    if [ "$1" -gt 0 ]; then LX_NODOWN=""; else LX_NODOWN=${LX_NODOWN:-$now}; fi
    [ -z "$PICK" ] || return 0
    [ "${WAITED:-0}" -lt "$EC2_AFTER" ] || return 0
    if [ -n "$LX_NODOWN" ]; then
        [ $((now - LX_NODOWN)) -lt "$EC2_DOWN" ] || return 0
        LX_LEFT="stopped, started once no other host has answered for $((EC2_DOWN / 60)) min"
    else
        LX_LEFT="stopped, started after $((EC2_AFTER / 60)) min of waiting"
    fi
    return 1
}

# One pass over the hosts, first to last. A stopped ec2: host is passed over,
# and started only when no other host was free and lx_ec2_due says so; until
# then it counts as up (the gate waits for it, it does not give up);
# this gate and the rest of the queue then take whichever is ready first. Sets HOST/NAME and returns 0 on the
# first one that is up, has the toolchain and gives up its lock (dry: that is
# free -- nothing taken). Else returns 1 with LX_HELD (what holds each busy
# host) and LX_UP (how many answered with a lock state) for the wait message.
LX_HELD=""; LX_UP=0; HIDX=0
lx_try_all() { # <id> <sha> [dry]
    local id=$1 sha=$2 dry=${3:-} i out last cold="" others=0
    LX_HELD=""; LX_UP=0
    for ((i = 0; i < ${#HN[@]}; i++)); do
        NAME=${HN[i]}; HIDX=$i
        if ! lx_address "${HA[i]}"; then
            case "$LX_EC2" in
                stopped) cold=${cold:-$i} ;;
                pending|stopping|running) LX_UP=$((LX_UP + 1)); LX_HELD="${LX_HELD:+$LX_HELD; }$NAME: $LX_EC2" ;;
                *) LX_HELD="${LX_HELD:+$LX_HELD; }$NAME: ${LX_EC2#unknown }" ;;
            esac
            continue
        fi
        if [ -z "$dry" ] && [ -n "$LX_EC2" ] && ! lx_ec2_ready; then
            LX_UP=$((LX_UP + 1)); LX_HELD="${LX_HELD:+$LX_HELD; }$NAME: still booting"
            continue
        fi
        if [ -n "$dry" ]; then
            out=$(onlock <<<"gl_need && { h=\$(GL_CLEAN=0 gl_holder | head -n 1); [ -z \"\$h\" ] && echo @@ok || echo \"@@busy \$h\"; }" 2>/dev/null)
        else
            out=$(onlock <<<"gl_need && gl_try '$id' '$sha' '$(hostname -s)'" 2>/dev/null)
        fi
        last=$(printf '%s\n' "$out" | tail -n 1)
        [ "${last#@@}" != "$last" ] || continue    # unreachable
        printf '%s\n' "$out" | sed -n "s/^note: /linux: $NAME: /p"
        case "$last" in @@notool*) ;; *) [ -n "$LX_EC2" ] || others=$((others + 1)) ;; esac
        case "$last" in
            @@ok) LX_UP=$((LX_UP + 1)); return 0 ;;
            @@busy*) LX_UP=$((LX_UP + 1)); LX_HELD="${LX_HELD:+$LX_HELD; }$NAME: ${last#@@busy }" ;;
            @@notool*) LX_HELD="${LX_HELD:+$LX_HELD; }$NAME: ${last#@@}" ;;
        esac
    done
    [ -n "$cold" ] || return 1
    if ! lx_ec2_due "$others"; then
        LX_UP=$((LX_UP + 1)); LX_HELD="${LX_HELD:+$LX_HELD; }${HN[cold]}: $LX_LEFT"; HOST=""
        return 1
    fi
    NAME=${HN[cold]}; HIDX=$cold; HOST=""
    if [ -n "$dry" ]; then HOST="stopped: a gate starts it"; LX_UP=$((LX_UP + 1)); return 0; fi
    out=$("$EC2" start "${HA[cold]}" 2>/dev/null) && LX_UP=$((LX_UP + 1))
    LX_HELD="${LX_HELD:+$LX_HELD; }$NAME: ${out#unknown }"
    return 1
}

# The queue (this Mac): one ticket a waiting gate, named <epoch>-<pid>, whose
# content is that pid. The head is the oldest ticket with a live pid; dead
# tickets are swept. Only the head tries the hosts, so the gate that has
# waited longest takes the next free one.
lq_tickets() { ls "${QDIR:?}" 2>/dev/null | grep -E '^[0-9]+-[0-9]+$' | sort; }
lq_join() { # <name>
    mkdir -p "${QDIR:?}"
    printf '%s\n' "$$" > "${QDIR:?}/${1:?}.tmp" && mv "${QDIR:?}/${1:?}.tmp" "${QDIR:?}/${1:?}"
}
lq_leave() { [ -n "${1:-}" ] && rm -f "${QDIR:?}/${1:?}" "${QDIR:?}/${1:?}.tmp"; return 0; }
lq_live() { local p; p=$(cat "${QDIR:?}/${1:?}" 2>/dev/null); [ -n "$p" ] && kill -0 "$p" 2>/dev/null; }
lq_head() { # prints the head ticket's name
    local f
    for f in $(lq_tickets); do
        if lq_live "$f"; then echo "$f"; return 0; fi
        rm -f "${QDIR:?}/${f:?}"
    done
    return 1
}
lq_may_try() { # <ticket>: a named host (--name) never queues; any host: the head
    [ -n "$PICK" ] || [ "$(lq_head)" = "$1" ]
}
lq_ahead() { # <name>: how many live tickets are older
    local f n=0
    for f in $(lq_tickets); do
        [ "$f" = "$1" ] && break
        lq_live "$f" && n=$((n + 1))
    done
    echo "$n"
}

# --self-test: the host choice and the queue, on fake hosts (a fake ssh runs
# the host's side in a scratch $HOME each). Seconds.
lx_selftest() {
    local fails=0 T rc out sleeper p1 p2 p3
    T=$(mktemp -d "${TMPDIR:-/tmp}/gate-linux-test.XXXXXX") || return 1
    check() { local what=$1; shift; if "$@"; then :; else echo "FAIL: $what"; fails=$((fails + 1)); fi; }
    mkdir -p "$T/bin" "$T/ha/gates" "$T/hb/gates" "$T/hc/gates"
    cat > "$T/bin/ssh" <<'FAKE'
#!/bin/bash
# fake ssh: the first word that is not "-o VALUE" is the host; it maps to a scratch HOME.
while [ "${1:-}" = -o ]; do shift 2; done
h=$1; shift
case "$h" in
    fa|*@fa) export HOME="$FAKE_ROOT/ha" ;;
    fb|*@fb) export HOME="$FAKE_ROOT/hb" ;;
    fc|*@fc) export HOME="$FAKE_ROOT/hc" ;;
    *) exit 255 ;;
esac
exec "$@"
FAKE
    chmod +x "$T/bin/ssh"
    export FAKE_ROOT="$T" PATH="$T/bin:$PATH"
    SSHOPT=(-o BatchMode=yes); SSHBASE=("${SSHOPT[@]}")
    printf '# test\nalpha fa\nbeta  fb\ngamma fc\ndead  fx\n' > "$T/hosts.conf"
    CONF="$T/hosts.conf"; NEED="bash"
    lock() { # <home> <id>: a held lock, its gate alive
        mkdir -p "$1/gates/.gatelock"
        printf 'id=%s\nsha=abcdefabcdef\nsince=%s\nfrom=x\n' "$2" "$(date +%s)" > "$1/gates/.gatelock/info"
        echo "$sleeper" > "$1/gates/$2.pid"
    }
    unlock() { rm -rf "${1:?}/gates/.gatelock"; }
    sleep 120 & sleeper=$!

    lx_hosts
    check "the file lists four hosts" [ "${#HN[@]}" = 4 ]
    out=$(lx_try_all x y dry; echo "$NAME")
    check "all free: the first host" [ "$out" = alpha ]
    check "a dry run takes nothing" [ ! -d "$T/ha/gates/.gatelock" ]
    lock "$T/ha" ga
    out=$(lx_try_all x y dry; echo "$NAME")
    check "first locked: the second" [ "$out" = beta ]
    lock "$T/hb" gb
    out=$(lx_try_all x y dry; echo "$NAME")
    check "two locked: the third" [ "$out" = gamma ]
    lock "$T/hc" gc
    lx_try_all x y dry; rc=$?
    check "all locked: none (rc 1)" [ "$rc" = 1 ]
    check "the dead host is not counted up" [ "$LX_UP" = 3 ]
    check "the wait message names the busy hosts" [ "${LX_HELD#alpha: gate abcdefabcdef running}" != "$LX_HELD" ]
    # A gate that died leaves a stale lock: free.
    echo 99999999 > "$T/ha/gates/ga.pid"
    out=$(lx_try_all x y dry; echo "$NAME")
    check "a dead gate's lock is free: the first host" [ "$out" = alpha ]
    unlock "$T/ha"; lock "$T/ha" ga
    # Real takes: the free host is taken once, the next caller goes elsewhere.
    unlock "$T/hb"; unlock "$T/hc"
    lx_try_all id1 sha1 >/dev/null; check "a real take gets beta" [ "$NAME" = beta ]
    check "its lock is there" grep -q '^id=id1$' "$T/hb/gates/.gatelock/info"
    lx_try_all id2 sha2 >/dev/null; check "the next gets gamma" [ "$NAME" = gamma ]
    lx_try_all id3 sha3 >/dev/null; rc=$?
    check "no free host: busy, nothing taken" [ "$rc" = 1 -a "$(sed -n 's/^id=//p' "$T/hc/gates/.gatelock/info")" = id2 ]
    # The toolchain check.
    unlock "$T/ha"; unlock "$T/hb"; unlock "$T/hc"
    NEED="no-such-tool-xyz"
    lx_try_all x y dry; rc=$?
    check "no toolchain on any host: none" [ "$rc" = 1 -a "$LX_UP" = 0 ]
    check "...and it says which" [ "${LX_HELD#alpha: notool}" != "$LX_HELD" ]
    NEED="bash"
    # use=explicit hosts (the Pi) are never taken unless named; a comma list
    # of addresses uses the first that answers; --name picks one host.
    printf 'alpha fa gate\npi fx,fb explicit 3 Release\n' > "$T/hosts2.conf"
    CONF="$T/hosts2.conf"; PICK=""; lx_hosts
    check "an explicit host is not in the default list" [ "${HN[*]}" = alpha ]
    PICK=pi; lx_hosts
    check "--name picks an explicit host with its jobs and type" [ "${HN[*]}/${HJ[*]}/${HQ[*]}/${HT[*]}" = "pi/3/Release/-" ]
    check "a comma list resolves to the first address that answers" [ "$(lx_resolve "${HA[0]}")" = fb ]
    out=$(lx_try_all x y dry; echo "$NAME@$HOST")
    check "the named host is used, at the resolved address" [ "$out" = "pi@fb" ]
    PICK=""; CONF="$T/hosts.conf"; lx_hosts
    # GATE_LINUX_HOST: one host only.
    out=$(GATE_LINUX_HOST=user@fc lx_hosts; echo "${HN[*]}/${HA[*]}")
    check "GATE_LINUX_HOST overrides the file" [ "$out" = "fc/user@fc" ]
    # The queue: oldest live first; a dead head is skipped.
    QDIR="$T/q"
    sleep 120 & p1=$!; sleep 120 & p2=$!; sleep 120 & p3=$!
    mkdir -p "$QDIR"
    echo $p2 > "$QDIR/1000-2"; echo $p1 > "$QDIR/1000-1"; echo $p3 > "$QDIR/1005-3"
    check "the oldest ticket is the head" [ "$(lq_head)" = 1000-1 ]
    check "two are ahead of the third" [ "$(lq_ahead 1005-3)" = 2 ]
    kill $p1 2>/dev/null; wait $p1 2>/dev/null
    check "a dead head is skipped" [ "$(lq_head)" = 1000-2 ]
    check "...and swept" [ ! -e "$QDIR/1000-1" ]
    lq_leave 1000-2
    check "leaving passes the head on" [ "$(lq_head)" = 1005-3 ]
    printf '# c\nalpha\n\nbeta # x\n' > "$T/maint.txt"
    GATE_MAINT="$T/maint.txt"
    in_maint alpha && in_maint beta && ! in_maint gamma && ! in_maint alph && check "maint list read" true || check "maint list read" false
    CONF="$T/hosts.conf"; PICK=""; lx_hosts
    check "a host in maintenance is not in the any-host list" [ "${HN[*]}" = "gamma dead" ]
    PICK=alpha; lx_hosts
    check "...but a named one still works" [ "${HN[*]}" = alpha ]
    PICK=""; unset GATE_MAINT; GATE_MAINT=/nonexistent
    # Per target: the Pi idle, the Linux host busy with two legs queued ahead:
    # a run that names the Pi starts at once; an any-host run waits its turn.
    printf 'alpha fa gate\npi fb explicit 3 Release\nslow fc explicit 6 - no\n' > "$T/hosts3.conf"
    CONF="$T/hosts3.conf"; PICK=slow; lx_hosts
    check "a host without the timing tests" [ "${HJ[*]}/${HT[*]}" = "6/no" ]
    PICK=""; lock "$T/ha" gbusy
    echo $p2 > "$QDIR/1000-2"; echo $p3 > "$QDIR/1005-3"; sleep 120 & local p4=$!; echo $p4 > "$QDIR/2000-4"
    PICK=pi; lx_hosts
    check "named pi: no queue wait (may try at once)" lq_may_try 2000-4
    out=$(lx_try_all x y dry; echo "$NAME")
    check "named pi: the idle Pi is picked while the Linux host is busy" [ "$out" = pi ]
    PICK=""; lx_hosts
    lq_may_try 2000-4 && check "any host: a newer ticket must queue" false || check "any host: a newer ticket must queue" true
    lx_try_all x y dry; rc=$?
    check "any host: the only gate host is busy" [ "$rc" = 1 ]
    unlock "$T/ha"; kill $p4 2>/dev/null
    # An EC2 host (a stub gate-ec2.sh: its state is a file).
    cat > "$T/ec2" <<'FAKE'
#!/bin/bash
echo "$1" >> "$FAKE_ROOT/ec2calls"
if [ "$1" = start ]; then echo pending > "$FAKE_ROOT/ec2state"; echo starting; exit 0; fi
cat "$FAKE_ROOT/ec2state"; ! grep -q unknown "$FAKE_ROOT/ec2state"
FAKE
    chmod +x "$T/ec2"; EC2="$T/ec2"
    printf 'cloud ec2:u:i-0abc:r gate\nalpha fa gate\n' > "$T/hosts4.conf"
    CONF="$T/hosts4.conf"; PICK=""; lx_hosts
    started() { grep -q start "$T/ec2calls"; }
    echo "running fb" > "$T/ec2state"
    out=$(lx_try_all x y dry; echo "$NAME@$HOST")
    check "a running ec2 host is used at its address now" [ "$out" = "cloud@u@fb" ]
    lx_address "${HA[0]}"
    out="${SSHOPT[*]}"
    check "its key is known by the instance id" [ "${out#*HostKeyAlias=i-0abc }" != "$out" ]
    lx_address ec2:u:i-0abc:r:fx,fb; out="${SSHOPT[*]}"
    check "its jump host is the first that answers" [ "${out#*ProxyJump=fb }" != "$out" ]
    lx_address fa
    check "...and only its" [ "${SSHOPT[*]}" = "${SSHBASE[*]}" ]
    echo stopped > "$T/ec2state"
    lx_try_all id5 sha5 >/dev/null
    check "stopped, another host free: that one" [ "$NAME" = alpha ]
    check "...and it is not started" bash -c "! grep -q start '$T/ec2calls'"
    unlock "$T/ha"; lock "$T/ha" gbusy
    WAITED=0; EC2_AFTER=2700; EC2_DOWN=300; LX_NODOWN=""
    lx_try_all id6 sha6 >/dev/null; rc=$?
    check "all else busy, not waited long: not started" bash -c "! grep -q start '$T/ec2calls'"
    check "...but the gate waits, and says why" [ "$rc" = 1 -a "$LX_UP" = 2 -a "${LX_HELD#*cloud: stopped, started after 45 min}" != "$LX_HELD" ]
    WAITED=2699; lx_ec2_due 1 && check "a second short of 45 min: no" false || check "a second short of 45 min: no" true
    WAITED=2700
    out=$(lx_try_all x y dry; echo "$?$NAME")
    check "waited 45 min: a dry run would pick the stopped one" [ "$out" = 0cloud ]
    check "...and starts nothing" bash -c "! grep -q start '$T/ec2calls'"
    lx_try_all id6 sha6 >/dev/null; rc=$?
    check "all else busy: it is started" started
    check "...and waited for" [ "$rc" = 1 -a "$LX_UP" = 2 ]
    : > "$T/ec2calls"; lx_try_all id6 sha6 >/dev/null
    check "still coming up: not started twice" bash -c "! grep -q start '$T/ec2calls'"
    echo "unknown the AWS login expired: run 'aws login' on this Mac" > "$T/ec2state"
    lx_try_all id6 sha6 >/dev/null
    # Every home host down: not at one blip, but after 5 min of it.
    printf 'cloud ec2:u:i-0abc:r gate\ndead fx gate\n' > "$T/hosts5.conf"
    CONF="$T/hosts5.conf"; lx_hosts; echo stopped > "$T/ec2state"; : > "$T/ec2calls"; WAITED=0; LX_NODOWN=""
    lx_try_all id6 sha6 >/dev/null
    check "home hosts down at first look: not started, but waited for" [ "$LX_UP" = 1 -a -z "$(grep start "$T/ec2calls")" ]
    LX_NODOWN=$(( $(date +%s) - 200 )); lx_try_all id6 sha6 >/dev/null
    check "...nor after 200 s" bash -c "! grep -q start '$T/ec2calls'"
    lx_ec2_due 1; check "a host that answers again clears the count" [ -z "$LX_NODOWN" ]
    LX_NODOWN=$(( $(date +%s) - 300 )); lx_try_all id6 sha6 >/dev/null
    check "...after 5 min it is started" started
    echo stopped > "$T/ec2state"; : > "$T/ec2calls"; LX_NODOWN=""; PICK=cloud; lx_hosts
    lx_try_all id6 sha6 >/dev/null; check "named: started at once" started
    PICK=""; CONF="$T/hosts4.conf"; lx_hosts
    lx_address ec2:u:i-0abc:r:fx,fy; out="${SSHOPT[*]}"
    check "no jump host answers: straight there" [ "$out" = "${out#*ProxyJump}" ]
    echo "running fb" > "$T/ec2state"; lx_address ec2:u:i-0abc:r:fx; out="$HOST ${SSHOPT[*]}"
    check "...a single dead one too" [ "${out#u@fb }" != "$out" -a "$out" = "${out#*ProxyJump}" ]
    echo "unknown the AWS login expired: run 'aws login' on this Mac" > "$T/ec2state"
    lx_try_all id6 sha6 >/dev/null
    check "login expired: said, and not counted as up" [ "$LX_UP" = 1 -a "${LX_HELD#*aws login}" != "$LX_HELD" ]
    echo "running fb" > "$T/ec2state"; : > "$T/ec2calls"
    LX_READY=false; lx_try_all id7 sha7 >/dev/null; rc=$?
    check "running but still booting: waited for, as up" [ "$rc" = 1 -a "$LX_UP" = 2 -a "${LX_HELD#*cloud: still booting}" != "$LX_HELD" ]
    check "...and not started again" bash -c "! grep -q start '$T/ec2calls'"
    out=$(lx_try_all x y dry; echo "$?$NAME")
    check "...a dry run does not wait for the boot" [ "$out" = 0cloud ]
    LX_READY=true; lx_try_all id7 sha7 >/dev/null; rc=$?
    check "booted: it is used" [ "$rc" = 0 -a "$NAME" = cloud ]
    unlock "$T/hb"
    unlock "$T/ha"
    kill $p2 $p3 $sleeper 2>/dev/null; wait 2>/dev/null
    rm -rf "${T:?}"
    if [ "$fails" -eq 0 ]; then echo "gate-linux.sh self-test: ok"; return 0; fi
    echo "gate-linux.sh self-test: $fails failed"; return 1
}

REV=HEAD; OUT=""; DRY="${GATE_DRYRUN:+1}"
while [ $# -gt 0 ]; do
    case "$1" in
        --rev)  shift; REV="${1:?--rev needs a commit}" ;;
        --out)  shift; OUT="${1:?--out needs a file}" ;;
        --host) shift; export GATE_LINUX_HOST="${1:?--host needs user@ip}" ;;
        --dry-run) DRY=1 ;;
        --mode) shift; MODE="${1:?--mode needs full, quick or strict}"
                case "$MODE" in full|quick|strict) ;; *) echo >&2 "gate-linux.sh: --mode full|quick|strict"; exit 2 ;; esac ;;
        --tests) shift; TESTS="${1-}" ;;
        --changed) shift; CHANGED="${1:?--changed needs a file}" ;;
        --name) shift; PICK="${1:?--name needs a host name}" ;;
        --list) LIST=1 ;;
        --self-test) lx_selftest; exit $? ;;
        -h|--help) sed -n '2,45p' "$0"; exit 0 ;;
        *) echo >&2 "gate-linux.sh: unknown option '$1'"; exit 2 ;;
    esac
    shift
done
[ -n "$OUT" ] || [ -n "$DRY" ] || [ -n "$LIST" ] || { echo >&2 "gate-linux.sh: --out FILE is required"; exit 2; }
if [ -n "$LIST" ]; then
    # Every host in the file, explicit ones too, one probe each, at once.
    LT=$(mktemp -d "${TMPDIR:-/tmp}/gate-linux-list.XXXXXX"); trap 'rm -rf "${LT:?}"' EXIT
    n0=0
    while read -r n a u j q _; do
        case "$n" in ''|'#'*) continue ;; esac
        [ -n "$a" ] || continue
        (   MODE=quick
            if ! lx_address "$a"; then
                printf '%s %s %s\nEC2 %s\n' "$n" "${u:-gate}" "$(echo "$a" | cut -d: -f3)" "${LX_EC2#unknown }" > "$LT/$n0"; exit
            fi
            if out=$(onlock 2>/dev/null <<'PROBE'
echo "$(nproc) $(cut -d' ' -f1 /proc/loadavg) $(df -Pm "$HOME" | awk 'NR==2 { print $4 }')"
gl_need >/dev/null && echo tool=yes || echo tool=no
echo "held=$(GL_CLEAN=0 gl_holder | grep -v '^note:' | head -n 1)"
s=$(cat /run/gate-idle/since 2>/dev/null) && echo "idle=$(( ($(date +%s) - s) / 60 ))"
true
PROBE
            ); then printf '%s %s %s\n%s\n' "$n" "${u:-gate}" "$HOST" "$out" > "$LT/$n0"
            else printf '%s %s %s\nDOWN\n' "$n" "${u:-gate}" "$a" > "$LT/$n0"; fi ) &
        n0=$((n0 + 1))
    done < "$CONF"
    wait
    printf '%-18s %-9s %-26s %s\n' host use address state >&2
    for ((k = 0; k < n0; k++)); do
        l2=""; l3=""; l4=""
        { read -r n u h; read -r l1; read -r l2; read -r l3; read -r l4; } < "$LT/$k"
        if [ "$l1" = DOWN ]; then st="unreachable"
        elif [ "${l1#EC2 }" != "$l1" ]; then
            st=${l1#EC2 }; [ "$st" != stopped ] || st="stopped (a gate starts it when the others are down 5 min or it has waited 45)"
        else
            read -r cpu load free <<<"$l1"
            st="load $load on $cpu cores, ${free} MB free"
            [ "$l2" = tool=yes ] || st="no toolchain (cmake ninja g++ Qt6); $st"
            [ -z "${l3#held=}" ] || st="BUSY: ${l3#held=}; $st"
            [ -z "$l4" ] || st="$st, idle ${l4#idle=} min (stops itself at 15)"
        fi
        printf '%-18s %-9s %-26s %s\n' "$n" "$u" "$h" "$st" >&2
    done
    exit 0
fi
lx_hosts || exit 2

SHA=$(git -C "$REPO" rev-parse --verify "$REV^{commit}" 2>/dev/null) \
    || { echo >&2 "gate-linux.sh: '$REV' is not a commit here"; exit 2; }
ID="lx-${SHA:0:12}-$(date +%Y%m%d-%H%M%S)-$$"
T0=$(date +%s)
RUN=""


fail() { # <code> <why>: the result file, then out
    say "$2"
    { echo "linux=$1 linux_qt=? linux_host=${NAME:-${HOST#*@}}"; echo "$2"; } > "$OUT"
    exit "$1"
}
# Dry run: which host would it be?
if [ -n "$DRY" ]; then
    if lx_try_all "$ID" "$SHA" dry; then
        say "would pick $NAME ($HOST)"; exit 0
    fi
    say "would wait: ${LX_HELD:-no host answers}"
    [ "$LX_UP" -gt 0 ] && exit 0
    exit 1
fi

# The host's lock dropped on the way out, whatever happens here -- unless the
# leg is still running there (lost touch): it drops it itself when done.
TICKET="$(date +%s)-$$"
trap '[ -n "$RUN" ] && rm -f "$RUN"; lq_leave "$TICKET"; [ -n "$HOST" ] && onlock <<<"gl_release $ID" >/dev/null 2>&1' EXIT

# A host: the first free one, once this gate is the head of the queue.
WAITED=0; DOWN=0; SAID=""
trap 'fail 130 "stopped while waiting for the Linux host"' INT TERM
[ -n "$PICK" ] || lq_join "$TICKET"
while :; do
    if lq_may_try "$TICKET"; then
        if lx_try_all "$ID" "$SHA"; then lq_leave "$TICKET"; break; fi
        if [ "$LX_UP" -gt 0 ]; then
            DOWN=0
            if [ "$LX_HELD" != "$SAID" ] || [ $((WAITED % 300)) -lt "$POLL" ]; then
                say "waiting for a Linux host: $LX_HELD (${WAITED}s so far)"
                SAID=$LX_HELD
            fi
        else
            [ "$WAITED" -eq 0 ] && fail 99 "no Linux host is usable (${LX_HELD:-all unreachable}; ALLOW_SKIP=1 to gate without it)"
            DOWN=$((DOWN + POLL))
            [ "$DOWN" -ge "$PATIENCE" ] && fail 99 "no Linux host was usable for ${DOWN}s while waiting (${LX_HELD:-all unreachable})"
        fi
    elif [ $((WAITED % 300)) -lt "$POLL" ]; then
        say "queued: $(lq_ahead "$TICKET") gate(s) ahead for a Linux host (${WAITED}s so far)"
    fi
    sleep "$POLL"
    WAITED=$((WAITED + POLL))
done
trap - INT TERM

say "${SHA:0:12} on $NAME ($HOST), ~/gates/$ID"
on <<EOF || fail 99 "the Linux host $HOST is unreachable (ALLOW_SKIP=1 to gate without it)"
mkdir -p "\$HOME/gates/$ID" && touch "\$HOME/gates/$ID.running"
EOF
# The copy is tried three times: one ssh drop (a host's network blip) should
# not cost the run.
copied=0
for try in 1 2 3; do
    if git -C "$REPO" archive "$SHA" | gzip -1 | ssh "${SSHOPT[@]}" "$HOST" "tar -xz -C \"\$HOME/gates/$ID\""; then
        copied=1; break
    fi
    [ "$try" = 3 ] || { say "copy to $NAME failed (try $try of 3), trying again in 15s"; sleep 15; }
done
[ "$copied" = 1 ] \
    || { on <<<"rm -rf \"\$HOME/gates/$ID\" \"\$HOME/gates/$ID.running\"" >/dev/null 2>&1; fail 99 "copy to the Linux host failed"; }

# A partial run (not a gate): QLC_TEST_ONLY="ui/test/a ui/test/b" tests just
# those dirs on the host (unittest.sh's own selection) and the count check is off.
ONLYEXPORT=""
if [ -n "${QLC_TEST_ONLY:-}" ]; then
    ONLYEXPORT="export QLC_TEST_ONLY=$(printf '%q' "$QLC_TEST_ONLY")"
fi
# A partial run's own build and environment (not a gate either): e.g.
# GATE_LINUX_CMAKE="-DCMAKE_BUILD_TYPE=Debug -Dcoverage=ON" for CI's coverage
# leg, GATE_LINUX_ENV="QLC_SLOW_BUILD=1", GATE_LINUX_WRAP="taskset -c 0-3"
# (each test program run under it), GATE_LINUX_KEEP_LOGS=1 keeps
# ~/gates/<id>.logs on a pass too.
BUILDARGS="${GATE_LINUX_CMAKE:-}"  # empty: each leg's own -DCMAKE_BUILD_TYPE
for v in ${GATE_LINUX_ENV:-}; do ONLYEXPORT="$ONLYEXPORT
export $(printf '%q' "$v")"; done
WRAP="${GATE_LINUX_WRAP:-}"
KEEPLOGS="${GATE_LINUX_KEEP_LOGS:-0}"
# A quick run's list of changed files (the pool computed it) goes up with the copy.
if [ "$MODE" != full ] && [ -n "$CHANGED" ] && [ -f "$CHANGED" ]; then
    ssh "${SSHOPT[@]}" "$HOST" "cat > \"\$HOME/gates/$ID/.quick-changed\"" < "$CHANGED" \
        || { on <<<"rm -rf \"\$HOME/gates/$ID\" \"\$HOME/gates/$ID.running\"" >/dev/null 2>&1; fail 99 "copy to the Linux host failed"; }
fi

# The run script, on the host: configure, build, test, summary, clean up.
RUN="$(mktemp "${TMPDIR:-/tmp}/gate-linux.XXXXXX")"
{
    printf 'ID=%q NAME=%q MODE=%q ONLY=%q JOBS=%q QTYPE=%q TIMED=%q\n' "$ID" "$NAME" "$MODE" "$TESTS" "${HJ[HIDX]:--}" "$([ "${HQ[HIDX]:--}" = - ] || echo "${HQ[HIDX]}")" "${HT[HIDX]:--}"
    printf 'BUILDARGS=%q WRAP=%q KEEPLOGS=%q\n' "$BUILDARGS" "$WRAP" "$KEEPLOGS"
    printf '%s\n' "$ONLYEXPORT"
    cat <<'BODYEOF'
G="$HOME/gates"
cd "$G/$ID" || exit 1
export QT_QPA_PLATFORM=offscreen CCACHE_BASEDIR="$PWD" CCACHE_NOHASHDIR=1 QT_RCC_SOURCE_DATE_OVERRIDE=1
L=build-gate-logs; mkdir -p $L
now() { date +%s; }
nt() { echo $(( $(now) - $1 )); }
QTV=$(qtpaths6 --qt-version 2>/dev/null || qmake6 -query QT_VERSION 2>/dev/null || echo ?)
case $MODE in
    full)   LEGS="build:Release" ;;
    quick)  LEGS="build:${QTYPE:-Debug}" ;;
    strict) LEGS="build:${QTYPE:-Debug}"; [ "${QTYPE:-Debug}" = Release ] || LEGS="$LEGS build-rel:Release" ;;
esac
LAUNCH=""; command -v ccache >/dev/null 2>&1 && LAUNCH="-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache"
JARG=""; [ "$JOBS" = - ] || JARG="-j $JOBS"
# What to test: a quick run's selection (given, else from the names a change
# touched); ALL = every program.
if [ "$MODE" != full ] && [ -z "$ONLY" ]; then
    if [ -f .quick-changed ] && [ -x platforms/linux/quick-tests.sh ]; then
        ONLY=$(platforms/linux/quick-tests.sh . < .quick-changed)
    else
        ONLY=ALL
    fi
fi
TESTWANT=1
[ "$MODE" != full ] && [ -z "$ONLY" ] && TESTWANT=0
[ "$ONLY" = ALL ] && { ONLY=""; TESTWANT=1; }
[ "$MODE" != full ] && [ -n "$ONLY" ] && export QLC_TEST_ONLY="$ONLY"
res=PASS; rc=0; tc=0; tb=0; tt=0; ta=0; ran=0; exp=?; legline=""; untimed=0; note=""
# A host too slow for the tests that measure time: they are not run, and said.
if [ "$TIMED" = no ]; then
    for t in $(sed -e 's/#.*//' platforms/linux/unittest-serial.txt); do [ -e "$t/test.sh" ] && untimed=$((untimed + 1)); done
    note=" (the $untimed timing tests are not run on $NAME)"
fi
# Disk: a Pi's card is small. Refuse rather than fill it.
free=$(df -Pm . | awk 'NR==2 { print $4 }')
need=$(( ${GL_MINFREE_MB:-2500} ))
if [ "${free:-0}" -lt "$need" ]; then
    res="FAIL(disk)"; rc=1
    echo "only ${free} MB free here, a build wants about $need MB" > $L/disk.log
fi
for leg in $LEGS; do
    [ $rc -eq 0 ] || break
    bd=${leg%%:*}; ty=${leg##*:}
    t0=$(now)
    cmake -S . -B $bd -G Ninja ${BUILDARGS:--DCMAKE_BUILD_TYPE=$ty} -DCMAKE_AUTOMOC_PATH_PREFIX=ON $LAUNCH > $L/configure-$bd.log 2>&1 \
        || { res="FAIL(configure)"; rc=1; }
    c=$(nt $t0); tc=$((tc + c))
    if [ $rc -eq 0 ]; then
        t0=$(now)
        cmake --build $bd -- $JARG -k 0 > $L/build-$bd.log 2>&1 || { res="FAIL(build)"; rc=1; }
        b=$(nt $t0); tb=$((tb + b))
    fi
    if [ $rc -eq 0 ] && [ $TESTWANT = 1 ]; then
        t0=$(now)
        QLC_TEST_PHASE=parallel $WRAP ./unittest.sh ui "$PWD/$bd" > $L/tests-$bd.log 2>&1 || { res="FAIL(check)"; rc=1; }
        tt=$((tt + $(nt $t0))); t0=$(now)
        if [ "$TIMED" != no ]; then
            echo "==================== tests (serial) ====================" >> $L/tests-$bd.log
            QLC_TEST_PHASE=serial $WRAP ./unittest.sh ui "$PWD/$bd" >> $L/tests-$bd.log 2>&1 || { res="FAIL(check)"; rc=1; }
            ta=$((ta + $(nt $t0)))
        fi
        grep -q "QLC_TEST_ONLY: no test dir" $L/tests-$bd.log && { res="FAIL(selection)"; rc=1; }
        if [ "$MODE" = full ]; then
            ran=$(grep -E "^Test programs run:" $L/tests-$bd.log | awk '{ n += $4 + $6 + $10 } END { print n + 0 }')
            # Every program unittest.sh runs on Linux: each plugin's too, and the
            # web pages' scripts (webaccess/test/pagescript, no test.sh of its own).
            exp=$({ ls engine/test/*/test.sh ui/test/*/test.sh ai/test/*/test.sh plugins/*/test/test.sh
                ls webaccess/test/test.sh; ls -d webaccess/test/pagescript webaccess/test/vcpage; } 2>/dev/null | wc -l)
            exp=$((exp - untimed))
            if [ -n "${QLC_TEST_ONLY:-}" ]; then exp=$ran; fi
            if [ "$ran" -lt "$exp" ]; then
                res="FAIL(count)"; rc=1
                echo "ran $ran test programs of the $exp in the tree. This is not a pass." >> $L/tests-$bd.log
            fi
        fi
    fi
    legline="$legline $ty"
done
{
    echo "linux=$rc linux_qt=$QTV linux_host=$NAME"
    if [ "$MODE" = full ]; then
        echo "  Linux        gcc $(gcc -dumpfullversion 2>/dev/null), ${BUILDARGS:-Release}, Ninja: configure ${tc}s   build ${tb}s   test ${tt}s   alone ${ta}s   tests ${ran}/${exp}   $res$note"
    else
        echo "  Linux        gcc $(gcc -dumpfullversion 2>/dev/null), $MODE ($(echo $legline))${BUILDARGS:+ $BUILDARGS}, Ninja: configure ${tc}s   build ${tb}s   test ${tt}s   alone ${ta}s   tests: ${ONLY:-$([ $TESTWANT = 1 ] && echo ALL || echo none)}   $res$note"
    fi
    if [ $rc -ne 0 ]; then
        echo "FAILED: Linux $res"
        case "$res" in
            "FAIL(disk)") cat $L/disk.log ;;
            "FAIL(configure)") tail -n 40 $L/configure-$bd.log ;;
            "FAIL(build)") grep -nE "error:|FAILED:" -A 3 $L/build-$bd.log | head -n 80; tail -n 20 $L/build-$bd.log ;;
            *) awk '/^==================== FAILED:/ { on = 1 } on { print } /^Unit tests failed/ { on = 0 }' $L/tests-$bd.log | head -n 300
               grep -nE "ran [0-9]+ test programs of|not valid|Traceback|no test dir" $L/tests-$bd.log | head; tail -n 15 $L/tests-$bd.log ;;
        esac
    fi
} > "$G/$ID.summary.txt"
{ [ $rc -eq 0 ] && [ "$KEEPLOGS" != 1 ]; } || { cp -R $L "$G/$ID.logs" 2>/dev/null; cp build/test-logs/* "$G/$ID.logs/" 2>/dev/null; }
cd "$G" && rm -rf "./$ID" "./$ID.sh"
echo $rc > "$ID.rc"; rm -f "$ID.running"
[ "$(sed -n 's/^id=//p' .gatelock/info 2>/dev/null)" = "$ID" ] && rm -rf .gatelock
exit 0
BODYEOF
} > "$RUN"
ssh "${SSHOPT[@]}" "$HOST" "cat > \"\$HOME/gates/$ID.sh\"" < "$RUN" || fail 99 "could not start on the Linux host"
# Detached (nohup: an ssh drop doesn't end it) in its own process group.
on <<EOF || fail 99 "could not start on the Linux host"
set -m
nohup bash "\$HOME/gates/$ID.sh" > /dev/null 2>&1 < /dev/null &
echo \$! > "\$HOME/gates/$ID.pid"
EOF

stop() {
    trap - INT TERM
    on <<EOF
G="\$HOME/gates"
p=\$(cat "\$G/$ID.pid" 2>/dev/null) && [ -n "\$p" ] && kill -TERM -- "-\$p" 2>/dev/null
sleep 2; rm -rf "\$G/$ID" "\$G/$ID.sh" "\$G/$ID.running" "\$G/$ID.pid"
EOF
    fail 130 "stopped"
}
trap stop INT TERM

LOST=0
while :; do
    sleep 20
    if out=$(on 2>/dev/null <<EOF
G="\$HOME/gates"
if [ -e "\$G/$ID.rc" ]; then echo "@@done \$(cat "\$G/$ID.rc")"
elif [ -e "\$G/$ID.running" ]; then echo "@@running"
else echo "@@gone"; fi
EOF
    ); then
        LOST=0
        case "$out" in
            "@@done "*) break ;;
            @@running) ;;
            *) fail 98 "the gate's copy on the Linux host went away" ;;
        esac
    else
        LOST=$((LOST + 20))
        [ $LOST -le 20 ] && say "the Linux host is not answering; waiting up to ${PATIENCE}s"
        [ $LOST -ge "$PATIENCE" ] && fail 98 "lost touch with the Linux host for ${LOST}s; ~/gates/$ID.summary.txt there may still appear"
    fi
done
trap - INT TERM

SUMMARY=$(on 2>/dev/null <<<"cat \"\$HOME/gates/$ID.summary.txt\"; rm -f \"\$HOME/gates/$ID.rc\" \"\$HOME/gates/$ID.pid\"")
[ -n "$SUMMARY" ] || fail 98 "no summary from the Linux host; see ~/gates/$ID.summary.txt there"
printf '%s\n' "$SUMMARY" > "$OUT"
rc=$(head -n 1 "$OUT" | sed -n 's/^linux=\([0-9]*\) .*/\1/p')
say "done in $(( $(date +%s) - T0 ))s: $(head -n 1 "$OUT")"
exit "${rc:-98}"
