#!/bin/bash
# Run the fixed-input replay harness for one backend.
#   run_replay.sh BACKEND REPS N TAMPER_INDEX LABEL
# Env: REPLAY_ROOT (default $WORK/replay), INPUT (default $REPLAY_ROOT/inputs/window),
#      BIN (default $REPLAY_ROOT/build/prysm-blockchain-replay.test), GOMAXPROCS (default: all CPUs),
#      TRACE=0 disables the BLS tracer (default on, 1 s flush), NICE (default 10).
set -euo pipefail
BACKEND=${1:?backend}; REPS=${2:-1}; N=${3:-0}; TAMPER=${4:--1}; LABEL=${5:-$BACKEND}
REPLAY_ROOT=${REPLAY_ROOT:-$WORK/replay-harness/build-replay}
INPUT=${INPUT:-$REPLAY_ROOT/inputs/window}
BIN=${BIN:-$REPLAY_ROOT/build/prysm-blockchain-replay.test}
OUT=$REPLAY_ROOT/results/$LABEL
mkdir -p $OUT $REPLAY_ROOT/work
rm -f $OUT/records.jsonl $OUT/trace.jsonl $OUT/node.log
TRACEENV=()
if [ "${TRACE:-1}" = "1" ]; then TRACEENV=(PRYSM_BLS_TRACE_FILE=$OUT/trace.jsonl PRYSM_BLS_TRACE_BUFFER=65536 PRYSM_BLS_TRACE_FLUSH_INTERVAL=1s); fi
{
  echo "label=$LABEL backend=$BACKEND reps=$REPS n=$N tamper=$TAMPER gomaxprocs=${GOMAXPROCS:-unset} trace=${TRACE:-1} host=$(hostname) date=$(date -u +%FT%TZ)"
  echo "bin=$BIN sha256=$(sha256sum $BIN | cut -d' ' -f1)"
  echo "input=$INPUT manifest_sha256=$(sha256sum $INPUT/manifest.json | cut -d' ' -f1)"
  echo "governor=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || echo n/a) load=$(cut -d' ' -f1-3 /proc/loadavg)"
} | tee $OUT/run.env
env PRYSM_BLS_BACKEND=$BACKEND "${TRACEENV[@]}" ${GOMAXPROCS:+GOMAXPROCS=$GOMAXPROCS} \
  REPLAY_INPUT_DIR=$INPUT REPLAY_OUT=$OUT/records.jsonl REPLAY_REPS=$REPS REPLAY_N=$N REPLAY_TAMPER=$TAMPER \
  REPLAY_WORKDIR=$REPLAY_ROOT/work REPLAY_LOG=$OUT/node.log \
  nice -n ${NICE:-10} $BIN -test.run '^TestReplayHarness$' -test.v -test.count=1 -test.timeout 6h 2>&1 | tee $OUT/test.log
echo "exit=${PIPESTATUS[0]}" | tee -a $OUT/run.env
