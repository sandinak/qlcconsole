#!/bin/bash
# buckets.sh: read-only snapshot of where memory sits (no sudo)
echo "@@time $(date '+%F %T')"; echo "@@vm_stat"; vm_stat; sysctl vm.swapusage 2>/dev/null; sysctl -a 2>/dev/null | grep -iE "^vm\.|^kern\.(num_vnodes|maxvnodes|num_files|num_tasks|num_threads)|iokit|agx"
echo "@@zprint"; zprint 2>&1
echo "@@ioclass"; ioclasscount 2>&1
echo "@@procs"; ps -axo pid,ppid,etime,rss,comm
echo "@@top"; top -l 1 -n 5000 -stats pid,mem,cmprs,purg,command
echo "@@lsof"; lsof -n -P 2>/dev/null | awk '{c[$1]++;t[$5]++} END{for(i in t)print "type",i,t[i]; for(i in c)if(c[i]>300)print "cmd",i,c[i]}'
echo "@@agx"; ioreg -r -d1 -w0 -c IOAccelerator 2>/dev/null | grep -oE '"PerformanceStatistics" = \{[^}]*\}'
echo "@@mounts"; mount | grep -vE "/System/|devfs|autofs"
echo "@@end"
