#!/usr/bin/env bash
# Zen 5, boost OFF (set by the operator; the script refuses otherwise): (1) front-end stage widths for the
# pre-fix (bench/frontend_bench, 11-13 build) and the fixed library (fi/build/go e6460a8a), ABAB, CPU 2, 2000 iter x 5
# rounds; (2) experiment 7 in full on the rebuilt Prysm test binaries (gates, mainpaths-t32, small t32/8/4; opt and
# blst; medians of five 3 s repetitions). Old exp7 results are preserved as raw/exp7-db7f654.
set -uo pipefail
D=$WORK_ZEN5; cd $D
boost(){ cat /sys/devices/system/cpu/cpufreq/boost; }
[ "$(boost)" = "0" ] || { echo "boost on - refusing"; exit 1; }
echo "ZEN5 BOOSTOFF START $(date)"
waitidle(){ local w=0; while true; do l=$(cut -d' ' -f1 /proc/loadavg); h=$(pgrep -x 'cargo|rustc|go|gcc|cc1|beacon-chain|lighthouse|grandine' | wc -l)
  if awk -v l=$l 'BEGIN{exit !(l<1.0)}' && [ $h -eq 0 ]; then echo "idle ok load=$l waited=${w}s"; return 0; fi
  [ $w -ge 1800 ] && { echo "idle wait timed out load=$l heavy=$h"; return 0; }; sleep 30; w=$((w+30)); done; }
cond(){ echo "--- $1 geth_cpu=$(ps -C geth -o pcpu= | head -1) $(date '+%F %T') boost=$(boost) gov=$(cat /sys/devices/system/cpu/cpu2/cpufreq/scaling_governor) load=$(cat /proc/loadavg) MHz: $(grep MHz /proc/cpuinfo | awk '{s+=$4;n++} END{printf "%.0f avg", s/n}')"; }

# (1) front end
W=$D/raw/frontend-zd; mkdir -p $W
cp -a bench/frontend_bench $W/frontend_bench_old
gcc -O2 -std=gnu11 -march=native -I$D/fi/include -I$D/fi/src -I$D/base-backend/bindings -I$D/bench/sched/src \
  $D/bench/sched/src/frontend_bench.c $D/fi/build/go/libavxpos4_vms8.a $D/base-backend/libblst.a -lm -o $W/frontend_bench_new > $W/build_new.log 2>&1 \
  || { echo "BUILD_FAILED"; head -20 $W/build_new.log; exit 1; }
sha256sum $W/frontend_bench_old $W/frontend_bench_new $D/fi/build/go/libavxpos4_vms8.a > $W/sha256.txt
for v in old new; do $W/frontend_bench_$v --check > $W/check_$v.log 2>&1; echo "check $v rc=$?"; done
for r in 1 2; do for v in old new; do
  [ "$(boost)" = "0" ] || { echo "boost changed - stopping"; exit 1; }
  waitidle > /dev/null; cond $v-r$r >> $W/conditions.txt; mkdir -p $W/$v-r$r/raw
  taskset -c 2 $W/frontend_bench_$v --iter 2000 --rounds 5 > $W/$v-r$r/raw/frontend.csv 2>&1; echo "frontend $v r$r rc=$?"
done; done
echo "FRONTEND DONE $(date)"

# (2) experiment 7
B=$D/build; PROD=$B/prysm-blst-production.test; PKG=$B/prysm-bls-pkg-production.test
BLSTDIR=$D/fi/integration/prysm/crypto/bls/blst
[ -d raw/exp7-db7f654 ] || mv raw/exp7 raw/exp7-db7f654
R=$D/raw/exp7; mkdir -p $R; sha256sum $PROD $PKG > $R/binaries.sha256
bench(){ local label=$1 bin=$2 be=$3 regex=$4 procs=$5; local log=$R/$label-$be.log
  [ "$(boost)" = "0" ] || { echo "boost changed - stopping"; exit 1; }
  waitidle >> $R/$label-$be.conditions; cond before >> $R/$label-$be.conditions
  echo "=== $label / $be GOMAXPROCS=$procs ($(date +%T))"
  ( cd $BLSTDIR && env GOMAXPROCS=$procs PRYSM_BLS_BACKEND=$be $bin -test.run '^$' -test.bench "$regex" -test.benchtime 3s -test.count 5 -test.benchmem -test.v > $log 2>&1 ); local rc=$?
  cond after >> $R/$label-$be.conditions; echo "rc=$rc lines=$(grep -c ns/op $log)"; }
SIX='^Test(PublicKey_Aggregate|AggregateVerify|FastAggregateVerify|Eth2FastAggregateVerify|AggregateVerify_CompressedSignatures|MultipleSignatureVerification)$'
for be in opt blst; do ( cd $BLSTDIR && PRYSM_BLS_BACKEND=$be GOMAXPROCS=32 $PROD -test.run "$SIX" -test.v > $R/gate-six-$be.log 2>&1 ); echo "six/$be rc=$? pass=$(grep -c '^--- PASS' $R/gate-six-$be.log) fail=$(grep -c '^--- FAIL' $R/gate-six-$be.log)"; done
( cd $D/fi/integration/prysm/crypto/bls && PRYSM_BLS_BACKEND=opt GOMAXPROCS=32 $PKG -test.run '^Test' -test.v > $R/gate-pkg-opt.log 2>&1 ); echo "crypto/bls opt rc=$? pass=$(grep -c '^--- PASS' $R/gate-pkg-opt.log) fail=$(grep -c '^--- FAIL' $R/gate-pkg-opt.log)"
if grep -q '^--- FAIL' $R/gate-*.log; then echo "GATE FAILED"; exit 1; fi
for be in blst opt; do bench mainpaths-t32 $PROD $be 'RealVerifyPath_BackendCompare$' 32; done
for t in 32 8 4; do for be in opt blst; do bench small-t$t $PROD $be 'BenchmarkVerifyMultipleSignatures_SmallBatches$' $t; done; done
echo "EXP7 DONE $(date)"
echo "ZEN5 BOOSTOFF DONE $(date) - operator: restore boost to 1"
