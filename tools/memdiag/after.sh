#!/bin/bash
# after.sh GATE_ID: snapshots at each phase change of that gate, at its end and 15 min later (no sudo)
G=~/gates/$1; M=~/gates/memdiag; bash $M/buckets.sh > $M/$1-start.txt 2>&1; seen=" "
while [ ! -e $G.summary.txt ] && [ -e $G.log ]; do
  for p in building: testing: "tests alone"; do case "$seen" in *" ${p// /_} "*) continue;; esac
    grep -E '^\[[0-9]+s\]' $G.log | grep -q "$p" && { seen="$seen${p// /_} "; bash $M/buckets.sh > "$M/$1-$(echo $p | tr -d ': ').txt" 2>&1; }; done; sleep 10; done
bash $M/buckets.sh > $M/$1-end.txt 2>&1; sleep 900; bash $M/buckets.sh > $M/$1-end15.txt 2>&1; echo done > $M/$1-snapshots.done
