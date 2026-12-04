#!/usr/bin/env bash
# Scalar-multiplication window sweep (paper Fig. scalar-window-selection) on the zero-digit-fixed library: exp1-rev's
# sched_bench (linked against opt-lib/fi c7c0737, archive 83e1e0fe), same protocol as exp1-api/run_sched.sh
# (turbo OFF, CPU 1, --iter 2000 --rounds 5, Miller part included). Starts after the T1 re-run.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh
R=$WORK; E=$R/exp1-rev; W=$E/window-zd; mkdir -p $W/raw $W/parsed
say(){ echo "[$(date '+%F %T')] $*"; }
say "waiting for T1"; while pgrep -f "[t]1_zd.sh" >/dev/null || pgrep -f "[p]rysm-beacon-chain-opt" >/dev/null; do sleep 120; done
sha256sum $E/sched/sched_bench $R/opt-lib/fi/build/go/libavxpos4_vms8.a > $W/sha256.txt
$E/sched/sched_bench --check > $W/check.log 2>&1; say "check rc=$? $(tail -1 $W/check.log)"
turbo off; wait_idle; conditions window-before > $W/conditions.txt
taskset -c 1 $E/sched/sched_bench --iter 2000 --rounds 5 > $W/raw/sched.csv 2>&1; say "sweep rc=$?"
conditions window-after >> $W/conditions.txt; turbo on
( cd $W && python3 -I $R/exp1-api/parse_sched.py $W > $W/parse.log 2>&1 ); say "parse rc=$?"
say "WINDOW ZD DONE"
