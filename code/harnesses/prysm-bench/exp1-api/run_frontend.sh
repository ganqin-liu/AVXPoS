#!/usr/bin/env bash
# Experiment 1c: front-end stage widths for opt. Turbo OFF, CPU 1 pinned (performance
# governor), same discipline as the paper's cycle benchmarks.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh
E=$WORK/exp1-api; RAW=$E/raw; mkdir -p $RAW
echo "FRONTEND START $(date)"
turbo off
wait_idle
conditions before > $RAW/frontend.conditions
echo "cpu1 governor=$(cat /sys/devices/system/cpu/cpu1/cpufreq/scaling_governor)" >> $RAW/frontend.conditions
taskset -c 1 $E/sched/frontend_bench --iter 2000 --rounds 5 > $RAW/frontend.csv 2>&1; echo "rc=$?"
conditions after >> $RAW/frontend.conditions
turbo on
echo "FRONTEND DONE $(date)"
