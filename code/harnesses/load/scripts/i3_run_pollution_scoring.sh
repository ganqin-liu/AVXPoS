#!/usr/bin/env bash
# i3 timed runs: pollution matrix (blst, then opt; 20 s cells, GOMAXPROCS=4, NICE=0), analysis, then the
# polluter scoring tests (flood 0 and 1).
# Before each timed run: idle gate (1-min load < 0.5 and no cargo/rustc/go/gcc/geth/beacon-chain/*.test process;
# re-check every 30 s, up to 20 min), turbo ON (no_turbo=0, paper mechanism only if it is not already 0),
# snapshot of no_turbo/governor/EPP/load/MHz before and after, and a 2 s sampler (load, no_turbo, per-CPU MHz)
# during the run. Conditions go to $LH/i3-results/conditions/.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh   # turbo() = the paper mechanism
eval "$(declare -f turbo | sed '1s/^turbo/bench_lib_turbo/')"
LH=$WORK/load-harness
COND=$LH/i3-results/conditions
mkdir -p "$COND" "$LH/i3-results"
SNAP=$COND/snapshots.txt

competing() {  # argv0 basename / go tool binaries; excludes this script's own helpers
  ps -eo pid=,args= | awk -v self=$$ '{ a0=$2; n=split(a0,p,"/"); b=p[n];
    if (b ~ /^(cargo|rustc|go|gcc|cc1|cc1plus|geth)$/ || b ~ /beacon-chain/ || b ~ /\.test$/ || a0 ~ /\/pkg\/tool\/linux_amd64\// ) print $1, a0 }'
}
mhz() { local s=""; for f in /sys/devices/system/cpu/cpu[0-9]*/cpufreq/scaling_cur_freq; do s="$s $(( $(cat "$f") / 1000 ))"; done; echo "${s# }"; }
snapshot() {
  {
    echo "== $1 $(date '+%F %T %Z')"
    echo "uptime: $(uptime)"
    echo "no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)"
    echo "governor: $(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor | sort | uniq -c | tr -s ' \n' ' ')"
    echo "epp: $(cat /sys/devices/system/cpu/cpu*/cpufreq/energy_performance_preference 2>/dev/null | sort | uniq -c | tr -s ' \n' ' ')"
    echo "mhz: $(mhz)"
    echo "competing: $(competing | tr '\n' ';')"
  } >> "$SNAP"
}
idle_gate() {  # $1 = label
  local t0=$(date +%s) load c
  while :; do
    load=$(cut -d' ' -f1 /proc/loadavg); c=$(competing)
    if awk -v l="$load" 'BEGIN{exit !(l<0.5)}' && [[ -z "$c" ]]; then
      echo "$(date '+%F %T') IDLE OK $1 load1=$load waited=$(( $(date +%s)-t0 ))s" | tee -a "$SNAP"; return 0; fi
    if (( $(date +%s) - t0 >= 1200 )); then
      echo "$(date '+%F %T') IDLE TIMEOUT $1 load1=$load competing=[$(echo "$c" | tr '\n' ';')] -- proceeding, flagged" | tee -a "$SNAP"; return 1; fi
    echo "$(date '+%F %T') waiting $1 load1=$load competing=[$(echo "$c" | tr '\n' ';')]"
    sleep 30
  done
}
turbo_on() {
  if [[ "$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)" != 0 ]]; then
    bench_lib_turbo on >/dev/null
    echo "$(date '+%F %T') turbo set ON via intel_pstate/no_turbo" | tee -a "$SNAP"
  else
    echo "$(date '+%F %T') turbo already ON (no_turbo=0), not written" | tee -a "$SNAP"
  fi
}
sampler_start() {  # $1 = csv
  ( echo "epoch_s,load1,no_turbo,mhz_cpu0,mhz_cpu1,mhz_cpu2,mhz_cpu3"
    while :; do echo "$(date +%s.%N | cut -c1-14),$(cut -d' ' -f1 /proc/loadavg),$(cat /sys/devices/system/cpu/intel_pstate/no_turbo),$(mhz | tr ' ' ',')"; sleep 2; done ) > "$1" &
  SAMPLER=$!
}
sampler_stop() { kill "$SAMPLER" 2>/dev/null; wait "$SAMPLER" 2>/dev/null; }
timed() {  # $1 = label, rest = command
  local label=$1; shift
  idle_gate "$label"; turbo_on; snapshot "before $label"
  sampler_start "$COND/$label.samples.csv"
  echo "$(date '+%F %T') START $label"
  "$@"; local rc=$?
  sampler_stop; snapshot "after $label rc=$rc"
  echo "$(date '+%F %T') END $label rc=$rc"
}
export GOMAXPROCS=4 NICE=0
echo "host $(hostname) kernel $(uname -r) cpu: $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2)" | tee -a "$SNAP"
sha256sum "$LH/src/polluter_scoring_test.go" "$LH/i3-work/build/"*.test | tee -a "$SNAP"
for be in blst opt; do
  timed "matrix-$be" bash -c "bash $LH/src/run_pollution_matrix.sh $LH/i3-work/build/sync-harness.test $be $LH/i3-results/matrix 20 2>&1 | tee -a $LH/logs/i3-matrix-$be.log"
done
echo "$(date '+%F %T') analyze"
python3 -I "$LH/src/analyze_pollution.py" --root "$LH/i3-results/matrix" --out "$LH/i3-results/matrix/analysis" 2>&1 | tee "$LH/logs/i3-analyze.log"
python3 -I "$LH/scripts/matrix_tables.py" "$LH/i3-results/matrix/analysis/summary.csv" > "$LH/i3-results/matrix/analysis/report-tables.md" 2>> "$LH/logs/i3-analyze.log"
for flood in 0 1; do
  mkdir -p "$LH/i3-results/scoring-flood$flood"
  timed "scoring-flood$flood" bash -c "POLLUTION_OUT=$LH/i3-results/scoring-flood$flood POLLUTION_FLOOD=$flood GOMAXPROCS=4 $LH/i3-work/build/p2p-scoring.test -test.run '^TestPolluterPeerScoring\$' -test.count=1 -test.v -test.timeout 20m 2>&1 | tee $LH/logs/i3-scoring-flood$flood.log"
done
grep POLLUTER "$LH"/logs/i3-scoring-flood*.log
echo "ALL I3 RUNS DONE $(date '+%F %T')"
