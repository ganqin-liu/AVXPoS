#!/usr/bin/env bash
# REVISION (2026-11-13) copy of run-20261106/clients-bench-r52/scripts/run_clients_bench_r52.sh.
# Lighthouse + Grandine BLS-boundary microbenchmarks, THREE-WAY: blst / earlier optimized library ("r52": the
# earlier binaries, archive 6189c33c..., kept as an in-session control) / REVISION library ("rev": opt-lib/fi @ 36d61b9,
# archive 3b24c15a..., subset libavxpos4_opt.a, adapters = published anonymous-package patch), Intel i3-1005G1.
# Same protocol as clients-bench/scripts/run_clients_bench.sh (2026-11-07): 5 repetitions, 2000 ms per size,
# sizes 1..512 with 1 signer and 8,32,128 with 16 signers; per repetition blst, avxpos(artifact), r52 for
# signers 1, then the same for signers 16; Lighthouse first (all repetitions), then Grandine; turbo ON.
# Before EVERY process: wait for no foreign benchmark; wait for 1-min load < 0.5 and no heavy process (30 s
# re-checks, 20 min cap, then proceed and record); re-check; ensure no_turbo == 0 (paper's mechanism); record
# conditions. A 2 s sampler runs during the process.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh   # turbo() = the paper mechanism
eval "$(declare -f turbo | sed '1s/^turbo/bench_lib_turbo/')"

R=$WORK
CB=$WORK/clients-bench-r52
COND=$CB/conditions
INDEX=$CB/run-index.tsv
REPS=${REPS:-5}
MS=${MS:-2000}
CLIENTS=${CLIENTS:-"lighthouse grandine"}
BACKENDS=${BACKENDS:-"blst r52 rev"}
SIZES1=1,2,4,8,16,32,64,128,256,512
SIZES16=8,32,128
declare -A BINS=(
  [lighthouse-blst]=$CB/bin/signature_set_bench-blst
  [lighthouse-r52]=$CB/bin/signature_set_bench-avxpos-r52
  [lighthouse-rev]=$CB/bin/signature_set_bench-avxpos-rev
  [grandine-blst]=$CB/bin/multi_verify_bench-blst
  [grandine-r52]=$CB/bin/multi_verify_bench-avxpos-r52
  [grandine-rev]=$CB/bin/multi_verify_bench-avxpos-rev
)
DRIVER_RE='^(/usr/bin/|/bin/)?bash $HOME/(artifactsp2027/run-20261106/prysm-r52/[^ ]*\.sh|inteleval/intel_gobench\.sh|[^ ]*/scripts/run_prysm_go_bls_benchmarks\.sh|artifactsp2027/run-20261106/clients-bench/scripts/run_clients_bench\.sh)'
GO_BENCH_RE='^[^ ]*\.test .*-test\.bench'
CLIENT_BENCH_RE='^[^ ]*(signature_set_bench|multi_verify_bench)'
HEAVY_RE='cargo|rustc|go|gcc|cc1|cc1plus|geth|beacon-chain|lighthouse|grandine|beacon_chain_tests'
export LC_ALL=C

