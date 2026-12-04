#!/usr/bin/env bash
# run_ablation.sh -- AVXPoS earlier: same-adapter ablation (A) and latency
# breakdown (B) at the Prysm VerifyMultipleSignatures boundary, Intel
# i3-1005G1 (2C/4T), opt build.  Specification: B-Q3_C-Q3_ablation/README.md (same directory).
#
# Benchmarks only.  Never builds, never edits any source tree, never touches
# the Zen 5 host.  Every timed run is gated: 1-min load < 0.5 and no foreign
# heavy/benchmark process, re-checked every 30 s for at most 20 min, then it
# proceeds and records the load.  Turbo uses the paper's mechanism and is
# restored to its initial state on exit.
#
# Usage: run_ablation.sh [PHASE ...]
#   default (no new binaries; production opt ELFs only):
#       preflight envarms final pprof cgo pbc noturbo analyze
#   optional no-edit phases:   g1 cap
#   link-time ablation phases (need ./build_wrap.sh outputs first):
#       wrapgate wraparms wrapfinal stages analyze
# Long runs:
#   nohup bash run_ablation.sh > logs/run-$(date +%Y%m%dT%H%M%S).log 2>&1 &
# Tunables (env): REPS=5 BT=3s FINAL_ROUNDS=3 WRAP_FINAL_ROUNDS=2 PPROF_BT=20s PPROF_AVX=0 AVX_ARMS=1
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh   # turbo() = the paper mechanism (sudo password kept there); other helpers are redefined below
eval "$(declare -f turbo | sed '1s/^turbo/bench_lib_turbo/')"

A=$WORK/ablation
RAW=$A/raw; PROF=$A/prof; RES=$A/results; MAN=$RAW/runs.jsonl
P=$WORK/exp1-rev/build/prysm-blst-production.test
P_SHA=2570bc27aa6b8684e30f5ad7363bf9688f74bf128e6179b80b5cdd46e3329098
PT=$WORK/ablation/build/prysm-blst-trace.test
PT_SHA=b0a4481c6c216eba6a78dc2556e1a37511f7185e8ddb63b46651cd02fdaa3c19
PB=$WORK/ablation/build/pb_opt
PB_SHA=54744a2586eaa8537882a3c3a9d1c8f41d336fb47526d0b41bf094202b40ec4d
ARCHIVE_SHA=83e1e0fe4cdd228eaef6dd89ab8c8c8d133fcea73c550cd5c9d9cf00c91fe6fd
X=$A/build/prysm-blst-ablwrap.test; XT=$A/build/prysm-blst-ablwrap-trace.test; S=$A/build/prysm-blst-stagewrap.test
GO=/usr/local/go/bin/go
REPS=${REPS:-5}; BT=${BT:-3s}; FINAL_ROUNDS=${FINAL_ROUNDS:-3}; WRAP_FINAL_ROUNDS=${WRAP_FINAL_ROUNDS:-2}
PPROF_BT=${PPROF_BT:-20s}; PPROF_AVX=${PPROF_AVX:-0}; AVX_ARMS=${AVX_ARMS:-1}
W1=1048576            # PRYSM_AVX_BATCH_WORKERS >= n  => every range holds one item
NT=/sys/devices/system/cpu/intel_pstate/no_turbo

# Public-API VMS set: SmallBatches n in {1,3,4,6,8,16,32}, Attestations (n=128),
# RealVerifyPath MAV n=1000.  Top-level '|' alternates whole slash patterns.
RE_API='VerifyMultipleSignatures_SmallBatches$/^n=(1|3|4|6|8|16|32)$|VerifyMultipleSignatures_Attestations$|RealVerifyPath_BackendCompare$/^backend=[a-z0-9]+$/^MAV$/^n=1000$'
RE_FINAL='BackendFinal$/^workers=4$/^VMS$/^n=(1|3|4|6|8|16|32|128|1024)$'
re_n() {  # regex selecting exactly one VMS size from the public-API set
  case $1 in 128) echo 'VerifyMultipleSignatures_Attestations$';;
             1000) echo 'RealVerifyPath_BackendCompare$/^backend=[a-z0-9]+$/^MAV$/^n=1000$';;
             *) echo "VerifyMultipleSignatures_SmallBatches\$/^n=$1\$";; esac
}

mkdir -p "$RAW" "$PROF" "$RES" "$A/logs"
exec 9>"$A/.run_ablation.lock"
flock -n 9 || { echo "another run_ablation.sh is active"; exit 1; }
say() { echo "[$(date '+%F %T')] $*"; }

