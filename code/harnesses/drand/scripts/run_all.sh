#!/usr/bin/env bash
# Correctness gate then ABBA timing (blst, opt, opt, blst) on the i3 (turbo on, powersave, as the paper's Intel config).
set -u
D=$WORK/drand; DATA=$D/data/beacons.bin; L=$D/logs; R=$D/results; mkdir -p $R
LOCK=$WORK/I3_BENCH_BUSY
pgrep -af "prysm-beacon|run_t1|go test|cargo|intel_gobench" | grep -v pgrep && { echo "i3 busy, abort"; exit 1; }
echo "drand bench $(date)" > $LOCK; trap 'rm -f $LOCK' EXIT
{ date; uname -r; cat /sys/devices/system/cpu/intel_pstate/no_turbo; cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor; uptime; lscpu | grep "Model name"; } > $L/env.txt
for b in blst opt; do $D/bin/drand_bench_$b $DATA check > $L/check-$b.log 2>&1; echo "check $b rc=$?"; tail -1 $L/check-$b.log; done
grep -q " 0 disagreements" $L/check-blst.log && grep -q " 0 disagreements" $L/check-opt.log || { echo "correctness gate failed"; exit 1; }
SIZES=1,2,4,8,16,32,64,128,256,512,1024,2880,4096
i=0
for b in blst opt opt blst; do
  i=$((i+1)); echo "round $i $b $(date +%T) load $(cut -d' ' -f1 /proc/loadavg)"
  $D/bin/drand_bench_$b $DATA bench single,batch,samekey 1,4 $SIZES 2.0 5 > $R/bench-$i-$b.csv 2> $L/bench-$i-$b.err
done
echo done $(date)
