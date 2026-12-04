#!/usr/bin/env bash
# Experiment 1b: Miller path / scheduler and scalar-mul window sweep for opt. Turbo OFF, CPU 1 pinned (performance
# governor), same discipline as the paper's cycle benchmarks.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh
E=$WORK/exp1-api; RAW=$E/raw; mkdir -p $RAW
echo "SCHED START $(date)"
turbo off
wait_idle
conditions before > $RAW/sched.conditions
echo "cpu1 governor=$(cat /sys/devices/system/cpu/cpu1/cpufreq/scaling_governor)" >> $RAW/sched.conditions
taskset -c 1 $E/sched/sched_bench --iter 2000 --rounds 5 > $RAW/sched.csv 2>&1; echo "rc=$?"
conditions after >> $RAW/sched.conditions
turbo on
echo "SCHED DONE $(date)"
