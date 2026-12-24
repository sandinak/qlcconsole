#!/bin/bash
# serial1.sh: put the built tree back at its original path (its libraries are found by that path) and measure tests one by one
O=~/gates/f0a25f301c06-20261224-092620-35793; M=~/gates/memdiag
while [ -e $O.running ] || [ -d $O ]; do sleep 3; done; mv $M/tree $O
B=$O/build-qt6-werror; ( cd $O && QLC_TEST_PHASE=stage ./unittest.sh ui "$B" ) > $M/stage.log 2>&1
bash $M/pertest2.sh $B $M/serial1.txt IDLE:60 ui/test/showscale:2 ui/test/surfacemap:2 IDLE:60 webaccess/test:2 engine/test/effectinstance:2 ui/test/timelineviewer:2 IDLE:60 engine/test/spreadeffects:3 ui/test/renderperf:2 ui/test/firespreadperf:2 engine/test/hazardarming:2 IDLE:60 ui/test/monkey:2 ui/test/showtreesearch:2 ui/test/padbenchshow:2 ui/test/mainbar:3 ui/test/monitor:2 ui/test/lightmapview:3 engine/test/padtraces:2 IDLE:60
echo DONE >> $M/serial1.txt
