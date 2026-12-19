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
GM_LEAK_PCT="${GATE_POOL_LEAK_PCT:-75}"

gm_measure() { # [big]
    local swap ram
    swap=$(sysctl -n vm.swapusage 2>/dev/null | sed -E 's/.*used = ([0-9]+).*/\1/')
    ram=$(( $(sysctl -n hw.memsize 2>/dev/null || echo 0) / 1048576 ))
    # lost = anonymous + compressed + swapped - what the processes own. Rough
    # (a healthy Mac shows 0 to 8 GB), so only a large share of RAM counts.
    { vm_stat; echo "@@top"; top -l 1 -n 5000 -stats mem,command; } 2>/dev/null \
        | awk -v swap="${swap:-0}" -v ram="$ram" -v big="${1:-}" '
        function mb(v,  u) { u = v; gsub(/[0-9.+-]/, "", u); v += 0
            return u == "G" ? v * 1024 : u == "K" ? v / 1024 : u == "B" ? v / 1048576 : v }
        /page size of/ { pg = $8 }
        /^Anonymous pages:/ || /^Pages stored in compressor:/ { gsub(/\./, "", $NF); have += $NF }
        /^@@top/ { t = 1 }
        t && $1 ~ /^[0-9.]+[BKMG][+-]?$/ && NF > 1 { m = mb($1); own += m; n++
            name = $2; for (i = 3; i <= NF; i++) name = name " " $i
            if (name ~ /^UniversalContr/) uc += m
            if (big != "" && m >= 1024) list = list sprintf("big=%d %s\n", m, name) }
        END { lost = n ? have * pg / 1048576 + swap - own : 0
              if (lost < 0) lost = 0
              printf "%d %d %d %d\n%s", swap, ram, lost, uc, list }' \
        || echo "${swap:-0} $ram 0 0"
}

gm_over() { # <lostMB> <ucMB> <ramMB>: true when both leaks together pass the limit
    [ "$GM_LEAK_PCT" -gt 0 ] && [ "${3:-0}" -gt 0 ] \
        && [ $(( ${1:-0} + ${2:-0} )) -gt $(( $3 * GM_LEAK_PCT / 100 )) ]
}

if [ -n "${BASH_SOURCE[0]:-}" ] && [ "${BASH_SOURCE[0]}" = "$0" ]; then gm_measure "${1:-}"; fi
