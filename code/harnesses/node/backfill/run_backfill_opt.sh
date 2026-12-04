#!/usr/bin/env bash
# T2 (Zen 5), revised 2026-11-09: b128 only; ONE shared base snapshot for both backends (identical backfill origin,
# so both backfill the same blocks); SAME beacon binary for both (fixed opt build, PRYSM_BLS_BACKEND switches the
# backend); stop after T2_TARGET_BATCHES valid backfill batches (default 100) or T2_CAP_SECONDS (safety, default 3 h).
# Purpose: per-batch verifier dispersion on identical inputs; wall time is download-bound and is reported
# as such, not as a backend comparison.
# Original header (2026-11-07): T2 (Zen 5): blst-only checkpoint-backfill, WHOLE-backfill wall time. Mirrors the artifact's
# scripts/run_backfill_trace_matrix.sh (frozen checkpoint snapshot cloned per configuration,
# 2 workers, batch sizes 32/64/128, START_GETH=0 against the running catch-up Geth, tracer on,
# blst) but instead of a fixed 900 s window each configuration runs until Prysm logs
# "Backfill is complete" or T2_CAP_SECONDS elapse. Timeline per configuration is written to
# $RUN_ROOT/timeline.tsv: process_start, head_ready, first_batch, last_batch, complete/cap, end.
# PRECONDITIONS: Geth catch-up node running; the sync driver (supervise_prysm_sync_driver.sh)
# STOPPED (it uses the same ports 3500/8080/13000/12000 and the engine endpoint).
# Usage: nohup bash run_backfill_whole_blst.sh > $TRACE_ROOT/run-20261107/t2/driver.log 2>&1 &
# Revision 2026-11-14: opt only, revision library 9a12bfa built on this host; same frozen base snapshot as the earlier
# (run-20261109-backfill-base, read only) so the backfilled blocks equal the earlier blst arm. The base is ~5 days
# old, so the node first forward-syncs (T2_HEAD_WAIT_SECONDS raised for that); datadirs are kept.
set -uo pipefail
TRACE_ROOT=$TRACE_ROOT
SCRIPT_DIR=$TRACE_ROOT/src/AVXPoS-artifact/scripts; RUNNER=$WORK_ZEN5/node-T2/run_prysm_mainnet_trace_t2.sh; BACKEND=${BACKEND:-opt}
export TRACE_ROOT
export CHECKPOINT_SYNC_URL=${CHECKPOINT_SYNC_URL:-https://mainnet.checkpoint.sigp.io}
case $BACKEND in blst|opt) ;; *) echo BACKEND must be blst or opt; exit 2 ;; esac
export BEACON_BIN=${T2_BEACON_BIN:-$WORK_ZEN5/node-T2/out/beacon/prysm-beacon-chain-opt}   # same ELF for both backends
export EXECUTION_ENDPOINT=http://zen5-host:8551
LABEL=${MATRIX_LABEL:-revision-backfill-b128-${BACKEND}}
RUN_ROOT=$WORK_ZEN5/node-T2/runs/$LABEL
BATCH_SIZES=${BACKFILL_BATCH_SIZES:-128}
WORKERS=${BACKFILL_WORKERS:-2}
MAX_SYNC_DISTANCE=${MAX_SYNC_DISTANCE:-64}
T2_CAP_SECONDS=${T2_CAP_SECONDS:-10800}     # safety cap per configuration
T2_TARGET_BATCHES=${T2_TARGET_BATCHES:-100}  # stop after this many valid backfill_batch events (0 = time cap only)
BASE_ROOT=${T2_BASE_ROOT:-$TRACE_ROOT/runs/run-20261109-backfill-base}
KEEP_DATADIRS=${KEEP_DATADIRS:-1}
BEACON_API=http://127.0.0.1:3500
METRICS_URL=http://127.0.0.1:8080/metrics
mkdir -p $RUN_ROOT/{logs,traces,analysis,datadirs}
TL=$RUN_ROOT/timeline.tsv; MANIFEST=$RUN_ROOT/manifest.tsv
[[ -s $TL ]] || printf 'configuration\tbatch_size\tworkers\tprocess_start_unix\thead_ready_unix\tfirst_batch_unix\tlast_batch_unix\tcomplete_unix\tend_unix\tbatches\tblocks\tstatus\n' >$TL
[[ -s $MANIFEST ]] || printf 'configuration\tbackend\tbatch_size\tworkers\tstart_unix\tend_unix\ttrace_file\tlog_file\tmetrics_file\tsummary_file\tstatus\n' >$MANIFEST
say(){ echo "[$(date -u +%FT%TZ)] $*"; }
PID=""
stop_prysm(){ if [[ -n $PID ]] && kill -0 $PID 2>/dev/null; then kill -TERM $PID; for _ in $(seq 1 60); do kill -0 $PID 2>/dev/null || break; sleep 1; done; kill -KILL $PID 2>/dev/null; wait $PID 2>/dev/null; fi; PID=""; }
trap 'say interrupted; stop_prysm; exit 1' INT TERM
if pgrep -f "beacon-chain-trace|prysm-beacon-chain" >/dev/null; then say "ERROR another beacon node is running (stop the sync driver first)"; exit 1; fi
if ! $TRACE_ROOT/bin/geth attach --exec 'eth.blockNumber' $TRACE_ROOT/run-20261107/data/geth/geth.ipc >/dev/null 2>&1; then say "ERROR catch-up Geth not reachable"; exit 1; fi
wait_head(){ local dl=$((SECONDS+${T2_HEAD_WAIT_SECONDS:-1800})) r d; while ((SECONDS<dl)); do kill -0 $PID 2>/dev/null || return 1
  r=$(curl -fs --max-time 5 $BEACON_API/eth/v1/node/syncing || true)
  [[ $r == *'"is_syncing":false'* ]] && return 0
  if [[ $r =~ \"sync_distance\":\"([0-9]+)\" ]]; then d=${BASH_REMATCH[1]}; ((d<=MAX_SYNC_DISTANCE)) && { say "head tolerance reached sync_distance=$d"; return 0; }; fi
  sleep 5; done; return 1; }
BASE=$BASE_ROOT/base-prysm; mkdir -p $BASE_ROOT/traces $BASE_ROOT/logs
if [[ ! -d $BASE ]]; then
  say "creating fresh checkpoint-synced SHARED base snapshot (same ELF, blst backend, tracer on, no backfill)"
  PRYSM_DATADIR=$BASE_ROOT/base-prysm-live TRACE_BACKEND=blst TRACE_FILE=$BASE_ROOT/traces/base-warmup.jsonl \
    bash $RUNNER >$BASE_ROOT/logs/base-warmup.log 2>&1 & PID=$!
  wait_head || { say "ERROR base snapshot never reached head"; stop_prysm; exit 1; }
  { date -u +%FT%TZ; sha256sum $BEACON_BIN; curl -fs --max-time 5 $BEACON_API/eth/v1/node/syncing; echo; } >$BASE_ROOT/base.info
  stop_prysm; cp -a --reflink=auto $BASE_ROOT/base-prysm-live $BASE; say "base snapshot frozen at $BASE"
else
  say "reusing shared base snapshot $BASE ($(head -1 $BASE_ROOT/base.info 2>/dev/null))"
fi
for bs in $BATCH_SIZES; do
  name=${BACKEND}-b${bs}-w${WORKERS}; dd=$RUN_ROOT/datadirs/$name; tf=$RUN_ROOT/traces/$name.jsonl; lf=$RUN_ROOT/logs/$name.log
  grep -q "^$name	" $TL && { say "skip $name (recorded)"; continue; }
  [[ -e $dd ]] && { say "ERROR datadir exists: $dd"; exit 1; }
  cp -a --reflink=auto ${T2_SEED_DATADIR:-$BASE} $dd
  PRYSM_DATADIR=$dd TRACE_BACKEND=$BACKEND TRACE_FILE=$tf bash $RUNNER \
    --enable-backfill --backfill-batch-size $bs --backfill-worker-count $WORKERS >$lf 2>&1 & PID=$!
  t0=$(date +%s); say "started $name pid=$PID"; status=running; th=""; tc=""
  if wait_head; then th=$(date +%s); say "$name head ready"; else status=sync_failed; fi
  while [[ $status == running ]]; do
    kill -0 $PID 2>/dev/null || { status=prysm_exited; break; }
    if grep -q "Backfill is complete" $lf; then tc=$(date +%s); status=complete; break; fi
    if ((T2_TARGET_BATCHES>0)); then nbv=$(grep -c '"kind":"backfill_batch".*"outcome":"valid"' $tf 2>/dev/null); nbv=${nbv:-0}
      ((nbv>=T2_TARGET_BATCHES)) && { status=target_reached; say "$name reached $nbv valid batches"; break; }; fi
    if ((T2_CAP_SECONDS>0)) && (( $(date +%s) - t0 >= T2_CAP_SECONDS )); then status=capped; break; fi
    sleep 15
  done
  curl -fs --max-time 10 $METRICS_URL >$RUN_ROOT/analysis/$name.metrics || true
  stop_prysm; te=$(date +%s)
  read -r tf1 tfl nb nblk < <(python3 - "$tf" <<'PY'
import json,sys
ts=[];n=0
try:
    for l in open(sys.argv[1]):
        try: e=json.loads(l)
        except Exception: continue
        if e.get("kind")=="backfill_batch": ts.append((e["time_unix_ns"]-e["duration_ns"])//10**9); n+=e.get("items",0)
except FileNotFoundError: pass
print(min(ts) if ts else "", max(ts) if ts else "", len(ts), n)
PY
)
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' $name $bs $WORKERS $t0 "$th" "$tf1" "$tfl" "$tc" $te "$nb" "$nblk" $status >>$TL
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' $name "$BACKEND" $bs $WORKERS "${th:-$t0}" $te $tf $lf $RUN_ROOT/analysis/$name.metrics $RUN_ROOT/analysis/$name/summary.json $status >>$MANIFEST
  [[ -s $tf ]] && python3 $SCRIPT_DIR/analyze_bls_trace.py --output-dir $RUN_ROOT/analysis/$name $tf
  say "$name status=$status batches=$nb blocks=$nblk"
  [[ $KEEP_DATADIRS == 0 ]] && rm -rf -- "$dd"
done
python3 $SCRIPT_DIR/compare_backfill_runs.py $RUN_ROOT || true
say "T2 done: $TL"
