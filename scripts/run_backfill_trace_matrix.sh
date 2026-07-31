#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
TRACE_ROOT="${TRACE_ROOT:?set TRACE_ROOT to the mainnet-trace deployment directory}"
CHECKPOINT_SYNC_URL="${CHECKPOINT_SYNC_URL:?set CHECKPOINT_SYNC_URL to a verified mainnet checkpoint provider}"
RUN_SECONDS="${RUN_SECONDS:-900}"
WAIT_SYNC_TIMEOUT_SECONDS="${WAIT_SYNC_TIMEOUT_SECONDS:-600}"
MAX_SYNC_DISTANCE="${MAX_SYNC_DISTANCE:-0}"
BACKENDS="${BACKENDS:-blst avx}"
BACKFILL_BATCH_SIZES="${BACKFILL_BATCH_SIZES:-32 64 128}"
BACKFILL_WORKERS="${BACKFILL_WORKERS:-2}"
BASE_PRYSM_DATADIR="${BASE_PRYSM_DATADIR:-$TRACE_ROOT/data/prysm}"
BACKFILL_BASE_SNAPSHOT="${BACKFILL_BASE_SNAPSHOT:-}"
START_GETH="${START_GETH:-1}"
KEEP_DATADIRS="${KEEP_DATADIRS:-0}"
BEACON_API="${BEACON_API:-http://127.0.0.1:3500}"
METRICS_URL="${METRICS_URL:-http://127.0.0.1:8080/metrics}"
MATRIX_LABEL="${MATRIX_LABEL:-backfill-$(date -u +%Y%m%dT%H%M%SZ)}"
MAINNET_MAX_REQUEST_BLOCKS_DENEB=128

RUN_ROOT="$TRACE_ROOT/runs/$MATRIX_LABEL"
LOG_ROOT="$RUN_ROOT/logs"
TRACE_OUTPUT_ROOT="$RUN_ROOT/traces"
ANALYSIS_ROOT="$RUN_ROOT/analysis"
DATADIR_ROOT="$RUN_ROOT/datadirs"
MANIFEST="$RUN_ROOT/manifest.tsv"
GETH_LOG="$LOG_ROOT/geth.log"
GETH_PID=""
PRYSM_PID=""

mkdir -p "$LOG_ROOT" "$TRACE_OUTPUT_ROOT" "$ANALYSIS_ROOT" "$DATADIR_ROOT"
printf 'configuration\tbackend\tbatch_size\tworkers\tstart_unix\tend_unix\ttrace_file\tlog_file\tmetrics_file\tsummary_file\tstatus\n' >"$MANIFEST"

case "$START_GETH" in
  0|1) ;;
  *)
    echo "START_GETH must be 0 or 1" >&2
    exit 2
    ;;
esac
case "$KEEP_DATADIRS" in
  0|1) ;;
  *)
    echo "KEEP_DATADIRS must be 0 or 1" >&2
    exit 2
    ;;
esac
if ! [[ "$RUN_SECONDS" =~ ^[1-9][0-9]*$ ]]; then
  echo "RUN_SECONDS must be a positive integer" >&2
  exit 2
fi
if ! [[ "$MAX_SYNC_DISTANCE" =~ ^[0-9]+$ ]]; then
  echo "MAX_SYNC_DISTANCE must be a non-negative integer" >&2
  exit 2
fi
if ! [[ "$BACKFILL_WORKERS" =~ ^[1-9][0-9]*$ ]]; then
  echo "BACKFILL_WORKERS must be a positive integer" >&2
  exit 2
fi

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
  if [[ "$START_GETH" == 0 ]]; then
    echo "Using an already running execution client"
    return
  fi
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
  local datadir="$2"
  local trace_file="$3"
  local log_file="$4"
  shift 4

  TRACE_ROOT="$TRACE_ROOT" \
    CHECKPOINT_SYNC_URL="$CHECKPOINT_SYNC_URL" \
    PRYSM_DATADIR="$datadir" \
    TRACE_BACKEND="$backend" \
    TRACE_FILE="$trace_file" \
    "$SCRIPT_DIR/run_prysm_mainnet_trace.sh" "$@" >"$log_file" 2>&1 &
  PRYSM_PID=$!
}

