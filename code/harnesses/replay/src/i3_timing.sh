#!/bin/bash
# i3 timing run: both backends, 5 repetitions each, GOMAXPROCS=4, 128 blocks,
# tampered copy of block index 64 submitted before the genuine block in every
# repetition, BLS tracer on (1 s flush). Order blst, opt, then opt, blst to
# expose drift. Keep the i3 otherwise idle.
#   bash i3_timing.sh [N=128] [REPS=5]
# Duration (v5 harness, Zen 5 reference: 0.06-0.08 s per block, 5-18 s warm-up
# per repetition, 335 MB origin state load per repetition): expect roughly
# 30-45 min for 4 runs x 5 reps on the i3 (v1-v4 estimates of ~1 h or more were
# dominated by the fcu_get_args clock artefact fixed in v4).
set -euo pipefail
SRC=$WORK/replay-harness/src
export REPLAY_ROOT=${REPLAY_ROOT:-$WORK/replay-harness/build-replay}
N=${1:-128}; REPS=${2:-5}; TAMPER=${TAMPER:-64}
OUT=$WORK/replay-harness/results/i3-$(date -u +%Y%m%dT%H%M%SZ)
mkdir -p $OUT
{ echo "host=$(hostname) cpu=$(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2) governor=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null) kernel=$(uname -r) go=$(/usr/local/go/bin/go version) gcc=$(/opt/gcc-13.3/bin/gcc --version | head -1) load=$(cut -d' ' -f1-3 /proc/loadavg) date=$(date -u +%FT%TZ)"; cat $REPLAY_ROOT/inputs/sha256.txt; } | tee $OUT/environment.txt
for label in blst-a opt-a opt-b blst-b; do
  backend=${label%-*}
  GOMAXPROCS=4 NICE=0 bash $SRC/run_replay.sh $backend $REPS $N $TAMPER i3-$label
  cp -r $REPLAY_ROOT/results/i3-$label $OUT/
done
python3 -I $SRC/analyze_replay.py --out $OUT/analysis \
  --run blst-a=$OUT/i3-blst-a/records.jsonl:$OUT/i3-blst-a/trace.jsonl \
  --run opt-a=$OUT/i3-opt-a/records.jsonl:$OUT/i3-opt-a/trace.jsonl \
  --run opt-b=$OUT/i3-opt-b/records.jsonl:$OUT/i3-opt-b/trace.jsonl \
  --run blst-b=$OUT/i3-blst-b/records.jsonl:$OUT/i3-blst-b/trace.jsonl
echo "results: $OUT/analysis/summary.md"
