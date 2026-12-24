#!/bin/bash
# collect.sh OUTDIR name=ssh-dest|name=local ... : copy what the analysis scripts read, compact, read-only.
#   mw/NAME.gz   ~/memwatch per-minute memory logs   gl/NAME.gz, gl/NAME2.gz   phase lines of past gate logs
#   g/NAME.txt   each gate's start, end and summary  times-NAME.txt            last run's time per test
S="$1"; shift; mkdir -p "$S"/{mw,gl,g}
MW='cd ~/memwatch && for f in 20*.log; do awk "/^## /{t=\$2\" \"\$3;sw=\$5} / mem: /{m=\$0} /WindowServer/{ws=\$3} /UniversalContr/{uc=\$3} /  gates: /{print t\"|\"sw\"|\"m\"|\"ws\"|\"uc\"|\"\$2\"|\"\$5; ws=\"\";uc=\"\"}" $f; done | gzip -1'
GL='cd ~/gates && for f in $(find . -maxdepth 1 -name "*-20*.log" -mtime -16); do echo "@@ $f"; grep -E "^\[[0-9]+s\]" $f | head -60; done | gzip -1'
GS='cd ~/gates && find . -maxdepth 1 -name "*-20*.log" -mtime -16 | while read f; do b=${f#./}; b=${b%.log}; s=$b.summary.txt; [ -f $s ] && e=$(stat -f %m $s) || e=$(stat -f %m $f); printf "%s|%s|%s|%s\n" $b $e $(stat -f %z $f) "$( [ -f $s ] && tr "\n" ";" <$s | cut -c1-500)"; done'
on() { if [ "$1" = local ]; then bash -c "$2"; else ssh -o BatchMode=yes -o ConnectTimeout=6 "$1" "nice bash -s" <<<"$2"; fi; }
for a in "$@"; do n=${a%%=*}; d=${a#*=}
    on "$d" "$MW" > "$S/mw/$n.gz" & on "$d" "$GS" > "$S/g/$n.txt" &
    { on "$d" "$GL" > "$S/gl/$n.gz"; cp "$S/gl/$n.gz" "$S/gl/${n}2.gz"; } &
    on "$d" 'cat ~/.cache/qlcconsole/unittest-times' > "$S/times-$n.txt" &
done; wait
cp "$(cd "$(dirname "$0")/../.." && pwd)/platforms/linux/unittest-serial.txt" "$S/" 2>/dev/null
