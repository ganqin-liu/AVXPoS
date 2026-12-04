#!/usr/bin/env bash
# Zen 5 experiment 3, part e: policy benchmark with interleaved repetitions (0007). Rebuild build-cal, gates, 10 calibrations, interleaved policy
# run + blst. Earlier part-b calibrations/policy (round-major, policy reps not interleaved) are kept in raw/exp3/superseded-roundmajor-count5/.
set -uo pipefail
D=$WORK_ZEN5; FI=$D/fi; ART=$D/base-backend; B=$D/build-cal; RAW=$D/raw/exp3; L=$RAW/logs
boost(){ cat /sys/devices/system/cpu/cpufreq/boost; }
say(){ echo "[$(date '+%F %T')] $*"; }
mkdir -p $RAW/superseded-roundmajor-count5; mv $RAW/calib-* $RAW/calib.conditions $RAW/policy-* $RAW/superseded-roundmajor-count5/ 2>/dev/null
[ "$(boost)" = "0" ] || { say "ERROR boost on"; exit 1; }
cd $FI && patch -p1 --forward -s < $D/zdpatch/0007-worker-calibration-policy-abba.patch || { say "ERROR patch 0007"; exit 1; }
AVXPOS4_BUILD_CC=/usr/bin/gcc ARTIFACT=$ART python3 scripts/build_prysm4.py --output-dir $B > $L/build-prod-e.log 2>&1; rc=$?; say "build rc=$rc"
[ $rc = 0 ] || { say "ERROR build"; exit 1; }
A=$(sha256sum $FI/build/go/libavxpos4_vms8.a | cut -d' ' -f1); [ "$A" = e6460a8affdf41416cda28c1f2e502e7b52d446643615bfc041a9379388dfbd9 ] || { say "ERROR archive $A"; exit 1; }
PROD=$B/prysm-blst-production.test; sha256sum $PROD $FI/build/go/libavxpos4_vms8.a > $RAW/binaries-e.sha256
cd $FI/integration/prysm/crypto/bls/blst
for be in opt avx; do PRYSM_BLS_BACKEND=$be GOMAXPROCS=32 $PROD -test.run 'TestWorkerCalibration_' -test.count 1 -test.v > $L/test-cal-e-$be.log 2>&1
  say "calibration tests $be rc=$? pass=$(grep -c -- '--- PASS' $L/test-cal-e-$be.log) fail=$(grep -c -- '--- FAIL' $L/test-cal-e-$be.log)"; done
PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=calibrate GOMAXPROCS=32 $PROD -test.count 1 > $L/test-pkg-calibrate-e.log 2>&1; say "package tests calibrate rc=$? $(tail -1 $L/test-pkg-calibrate-e.log)"
if grep -q -- '--- FAIL' $L/test-*-e*.log; then say "ERROR gate failed"; exit 1; fi
waitidle(){ local w=0; while true; do l=$(cut -d' ' -f1 /proc/loadavg); h=$(pgrep -x 'cargo|rustc|go|gcc|cc1|beacon-chain|lighthouse|grandine' | wc -l)
  if awk -v l=$l 'BEGIN{exit !(l<1.0)}' && [ $h -eq 0 ]; then echo "idle ok load=$l waited=${w}s"; return 0; fi
  [ $w -ge 1800 ] && { echo "idle wait timed out"; return 0; }; sleep 30; w=$((w+30)); done; }
cond(){ echo "--- $1 geth_cpu=$(ps -C geth -o pcpu= | head -1) $(date '+%F %T') boost=$(boost) load=$(cat /proc/loadavg) MHz: $(grep MHz /proc/cpuinfo | awk '{s+=$4;n++} END{printf "%.0f avg", s/n}')"; }
for i in $(seq 1 10); do
  [ "$(boost)" = "0" ] || { say "ERROR boost changed"; exit 1; }
  waitidle > /dev/null; cond calib-$i >> $RAW/calib.conditions
  GOMAXPROCS=32 PRYSM_BLS_BACKEND=opt PRYSM_CAL_REPORT=$RAW/calib-$i.json $PROD -test.run 'TestWorkerCalibration_Report$' -test.v > $RAW/calib-$i.log 2>&1
  say "calib $i rc=$? $(grep -o 'calibration: [^,]*' $RAW/calib-$i.log)"
done
export PRYSM_CAL_POLICY_SIZES=1,2,3,4,6,8,12,16,24,32,48,64,128
for be in opt blst; do
  [ "$(boost)" = "0" ] || { say "ERROR boost changed"; exit 1; }
  waitidle >> $RAW/policy-$be.conditions; cond before >> $RAW/policy-$be.conditions; say "=== policy / $be"
  extra=(); [ $be = opt ] && extra=(PRYSM_AVX_BATCH_WORKERS=calibrate)
  env GOMAXPROCS=32 PRYSM_BLS_BACKEND=$be "${extra[@]}" $PROD -test.run '^$' -test.bench 'BenchmarkVMSPolicy$' -test.benchtime 3s -test.count 1 -test.benchmem -test.v > $RAW/policy-$be.log 2>&1
  say "rc=$? lines=$(grep -c ns/op $RAW/policy-$be.log)"; cond after >> $RAW/policy-$be.conditions
done
say "EXP3 ZEN5 DONE - operator: restore boost to 1"
