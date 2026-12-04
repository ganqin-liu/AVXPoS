#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
TRACE_ROOT="${TRACE_ROOT:?set TRACE_ROOT to the mainnet-trace deployment directory}"
CHECKPOINT_SYNC_URL="${CHECKPOINT_SYNC_URL:?set CHECKPOINT_SYNC_URL to a verified mainnet checkpoint provider}"
RUN_SECONDS="${RUN_SECONDS:-3600}"
WAIT_SYNC_TIMEOUT_SECONDS="${WAIT_SYNC_TIMEOUT_SECONDS:-7200}"
BEACON_API="${BEACON_API:-http://127.0.0.1:3500}"
MATRIX_LABEL="${MATRIX_LABEL:-$(date -u +%Y%m%dT%H%M%SZ)}"

RUN_ROOT="$TRACE_ROOT/runs/$MATRIX_LABEL"
LOG_ROOT="$RUN_ROOT/logs"
TRACE_OUTPUT_ROOT="$RUN_ROOT/traces"
MANIFEST="$RUN_ROOT/manifest.tsv"
GETH_LOG="$LOG_ROOT/geth.log"
GETH_PID=""
PRYSM_PID=""

mkdir -p "$LOG_ROOT" "$TRACE_OUTPUT_ROOT"
printf 'configuration\tbackend\tsubnet_policy\tstart_unix\tend_unix\ttrace_file\tlog_file\tstatus\n' >"$MANIFEST"

cleanup_prysm() {
  if [[ -n "$PRYSM_PID" ]] && kill -0 "$PRYSM_PID" 2>/dev/null; then
    kill -TERM "$PRYSM_PID"
    for _ in $(seq 1 30); do
      if ! kill -0 "$PRYSM_PID" 2>/dev/null; then
        wait "$PRYSM_PID" 2>/dev/null || true
        PRYSM_PID=""
        return
      fi
      sleep 1
    done
    kill -KILL "$PRYSM_PID" 2>/dev/null || true
    wait "$PRYSM_PID" 2>/dev/null || true
  fi
  PRYSM_PID=""
}

cleanup_all() {
  cleanup_prysm
  if [[ -n "$GETH_PID" ]] && kill -0 "$GETH_PID" 2>/dev/null; then
    kill -TERM "$GETH_PID"
    wait "$GETH_PID" 2>/dev/null || true
  fi
}
trap cleanup_all EXIT INT TERM

start_geth() {
  TRACE_ROOT="$TRACE_ROOT" "$SCRIPT_DIR/run_geth_mainnet.sh" >"$GETH_LOG" 2>&1 &
  GETH_PID=$!
  sleep 2
  if ! kill -0 "$GETH_PID" 2>/dev/null; then
    echo "Geth exited during startup; see $GETH_LOG" >&2
    exit 1
  fi
  echo "Started Geth pid=$GETH_PID log=$GETH_LOG"
}

start_prysm() {
  local backend="$1"
  local label="$2"
  local trace_file="$3"
  local log_file="$4"
  shift 4

  TRACE_ROOT="$TRACE_ROOT" \
    CHECKPOINT_SYNC_URL="$CHECKPOINT_SYNC_URL" \
    TRACE_BACKEND="$backend" \
    TRACE_LABEL="$label" \
    TRACE_FILE="$trace_file" \
    "$SCRIPT_DIR/run_prysm_mainnet_trace.sh" "$@" >"$log_file" 2>&1 &
  PRYSM_PID=$!
}

wait_for_consensus_head() {
  local deadline=$((SECONDS + WAIT_SYNC_TIMEOUT_SECONDS))
  while ((SECONDS < deadline)); do
    if [[ -z "$PRYSM_PID" ]] || ! kill -0 "$PRYSM_PID" 2>/dev/null; then
      echo "Prysm exited before reaching the consensus head" >&2
      return 1
    fi
    response="$(curl --fail --silent --max-time 5 "$BEACON_API/eth/v1/node/syncing" || true)"
    if [[ "$response" == *'"is_syncing":false'* ]]; then
      echo "Prysm reports consensus sync complete"
      return 0
    fi
    sleep 10
  done
  echo "Timed out waiting for Prysm consensus sync after ${WAIT_SYNC_TIMEOUT_SECONDS}s" >&2
  return 1
}

run_configuration() {
  local name="$1"
  local backend="$2"
  local subnet_policy="$3"
  shift 3
  local trace_file="$TRACE_OUTPUT_ROOT/${name}.jsonl"
  local log_file="$LOG_ROOT/${name}.log"
  local start_unix end_unix deadline status

  start_prysm "$backend" "$name" "$trace_file" "$log_file" "$@"
  wait_for_consensus_head
  start_unix="$(date +%s)"
  deadline=$((start_unix + RUN_SECONDS))
  status=complete
  echo "Collecting $name for ${RUN_SECONDS}s pid=$PRYSM_PID"

  while (($(date +%s) < deadline)); do
    if ! kill -0 "$PRYSM_PID" 2>/dev/null; then
      status=prysm_exited
      break
    fi
    sleep 5
  done
  end_unix="$(date +%s)"
  cleanup_prysm

  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$name" "$backend" "$subnet_policy" "$start_unix" "$end_unix" \
    "$trace_file" "$log_file" "$status" >>"$MANIFEST"
  if [[ "$status" != complete ]]; then
    echo "$name failed because Prysm exited early; see $log_file" >&2
    exit 1
  fi
}

echo "Matrix label: $MATRIX_LABEL"
echo "Run root: $RUN_ROOT"
start_geth

WARMUP_TRACE="$TRACE_OUTPUT_ROOT/warmup.jsonl"
WARMUP_LOG="$LOG_ROOT/warmup.log"
start_prysm blst warmup "$WARMUP_TRACE" "$WARMUP_LOG"
wait_for_consensus_head
cleanup_prysm

run_configuration blst-default blst default
run_configuration avx-default avx default
run_configuration blst-all-subnets blst all-subnets --subscribe-all-subnets
run_configuration avx-all-subnets avx all-subnets --subscribe-all-subnets

echo "Trace matrix complete: $MANIFEST"