INIT_NT=$(cat "$NT")
turbo() {  # turbo on|off  -- the paper's mechanism; the actual state is recorded
  local v=1; [ "$1" = on ] && v=0
  bench_lib_turbo "$1" >/dev/null
  sleep 2
  local now; now=$(cat "$NT")
  say "turbo $1 requested -> no_turbo=$now"
  [ "$now" = "$v" ] || say "WARNING: turbo toggle failed; continuing with no_turbo=$now (recorded per run)"
}
restore_turbo() { [ "$(cat "$NT")" = "$INIT_NT" ] || { [ "$INIT_NT" = 0 ] && turbo on || turbo off; }; }
trap restore_turbo EXIT

foreign_heavy() {  # names of heavy/benchmark processes that are not ours
  { pgrep -x 'cargo|rustc|go|gcc|cc1|cc1plus|collect2|ld|make|geth|beacon-chain|lighthouse|grandine'
    pgrep -f '[p]rysm-[^ ]*\.test|[p]b_r5[02]|[p]b_avx|[s]ignature_set_bench|[m]ulti_verify_bench|[t]13_(e1|e2|fp12|iso|line|sqrt)'
  } 2>/dev/null | sort -u | tr '\n' ' '
}
wait_idle() {  # environment rule: load < 0.5 and no heavy process; 30 s polls; 20 min cap
  local waited=0 load heavy
  while :; do
    load=$(cut -d' ' -f1 /proc/loadavg); heavy=$(foreign_heavy)
    if awk -v l="$load" 'BEGIN{exit !(l<0.5)}' && [ -z "$heavy" ]; then
      echo "idle ok load=$load waited=${waited}s"; return 0; fi
    if [ "$waited" -ge 1200 ]; then
      echo "IDLE TIMEOUT load=$load heavy=[$heavy] waited=${waited}s -- proceeding, recorded"; return 0; fi
    sleep 30; waited=$((waited + 30))
  done
}
conditions() {
  echo "--- conditions[$1] $(date -Is) ---"
  echo "no_turbo=$(cat "$NT") governors=$(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor | tr '\n' ' ')"
  echo "epp=$(cat /sys/devices/system/cpu/cpu*/cpufreq/energy_performance_preference 2>/dev/null | tr '\n' ' ')"
  echo "loadavg=$(cat /proc/loadavg)"
  echo "MHz=$(awk '/MHz/{printf "%s ", $4}' /proc/cpuinfo)"
  echo "temp_mC=$(cat /sys/class/thermal/thermal_zone*/temp 2>/dev/null | tr '\n' ' ')"
  echo "foreign=[$(foreign_heavy)]"
}
mhz_sampler() { while :; do echo "$(date +%T) load=$(cut -d' ' -f1 /proc/loadavg) MHz=$(awk '/MHz/{printf "%s ", $4}' /proc/cpuinfo)"; sleep 20; done >> "$1"; }
sha() { sha256sum "$1" | cut -d' ' -f1; }
record() {  # record KEY=VALUE ... (one JSON object per invocation)
  python3 -I - "$MAN" "$@" <<'PY'
import json, sys
man, *kv = sys.argv[1:]
rec, env = {}, {}
for item in kv:
    k, _, v = item.partition("=")
    if k == "env":
        e, _, val = v.partition("=")
        env[e] = val
    elif k in ("rc", "count"):
        rec[k] = int(v)
    else:
        rec[k] = v
rec["env"] = env
open(man, "a").write(json.dumps(rec) + "\n")
PY
}