exec 9> "$CB/.run_clients_bench_rev.lock"
if ! flock -n 9; then echo "another run_clients_bench_rev.sh holds the lock; exiting"; exit 1; fi
mkdir -p "$COND" "$CB/results/lighthouse" "$CB/results/grandine"
ts() { date '+%F %T'; }
foreign_bench() { { pgrep -af -- "$DRIVER_RE"; pgrep -af -- "$GO_BENCH_RE"; pgrep -af -- "$CLIENT_BENCH_RE"; } 2>/dev/null | sort -u; }
wait_no_foreign_bench() {
  local waited=0 fb
  while true; do
    fb=$(foreign_bench)
    if [ -z "$fb" ]; then echo "$(ts) no foreign benchmark running (waited ${waited}s)"; return 0; fi
    if [ $((waited % 600)) -eq 0 ]; then echo "$(ts) foreign benchmark running, waiting (waited ${waited}s):"; echo "$fb" | cut -c1-200 | sed 's/^/    /'; fi
    sleep 30; waited=$((waited + 30))
  done
}
wait_idle() {
  local waited=0 load heavy
  while true; do
    load=$(cut -d' ' -f1 /proc/loadavg)
    heavy=$(pgrep -x "$HEAVY_RE" | wc -l)
    if awk -v l="$load" 'BEGIN{exit !(l<0.5)}' && [ "$heavy" -eq 0 ]; then echo "$(ts) idle ok: load=$load heavy=$heavy waited=${waited}s"; return 0; fi
    if [ "$waited" -ge 1200 ]; then echo "$(ts) idle wait timed out after ${waited}s: load=$load heavy=$heavy ($(pgrep -lx "$HEAVY_RE" | tr '\n' ' ')) -> proceeding"; return 0; fi
    sleep 30; waited=$((waited + 30))
  done
}
ensure_turbo_on() {
  local nt; nt=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)
  if [ "$nt" != "0" ]; then
    echo "$(ts) no_turbo=$nt -> requesting turbo ON with the paper's mechanism"
    bench_lib_turbo on >/dev/null
    echo "$(ts) after toggle: no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)"
  else echo "$(ts) turbo state: no_turbo=0 (turbo ON), no toggle needed"; fi
}
conditions() {
  echo "--- conditions[$1] $(ts) ---"
  echo "no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo) intel_pstate=$(cat /sys/devices/system/cpu/intel_pstate/status)"
  for c in /sys/devices/system/cpu/cpu[0-9]*; do
    [ -r "$c/cpufreq/scaling_governor" ] && echo "$(basename "$c") governor=$(cat "$c/cpufreq/scaling_governor") epp=$(cat "$c/cpufreq/energy_performance_preference" 2>/dev/null) cur_khz=$(cat "$c/cpufreq/scaling_cur_freq")"
  done
  echo "loadavg: $(cat /proc/loadavg)"
  echo "MHz: $(grep MHz /proc/cpuinfo | awk '{printf "%s ", $4}')"
  echo "temp_mC: $(cat /sys/class/thermal/thermal_zone*/temp 2>/dev/null | tr '\n' ' ')"
}
sampler() {
  while true; do
    printf '%s %s %s %s %s %s\n' "$(date '+%T')" "$(cut -d' ' -f1 /proc/loadavg)" "$(grep MHz /proc/cpuinfo | awk '{printf "%s ", $4}')" \
      "$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)" "$( { pgrep -f -- "$DRIVER_RE"; pgrep -f -- "$GO_BENCH_RE"; } 2>/dev/null | wc -l)" "$(pgrep -x "$HEAVY_RE" | wc -l)"
    sleep 2
  done >> "$1"
}
run_one() {  # run_one <client> <backend> <signers> <rep>
  local client=$1 backend=$2 signers=$3 rep=$4 bin sizes prefix out label cond smp err rc start end expect
  bin=${BINS[$client-$backend]}
  if [ "$client" = lighthouse ]; then prefix=LIGHTHOUSE; else prefix=GRANDINE; fi
  if [ "$signers" = 1 ]; then sizes=$SIZES1; else sizes=$SIZES16; fi
  if [ "$backend" = blst ]; then expect=blst; else expect=avxpos; fi   # the r52 and rev binaries' compile-time label is also "avxpos"
  out=$CB/results/$client/$backend-signers$signers-run$rep.csv
  label=$client-$backend-signers$signers-run$rep
  cond=$COND/$label.conditions; smp=$COND/$label.samples; err=$COND/$label.stderr
  {
    echo "# $label | backend=$backend (blst = client's blst 0.3.16; r52 = earlier optimized library, archive 6189c33c, port-r52 binary; rev = revision library opt-lib/fi@36d61b9, archive 3b24c15a)"
    wait_no_foreign_bench; wait_idle; wait_no_foreign_bench; ensure_turbo_on; conditions before
    echo "cmd: ${prefix}_BLS_BENCH_MS=$MS ${prefix}_BLS_BENCH_SIZES=$sizes ${prefix}_BLS_BENCH_SIGNERS=$signers $bin > $out"
    echo "binary_sha256: $(sha256sum "$bin" | cut -d' ' -f1)"
  } 2>&1 | tee -a "$cond"
  echo "# time load mhz_cpu0 mhz_cpu1 mhz_cpu2 mhz_cpu3 no_turbo foreign_bench_procs heavy_procs | $label" > "$smp"
  sampler "$smp" & local sp=$!
  start=$(date +%s.%N)
  env "${prefix}_BLS_BENCH_MS=$MS" "${prefix}_BLS_BENCH_SIZES=$sizes" "${prefix}_BLS_BENCH_SIGNERS=$signers" "$bin" > "$out" 2> "$err"
  rc=$?
  end=$(date +%s.%N)
  kill "$sp" 2>/dev/null; wait "$sp" 2>/dev/null
  { conditions after; echo "rc=$rc wall_s=$(awk -v a="$start" -v b="$end" 'BEGIN{printf "%.1f", b-a}') csv_lines=$(wc -l < "$out")"; } >> "$cond" 2>&1
  local nrows bad flags
  nrows=$(($(wc -l < "$out") - 1))
  bad=$(awk -F, -v b="$expect" 'NR>1 && $1!=b' "$out" | wc -l)
  flags=$(awk 'NR>1 { if ($7!="0") t=1; if ($8+0>0) f=1; if ($9+0>0) h=1; n++; s+=($3+$4+$5+$6)/4; if ($2>ml) ml=$2 }
               END { printf "%s\t%.0f\t%s", (t?"turbo_off ":"") (f?"foreign_bench ":"") (h?"heavy_proc":"") , (n?s/n:0), ml }' "$smp")
  [ -z "${flags%%$'\t'*}" ] && flags="clean${flags}"
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$label" "$client" "$backend" "$signers" "$rep" \
    "$(date -d "@${start%.*}" '+%F %T')" "$(date -d "@${end%.*}" '+%F %T')" "$rc" "$nrows" "$bad" "$flags" >> "$INDEX"
  echo "$(ts) done $label rc=$rc rows=$nrows wrong_backend_rows=$bad flags=$(echo "$flags" | tr '\t' ' ')"
}
echo "CLIENTS-BENCH-REV START $(ts) reps=$REPS ms=$MS clients=[$CLIENTS] backends=[$BACKENDS]"
[ -f "$INDEX" ] || printf 'label\tclient\tbackend\tsigners\trep\tstart\tend\trc\trows\twrong_backend_rows\tflags\tmean_mhz\tmax_load\n' > "$INDEX"
for k in "${!BINS[@]}"; do echo "$k $(sha256sum "${BINS[$k]}")"; done | sort
echo "$(ts) waiting for any running benchmark agent to finish before the first process"
wait_no_foreign_bench; ensure_turbo_on
for client in $CLIENTS; do
  echo "########## $client ($(ts)) ##########"
  for rep in $(seq 1 "$REPS"); do
    for signers in 1 16; do
      for backend in $BACKENDS; do run_one "$client" "$backend" "$signers" "$rep"; done
    done
  done
done
echo "$(ts) final turbo state: no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)"
echo "CLIENTS-BENCH-REV DONE $(ts)"
