#!/bin/bash
# memsample.sh OUT.csv [seconds between] : one CSV line per sample, all MB. Read-only; stops when OUT.csv.stop exists.
out="$1"; every="${2:-30}"
echo "time,epoch,load1,free,active,inactive,spec,wired,anon,filebacked,stored,compr_occ,swap,own,lost,uc,ws,code42,druva,mds,procs,gate_procs,compilers,linkers,qtests,top1,top2,top3" > "$out"
while [ ! -e "$out.stop" ]; do
  t0=$(date +%s)
  sw=$(sysctl -n vm.swapusage | sed -E 's/.*used = ([0-9]+).*/\1/'); ld=$(sysctl -n vm.loadavg | awk '{print $2}')
  { vm_stat; echo "@@top"; top -l 1 -n 5000 -stats mem,command; echo "@@ps"; ps -axo command; } 2>/dev/null | awk -v sw="$sw" -v ld="$ld" -v t="$(date '+%m-%d %H:%M:%S')" -v e="$t0" '
    function mb(v,u){u=v;gsub(/[0-9.+-]/,"",u);v+=0;return u=="G"?v*1024:u=="K"?v/1024:u=="B"?v/1048576:v}
    /page size of/{pg=$8/1048576}
    /^@@top/{s=1;next} /^@@ps/{s=2;next}
    !s&&/^Pages|^Anonymous|^File-backed/{k=$0;sub(/:.*/,"",k);v=$NF;sub(/\./,"",v);V[k]=v*pg}
    s==1&&$1~/^[0-9.]+[BKMG][+-]?$/{m=mb($1);own+=m;n++;name=$2;for(i=3;i<=NF;i++)name=name"_"$i;gsub(/,/,"",name)
      if(name~/^UniversalContr/)uc+=m;if(name~/^WindowServer/)ws+=m;if(name~/code42/)c42+=m;if(name~/^inSync/)dr+=m;if(name~/^(mds|corespotlight)/)md+=m
      if(m>a1){a3=a2;b3=b2;a2=a1;b2=b1;a1=m;b1=name}else if(m>a2){a3=a2;b3=b2;a2=m;b2=name}else if(m>a3){a3=m;b3=name}}
    s==2{if($0~/\/gates[-\/]/)g++;if($1~/(clang|cc1plus|clang\+\+|c\+\+)$/)cc++;if($1~/\/(ld|ld-prime|lld)$/)l++;if($1~/_test$|\/tst_/)q++}
    END{lost=V["Anonymous pages"]+V["Pages stored in compressor"]+sw-own
      printf "%s,%s,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s:%d,%s:%d,%s:%d\n",t,e,ld,V["Pages free"],V["Pages active"],V["Pages inactive"],V["Pages speculative"],V["Pages wired down"],V["Anonymous pages"],V["File-backed pages"],V["Pages stored in compressor"],V["Pages occupied by compressor"],sw,own,lost,uc,ws,c42,dr,md,n,g,cc,l,q,b1,a1,b2,a2,b3,a3}' >> "$out"
  d=$(( every - ($(date +%s) - t0) )); [ $d -gt 0 ] && sleep $d
done
