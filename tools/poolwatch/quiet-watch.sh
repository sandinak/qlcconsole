#!/bin/bash
# Runs on the Linux build host, from cron, every 5 minutes: notices when the Mac
# that manages the gate pool goes quiet. That Mac cannot say it is asleep.
#
# poolwatch.py on the Mac writes ~/poolwatch/beat (the time, in seconds) on each
# run (15 min). When the beat is older than QW_QUIET seconds (default 2400) this writes
# one line to ~/poolwatch/quiet.now; when the beat comes back, one line
#     QUIET nothing heard from <start> to <end>
# goes to ~/poolwatch/quiet.log, which poolwatch.py picks up and passes on.
# Set QW_NOTIFY to a command to be told at once: it gets the text as $1.
# Nothing is sent to anyone while it is unset.
#
#   cron: */5 * * * * $HOME/poolwatch/quiet-watch.sh
#   quiet-watch.sh --self-test
set -u
DIR="${QW_DIR:-$HOME/poolwatch}"; QUIET="${QW_QUIET:-2400}"

when() { date -d "@$1" '+%Y-%m-%d %H:%M' 2>/dev/null || date -r "$1" '+%Y-%m-%d %H:%M'; }

watch() { # <now>
    local now=$1 beat start
    beat=$(cat "$DIR/beat" 2>/dev/null)
    case "$beat" in ''|*[!0-9]*) return 0 ;; esac      # never heard from: not set up yet
    if [ $((now - beat)) -gt "$QUIET" ]; then
        [ -e "$DIR/quiet.now" ] && return 0            # said already
        echo "$beat" > "$DIR/quiet.now"
        [ -n "${QW_NOTIFY:-}" ] && "$QW_NOTIFY" "The Mac that runs the gate pool has been quiet since $(when "$beat")"
    elif [ -e "$DIR/quiet.now" ]; then
        start=$(cat "$DIR/quiet.now")
        echo "QUIET nothing heard from $(when "$start") to $(when "$beat")" >> "$DIR/quiet.log"
        rm -f "$DIR/quiet.now"
    fi
    return 0
}

if [ "${1:-}" = --self-test ]; then
    DIR=$(mktemp -d) || exit 2
    trap 'rm -rf "${DIR:?}"' EXIT
    bad=0; QUIET=900
    ok() { if eval "$2"; then echo "ok - $1"; else echo "NOT OK - $1"; bad=1; fi; }
    printf '#!/bin/sh\necho "$1" >> "%s/told"\n' "$DIR" > "$DIR/tell"; chmod +x "$DIR/tell"; QW_NOTIFY="$DIR/tell"
    watch 100000;                            ok "no beat yet: nothing said" '[ ! -e "$DIR/quiet.now" ]'
    echo 100000 > "$DIR/beat"; watch 100600; ok "10 minutes: fine" '[ ! -e "$DIR/quiet.now" ]'
    watch 101000; watch 101300;              ok "quiet: said once" '[ "$(grep -c "quiet since" "$DIR/told")" = 1 ]'
    ok "not in the log while it lasts" '[ ! -e "$DIR/quiet.log" ]'
    echo 130000 > "$DIR/beat"; watch 130060; ok "back: one line with both times" 'grep -qE "^QUIET nothing heard from .+ to .+" "$DIR/quiet.log"'
    watch 130120;                            ok "and only one" '[ "$(wc -l < "$DIR/quiet.log")" -eq 1 ]'
    [ "$bad" = 0 ] && echo "self-test passed" || echo "self-test FAILED"
    exit "$bad"
fi
watch "$(date +%s)"
