#!/usr/bin/env bash
# Calibration-method diagnostic on i3 (turbo on, GOMAXPROCS=4): which sample length / warm-up reproduces the sweep's choices.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh
R=$WORK; E=$R/exp3; RAW=$E/raw/diag; mkdir -p $RAW
PROD=$E/build/prysm-blst-production.test
cd $R/opt-lib/fi-cal/integration/prysm/crypto/bls/blst || exit 1
export GOMAXPROCS=4 PRYSM_BLS_BACKEND=opt PRYSM_CAL_SIZES=2,3,4,6,7,8,10,11,12,13,14,15,16,24
turbo on
for rep in 1 2 3; do for v in "2ms 0" "2ms 1" "10ms 1" "20ms 1"; do set -- $v
  wait_idle >/dev/null
  PRYSM_CAL_MIN_SAMPLE=$1 PRYSM_CAL_WARMUP=$2 PRYSM_CAL_REPORT=$RAW/ms$1-w$2-r$rep.json $PROD -test.run 'TestWorkerCalibration_Report$' -test.v > $RAW/ms$1-w$2-r$rep.log 2>&1
  echo "$(date +%T) ms=$1 warmup=$2 rep=$rep rc=$? $(grep -o 'calibration: [^,]*' $RAW/ms$1-w$2-r$rep.log)"
done; done
echo "DIAG DONE"