XFLAGS=()
GMP=4
bench() {  # bench PHASE LABEL KIND BIN REGEX COUNT BENCHTIME [ENV=VAL ...]; extra go-test flags in XFLAGS
  local phase=$1 label=$2 kind=$3 bin=$4 regex=$5 count=$6 bt=$7; shift 7
  local tag; tag=$(printf '%s' "$label" | tr -c 'A-Za-z0-9._-' '_')
  local dir=$RAW/$phase; mkdir -p "$dir"
  local log=$dir/$tag.log cond=$dir/$tag.cond
  wait_idle >> "$cond"; conditions before >> "$cond"
  mhz_sampler "$dir/$tag.mhz" & local sp=$!
  local t0; t0=$(date -Is)
  say "RUN $phase/$label bin=$(basename "$bin") env=[$*] count=$count bt=$bt ${XFLAGS[*]:-}"
  env -i HOME="$HOME" PATH=/usr/bin:/bin GOMAXPROCS="$GMP" "$@" \
    "$bin" -test.run '^$' -test.bench "$regex" -test.benchtime "$bt" -test.count "$count" \
    -test.benchmem -test.v "${XFLAGS[@]}" > "$log" 2>&1
  local rc=$?
  kill "$sp" 2>/dev/null; wait "$sp" 2>/dev/null
  conditions after >> "$cond"
  local envargs=(); for e in "$@"; do envargs+=("env=$e"); done
  record kind=go phase="$phase" label="$label" binary_kind="$kind" binary="$bin" binary_sha256="$(sha "$bin")" \
    regex="$regex" count="$count" benchtime="$bt" gomaxprocs="$GMP" xflags="${XFLAGS[*]:-}" log="$log" cond="$cond" \
    start="$t0" end="$(date -Is)" rc="$rc" no_turbo="$(cat "$NT")" "${envargs[@]}"
  say "  rc=$rc ns/op-lines=$(grep -c 'ns/op' "$log")"
  return 0
}
gotest() {  # gotest PHASE LABEL BIN RUNREGEX [ENV=VAL ...]  (correctness, not timed)
  local phase=$1 label=$2 bin=$3 re=$4; shift 4
  local dir=$RAW/$phase; mkdir -p "$dir"; local log=$dir/$(printf '%s' "$label" | tr -c 'A-Za-z0-9._-' '_').log
  env -i HOME="$HOME" PATH=/usr/bin:/bin GOMAXPROCS=4 "$@" "$bin" -test.run "$re" -test.count=1 -test.v > "$log" 2>&1
  local rc=$? pass fail
  pass=$(grep -c '^--- PASS' "$log"); fail=$(grep -c '^--- FAIL' "$log")
  local envargs=(); for e in "$@"; do envargs+=("env=$e"); done
  record kind=test phase="$phase" label="$label" binary="$bin" binary_sha256="$(sha "$bin")" run="$re" log="$log" \
    rc="$rc" pass="$pass" fail="$fail" "${envargs[@]}"
  say "  TEST $label rc=$rc pass=$pass fail=$fail"
  return "$rc"
}
pbrun() {  # pbrun PHASE LABEL  -- one pinned pb_opt run (Miller / final exponentiation, TSC ticks)
  local phase=$1 label=$2; local dir=$RAW/$phase; mkdir -p "$dir"
  local log=$dir/$label.log cond=$dir/$label.cond
  wait_idle >> "$cond"; conditions before >> "$cond"
  local t0; t0=$(date -Is)
  taskset -c 1 "$PB" --iter 50 --rounds 1 > "$log" 2>&1; local rc=$?
  conditions after >> "$cond"
  record kind=pb phase="$phase" label="$label" binary="$PB" binary_sha256="$(sha "$PB")" log="$log" cond="$cond" \
    start="$t0" end="$(date -Is)" rc="$rc" no_turbo="$(cat "$NT")" cmd="taskset -c 1 pb_opt --iter 50 --rounds 1"
  say "  pb $label rc=$rc rows=$(grep -c '^PB,' "$log")"
}
need() { [ -x "$1" ] && [ "$(sha "$1")" = "$2" ] || { say "FATAL: $1 missing or sha256 != $2"; exit 2; }; }
need_wrap() {
  [ -f "$A/build/build-wrap.json" ] || { say "FATAL: run ./build_wrap.sh first"; exit 2; }
  local b; for b in "$X" "$XT" "$S"; do
    need "$b" "$(python3 -I -c 'import json,sys;print(json.load(open(sys.argv[1]))["binaries"][sys.argv[2]])' \
                 "$A/build/build-wrap.json" "$(basename "$b")")"; done
}

