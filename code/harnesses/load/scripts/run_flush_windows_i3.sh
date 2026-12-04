#!/usr/bin/env bash
# Live flush-interval measurement (i3 host): one window per (flush interval, backend) with the PATCHED
# beacon node (PRYSM_BLS_FLUSH_MS), all-subnets subscription, BLS tracer on, gated on a synced,
# non-optimistic head (stop any other consensus client driving the same execution client first).
# Usage: bash run_flush_windows_i3.sh            (intervals 5 10 20; backends blst opt; 1800 s each)
#   env: RUN_SECONDS, INTERVALS="5 10 20", BACKENDS="blst opt", WAIT_SYNC_TIMEOUT_SECONDS, REQUIRE_NON_OPTIMISTIC
# Order: for each interval, blst then opt (interleaved so that network drift affects both backends alike).
set -euo pipefail
LH=$WORK/load-harness
I3=$WORK/node-baseline/i3
W="${I3_WORK:-$LH/i3-work}"
source "$I3/mainnet_trace.env"                          # EXECUTION_ENDPOINT, JWT, datadir, checkpoint URL, GODEBUG
export BEACON_BIN="$W/build/beacon/prysm-beacon-chain-opt"   # patched tree, all three backends via PRYSM_BLS_BACKEND
RUN_SECONDS="${RUN_SECONDS:-1800}"; INTERVALS="${INTERVALS:-5 10 20}"; BACKENDS="${BACKENDS:-blst opt}"
WAIT_SYNC_TIMEOUT_SECONDS="${WAIT_SYNC_TIMEOUT_SECONDS:-7200}"; REQUIRE_NON_OPTIMISTIC="${REQUIRE_NON_OPTIMISTIC:-1}"
LABEL="${MATRIX_LABEL:-flush-windows-$(date -u +%Y%m%dT%H%M%SZ)}"
RUN_ROOT="$LH/i3-runs/$LABEL"; LOG_ROOT="$RUN_ROOT/logs"; TRACE_OUT="$RUN_ROOT/traces"; MANIFEST="$RUN_ROOT/manifest.tsv"
mkdir -p "$LOG_ROOT" "$TRACE_OUT" "$PRYSM_DATADIR" "$RUN_ROOT/analysis"
[[ -x "$BEACON_BIN" ]] || { echo "missing $BEACON_BIN (run scripts/i3_build.sh)"; exit 2; }
printf 'configuration\tbackend\tflush_ms\tstart_unix\tend_unix\ttrace_file\tcpu_file\tlog_file\tstatus\n' >"$MANIFEST"
{ echo "label=$LABEL"; echo "kernel=$(uname -srm)"; echo "beacon_sha256=$(sha256sum "$BEACON_BIN" | cut -d' ' -f1)"; "$BEACON_BIN" --version | head -1;
  echo "governor=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)"; lscpu | grep -E 'Model name|^CPU\(s\)|Thread|Core|MHz';
  echo "execution_endpoint=$EXECUTION_ENDPOINT"; echo "run_seconds=$RUN_SECONDS"; } >"$RUN_ROOT/environment.txt"
PRYSM_PID=""; SAMPLER_PID=""
cleanup() { if [[ -n "$SAMPLER_PID" ]]; then kill "$SAMPLER_PID" 2>/dev/null || true; SAMPLER_PID=""; fi
  if [[ -n "$PRYSM_PID" ]] && kill -0 "$PRYSM_PID" 2>/dev/null; then kill -TERM "$PRYSM_PID"; for _ in $(seq 1 60); do kill -0 "$PRYSM_PID" 2>/dev/null || break; sleep 1; done; kill -KILL "$PRYSM_PID" 2>/dev/null || true; wait "$PRYSM_PID" 2>/dev/null || true; fi; PRYSM_PID=""; }
trap cleanup EXIT INT TERM
wait_head() { local deadline=$((SECONDS + WAIT_SYNC_TIMEOUT_SECONDS)) r; while ((SECONDS < deadline)); do
  kill -0 "$PRYSM_PID" 2>/dev/null || { echo "prysm exited"; return 1; }
  r="$(curl --fail --silent --max-time 5 "$BEACON_API/eth/v1/node/syncing" || true)"
  if [[ "$r" == *'"is_syncing":false'* ]]; then
    if [[ "$REQUIRE_NON_OPTIMISTIC" == 1 && "$r" == *'"is_optimistic":true'* ]]; then echo "head optimistic, waiting: $r"; sleep 30; continue; fi
    echo "head ready: $r"; return 0; fi; sleep 10; done; echo "timeout waiting for head"; return 1; }
# CPU sampler: utime+stime of the beacon process from /proc (clock ticks) and process_cpu_seconds_total from /metrics, every 10 s.
sample_cpu() { local pid="$1" out="$2" hz; hz=$(getconf CLK_TCK); echo "t_unix,proc_ticks_user,proc_ticks_sys,clk_tck,metrics_process_cpu_seconds" >"$out"
  while kill -0 "$pid" 2>/dev/null; do local st m; st=$(awk '{print $14","$15}' "/proc/$pid/stat" 2>/dev/null || echo ","); m=$(curl -s --max-time 3 http://127.0.0.1:8080/metrics | awk '/^process_cpu_seconds_total/ {print $2}' | head -1)
    echo "$(date +%s),$st,$hz,${m:-}" >>"$out"; sleep 10; done; }
run_window() { local backend="$1" ms="$2"; local name="${backend}-flush${ms}ms"; local tf="$TRACE_OUT/${backend}-flush${ms}ms.jsonl" lf="$LOG_ROOT/$name.log" cf="$RUN_ROOT/${backend}-flush${ms}ms.cpu.csv" s e status=complete
  PRYSM_BLS_FLUSH_MS="$ms" TRACE_BACKEND="$backend" TRACE_LABEL="$name" TRACE_FILE="$tf" bash "$LH/src/run_prysm_mainnet_trace_opt.sh" --subscribe-all-subnets >"$lf" 2>&1 & PRYSM_PID=$!
  echo "$(date -u +%FT%TZ) started $name pid=$PRYSM_PID flush_ms=$ms log=$lf"; wait_head || { cleanup; status=sync_failed; }
  s=$(date +%s); if [[ $status == complete ]]; then sample_cpu "$PRYSM_PID" "$cf" & SAMPLER_PID=$!; echo "collecting $name for ${RUN_SECONDS}s"; local dl=$((s + RUN_SECONDS))
    while (( $(date +%s) < dl )); do kill -0 "$PRYSM_PID" 2>/dev/null || { status=prysm_exited; break; }; sleep 5; done; fi
  e=$(date +%s); cleanup
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$backend" "$ms" "$s" "$e" "$tf" "$cf" "$lf" "$status" >>"$MANIFEST"
  [[ -s "$tf" ]] && python3 -I "$LH/offline/flush_window_metrics.py" --trace "$tf" --label "$name" --mode live --start-unix "$s" --end-unix "$e" --out "$RUN_ROOT/analysis" >>"$LOG_ROOT/analysis.log" 2>&1 || true
  echo "$name status=$status"; }
echo "run root: $RUN_ROOT"
for ms in $INTERVALS; do for be in $BACKENDS; do run_window "$be" "$ms"; done; done
echo "FLUSH WINDOWS DONE: $MANIFEST"
