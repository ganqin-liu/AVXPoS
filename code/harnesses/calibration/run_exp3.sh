#!/usr/bin/env bash
# Experiment 3 on i3 (GOMAXPROCS=4, turbo on = the paper's main-path protocol, bench_lib.sh idle/conditions/MHz):
#  1 exhaustive sweep: every distinct worker plan per size (BenchmarkVMSWorkerSweep), opt, 5 x 3 s
#  2 calibration quality: 10 fresh processes, start-up configuration (TestWorkerCalibration_Report -> JSON)
#  3 end-to-end: BenchmarkVMSPolicy under default / calibrate (opt) and blst, 5 x 3 s
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh
R=$WORK; E=$R/exp3; RAW=$E/raw; mkdir -p $RAW
PROD=$E/build/prysm-blst-production.test
cd $R/opt-lib/fi-cal/integration/prysm/crypto/bls/blst || exit 1
export GOMAXPROCS=4
say(){ echo "[$(date '+%F %T')] $*"; }
GRP=${1:-sweep,calib,policy}
say "EXP3 START groups=$GRP prod=$(sha256sum $PROD | cut -c1-16)"
turbo on
case ",$GRP," in *,sweep,*)
  bench sweep "$PROD" opt 'BenchmarkVMSWorkerSweep$' 5 3s;; esac
case ",$GRP," in *,calib,*)
  for i in $(seq 1 10); do
    wait_idle >/dev/null; conditions "calib-$i" >> $RAW/calib.conditions
    PRYSM_BLS_BACKEND=opt PRYSM_CAL_REPORT=$RAW/calib-$i.json $PROD -test.run 'TestWorkerCalibration_Report$' -test.v > $RAW/calib-$i.log 2>&1
    say "calib $i rc=$? $(grep -o 'calibration: .*' $RAW/calib-$i.log | cut -c1-160)"
  done;; esac
case ",$GRP," in *,policy,*)
  export PRYSM_CAL_POLICY_SIZES=1,2,3,4,6,8,12,16,24,32,48,64,128
  # one opt process started with calibrate: default and calibrated policy interleaved per size
  bench policy "$PROD" opt 'BenchmarkVMSPolicy$' 1 3s PRYSM_AVX_BATCH_WORKERS=calibrate
  bench policy "$PROD" blst 'BenchmarkVMSPolicy$' 1 3s;; esac
say "EXP3 DONE"