wait_for_consensus_head() {
  local deadline=$((SECONDS + WAIT_SYNC_TIMEOUT_SECONDS))
  local response sync_distance
  while ((SECONDS < deadline)); do
    if [[ -z "$PRYSM_PID" ]] || ! kill -0 "$PRYSM_PID" 2>/dev/null; then
      echo "Prysm exited before reaching the consensus head" >&2
      return 1
    fi
    response="$(curl --fail --silent --max-time 5 "$BEACON_API/eth/v1/node/syncing" || true)"
    if [[ "$response" == *'"is_syncing":false'* ]]; then
      return 0
    fi
    if [[ "$response" =~ \"sync_distance\":\"([0-9]+)\" ]]; then
      sync_distance="${BASH_REMATCH[1]}"
      if ((sync_distance <= MAX_SYNC_DISTANCE)); then
        echo "Prysm is within configured head tolerance: sync_distance=$sync_distance max=$MAX_SYNC_DISTANCE"
        return 0
      fi
    fi
    sleep 5
  done
  echo "Timed out waiting for Prysm consensus sync after ${WAIT_SYNC_TIMEOUT_SECONDS}s" >&2
  return 1
}

clone_datadir() {
  local source="$1"
  local destination="$2"
  if [[ ! -d "$source" ]]; then
    echo "Prysm datadir source does not exist: $source" >&2
    return 1
  fi
  if [[ -e "$destination" ]]; then
    echo "Refusing to overwrite existing datadir: $destination" >&2
    return 1
  fi
  mkdir -p "$destination"
  cp -a --reflink=auto "$source/." "$destination/"
}

remove_run_datadir() {
  local target="$1"
  local parent_real target_real
  parent_real="$(realpath "$DATADIR_ROOT")"
  target_real="$(realpath "$target")"
  case "$target_real" in
    "$parent_real"/*) ;;
    *)
      echo "Refusing to remove datadir outside run root: $target_real" >&2
      return 1
      ;;
  esac
  rm -rf -- "$target_real"
}

prepare_base_snapshot() {
  if [[ -n "$BACKFILL_BASE_SNAPSHOT" ]]; then
    if [[ ! -d "$BACKFILL_BASE_SNAPSHOT" ]]; then
      echo "BACKFILL_BASE_SNAPSHOT does not exist: $BACKFILL_BASE_SNAPSHOT" >&2
      exit 2
    fi
    echo "Using frozen checkpoint snapshot: $BACKFILL_BASE_SNAPSHOT"
    return
  fi

  if pgrep -af 'beacon-chain' | grep -F -- "--datadir $BASE_PRYSM_DATADIR" >/dev/null; then
    echo "A beacon node is already using BASE_PRYSM_DATADIR: $BASE_PRYSM_DATADIR" >&2
    exit 1
  fi

  local warmup_trace="$TRACE_OUTPUT_ROOT/base-warmup.jsonl"
  local warmup_log="$LOG_ROOT/base-warmup.log"
  start_prysm blst "$BASE_PRYSM_DATADIR" "$warmup_trace" "$warmup_log"
  wait_for_consensus_head
  cleanup_prysm

  BACKFILL_BASE_SNAPSHOT="$RUN_ROOT/base-prysm"
  echo "Freezing checkpoint-synced Prysm datadir at $BACKFILL_BASE_SNAPSHOT"
  clone_datadir "$BASE_PRYSM_DATADIR" "$BACKFILL_BASE_SNAPSHOT"
}

run_configuration() {
  local backend="$1"
  local batch_size="$2"
  local name="${backend}-b${batch_size}-w${BACKFILL_WORKERS}"
  local datadir="$DATADIR_ROOT/$name"
  local trace_file="$TRACE_OUTPUT_ROOT/$name.jsonl"
  local log_file="$LOG_ROOT/$name.log"
  local metrics_file="$ANALYSIS_ROOT/$name.metrics"
  local summary_dir="$ANALYSIS_ROOT/$name"
  local summary_file="$summary_dir/summary.json"
  local process_start_unix start_unix end_unix deadline status

  clone_datadir "$BACKFILL_BASE_SNAPSHOT" "$datadir"
  start_prysm "$backend" "$datadir" "$trace_file" "$log_file" \
    --enable-backfill \
    --backfill-batch-size "$batch_size" \
    --backfill-worker-count "$BACKFILL_WORKERS"

  process_start_unix="$(date +%s)"
  start_unix="$process_start_unix"
  deadline="$process_start_unix"
  status=complete
  echo "Starting $name from frozen checkpoint snapshot pid=$PRYSM_PID"
  if ! wait_for_consensus_head; then
    status=sync_failed
  fi
  if [[ "$status" == complete ]]; then
    start_unix="$(date +%s)"
    deadline=$((start_unix + RUN_SECONDS))
    echo "Measuring $name for ${RUN_SECONDS}s after consensus-head readiness"
  fi

  while [[ "$status" == complete ]] && (($(date +%s) < deadline)); do
    if ! kill -0 "$PRYSM_PID" 2>/dev/null; then
      status=prysm_exited
      break
    fi
    sleep 5
  done
  end_unix="$(date +%s)"
  curl --fail --silent --max-time 10 "$METRICS_URL" >"$metrics_file" || true
  cleanup_prysm

  if [[ ! -s "$trace_file" ]] || ! grep -q '"kind":"backfill_batch"' "$trace_file"; then
    status=no_backfill_events
  fi
  if [[ -s "$trace_file" ]]; then
    python3 "$SCRIPT_DIR/analyze_bls_trace.py" \
      --output-dir "$summary_dir" \
      "$trace_file"
  fi

  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$name" "$backend" "$batch_size" "$BACKFILL_WORKERS" \
    "$start_unix" "$end_unix" "$trace_file" "$log_file" \
    "$metrics_file" "$summary_file" "$status" >>"$MANIFEST"

  if [[ "$KEEP_DATADIRS" == 0 ]]; then
    remove_run_datadir "$datadir"
  fi
  if [[ "$status" != complete ]]; then
    echo "$name did not complete: $status; see $log_file" >&2
    return 1
  fi
}

read -r -a backend_list <<<"$BACKENDS"
read -r -a batch_size_list <<<"$BACKFILL_BATCH_SIZES"
for backend in "${backend_list[@]}"; do
  case "$backend" in
    blst|avx) ;;
    *)
      echo "BACKENDS contains unsupported backend: $backend" >&2
      exit 2
      ;;
  esac
done
for batch_size in "${batch_size_list[@]}"; do
  if ! [[ "$batch_size" =~ ^[1-9][0-9]*$ ]]; then
    echo "BACKFILL_BATCH_SIZES contains a non-positive integer: $batch_size" >&2
    exit 2
  fi
  if ((batch_size > MAINNET_MAX_REQUEST_BLOCKS_DENEB)); then
    echo "BACKFILL_BATCH_SIZES exceeds mainnet MAX_REQUEST_BLOCKS_DENEB=$MAINNET_MAX_REQUEST_BLOCKS_DENEB: $batch_size" >&2
    exit 2
  fi
done

echo "Backfill matrix label: $MATRIX_LABEL"
echo "Run root: $RUN_ROOT"
echo "Backends: $BACKENDS"
echo "Batch sizes: $BACKFILL_BATCH_SIZES"
echo "Workers: $BACKFILL_WORKERS"
start_geth
prepare_base_snapshot

for batch_size in "${batch_size_list[@]}"; do
  for backend in "${backend_list[@]}"; do
    run_configuration "$backend" "$batch_size"
  done
done

python3 "$SCRIPT_DIR/compare_backfill_runs.py" "$RUN_ROOT"
echo "Backfill trace matrix complete: $MANIFEST"
