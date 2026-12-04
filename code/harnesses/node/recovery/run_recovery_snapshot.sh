#!/usr/bin/env bash
# Recovery from an IDENTICAL saved state, i3 host.
# Per snapshot k (SNAPSHOTS, default 3):
#   1. bring the live datadir to the head (blst, default subnets), stop; copy it to snap-k; S0 = head slot at stop.
#   2. wait DOWNTIME_SECONDS (default 1800 s, ~150 slots).
#   3. warm-up run from a fresh copy of snap-k (blst, discarded) until head_slot >= S0+K: Geth executes the same
#      payloads once, so both measured runs see identical EL conditions (blocks already known to Geth).
#   4. two measured runs, each from its own fresh copy of snap-k, order alternating per snapshot
#      (k odd: blst then opt; k even: opt then blst). Primary metric: wall time and beacon CPU seconds from process
#      start until head_slot >= S0+K (identical blocks S0+1..S0+K from an identical state). Secondary: time/CPU to the
#      live head (is_syncing false, is_optimistic false, sync_distance <= 1). Go CPU profiles per measured run: --pprof and
#      back-to-back 60 s captures of /debug/pprof/profile from the moment the pprof server answers until the run stops.
# Same fixed opt ELF for both backends (PRYSM_BLS_BACKEND via TRACE_BACKEND), tracer on. No datadir is deleted;
# every copy stays under $WORK (remove manually after review).
set -uo pipefail
I3=$WORK/node-baseline/i3
source "$I3/mainnet_trace.env"
export BEACON_BIN="$I3/bin-opt/prysm-beacon-chain-opt"
RUNNER="$I3/scripts/run_prysm_mainnet_trace_opt.sh"
SNAPSHOTS="${SNAPSHOTS:-3}"; DOWNTIME_SECONDS="${DOWNTIME_SECONDS:-1800}"; K="${TARGET_SLOTS:-140}"; TIMEOUT="${RUN_TIMEOUT_SECONDS:-3600}"
LABEL="${MATRIX_LABEL:-recovery-snap-$(date -u +%Y%m%dT%H%M%SZ)}"; RUN_ROOT="$I3/runs/$LABEL"
WORK="${SNAP_WORK:-$WORK/prysm-data/recovery-snap-$LABEL}"
mkdir -p "$RUN_ROOT/logs" "$RUN_ROOT/traces" "$RUN_ROOT/prof" "$WORK"
TSV="$RUN_ROOT/runs.tsv"
printf 'snapshot\trole\tbackend\tS0\ttarget_slot\tstart_unix\tinitial_sync_distance\ttarget_unix\tto_target_s\tcpu_s_to_target\tsynced_unix\tto_head_s\tcpu_s_to_head\tstatus\n' >"$TSV"
{ echo "label=$LABEL"; echo "kernel=$(uname -srm)"; echo "beacon_sha256=$(sha256sum "$BEACON_BIN" | cut -d' ' -f1)"; echo "K=$K downtime=$DOWNTIME_SECONDS snapshots=$SNAPSHOTS";
  echo "governor=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)"; echo "no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo 2>/dev/null)"; lscpu | grep -E 'Model name|^CPU\(s\)'; } >"$RUN_ROOT/environment.txt"
PID=""; PROF_PID=""
prof_loop(){ local name="$1" i=0; until curl -fs --max-time 2 -o /dev/null http://127.0.0.1:6060/debug/pprof/ ; do kill -0 "$PID" 2>/dev/null || return; sleep 1; done
  while kill -0 "$PID" 2>/dev/null; do i=$((i+1)); curl -fs --max-time 75 -o "$RUN_ROOT/prof/$name-$(printf %02d $i).pb.gz" "http://127.0.0.1:6060/debug/pprof/profile?seconds=60" || sleep 2; done; }
