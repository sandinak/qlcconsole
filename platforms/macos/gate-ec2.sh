#!/bin/bash
# A gate host that is an EC2 instance: found by its id, started when a gate
# needs it, stopped by itself when it is idle (owner's rule, 2026-12-18:
# "shut that thing down if not active and bring it back up when needed").
#
# In gate-linux-hosts.conf its ssh column is  ec2:USER:INSTANCE-ID:REGION[:JUMP] --
# a stopped instance comes back with another public IP, so the address is
# asked for at run time (gate-linux.sh, through this script). JUMP: the hosts
# (user@ip,user@ip: the first that answers) ssh goes through, for an instance
# that lets in only the house's address while this Mac is out on a VPN.
#
#   gate-ec2.sh state SPEC       "running IP", "stopped", "pending", ... or
#                                "unknown WHY" (exit 1; e.g. the login expired)
#   gate-ec2.sh start SPEC       start it if it is stopped; does not wait
#   gate-ec2.sh install SPEC     put the idle stop on the (running) instance
#   gate-ec2.sh --self-test      with a stub aws, on a scratch ~/gates
#
# Starting needs a valid `aws login` on this Mac. Stopping must not: those
# logins expire, and a Mac that is asleep stops nothing. So the instance
# stops ITSELF: a systemd timer there runs this script's `idle-check` every
# minute, and after GE_IDLE seconds (default 900) with no gate it takes the
# gate lock (so no gate can start under it) and powers off. `install` first
# checks that a power-off from inside means "stop" and not "terminate".
#
# Starts are logged in ~/gates/aws.log here, stops in ~/gates/aws.log there.
set -u

GE_IDLE="${GE_IDLE:-900}"
GE_AWS="${GE_AWS:-aws}"
case ":$PATH:" in *:/opt/homebrew/bin:*) ;; *) PATH="$PATH:/opt/homebrew/bin:/usr/local/bin" ;; esac

ge_parse() { # <spec>: GE_USER GE_ID GE_REGION GE_JUMP
    local rest
    case "$1" in ec2:*:i-*:?*) ;; *) echo >&2 "gate-ec2.sh: not ec2:USER:INSTANCE-ID:REGION: '$1'"; return 2 ;; esac
    rest=${1#ec2:}; GE_USER=${rest%%:*}; rest=${rest#*:}
    GE_ID=${rest%%:*}; rest=${rest#*:}
    GE_REGION=${rest%%:*}; GE_JUMP=""; [ "$rest" = "$GE_REGION" ] || GE_JUMP=${rest#*:}
}
ge_aws() { "$GE_AWS" ec2 "$@" --region "$GE_REGION" --output text --cli-connect-timeout 5 --cli-read-timeout 15 </dev/null; }
ge_log() { mkdir -p "$HOME/gates"; echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$HOME/gates/aws.log"; }

ge_state() {
    local out
    if ! out=$(ge_aws describe-instances --instance-ids "$GE_ID" \
            --query 'Reservations[0].Instances[0].[State.Name,PublicIpAddress]' 2>&1); then
        case "$out" in
            *expired*|*"aws login"*|*credentials*) echo "unknown the AWS login expired: run 'aws login' on this Mac" ;;
            *) echo "unknown $(printf '%s' "$out" | tr '\n' ' ' | cut -c1-160)" ;;
        esac
        return 1
    fi
    set -- $out
    if [ "${1:-}" = running ] && [ "${2:-None}" != None ]; then echo "running $2"; else echo "${1:-unknown no answer}"; fi
}

ge_start() {
    local s out
    s=$(ge_state) || { echo "$s"; return 1; }
    case "$s" in
        stopped) ;;
        *) echo "${s%% *}"; return 0 ;;   # running, pending, or still stopping: the caller asks again
    esac
    if out=$(ge_aws start-instances --instance-ids "$GE_ID" 2>&1); then
        ge_log "started $GE_ID (a gate needed it)"; echo starting
    else
        ge_log "could not start $GE_ID: $(printf '%s' "$out" | tr '\n' ' ')"; echo "unknown could not start it"; return 1
    fi
}

# --- on the instance -------------------------------------------------------