# ------------------------------------------------------------------ phases
ph_preflight() {
  say "== preflight"
  need "$P" "$P_SHA"; need "$PT" "$PT_SHA"; need "$PB" "$PB_SHA"
  nm --defined-only "$P" | grep -c "avxpos4_archive_$ARCHIVE_SHA" >/dev/null || { say "FATAL: archive marker missing in $P"; exit 2; }
  local d=$RAW/preflight; mkdir -p "$d"
  { echo "date=$(date -Is)"; uname -a; grep -m1 'model name' /proc/cpuinfo; nproc
    echo "go=$($GO version)"; /opt/gcc-13.3/bin/gcc --version | head -1
    echo "initial no_turbo=$INIT_NT"; conditions preflight
    echo "P=$P $P_SHA"; echo "PT=$PT $PT_SHA"; echo "PB=$PB $PB_SHA"
    echo "exp1-rev correctness gate logs (not re-run):"
    grep -H -c '^--- PASS' $WORK/exp1-rev/raw/gate-*.log
  } > "$d/env.txt" 2>&1
  python3 -I "$A/tools/vms_plan.py" > "$RES/plan.md"
  # Go-side plan check at n=128 (no crypto; ~1 s): must match results/plan.md.
  local w
  for w in default 32 $W1 auto 1; do
    local e=(PRYSM_BLS_BACKEND=opt); [ "$w" = default ] || e+=(PRYSM_AVX_BATCH_WORKERS=$w)
    env -i HOME="$HOME" PATH=/usr/bin:/bin GOMAXPROCS=4 "${e[@]}" "$P" -test.run '^$' \
      -test.bench 'BenchmarkAVXSplitPlan_MultipleAggregateVerify$' -test.benchtime 1x -test.v 2>&1 \
      | grep -m1 'MultipleAggregateVerify n=' | sed "s/^/workers=$w: /" >> "$d/plan-check-n128.txt"
  done
  cat "$d/plan-check-n128.txt"
}

ph_envarms() {  # PHASE-SUFFIX (e.g. "" or "-noturbo"); arms on the production ELF
  local ph=envarms$1; say "== $ph"
  bench "$ph" "A1:blst"        production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=blst
  bench "$ph" "A3:opt"        production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt
  bench "$ph" "A2e:opt-W1"    production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=$W1
  bench "$ph" "A2z:opt-Z32"   production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=32
  if [ -z "$1" ] && [ "$AVX_ARMS" = 1 ]; then
    bench "$ph" "A3avx:avx"      production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=avx
    bench "$ph" "A2e48:avx-W1"   production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=avx PRYSM_AVX_BATCH_WORKERS=$W1
    bench "$ph" "A2z48:avx-Z32"  production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=avx PRYSM_AVX_BATCH_WORKERS=32
  fi
  [ -z "$1" ] && bench "$ph" "A3d:opt-driftcheck" production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt
}

ph_avx() {  # avx (paper avx backend) arms only, same phase name as envarms so parse_bench groups them
  local ph=envarms; say "== envarms (avx arms only)"
  bench "$ph" "A3avx:avx"      production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=avx
  bench "$ph" "A2e48:avx-W1"   production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=avx PRYSM_AVX_BATCH_WORKERS=$W1
  bench "$ph" "A2z48:avx-Z32"  production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=avx PRYSM_AVX_BATCH_WORKERS=32
}

ph_final() {  # identical deterministic inputs, blst/avx/opt interleaved in one process
  say "== final"; local r
  for ((r = 0; r < FINAL_ROUNDS; r++)); do
    bench final "F:round$r" production "$P" "$RE_FINAL" 1 1s PRYSM_BLS_BACKEND=opt OPT_BENCH_ROUND=$r
  done
}

