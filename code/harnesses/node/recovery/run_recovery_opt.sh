#!/usr/bin/env bash
# Table 9 re-run (2026-11-15): default-subnet transient recovery with the REVISION library (opt), Zen 5.
# Same protocol as the 2026-08-04 runs (pending-recovery-controlled): fresh node start per episode, one-shot fault
# injector (PRYSM_PENDING_RECOVERY_TRIGGER_UNIX / _DELAY_SLOTS=4) withholds the first gossip block after the trigger
# for 48 s; pending-path VMS calls are analysed in the 30 s after release with the artifact's
# analyze_pending_recovery.py. Same opt beacon ELF as exp7/T2 (archive marker 676914b6, = 9a12bfa content).
# Datadir: copy of the T2 r3 datadir (r3 itself untouched). Default subnets, no backfill flags.
set -uo pipefail
TRACE_ROOT=$TRACE_ROOT; export TRACE_ROOT
export CHECKPOINT_SYNC_URL=${CHECKPOINT_SYNC_URL:-https://mainnet.checkpoint.sigp.io}
export BEACON_BIN=$WORK_ZEN5/node-T2/out/beacon/prysm-beacon-chain-opt
export EXECUTION_ENDPOINT=http://zen5-host:8551
RUNNER=$WORK_ZEN5/node-T2/run_prysm_mainnet_trace_t2.sh
SCRIPT_DIR=$TRACE_ROOT/src/AVXPoS-artifact/scripts
ROOT=$WORK_ZEN5/node-T9
RUN=$ROOT/runs/${LABEL:-revision-recovery-opt}
SEED=${T9_SEED:-$WORK_ZEN5/node-T2/runs/revision-backfill-b128-opt-r3/datadirs/opt-b128-w2}
DD=$RUN/datadir
N_EPISODES=${N_EPISODES:-5}; MAX_ATTEMPTS=${MAX_ATTEMPTS:-8}; TRIGGER_AFTER=${TRIGGER_AFTER:-300}; DELAY_SLOTS=4
CATCHUP_WAIT=${CATCHUP_WAIT:-14400}
BEACON_API=http://127.0.0.1:3500
mkdir -p $RUN/{logs,traces,analysis}
EP=$RUN/episodes.tsv
[[ -s $EP ]] || printf 'attempt\tlabel\tprocess_start_unix\ttrigger_unix\tsync_at_trigger\tgate_event_unix\tgate_outcome\tstop_unix\tvalid\n' >$EP
say(){ echo "[$(date -u +%FT%TZ)] $*"; }
PID=""
stop_prysm(){ if [[ -n $PID ]] && kill -0 $PID 2>/dev/null; then kill -TERM $PID; for _ in $(seq 1 60); do kill -0 $PID 2>/dev/null || break; sleep 1; done; kill -KILL $PID 2>/dev/null; wait $PID 2>/dev/null; fi; PID=""; }
trap 'say interrupted; stop_prysm; exit 1' INT TERM
if pgrep -f "beacon-chain-trace|prysm-beacon-chain" >/dev/null; then say "ERROR another beacon node is running"; exit 1; fi
if ! $TRACE_ROOT/bin/geth attach --exec 'eth.blockNumber' $TRACE_ROOT/run-20261107/data/geth/geth.ipc >/dev/null 2>&1; then say "ERROR Geth not reachable"; exit 1; fi
synced(){ local r; r=$(curl -fs --max-time 5 $BEACON_API/eth/v1/node/syncing || true); echo "$r"; [[ $r == *'"is_syncing":false'* && $r =~ \"sync_distance\":\"([0-1])\" ]]; }
{ date -u +%FT%TZ; sha256sum $BEACON_BIN; echo "seed=$SEED"; cat /sys/devices/system/cpu/cpufreq/boost | sed 's/^/boost=/'; } >$RUN/run.info
if [[ ! -d $DD ]]; then say "copying seed datadir"; cp -a $SEED $DD || { say "ERROR copy failed"; exit 1; }; fi
if [[ ! -f $RUN/catchup.done ]]; then
  say "catch-up start"
  TRACE_BACKEND=opt PRYSM_DATADIR=$DD TRACE_FILE=$RUN/traces/catchup.jsonl bash $RUNNER >$RUN/logs/catchup.log 2>&1 & PID=$!
  dl=$((SECONDS+CATCHUP_WAIT)); ok=0
  while ((SECONDS<dl)); do kill -0 $PID 2>/dev/null || break; if synced >/dev/null; then ok=1; break; fi; sleep 10; done
  ((ok)) || { say "ERROR catch-up did not reach head"; stop_prysm; exit 1; }
  say "head reached: $(synced)"; sleep 300; say "following head: $(synced)"
  stop_prysm; date -u +%FT%TZ >$RUN/catchup.done; sleep 20
fi
valid=$(awk -F'\t' 'NR>1 && $9==1' $EP | wc -l); attempt=$(awk 'NR>1' $EP | wc -l)
while (( valid < N_EPISODES && attempt < MAX_ATTEMPTS )); do
  attempt=$((attempt+1)); label=opt-default-delay4-a$attempt; tf=$RUN/traces/$label.jsonl
  start=$(date +%s); T=$((start+TRIGGER_AFTER))
  say "episode attempt $attempt: trigger at $T"
  PRYSM_PENDING_RECOVERY_TRIGGER_UNIX=$T PRYSM_PENDING_RECOVERY_DELAY_SLOTS=$DELAY_SLOTS \
    TRACE_BACKEND=opt PRYSM_DATADIR=$DD TRACE_FILE=$tf bash $RUNNER >$RUN/logs/$label.log 2>&1 & PID=$!
  while (( $(date +%s) < T )); do kill -0 $PID 2>/dev/null || break; sleep 2; done
  st=$(synced); st=${st//$'\t'/ }
  say "sync at trigger: $st"
  gate_t=""; outcome=none; dl=$((T+400))
  while (( $(date +%s) < dl )); do
    kill -0 $PID 2>/dev/null || break
    l=$(grep -m1 '"kind":"recovery_block_delay"' $tf 2>/dev/null || true)
    if [[ -n $l ]]; then gate_t=$(date +%s); outcome=$(sed -n 's/.*"outcome":"\([a-z]*\)".*/\1/p' <<<"$l"); break; fi
    sleep 2; done
  [[ -n $gate_t ]] && sleep 60
  stop_prysm; stop_t=$(date +%s)
  v=0; [[ $outcome == released && $st == *'"is_syncing":false'* ]] && [[ $st =~ \"sync_distance\":\"([0-1])\" ]] && v=1
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' $attempt $label $start $T "$st" "${gate_t:-}" $outcome $stop_t $v >>$EP
  say "attempt $attempt outcome=$outcome valid=$v"
  valid=$((valid+v)); sleep 30
done
mapfile -t VT < <(awk -F'\t' -v r=$RUN 'NR>1 && $9==1 {print r"/traces/"$2".jsonl"}' $EP)
if ((${#VT[@]})); then python3 $SCRIPT_DIR/analyze_pending_recovery.py --window-seconds 30 --output-dir $RUN/analysis "${VT[@]}" >$RUN/logs/analysis.log 2>&1; fi
say "DONE valid=$valid attempts=$attempt"