# Whether a gate is here: the lock, or any gate process still alive (whatever
# its age: gate-lock.sh calls a lock over 2 h stale, but a live gate is never
# powered off).
ge_busy() {
    local f p
    [ -z "$(GL_CLEAN=0 gl_holder | grep -v '^note:')" ] || return 0
    for f in "$HOME"/gates/*.pid; do
        p=$(cat "$f" 2>/dev/null) && [ -n "$p" ] && kill -0 "$p" 2>/dev/null && return 0
    done
    return 1
}

# One look, each minute. GE_RUN (cleared by a boot) keeps "idle since".
ge_idle_check() {
    local run="${GE_RUN:-/run/gate-idle}" now since
    mkdir -p "$run" "$HOME/gates"
    now=$(date +%s)
    if [ ! -e "$run/since" ]; then
        # First look after a boot: the last power-off's own lock goes.
        gl_done idle-stop
        echo "$now" > "$run/since"; return 0
    fi
    if ge_busy; then echo "$now" > "$run/since"; return 0; fi
    since=$(cat "$run/since")
    [ $((now - since)) -ge "$GE_IDLE" ] || return 0
    # The lock first: a gate arriving now finds the host taken, not going down.
    [ "$(gl_try idle-stop idle-stop | tail -n 1)" = "@@ok" ] || { echo "$now" > "$run/since"; return 0; }
    ge_log "idle $(( (now - since) / 60 )) min: stopping"
    ${GE_POWEROFF:-systemctl poweroff} || { gl_done idle-stop; ge_log "power-off failed"; return 1; }
}

# --- here: put that on the instance ----------------------------------------

ge_install() {
    local s b here ip j via=()
    here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    s=$(ge_state) || { echo >&2 "gate-ec2.sh: $s"; return 1; }
    case "$s" in running\ *) ip=${s#running } ;; *) echo >&2 "gate-ec2.sh: $GE_ID is $s; start it first"; return 1 ;; esac
    b=$(ge_aws describe-instance-attribute --instance-id "$GE_ID" --attribute instanceInitiatedShutdownBehavior \
        --query InstanceInitiatedShutdownBehavior.Value 2>&1)
    [ "$b" = stop ] || { echo >&2 "gate-ec2.sh: a power-off from inside would '$b' $GE_ID, not stop it: not installing"; return 1; }
    for j in $(printf '%s' "$GE_JUMP" | tr ',' ' '); do
        ssh -o BatchMode=yes -o ConnectTimeout=5 "$j" true >/dev/null 2>&1 </dev/null && { via=(-J "$j"); break; }
    done
    tar -C "$here" -cf - gate-ec2.sh gate-lock.sh | ssh -o BatchMode=yes -o ConnectTimeout=10 ${via[@]+"${via[@]}"} \
        -o "HostKeyAlias=$GE_ID" -o StrictHostKeyChecking=accept-new "$GE_USER@$ip" "
        set -e
        sudo -n true
        sudo mkdir -p /usr/local/lib/qlc-gate
        sudo tar -C /usr/local/lib/qlc-gate --no-same-owner -xf -
        printf '%s\n' '[Unit]' 'Description=Stop this gate host when no gate has run for a while' '[Service]' \
            'Type=oneshot' \"User=\$(id -un)\" 'RuntimeDirectory=gate-idle' 'RuntimeDirectoryPreserve=yes' \
            \"Environment=HOME=\$HOME GE_IDLE=$GE_IDLE 'GE_POWEROFF=sudo systemctl poweroff'\" \
            'ExecStart=/bin/bash /usr/local/lib/qlc-gate/gate-ec2.sh idle-check' | sudo tee /etc/systemd/system/gate-idle.service >/dev/null
        printf '%s\n' '[Unit]' 'Description=Look every minute whether this gate host is idle' '[Timer]' \
            'OnBootSec=5' 'OnUnitActiveSec=60' 'AccuracySec=5' '[Install]' 'WantedBy=timers.target' | sudo tee /etc/systemd/system/gate-idle.timer >/dev/null
        sudo systemctl daemon-reload
        sudo systemctl enable --now gate-idle.timer
        sudo systemctl start gate-idle.service
        systemctl is-active gate-idle.timer" || return 1
    ge_log "installed the idle stop (${GE_IDLE}s) on $GE_ID"
}

# --- self-test ---------------------------------------------------------------

ge_selftest() {
    local fails=0 T out live
    T=$(mktemp -d "${TMPDIR:-/tmp}/gate-ec2-test.XXXXXX") || return 1
    check() { local what=$1; shift; if "$@"; then :; else echo "FAIL: $what"; fails=$((fails + 1)); fi; }
    local HOME="$T" GE_AWS="$T/aws" GE_RUN="$T/run" GE_POWEROFF="touch $T/off"
    cat > "$T/aws" <<'FAKE'
#!/bin/bash
# stub aws: the state is a file beside it; every call is logged.
d=$(dirname "$0"); echo "$*" >> "$d/calls"
[ -e "$d/expired" ] && { echo "aws: [ERROR]: Your session has expired. Please reauthenticate using 'aws login'."; exit 255; }
case "$2" in
    describe-instances) cat "$d/state" ;;
    start-instances) printf 'pending\tNone\n' > "$d/state" ;;
esac
FAKE
    chmod +x "$T/aws"
    ge_parse ec2:admin:i-0abc:us-east-1
    check "the spec is read" [ "$GE_USER/$GE_ID/$GE_REGION" = admin/i-0abc/us-east-1 ]
    ge_parse ec2:admin:i-0abc:us-east-1:u@h1,u@h2
    check "the jump hosts are read" [ "$GE_REGION/$GE_JUMP" = us-east-1/u@h1,u@h2 ]
    ge_parse admin@1.2.3.4 2>/dev/null; check "another form is refused" [ $? = 2 ]
    ge_parse ec2:admin:i-0abc:us-east-1
    printf 'running\t1.2.3.4\n' > "$T/state"
    check "running gives the address" [ "$(ge_state)" = "running 1.2.3.4" ]
    ge_start >/dev/null
    check "a running one is not started" bash -c "! grep -q start-instances '$T/calls'"
    printf 'stopping\tNone\n' > "$T/state"; ge_start >/dev/null
    check "a stopping one is not started yet" bash -c "! grep -q start-instances '$T/calls'"
    printf 'stopped\tNone\n' > "$T/state"
    check "stopped is said" [ "$(ge_state)" = stopped ]
    check "a stopped one is started" [ "$(ge_start)" = starting ]
    check "...the call names it and its region" grep -q 'start-instances --instance-ids i-0abc --region us-east-1' "$T/calls"
    check "...and it is logged" grep -q 'started i-0abc' "$T/gates/aws.log"
    check "then it is pending" [ "$(ge_state)" = pending ]
    touch "$T/expired"; out=$(ge_state); check "an expired login fails" [ $? = 1 ]
    check "...and says what to do" [ "${out#*aws login}" != "$out" ]

    # The idle stop.
    local GE_IDLE=900
    idle_for() { echo $(( $(date +%s) - $1 )) > "$T/run/since"; }
    ge_idle_check; check "the first look only notes the time" [ -e "$T/run/since" -a ! -e "$T/off" ]
    idle_for 800; ge_idle_check; check "not idle long enough: stays up" [ ! -e "$T/off" ]
    sleep 60 & live=$!
    gl_try g1 g1 >/dev/null; echo $live > "$T/gates/g1.pid"
    idle_for 5000; ge_idle_check
    check "a running gate keeps it up" [ ! -e "$T/off" ]
    check "...and starts the idle time again" [ $(( $(date +%s) - $(cat "$T/run/since") )) -lt 60 ]
    sed -i.bak "s/^since=.*/since=$(( $(date +%s) - 9000 ))/" "$T/gates/.gatelock/info"
    idle_for 5000; ge_idle_check
    check "a live gate past the lock's 2 h keeps it up" [ ! -e "$T/off" ]
    kill $live 2>/dev/null; wait $live 2>/dev/null; gl_done g1; rm -f "${T:?}/gates/g1.pid"
    gl_try g2 g2 >/dev/null; idle_for 5000; ge_idle_check
    check "a gate still copying (no pid yet) keeps it up" [ ! -e "$T/off" ]
    gl_done g2; idle_for 5000; ge_idle_check
    check "idle: it powers off" [ -e "$T/off" ]
    check "...holding the lock" [ "$(gl_info id)" = idle-stop ]
    check "...and logs it" grep -q 'idle 83 min: stopping' "$T/gates/aws.log"
    check "a gate arriving then is told busy" [ "$(gl_try g3 g3 | tail -n 1 | cut -c1-6)" = "@@busy" ]
    rm -f "${T:?}/run/since"; ge_idle_check
    check "the next boot drops that lock" [ ! -d "$T/gates/.gatelock" ]
    rm -rf "${T:?}"
    if [ "$fails" -eq 0 ]; then echo "gate-ec2.sh self-test: ok"; return 0; fi
    echo "gate-ec2.sh self-test: $fails failed"; return 1
}

# gl_holder, gl_try, gl_done ...
. "$(dirname "${BASH_SOURCE[0]}")/gate-lock.sh"

case "${1:-}" in
    state|start|install) ge_parse "${2:-}" || exit 2; "ge_$1" ;;
    idle-check) ge_idle_check ;;
    --self-test) ge_selftest ;;
    *) sed -n '2,27p' "${BASH_SOURCE[0]}"; [ "${1:-}" = --help ] || exit 2 ;;
esac