ph_pprof() {
  say "== pprof"; local be n
  local sets=("opt:1" "opt:8" "opt:32" "opt:1000" "blst:1" "blst:8" "blst:32" "blst:1000")
  [ "$PPROF_AVX" = 1 ] && sets+=("avx:8" "avx:1000")
  for s in "${sets[@]}"; do
    be=${s%%:*}; n=${s##*:}
    XFLAGS=(-test.cpuprofile "$PROF/cpu-$be-n$n.pprof")
    bench pprof "B:$be-n$n" production "$P" "$(re_n "$n")" 1 "$PPROF_BT" PRYSM_BLS_BACKEND="$be"
  done
  for n in 8 32; do
    XFLAGS=(-test.cpuprofile "$PROF/cpu-optZ32-n$n.pprof")
    bench pprof "B:optZ32-n$n" production "$P" "$(re_n "$n")" 1 "$PPROF_BT" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=32
  done
  XFLAGS=(-test.cpuprofile "$PROF/cpu-optW1-n1000.pprof")
  bench pprof "B:optW1-n1000" production "$P" "$(re_n 1000)" 1 "$PPROF_BT" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=$W1
  for s in opt:8 opt:32 blst:8 blst:32; do
    be=${s%%:*}; n=${s##*:}
    XFLAGS=(-test.trace "$PROF/trace-$be-n$n.out")
    bench pprof "T:$be-n$n" production "$P" "$(re_n "$n")" 1 2s PRYSM_BLS_BACKEND="$be"
  done
  XFLAGS=()
}

ph_cgo() { say "== cgo"; bench cgo "C:noop" production "$P" 'BenchmarkSingleVerifyAligned$/^AVXBridgeCgoNoop$' 5 1s PRYSM_BLS_BACKEND=opt; }

ph_pbc() { say "== pbc$1"; local r; for r in 0 1 2; do pbrun "pbc$1" "pb_opt-r$r"; done; }

ph_noturbo() { say "== noturbo"; turbo off; ph_envarms -noturbo; ph_pbc -noturbo; turbo on; }

ph_g1() {  # optional: single P (no thread-level parallelism in any arm)
  say "== g1"; GMP=1
  bench envarms-g1 "A1:blst"      production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=blst
  bench envarms-g1 "A3:opt"      production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt
  bench envarms-g1 "A2e:opt-W1"  production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=$W1
  bench envarms-g1 "A3s:opt-single-range" production "$P" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=1
  GMP=4
}

ph_cap() {  # optional: worker-cap sweep at small n
  say "== cap"; local w re='VerifyMultipleSignatures_SmallBatches$/^n=(2|3|4|6|8)$'
  bench cap "K:blst" production "$P" "$re" "$REPS" "$BT" PRYSM_BLS_BACKEND=blst
  for w in 1 2 3 4 auto; do
    bench cap "K:opt-w$w" production "$P" "$re" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=$w
  done
}

CAPX_SIZES='(2|3|4|6|8|16|32)'
capx_re() {  # capx_re BACKEND: SmallBatches n in CAPX_SIZES, Attestations (n=128), RealVerifyPath MAV n=1000 for BACKEND
  echo "VerifyMultipleSignatures_SmallBatches\$/^n=$CAPX_SIZES\$|VerifyMultipleSignatures_Attestations\$|RealVerifyPath_BackendCompare\$/^backend=$1\$/^MAV\$/^n=1000\$"
}
capx_arms() {  # capx_arms PHASE COUNT BENCHTIME: blst, then opt with 1/2/3/4/auto workers and the width-one plan
  local ph=$1 cnt=$2 bt=$3 w lab
  bench "$ph" "K:blst" production "$P" "$(capx_re blst)" "$cnt" "$bt" PRYSM_BLS_BACKEND=blst
  for w in 1 2 3 4 auto "$W1"; do
    lab=$w; [ "$w" = "$W1" ] && lab=W1
    bench "$ph" "K:opt-w$lab" production "$P" "$(capx_re opt)" "$cnt" "$bt" PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=$w
  done
}
ph_capq() {  # supplementary (2026-11-10): quick calibration sweep (count 1, 0.5 s): what a start-up calibration would measure
  say "== capq"; capx_arms capq 1 0.5s
}
ph_capx() {  # supplementary (2026-11-10): full worker-cap sweep at every public-API size
  say "== capx"; capx_arms capx "$REPS" "$BT"
}

ph_g1x() {  # supplementary (2026-11-08): same-ELF link-time arms at GOMAXPROCS=1 (one range, no thread parallelism)
  say "== g1x"; need_wrap; GMP=1
  bench wraparms-g1 "X1:blst"            ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=blst
  bench wraparms-g1 "X3:opt-native"     ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=native
  bench wraparms-g1 "X2p:opt-width1"    ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=width1
  bench wraparms-g1 "X4:opt-blstkernel" ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=blst
  GMP=4
}

ph_w3() {  # supplementary (2026-11-08): adapter arms on Prysm/blst's 3-worker budget (prysm blst/init.go: SetMaxProcs(GOMAXPROCS-1))
  say "== w3"; need_wrap
  bench wraparms "X4w3:blstkernel-w3"  ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=blst PRYSM_AVX_BATCH_WORKERS=3
  bench wraparms "X2pw3:width1-w3"     ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=width1 PRYSM_AVX_BATCH_WORKERS=3
  bench wraparms "X3w3:native-w3"      ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=native PRYSM_AVX_BATCH_WORKERS=3
}

ph_stages2() {  # supplementary (2026-11-08): stage timers at the remaining ablation sizes
  say "== stages2"; need_wrap
  local spec mode plan n it be extra
  for spec in opt:native:default:3:1600 opt:native:default:4:1600 opt:native:default:6:1200 opt:native:default:16:800 \
              opt:native:default:128:160 opt:width1:default:16:600 opt:width1:default:128:80 \
              blst:native:default:3:1000 blst:native:default:4:1000 blst:native:default:6:600 blst:native:default:8:600 \
              blst:native:default:16:320 blst:native:default:128:48; do
    IFS=: read -r be mode plan n it <<< "$spec"
    extra=(); [ "$plan" = Z32 ] && extra=(PRYSM_AVX_BATCH_WORKERS=32)
    local lab="S:$be-$mode-$plan-n$n"; local out=$RAW/stages/$(printf '%s' "$lab" | tr -c 'A-Za-z0-9._-' '_').csv
    mkdir -p "$RAW/stages"; rm -f "$out"
    bench stages "$lab" stagewrap "$S" "$(re_n "$n")" 1 "${it}x" PRYSM_BLS_BACKEND="$be" ABL_VMS_KERNEL="$mode" \
      ABL_STAGE_OUT="$out" ABL_STAGE_EVERY=$(( it / 8 > 0 ? it / 8 : 1 )) "${extra[@]}"
  done
}

ph_wrapnoturbo() {  # supplementary (2026-11-08): the four same-ELF arms at turbo OFF (fixed 1.2 GHz; no AVX-512 license / thermal effects)
  say "== wrapnoturbo"; need_wrap; turbo off
  bench wraparms-noturbo "X1:blst"            ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=blst
  bench wraparms-noturbo "X4:opt-blstkernel" ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=blst
  bench wraparms-noturbo "X2p:opt-width1"    ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=width1
  bench wraparms-noturbo "X3:opt-native"     ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=native
  turbo on
}

ph_wrapgate() {  # correctness + routing proof of the link-time ELFs (not timed)
  say "== wrapgate"; need_wrap
  local d=$RAW/wrapgate; mkdir -p "$d"; local bad=0 m
  [ -z "$(foreign_heavy)" ] || say "WARNING: foreign heavy process present: $(foreign_heavy)"
  # Negative control: an unknown mode must abort inside the wrapper (proves it is on the call path).
  env -i HOME="$HOME" PATH=/usr/bin:/bin GOMAXPROCS=4 PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=bogus \
    "$X" -test.run '^TestMultipleSignatureVerification$' -test.count=1 > "$d/negative-control.log" 2>&1
  if grep -q 'ABLWRAP FATAL unknown ABL_VMS_KERNEL=bogus' "$d/negative-control.log"; then say "  negative control ok"
  else say "  NEGATIVE CONTROL FAILED: wrapper not on the VMS path"; bad=1; fi
  local six='Test(PublicKey_Aggregate|AggregateVerify|FastAggregateVerify|Eth2FastAggregateVerify|AggregateVerify_CompressedSignatures|MultipleSignatureVerification)$'
  # VMS-path tests are fatal in every mode.  The full suite is fatal only for
  # native: in blst mode AggregateVerify contexts are also committed/finalized
  # by BLST (opt_commit/opt_finalverify are shared), which the VMS arms never use.
  local vms='^(TestOptDifferentialLateReject|TestOptContextLifetime|TestOptParallelFailureReuse|TestOptColdConcurrency|TestOptContracts|TestMultipleSignatureVerification)$'
  for m in native width1 blst; do
    gotest wrapgate "XT-vms-$m" "$XT" "$vms" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=$m || bad=1
    if [ "$m" = native ]; then
      gotest wrapgate "XT-TestOpt-$m" "$XT" '^TestOpt' PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=$m || bad=1
      gotest wrapgate "X-six-$m" "$X" "$six" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=$m || bad=1
    else
      gotest wrapgate "XT-TestOpt-$m-info" "$XT" '^TestOpt' PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=$m || say "  (informational) full TestOpt suite not clean in mode $m"
      gotest wrapgate "X-six-$m-info" "$X" "$six" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=$m || say "  (informational) six tests not clean in mode $m"
    fi
    grep -q "ABLWRAP pid=[0-9]* mode=$m" "$RAW/wrapgate/XT-vms-$m.log" || { say "  banner mode=$m missing"; bad=1; }
    # Routing proof: n=32 = 4 ranges of 8 at GOMAXPROCS=4.
    local snap=$d/route-$m.csv; rm -f "$snap"
    env -i HOME="$HOME" PATH=/usr/bin:/bin GOMAXPROCS=4 PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=$m \
      ABL_STAGE_OUT="$snap" ABL_STAGE_EVERY=8 "$S" -test.run '^$' -test.bench "$(re_n 32)" -test.benchtime 48x \
      -test.count 1 > "$d/route-$m.log" 2>&1
    python3 -I - "$snap" "$m" <<'PY' || bad=1
import sys
path, mode = sys.argv[1:]
lines = [l.rstrip("\n").split(",") for l in open(path) if l.startswith(("ABLHDR", "ABLSNAP"))]
hdr = lines[0][2:]; a = dict(zip(hdr, map(int, lines[1][2:]))); b = dict(zip(hdr, map(int, lines[-1][2:])))
d = {k: b[k] - a[k] for k in hdr}; v = d["verifies"]
per = lambda k: d[k] / v
got = dict(ranges=per("acc_calls"), items=per("acc_items"), miller_n=per("avxpos4_miller_loop_n@acc_calls"),
           blst_items=per("blst_pairing_chk_n_mul_n_aggr_pk_in_g1@acc_calls"), hash1=per("avxpos4_hash_to_g2_1x@acc_calls"),
           hash8=per("avxpos4_hash_to_g2_8x@acc_calls"), fexp=per("avxpos4_fp12_finalverify@fin_calls"))
want = {"native": dict(ranges=4, items=32, miller_n=4, blst_items=0, hash1=0, hash8=4, fexp=1),
        "width1": dict(ranges=4, items=32, miller_n=32, blst_items=0, hash1=32, hash8=0, fexp=1),
        "blst":   dict(ranges=4, items=32, miller_n=0, blst_items=32, hash1=0, hash8=0, fexp=0)}[mode]
ok = all(abs(got[k] - want[k]) < 1e-9 for k in want)
print(f"route {mode}: {'ok' if ok else 'MISMATCH'} got={got} want={want}")
sys.exit(0 if ok else 1)
PY
  done
  [ "$bad" = 0 ] || { say "WRAPGATE FAILED -- do not run wraparms/wrapfinal/stages; see B-Q3_C-Q3_ablation/README.md fallback"; exit 3; }
  say "wrapgate passed"
}

ph_wraparms() {  # arms 2p / 4 (+ plan variants) on the link-time ELF, same protocol as envarms
  local ph=wraparms$1; say "== $ph"; need_wrap
  bench "$ph" "X3:opt-native"       ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=native
  bench "$ph" "X2p:opt-width1"      ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=width1
  bench "$ph" "X4:opt-blstkernel"   ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=blst
  bench "$ph" "X4e:blstkernel-W1"    ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=blst PRYSM_AVX_BATCH_WORKERS=$W1
  bench "$ph" "X4z:blstkernel-Z32"   ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=blst PRYSM_AVX_BATCH_WORKERS=32
  bench "$ph" "X1:blst"              ablwrap "$X" "$RE_API" "$REPS" "$BT" PRYSM_BLS_BACKEND=blst
}

ph_wrapfinal() {  # identical inputs in-process: leaf opt = arm of the mode, leaf blst = arm 1, leaf avx = avx
  say "== wrapfinal"; need_wrap; local r m
  for ((r = 0; r < WRAP_FINAL_ROUNDS; r++)); do
    for m in native width1 blst; do
      bench wrapfinal "XF:$m-round$r" ablwrap "$X" "$RE_FINAL" 1 1s PRYSM_BLS_BACKEND=opt ABL_VMS_KERNEL=$m OPT_BENCH_ROUND=$r
    done
  done
}

ph_stages() {  # per-stage native timing (B), stage-timing ELF; iterations fixed per n
  say "== stages"; need_wrap
  local spec mode plan n it be extra
  for spec in opt:native:default:1:2000 opt:native:default:8:1000 opt:native:default:32:400 opt:native:default:1000:24 \
              opt:width1:default:8:1000 opt:width1:default:32:400 opt:width1:default:1000:16 \
              opt:native:Z32:8:1000 opt:native:Z32:32:400 opt:blst:default:8:400 opt:blst:default:32:200 \
              blst:native:default:1:1000 blst:native:default:32:200 blst:native:default:1000:12; do
    IFS=: read -r be mode plan n it <<< "$spec"
    extra=(); [ "$plan" = Z32 ] && extra=(PRYSM_AVX_BATCH_WORKERS=32)
    local lab="S:$be-$mode-$plan-n$n"; local out=$RAW/stages/$(printf '%s' "$lab" | tr -c 'A-Za-z0-9._-' '_').csv
    mkdir -p "$RAW/stages"; rm -f "$out"
    bench stages "$lab" stagewrap "$S" "$(re_n "$n")" 1 "${it}x" PRYSM_BLS_BACKEND="$be" ABL_VMS_KERNEL="$mode" \
      ABL_STAGE_OUT="$out" ABL_STAGE_EVERY=$(( it / 8 > 0 ? it / 8 : 1 )) "${extra[@]}"
  done
}

ph_analyze() {  # CPU-light post-processing; never concurrent with a timed run of ours
  say "== analyze"
  [ -z "$(foreign_heavy)" ] || say "note: foreign process active during analysis: $(foreign_heavy)"
  nice -n 19 python3 -I "$A/tools/parse_bench.py" > "$RES/parse.log" 2>&1; say "  tables -> $RES/tables.md"
  python3 -I - "$MAN" > "$RES/analysis-jobs.txt" <<'PY'
import json, re, sys
for l in open(sys.argv[1]):
    r = json.loads(l)
    if r.get("kind") != "go":
        continue
    x = r.get("xflags", "")
    m = re.search(r"-test\.(cpuprofile|trace) (\S+)", x)
    ops = None
    for line in open(r["log"], errors="replace"):
        mm = re.match(r"^Benchmark\S+\s+(\d+)\s+([\d.]+) ns/op", line.strip())
        if mm:
            ops, nsop = int(mm[1]), float(mm[2])
    if m and ops:
        print(m[1], m[2], r["binary"], ops, r["label"])
    if r["phase"] == "stages" and ops:
        print("stages", r["env"]["ABL_STAGE_OUT"], r["binary"], nsop, r["label"])
PY
  local kind file bin ops label
  : > "$RES/pprof.md"; : > "$RES/stages.md"; : > "$RES/sched.md"
  while read -r kind file bin ops label; do
    case $kind in
      cpuprofile)
        nice -n 19 python3 -I "$A/tools/pprof_buckets.py" "$bin" "$file" --ops "$ops" --label "$label" \
          --json "${file%.pprof}.buckets.json" >> "$RES/pprof.md" 2>&1
        nice -n 19 "$GO" tool pprof -top -nodecount=40 "$bin" "$file" > "${file%.pprof}.top.txt" 2>&1
        nice -n 19 "$GO" tool pprof -peek 'runtime\.cgocall$' "$bin" "$file" > "${file%.pprof}.peek-cgocall.txt" 2>&1 ;;
      trace)
        nice -n 19 "$GO" tool trace -pprof=sched "$file" > "${file%.out}.sched.pprof" 2>/dev/null
        { echo "## $label: scheduler latency (runnable->running), ops=$ops"; echo '```'
          nice -n 19 "$GO" tool pprof -top -nodecount=15 "${file%.out}.sched.pprof" 2>&1 | head -25; echo '```'; echo; } >> "$RES/sched.md" ;;
      stages)
        nice -n 19 python3 -I "$A/tools/stage_report.py" "$file" --nsop "$ops" --label "$label" \
          --json "${file%.csv}.json" >> "$RES/stages.md" 2>&1 ;;
    esac
  done < "$RES/analysis-jobs.txt"
  say "  pprof -> $RES/pprof.md ; sched -> $RES/sched.md ; stages -> $RES/stages.md"
}

# ------------------------------------------------------------------ driver
PHASES=("$@"); [ ${#PHASES[@]} -gt 0 ] || PHASES=(preflight envarms final pprof cgo pbc noturbo analyze)
say "run_ablation start phases=[${PHASES[*]}] initial no_turbo=$INIT_NT"
turbo on
for ph in "${PHASES[@]}"; do
  case $ph in
    preflight) ph_preflight;; envarms) ph_envarms "";; final) ph_final;; pprof) ph_pprof;; cgo) ph_cgo;;
    pbc) ph_pbc "";; noturbo) ph_noturbo;; avx) ph_avx;; g1) ph_g1;; cap) ph_cap;; capq) ph_capq;; capx) ph_capx;; g1x) ph_g1x;; w3) ph_w3;; stages2) ph_stages2;; wrapnoturbo) ph_wrapnoturbo;;
    wrapgate) ph_wrapgate;; wraparms) ph_wraparms "";; wrapfinal) ph_wrapfinal;; stages) ph_stages;;
    analyze) ph_analyze;;
    *) say "unknown phase $ph"; exit 1;;
  esac
done
say "run_ablation done"
