#!/usr/bin/env bash
# Experiment 7 (Zen 5): Prysm-boundary results of the revision library (Zen 5 tables, fused G1 pmul4), against
# Prysm's blst backend in the same binary. Paper protocol for Zen 5: boost disabled (set by the operator before this
# script runs; the script refuses otherwise), medians of five 3 s repetitions, GOMAXPROCS=32 unless stated.
# Groups: gate, mainpaths (32 threads), small (32/8/4 threads). A long-running geth node on this host is not counted as a heavy process (it uses about a fifth of one core); it is recorded in the conditions.
set -uo pipefail
D=$WORK_ZEN5; B=$D/build; R=$D/raw/exp7; mkdir -p $R
PROD=$B/prysm-blst-production.test; PKG=$B/prysm-bls-pkg-production.test
BLSTDIR=$D/fi/integration/prysm/crypto/bls/blst
waitidle(){ local w=0; while true; do l=$(cut -d' ' -f1 /proc/loadavg); h=$(pgrep -x 'cargo|rustc|go|gcc|cc1|beacon-chain|lighthouse|grandine' | wc -l)
  if awk -v l=$l 'BEGIN{exit !(l<1.0)}' && [ $h -eq 0 ]; then echo "idle ok load=$l waited=${w}s"; return 0; fi
  [ $w -ge 1800 ] && { echo "idle wait timed out load=$l heavy=$h"; return 0; }; sleep 30; w=$((w+30)); done; }
cond(){ echo "--- $1 geth_cpu=$(ps -C geth -o pcpu= | head -1) $(date '+%F %T') boost=$(cat /sys/devices/system/cpu/cpufreq/boost) gov=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor) load=$(cat /proc/loadavg) MHz: $(grep MHz /proc/cpuinfo | awk '{s+=$4;n++} END{printf "%.0f avg", s/n}')"; }
bench(){ local label=$1 bin=$2 be=$3 regex=$4 procs=$5; local log=$R/$label-$be.log
  waitidle >> $R/$label-$be.conditions; cond before >> $R/$label-$be.conditions
  echo "=== $label / $be GOMAXPROCS=$procs ($(date +%T))"
  ( cd $BLSTDIR && env GOMAXPROCS=$procs PRYSM_BLS_BACKEND=$be $bin -test.run '^$' -test.bench "$regex" -test.benchtime 3s -test.count 5 -test.benchmem -test.v > $log 2>&1 ); local rc=$?
  cond after >> $R/$label-$be.conditions; echo "rc=$rc lines=$(grep -c ns/op $log)"; }
[ "$(cat /sys/devices/system/cpu/cpufreq/boost)" = "0" ] || { echo "boost on - refusing"; exit 1; }
echo "EXP7 START $(date)"
if false; then
SIX='^Test(PublicKey_Aggregate|AggregateVerify|FastAggregateVerify|Eth2FastAggregateVerify|AggregateVerify_CompressedSignatures|MultipleSignatureVerification)$'
for be in opt blst; do ( cd $BLSTDIR && PRYSM_BLS_BACKEND=$be GOMAXPROCS=32 $PROD -test.run "$SIX" -test.v > $R/gate-six-$be.log 2>&1 ); echo "six/$be rc=$? pass=$(grep -c '^--- PASS' $R/gate-six-$be.log) fail=$(grep -c '^--- FAIL' $R/gate-six-$be.log)"; done
( cd $D/fi/integration/prysm/crypto/bls && PRYSM_BLS_BACKEND=opt GOMAXPROCS=32 $PKG -test.run '^Test' -test.v > $R/gate-pkg-opt.log 2>&1 ); echo "crypto/bls opt rc=$? pass=$(grep -c '^--- PASS' $R/gate-pkg-opt.log) fail=$(grep -c '^--- FAIL' $R/gate-pkg-opt.log)"
fi
if grep -q '^--- FAIL' $R/gate-*.log; then echo "GATE FAILED"; exit 1; fi
# mainpaths-t32 / blst completed in the first launch; continue from opt
GROUPS=${GROUPS:-resume}
for be in opt; do bench mainpaths-t32 $PROD $be 'RealVerifyPath_BackendCompare$' 32; done
for t in 32 8 4; do for be in opt blst; do bench small-t$t $PROD $be 'BenchmarkVerifyMultipleSignatures_SmallBatches$' $t; done; done
echo "EXP7 DONE $(date)"
