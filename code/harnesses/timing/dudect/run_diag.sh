#!/usr/bin/env bash
# Follow-up diagnostics, run serially after run_all.sh has finished (waits for ALL_DONE).
set -uo pipefail
W=$WORK/ct-audit
D=$W/dudect; R=$D/results_diag; mkdir -p $R
ART=$ARTIFACT
CPU=1
until grep -q ALL_DONE $W/logs/dudect_run.log; do sleep 60; done
cd $D
/opt/gcc-13.3/bin/gcc -O2 -std=gnu11 -march=native -Wall -Wextra -isystem $ART/bindings ct_dudect_diag.c \
  $W/build/prod/libavxpos4_vms8.a $ART/libblst.a -lm -o ct_dudect_diag || { echo BUILD_FAILED; exit 1; }
{ date -u '+start %F %T UTC'; echo "pinned_cpu=$CPU no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo) governor_cpu$CPU=$(cat /sys/devices/system/cpu/cpu$CPU/cpufreq/scaling_governor)"; uptime; sha256sum ct_dudect_diag ct_dudect_diag.c $W/build/prod/libavxpos4_vms8.a; } > $R/environment.txt
run() { # tag kernel traces env...
  local tag=$1 k=$2 n=$3; shift 3
  echo "== $tag $k traces=$n $* $(date -u +%T)"
  env TRACES=$n WARMUP=1000 SEED=0xdecafbad12345678 "$@" taskset -c $CPU ./ct_dudect_diag $k > $R/$tag.txt 2>&1
  echo "rc=$? $(grep -E '^(kernel|probe) ' $R/$tag.txt | tail -2 | tr '\n' ' ')"
}
run aa_g1_8   g1_8 1000000 CLASSMODE=1
run aa_g2_8   g2_8 1000000 CLASSMODE=1
run fx1_g1_8  g1_8 1000000 FIXEDSET=1
run probe_g1_8 g1_8 4000000 PROBE=20000
run probe_g2_8 g2_8 2000000 PROBE=20000
run fx1_g2_8  g2_8 1000000 FIXEDSET=1
date -u '+end %F %T UTC' >> $R/environment.txt
echo DIAG_DONE