stop_node(){ if [[ -n "$PROF_PID" ]]; then kill "$PROF_PID" 2>/dev/null; wait "$PROF_PID" 2>/dev/null; PROF_PID=""; fi;  if [[ -n "$PID" ]] && kill -0 "$PID" 2>/dev/null; then kill -TERM "$PID"; for _ in $(seq 1 120); do kill -0 "$PID" 2>/dev/null || break; sleep 1; done; kill -KILL "$PID" 2>/dev/null || true; wait "$PID" 2>/dev/null || true; fi; PID=""; }
trap 'stop_node; exit 1' INT TERM
cpu_s(){ local hz; hz=$(getconf CLK_TCK); awk -v hz="$hz" '{printf "%.1f", ($14+$15)/hz}' "/proc/$1/stat" 2>/dev/null; }
field(){ [[ "$1" =~ \"$2\":\"?([0-9a-z]+)\"? ]] && echo "${BASH_REMATCH[1]}"; }
LAST_HEAD=""
# run_node <datadir> <backend> <name> <mode: head|target|both> <target_slot> [extra flags...]
run_node(){ local dd="$1" be="$2" name="$3" mode="$4" tgt="$5"; shift 5
  local tf="$RUN_ROOT/traces/$name.jsonl" lf="$RUN_ROOT/logs/$name.log" t0 d0="" tt="" ct="" ts="" cs="" status=timeout r h dist
  PRYSM_DATADIR="$dd" TRACE_BACKEND="$be" TRACE_LABEL="$name" TRACE_FILE="$tf" bash "$RUNNER" "$@" >"$lf" 2>&1 & PID=$!
  t0=$(date +%s.%N); echo "$(date -u +%FT%TZ) $name started pid=$PID datadir=$dd"
  if [[ " $* " == *" --pprof "* ]]; then prof_loop "$name" & PROF_PID=$!; fi
  local dl=$(( $(date +%s) + TIMEOUT ))
  while (( $(date +%s) < dl )); do
    kill -0 "$PID" 2>/dev/null || { status=prysm_exited; break; }
    r="$(curl -fs --max-time 2 "$BEACON_API/eth/v1/node/syncing" || true)"
    if [[ -n "$r" ]]; then
      h=$(field "$r" head_slot); dist=$(field "$r" sync_distance); [[ -z "$d0" && -n "$dist" ]] && d0="$dist"
      if [[ -z "$tt" && -n "$tgt" && -n "$h" && "$h" -ge "$tgt" ]]; then tt=$(date +%s.%N); ct=$(cpu_s "$PID"); echo "  target $tgt reached (head $h) after $(awk -v a=$t0 -v b=$tt 'BEGIN{printf "%.1f",b-a}') s cpu=$ct"
        [[ "$mode" == target ]] && { status=target; break; }; fi
      if [[ "$r" == *'"is_syncing":false'* && "$r" == *'"is_optimistic":false'* && -n "$dist" && "$dist" -le 1 ]]; then
        if [[ "$mode" != target || -n "$tt" ]]; then ts=$(date +%s.%N); cs=$(cpu_s "$PID"); LAST_HEAD="$h"; status=synced; echo "  at head $h after $(awk -v a=$t0 -v b=$ts 'BEGIN{printf "%.1f",b-a}') s cpu=$cs"; break; fi; fi
    fi
    sleep 1
  done
  [[ $status == synced && "$mode" == head ]] && sleep 60
  stop_node
  RES="$t0|$d0|$tt|$ct|$ts|$cs|$status"; }
row(){ local k="$1" role="$2" be="$3" s0="$4" tgt="$5"; IFS='|' read -r t0 d0 tt ct ts cs st <<<"$RES"
  local a="" b=""; [[ -n "$tt" ]] && a=$(awk -v x=$t0 -v y=$tt 'BEGIN{printf "%.1f",y-x}'); [[ -n "$ts" ]] && b=$(awk -v x=$t0 -v y=$ts 'BEGIN{printf "%.1f",y-x}')
  printf '%s\t%s\t%s\t%s\t%s\t%.0f\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$k" "$role" "$be" "$s0" "$tgt" "$t0" "$d0" "${tt%.*}" "$a" "$ct" "${ts%.*}" "$b" "$cs" "$st" >>"$TSV"; }
echo "run root: $RUN_ROOT  work: $WORK"
LIVE="$PRYSM_DATADIR"
for k in $(seq 1 "$SNAPSHOTS"); do
  run_node "$LIVE" blst "s$k-prep" head ""; row "$k" prep blst "" ""
  [[ -n "$LAST_HEAD" ]] || { echo "prep failed to reach head"; exit 1; }
  S0="$LAST_HEAD"; TGT=$((S0 + K)); SNAP="$WORK/snap-$k"
  cp -a "$LIVE" "$SNAP" || { echo "snapshot copy failed"; exit 1; }
  echo "$(date -u +%FT%TZ) snapshot $k at head slot $S0 ($(du -sh "$SNAP" | cut -f1)); target slot $TGT; down ${DOWNTIME_SECONDS}s"
  sleep "$DOWNTIME_SECONDS"
  cp -a "$SNAP" "$WORK/s$k-warm"; run_node "$WORK/s$k-warm" blst "s$k-warm" target "$TGT"; row "$k" warm blst "$S0" "$TGT"
  if (( k % 2 )); then ORDER="blst opt"; else ORDER="opt blst"; fi
  for be in $ORDER; do
    cp -a "$SNAP" "$WORK/s$k-$be"
    run_node "$WORK/s$k-$be" "$be" "s$k-$be" both "$TGT" --pprof --pprofaddr 127.0.0.1 --pprofport 6060; row "$k" measured "$be" "$S0" "$TGT"
    LIVE="$WORK/s$k-$be"
  done
done
python3 -I - "$TSV" <<'PY' | tee "$RUN_ROOT/summary.txt"
import csv,sys,statistics as st
rows=[r for r in csv.DictReader(open(sys.argv[1]),delimiter='\t') if r['role']=='measured']
for be in ('blst','opt'):
    ok=[r for r in rows if r['backend']==be and r['to_target_s']]
    f=lambda k:[float(r[k]) for r in ok if r[k]]
    print(f"{be}: n={len(ok)} to_target_s={f('to_target_s')} cpu_to_target={f('cpu_s_to_target')} to_head_s={f('to_head_s')} cpu_to_head={f('cpu_s_to_head')}")
    for k in ('to_target_s','cpu_s_to_target'):
        v=f(k)
        if v: print(f"   median {k} = {st.median(v):.1f}")
by={}
for r in rows: by.setdefault(r['snapshot'],{})[r['backend']]=r
for k,d in sorted(by.items()):
    if 'blst' in d and 'opt' in d and d['blst']['to_target_s'] and d['opt']['to_target_s']:
        b,a=d['blst'],d['opt']
        print(f"snapshot {k}: to_target blst/opt = {float(b['to_target_s'])/float(a['to_target_s']):.2f}; cpu_to_target blst/opt = {float(b['cpu_s_to_target'])/float(a['cpu_s_to_target']):.2f}")
PY
echo "RECOVERY SNAPSHOT DONE: $TSV"
