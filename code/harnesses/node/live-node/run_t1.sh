#!/usr/bin/env bash
# T1 driver (i3 host): one-hour blst traces, default subscriptions then all-subnets, like
# avxpos-artifact/scripts/run_mainnet_trace_matrix.sh run_configuration but blst only and with
# an additional is_optimistic:false gate (the execution layer must be synced, unlike the paper runs).
# Usage: bash run_t1_blst.sh [default|all-subnets|both]   (default: both)
set -euo pipefail
I3=$WORK/node-baseline/i3
SCRIPTS=$ARTIFACT/scripts
source "$I3/mainnet_trace.env"
WHICH="${1:-both}"; BACKEND="${BACKEND:-blst}"
RUN_SECONDS="${RUN_SECONDS:-3600}"
WAIT_SYNC_TIMEOUT_SECONDS="${WAIT_SYNC_TIMEOUT_SECONDS:-7200}"
REQUIRE_NON_OPTIMISTIC="${REQUIRE_NON_OPTIMISTIC:-1}"
LABEL="${MATRIX_LABEL:-t1-${BACKEND}-$(date -u +%Y%m%dT%H%M%SZ)}"
RUN_ROOT="$I3/runs/$LABEL"; LOG_ROOT="$RUN_ROOT/logs"; TRACE_OUT="$RUN_ROOT/traces"; MANIFEST="$RUN_ROOT/manifest.tsv"
mkdir -p "$LOG_ROOT" "$TRACE_OUT" "$PRYSM_DATADIR"
case "$BACKEND" in blst) export TRACE_BACKEND=blst ;; opt) export TRACE_BACKEND=opt; export BEACON_BIN="$I3/bin-opt/prysm-beacon-chain-opt" ;; *) echo "BACKEND must be blst or opt"; exit 2 ;; esac; RUNNER="$I3/scripts/run_prysm_mainnet_trace_opt.sh"
printf 'configuration\tbackend\tsubnet_policy\tstart_unix\tend_unix\ttrace_file\tlog_file\tstatus\n' >"$MANIFEST"
{ echo "matrix_label=$LABEL"; echo "kernel=$(uname -srm)"; echo "go=$($GO_BIN version)"; echo "gcc=$($CC_BIN --version | head -1)";
  echo "beacon_sha256=$(sha256sum "$BEACON_BIN" | cut -d' ' -f1)"; echo "governor=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)";
  lscpu | grep -E 'Model name|^CPU\(s\)|Thread|Core|MHz'; echo "execution_endpoint=$EXECUTION_ENDPOINT"; } >"$RUN_ROOT/environment.txt"
PRYSM_PID=""
cleanup_prysm() { if [[ -n "$PRYSM_PID" ]] && kill -0 "$PRYSM_PID" 2>/dev/null; then kill -TERM "$PRYSM_PID"; for _ in $(seq 1 60); do kill -0 "$PRYSM_PID" 2>/dev/null || break; sleep 1; done; kill -KILL "$PRYSM_PID" 2>/dev/null || true; wait "$PRYSM_PID" 2>/dev/null || true; fi; PRYSM_PID=""; }
trap cleanup_prysm EXIT INT TERM
wait_head() { local deadline=$((SECONDS + WAIT_SYNC_TIMEOUT_SECONDS)) r; while ((SECONDS < deadline)); do
  kill -0 "$PRYSM_PID" 2>/dev/null || { echo "prysm exited"; return 1; }
  r="$(curl --fail --silent --max-time 5 "$BEACON_API/eth/v1/node/syncing" || true)"
  if [[ "$r" == *'"is_syncing":false'* ]]; then
    if [[ "$REQUIRE_NON_OPTIMISTIC" == 1 && "$r" == *'"is_optimistic":true'* ]]; then echo "head optimistic, waiting: $r"; sleep 30; continue; fi
    echo "head ready: $r"; return 0; fi; sleep 10; done; echo "timeout waiting for head"; return 1; }
run_cfg() { local name="$1" policy="$2"; shift 2; local tf="$TRACE_OUT/$name.jsonl" lf="$LOG_ROOT/$name.log" s e status=complete
  TRACE_LABEL="$name" TRACE_FILE="$tf" bash "$RUNNER" "$@" >"$lf" 2>&1 & PRYSM_PID=$!
  echo "started $name pid=$PRYSM_PID log=$lf"; wait_head || { cleanup_prysm; status=sync_failed; }
  s=$(date +%s); if [[ $status == complete ]]; then echo "collecting $name for ${RUN_SECONDS}s"; local dl=$((s + RUN_SECONDS))
    while (( $(date +%s) < dl )); do kill -0 "$PRYSM_PID" 2>/dev/null || { status=prysm_exited; break; }; sleep 5; done; fi
  e=$(date +%s); cleanup_prysm
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$BACKEND" "$policy" "$s" "$e" "$tf" "$lf" "$status" >>"$MANIFEST"
  echo "$name status=$status"; [[ $status == complete ]]; }
echo "run root: $RUN_ROOT"
case "$WHICH" in
  default)     run_cfg "$BACKEND-default" default ;;
  all-subnets) run_cfg "$BACKEND-all-subnets" all-subnets --subscribe-all-subnets ;;
  both)        run_cfg "$BACKEND-default" default; run_cfg "$BACKEND-all-subnets" all-subnets --subscribe-all-subnets ;;
  *) echo "usage: $0 [default|all-subnets|both]"; exit 2 ;;
esac
echo "T1 done: $MANIFEST"
