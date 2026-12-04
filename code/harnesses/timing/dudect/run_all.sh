#!/usr/bin/env bash
# Serial dudect campaign on the Intel i3 host, pinned to one logical CPU. No system settings are changed.
set -uo pipefail
W=$WORK/ct-audit
D=$W/dudect; R=$D/results; mkdir -p $R
CPU=${CPU:-1}
cd $D
{
  date -u '+start %F %T UTC'
  echo "host=$(hostname) kernel=$(uname -r)"
  LC_ALL=C lscpu | grep -E 'Model name|^CPU\(s\)|Thread|Core\(s\)|max MHz|min MHz'
  echo "pinned_cpu=$CPU siblings=$(cat /sys/devices/system/cpu/cpu$CPU/topology/thread_siblings_list)"
  echo "intel_pstate/status=$(cat /sys/devices/system/cpu/intel_pstate/status) no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo)"
  for c in 0 1 2 3; do echo "cpu$c governor=$(cat /sys/devices/system/cpu/cpu$c/cpufreq/scaling_governor) epp=$(cat /sys/devices/system/cpu/cpu$c/cpufreq/energy_performance_preference 2>/dev/null)"; done
  uptime
  sha256sum ct_dudect ct_dudect.c $W/build/prod/libavxpos4_vms8.a
} > $R/environment.txt 2>&1
run() { # kernel traces seed
  local k=$1 n=$2 seed=$3 tag=${4:-}
  echo "== $k traces=$n seed=$seed $(date -u +%T)"
  TRACES=$n WARMUP=1000 SEED=$seed RAW=$R/raw_${k}${tag}.bin taskset -c $CPU ./ct_dudect $k > $R/${k}${tag}.txt 2>&1
  echo "rc=$? $(grep max_abs_t $R/${k}${tag}.txt)"
}
SEED=0xdecafbad12345678
for k in g1_8 g1_4 g1_2 g1_1 g2_8 g2_4 g2_2 g2_1; do run $k 1000000 $SEED; done
run vms8 200000 $SEED
run ctrl_varlen 100000 $SEED
# Independent replicate of the primary 8-lane G1 kernel with another seed.
run g1_8 1000000 0x0123456789abcdef _seed2
date -u '+end %F %T UTC' >> $R/environment.txt
uptime >> $R/environment.txt
echo ALL_DONE
