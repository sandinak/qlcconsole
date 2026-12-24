#!/bin/bash
# How much memory a Mac has lost, and when that is too much for a gate. Sent to
# each host by gate-pool.sh's probe and by tools/poolwatch/poolwatch.py, so the
# pool and the watchdog draw one line.
#
# Two leaks were measured on 2026-12-19 (docs/dev/POOL_FAILURES.md), neither in
# our code and neither given back when a gate ends:
#   - memory no process owns. ender gained 34 GB in 57 hours with gates and
#     0.2 GB in 108 without. Only a restart clears it.
#   - macOS's Universal Control: 23 GB on dink, 26 on brm, 11 on brm2.
# ender began to swap with about 20 GB lost (55% of its RAM) and reached the
# swap limit at 32 to 36 GB (90 to 100%). GATE_POOL_LEAK_PCT (percent of RAM;
# 0 = off) is in between: 27 GB there, about ten gate hours before the swap limit.
# A restarted Mac measures low again, so it is back in the pool by itself.
#
#   platforms/macos/gate-mem.sh         this Mac: "swapMB ramMB lostMB ucMB"
#   platforms/macos/gate-mem.sh big     and each process over 1 GB
#   platforms/macos/gate-mem.sh --self-test   on figures measured on two Macs
GM_LEAK_PCT="${GATE_POOL_LEAK_PCT:-75}"

# lost = anonymous + compressed + swapped - what the processes own - reusable.
# Reusable: pages a program has freed. They still count as anonymous, but no
# process is charged for them and macOS takes them back when it needs them. On
# 2026-12-24 they were all of the 8.9 GB brm2 seemed to have lost, 41 minutes
# after a restart. Rough, so only a large share of RAM counts.
gm_count() { # <swapMB> <ramMB> <reusable pages> [big]; vm_stat, "@@top" and top on stdin
    awk -v swap="${1:-0}" -v ram="${2:-0}" -v reusable="${3:-0}" -v big="${4:-}" '
        function mb(v,  u) { u = v; gsub(/[0-9.+-]/, "", u); v += 0
            return u == "G" ? v * 1024 : u == "K" ? v / 1024 : u == "B" ? v / 1048576 : v }
        /page size of/ { pg = $8 }
        /^Anonymous pages:/ || /^Pages stored in compressor:/ { gsub(/\./, "", $NF); have += $NF }
        /^@@top/ { t = 1 }
        t && $1 ~ /^[0-9.]+[BKMG][+-]?$/ && NF > 1 { m = mb($1); own += m; n++
            name = $2; for (i = 3; i <= NF; i++) name = name " " $i
            if (name ~ /^UniversalContr/) uc += m
            if (big != "" && m >= 1024) list = list sprintf("big=%d %s\n", m, name) }
        END { lost = n ? (have - reusable) * pg / 1048576 + swap - own : 0
              if (lost < 0) lost = 0
              printf "%d %d %d %d\n%s", swap, ram, lost, uc, list }'
}

gm_measure() { # [big]
    local swap ram reusable
    swap=$(sysctl -n vm.swapusage 2>/dev/null | sed -E 's/.*used = ([0-9]+).*/\1/')
    ram=$(( $(sysctl -n hw.memsize 2>/dev/null || echo 0) / 1048576 ))
    reusable=$(sysctl -n vm.page_reusable_count 2>/dev/null || echo 0) # not on every macOS
    { vm_stat; echo "@@top"; top -l 1 -n 5000 -stats mem,command; } 2>/dev/null \
        | gm_count "${swap:-0}" "$ram" "${reusable:-0}" "${1:-}" \
        || echo "${swap:-0} $ram 0 0"
}

gm_over() { # <lostMB> <ucMB> <ramMB>: true when both leaks together pass the limit
    [ "$GM_LEAK_PCT" -gt 0 ] && [ "${3:-0}" -gt 0 ] \
        && [ $(( ${1:-0} + ${2:-0} )) -gt $(( $3 * GM_LEAK_PCT / 100 )) ]
}

# --self-test: what brm2 and val showed on 2026-12-24, without a Mac to measure.
gm_selftest() {
    local fails=0
    figures() { # <page size> <anonymous> <stored in compressor> <top's lines>
        printf 'Mach Virtual Memory Statistics: (page size of %s bytes)\n' "$1"
        printf 'Anonymous pages: %s.\nPages stored in compressor: %s.\n' "$2" "$3"
        printf '@@top\nPhysMem: 47G used (3G wired), 266M unused.\nMEM COMMAND\n%s\n' "$4"
    }
    is() { # <what> <expected> <got>
        [ "$2" = "$3" ] && return
        echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1))
    }
    # brm2, just restarted: 8.7 GB by the old sum, all of it reusable pages.
    is "brm2 lost nothing" "0 49152 0 0" \
        "$(figures 16384 1307307 1138 '11539M all programs' | gm_count 0 49152 595108)"
    # The same Mac where the reusable count can't be read: the old sum.
    is "no reusable count" "0 49152 8905 0" \
        "$(figures 16384 1307307 1138 '11539M all programs' | gm_count 0 49152 '')"
    # val, up five days: a real loss, 5.6 GB of the old sum was reusable.
    is "val lost 67 GB" "0 131072 68853 0" \
        "$(figures 4096 5740532 19629863 '24538M all programs' | gm_count 0 131072 1462063)"
    # Swap adds, Universal Control is summed, and big lists what is over 1 GB.
    is "swap, Universal Control, big" "$(printf '100 36864 1124 3072\nbig=3072 UniversalControl')" \
        "$(figures 16384 327680 0 "$(printf '3G+ UniversalControl\n1023M- Some App\n1024K tiny')" \
            | gm_count 100 36864 0 big)"
    is "no top, no figure" "0 36864 0 0" "$(figures 16384 327680 0 '' | gm_count 0 36864 0)"
    # The pool's line, at 75% of RAM.
    GM_LEAK_PCT=75
    gm_over 68853 0 131072 && is "val at 53% is under the limit" in out
    gm_over 27649 0 36864 || is "36 GB Mac over 27 GB lost" out in
    gm_over 27648 0 36864 && is "36 GB Mac at 27 GB lost" in out
    if [ "$fails" -eq 0 ]; then echo "gate-mem.sh self-test: ok"; return 0; fi
    echo "gate-mem.sh self-test: $fails failed"; return 1
}

if [ -n "${BASH_SOURCE[0]:-}" ] && [ "${BASH_SOURCE[0]}" = "$0" ]; then
    case "${1:-}" in
        --self-test) gm_selftest; exit $? ;;
        *) gm_measure "${1:-}" ;;
    esac
fi
