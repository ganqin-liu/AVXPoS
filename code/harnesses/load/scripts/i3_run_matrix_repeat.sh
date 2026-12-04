#!/usr/bin/env bash
# Repeat (r2) of the i3 pollution matrix with the same documented command, reverse backend order (opt, then blst)
# to expose order/thermal effects; separate out-root and logs. Same idle gate / turbo / conditions as
# i3_run_pollution_scoring.sh; the 2 s sampler additionally counts foreign heavy processes.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh   # turbo() = the paper mechanism
eval "$(declare -f turbo | sed '1s/^turbo/bench_lib_turbo/')"
LH=$WORK/load-harness
OUTR=$LH/i3-results/matrix-r2
COND=$LH/i3-results/conditions-r2
mkdir -p "$COND"
SNAP=$COND/snapshots.txt
competing() {
  ps -eo pid=,args= | awk '{ a0=$2; n=split(a0,p,"/"); b=p[n];
    if (b ~ /^(cargo|rustc|go|gcc|cc1|cc1plus|geth)$/ || b ~ /beacon-chain/ || b ~ /\.test$/ || a0 ~ /\/pkg\/tool\/linux_amd64\// ) print $1, a0 }'
}
foreign() { competing | grep -v "sync-harness.test" | wc -l; }
mhz() { local s=""; for f in /sys/devices/system/cpu/cpu[0-9]*/cpufreq/scaling_cur_freq; do s="$s $(( $(cat "$f") / 1000 ))"; done; echo "${s# }"; }
snapshot() {
  { echo "== $1 $(date '+%F %T %Z')"; echo "uptime: $(uptime)"
    echo "no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)"
    echo "governor: $(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor | sort | uniq -c | tr -s ' \n' ' ')"
    echo "epp: $(cat /sys/devices/system/cpu/cpu*/cpufreq/energy_performance_preference 2>/dev/null | sort | uniq -c | tr -s ' \n' ' ')"
    echo "mhz: $(mhz)"; echo "competing: $(competing | tr '\n' ';')"; } >> "$SNAP"
}
idle_gate() {
  local t0=$(date +%s) load c
  while :; do
    load=$(cut -d' ' -f1 /proc/loadavg); c=$(competing)
    if awk -v l="$load" 'BEGIN{exit !(l<0.5)}' && [[ -z "$c" ]]; then
      echo "$(date '+%F %T') IDLE OK $1 load1=$load waited=$(( $(date +%s)-t0 ))s" | tee -a "$SNAP"; return 0; fi
    if (( $(date +%s) - t0 >= 1200 )); then
      echo "$(date '+%F %T') IDLE TIMEOUT $1 load1=$load competing=[$(echo "$c" | tr '\n' ';')] -- proceeding, flagged" | tee -a "$SNAP"; return 1; fi
    echo "$(date '+%F %T') waiting $1 load1=$load"
    sleep 30
  done
}
turbo_on() {
  if [[ "$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)" != 0 ]]; then
    bench_lib_turbo on >/dev/null
    echo "$(date '+%F %T') turbo set ON via intel_pstate/no_turbo" | tee -a "$SNAP"
  else echo "$(date '+%F %T') turbo already ON (no_turbo=0), not written" | tee -a "$SNAP"; fi
}
sampler_start() {
  ( echo "epoch_s,load1,no_turbo,mhz_cpu0,mhz_cpu1,mhz_cpu2,mhz_cpu3,foreign_heavy_procs"
    while :; do echo "$(date +%s.%N | cut -c1-14),$(cut -d' ' -f1 /proc/loadavg),$(cat /sys/devices/system/cpu/intel_pstate/no_turbo),$(mhz | tr ' ' ','),$(foreign)"; sleep 2; done ) > "$1" &
  SAMPLER=$!
}
sampler_stop() { kill "$SAMPLER" 2>/dev/null; wait "$SAMPLER" 2>/dev/null; }
export GOMAXPROCS=4 NICE=0
echo "host $(hostname) $(date '+%F %T')" | tee -a "$SNAP"; sha256sum "$LH/i3-work/build/sync-harness.test" | tee -a "$SNAP"
for be in opt blst; do
  idle_gate "matrix-r2-$be"; turbo_on; snapshot "before matrix-r2-$be"
  sampler_start "$COND/matrix-r2-$be.samples.csv"; echo "$(date '+%F %T') START matrix-r2-$be"
  bash "$LH/src/run_pollution_matrix.sh" "$LH/i3-work/build/sync-harness.test" "$be" "$OUTR" 20 2>&1 | tee -a "$LH/logs/i3-matrix-r2-$be.log"
  sampler_stop; snapshot "after matrix-r2-$be"; echo "$(date '+%F %T') END matrix-r2-$be"
done
python3 -I "$LH/src/analyze_pollution.py" --root "$OUTR" --out "$OUTR/analysis" 2>&1 | tee "$LH/logs/i3-analyze-r2.log"
echo "R2 DONE $(date '+%F %T')"
