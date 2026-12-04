#!/usr/bin/env bash
# Re-measure the front-end stage widths (exp 1c protocol: turbo OFF, CPU 1, 2000 iter x 5 rounds) for the
# current library (old, 9a12bfa) and the zero-digit fix (new), ABAB, then re-run the tail selection (parse_frontend.py).
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh
E=$WORK/exp1-api; C=$WORK/ct-audit
ART=$ARTIFACT; FI=$LIBRARY-zd
W=$C/zdfix/frontend; mkdir -p $W
for v in old new; do A=$C/build/prod/libavxpos4_vms8.a; [[ $v == new ]] && A=$C/zdfix/prod/libavxpos4_vms8.a
  /opt/gcc-13.3/bin/gcc -O2 -std=gnu11 -march=native -I$FI/include -I$FI/src -I$ART/bindings -I$E/sched/src \
    $E/sched/src/frontend_bench.c $A $ART/libblst.a -lm -o $W/frontend_bench_$v > $W/build_$v.log 2>&1 || { echo "BUILD_FAILED $v"; cat $W/build_$v.log | head -20; exit 1; }
  $W/frontend_bench_$v --check > $W/check_$v.log 2>&1; echo "check $v rc=$?"
done
turbo off; wait_idle; conditions before > $W/conditions.txt
for r in 1 2; do for v in old new; do
  mkdir -p $W/$v-r$r/raw
  taskset -c 1 $W/frontend_bench_$v --iter 2000 --rounds 5 > $W/$v-r$r/raw/frontend.csv 2>&1; echo "run $v r$r rc=$?"
done; done
conditions after >> $W/conditions.txt; turbo on
for d in $W/old-r1 $W/new-r1 $W/old-r2 $W/new-r2; do mkdir -p $d/parsed; (cd $d && python3 -I $E/parse_frontend.py $d > $d/parse.log 2>&1); echo "parsed $d rc=$?"; done
echo FRONTEND_DONE
