#!/bin/bash
# pertest2.sh BUILD_DIR OUT item... ; item = IDLE:secs | SPAWN:count | testdir[:repeats]. Unowned memory (MB) and kernel VM objects around each.
B="$1"; OUT="$2"; shift 2; cd "$B" || exit 1
own() { { vm_stat; echo "@@top"; top -l 1 -n 5000 -stats mem,command; } | awk '
  function mb(v,u){u=v;gsub(/[0-9.+-]/,"",u);v+=0;return u=="G"?v*1024:u=="K"?v/1024:u=="B"?v/1048576:v}
  /page size of/{pg=$8/1048576} /^Anonymous pages:/{gsub(/\./,"",$NF);a=$NF} /^Pages stored in compressor:/{gsub(/\./,"",$NF);c=$NF} /^@@top/{t=1}
  t&&$1~/^[0-9.]+[BKMG][+-]?$/{o+=mb($1)} END{printf "%d %d %d %d\n",(a+c)*pg-o,a*pg,c*pg,o}'; }
med() { for i in 1 2 3 4 5; do own; done | sort -n | sed -n 3p; }
obj() { zprint 2>/dev/null | awk '$1=="vm.objects"{o=$7} $1=="VM.map.entries"{e=$7} $1=="ipc.ports"{p=$7} END{print o"/"e"/"p}'; }
export QT_QPA_PLATFORM=offscreen QLC_NO_RECOVERY_PROMPT=1
for it in "$@"; do t=${it%%:*}; n=1; [ "$t" != "$it" ] && n=${it##*:}
  read a r1 c1 p1 <<<"$(med)"; o1=$(obj); s=$(date +%s); rc=0
  case "$t" in
    IDLE) sleep $n;; SPAWN) for ((k=0;k<n;k++)); do /usr/bin/true; done;;
    *) for ((k=0;k<n;k++)); do T=$(mktemp -d /tmp/pertest.XXXXXX); mkdir $T/home; ( cd "$t" && TMPDIR=$T/ HOME=$T/home ./test.sh ) >"$OUT.$(echo $t|tr / _).log" 2>&1 </dev/null || rc=$?; rm -rf "$T"; done;;
  esac
  e=$(date +%s); sleep 3; read b r2 c2 p2 <<<"$(med)"
  printf '%s %-30s rc=%s %4ss unowned %6d -> %6d %+6d | anon %+d compressed %+d procs %+d | obj/entries/ports %s -> %s\n' "$(date +%T)" "$it" $rc $((e-s)) $a $b $((b-a)) $((r2-r1)) $((c2-c1)) $((p2-p1)) $o1 "$(obj)" | tee -a "$OUT"
done
