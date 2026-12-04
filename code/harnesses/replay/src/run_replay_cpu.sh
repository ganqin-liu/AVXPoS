#!/usr/bin/env bash
# Replay re-run with whole-process CPU and memory (audit P0, 2026-11-09). Same fixed binary, inputs and protocol as the
# 2026-11-08 v2 timing (i3_timing.sh 128 5: arms blst-a opt-a opt-b blst-b, GOMAXPROCS=4, 5 reps x (32 warm-up + 128
# measured + tampered) per arm). Adds a 0.5 s /proc sampler on the replay test process: utime+stime, VmRSS, VmHWM.
# Analysis (replay_cpu_analyze.py): per repetition, process CPU over the measured window (first measured block start ->
# last measured block end), CPU per measured block, wall completion of the 128 blocks, block-import p50/p95/p99,
# peak RSS; run-level (per repetition) medians and 95% bootstrap CIs, blst/opt ratios.
set -uo pipefail
SRC=$WORK/replay-harness/src; export REPLAY_ROOT=$WORK/replay-harness/build-replay
OUT=$WORK/replay-harness/results/i3-cpu-$(date -u +%Y%m%dT%H%M%SZ); mkdir -p $OUT
BIN=$REPLAY_ROOT/build/prysm-blockchain-replay.test
{ echo "date=$(date -u +%FT%TZ) load=$(cut -d' ' -f1-3 /proc/loadavg) no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo) governor=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor)"; sha256sum $BIN; cat $REPLAY_ROOT/inputs/sha256.txt; } > $OUT/environment.txt
sampler(){ local out=$1 pid=""; for _ in $(seq 1 600); do pid=$(pgrep -n -f "prysm-blockchain-replay.test -test.run") && break; sleep 0.2; done
  [[ -n "$pid" ]] || { echo "no test process" > $out; return; }; local hz; hz=$(getconf CLK_TCK); echo "t_unix,cpu_s,rss_kb,hwm_kb,pid=$pid" > $out
  while kill -0 $pid 2>/dev/null; do st=$(awk -v hz=$hz '{printf "%.2f", ($14+$15)/hz}' /proc/$pid/stat 2>/dev/null); m=$(awk '/VmRSS|VmHWM/ {print $2}' /proc/$pid/status 2>/dev/null | tr '\n' ',');
    [[ -n "$st" ]] && echo "$(date +%s.%N),$st,${m%,}" >> $out; sleep 0.5; done; }
for label in blst-a opt-a opt-b blst-b; do
  backend=${label%-*}; sampler $OUT/cpu-$label.csv & SP=$!
  GOMAXPROCS=4 NICE=0 bash $SRC/run_replay.sh $backend 5 128 64 i3cpu-$label; wait $SP
  cp -r $REPLAY_ROOT/results/i3cpu-$label $OUT/i3-$label; echo "$(date +%T) $label done"
done
python3 -I $SRC/analyze_replay.py --out $OUT/analysis \
  --run blst-a=$OUT/i3-blst-a/records.jsonl:$OUT/i3-blst-a/trace.jsonl --run opt-a=$OUT/i3-opt-a/records.jsonl:$OUT/i3-opt-a/trace.jsonl \
  --run opt-b=$OUT/i3-opt-b/records.jsonl:$OUT/i3-opt-b/trace.jsonl --run blst-b=$OUT/i3-blst-b/records.jsonl:$OUT/i3-blst-b/trace.jsonl > $OUT/analyze.log 2>&1
python3 -I $WORK/replay-harness/src/replay_cpu_analyze.py $OUT | tee $OUT/cpu-summary.md
echo "REPLAY CPU DONE: $OUT"
