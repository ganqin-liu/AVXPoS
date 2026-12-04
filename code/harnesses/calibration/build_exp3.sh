#!/usr/bin/env bash
# Experiment 3 build + gates: opt-lib/fi-cal (branch worker-calibration on c7c0737), production test binary, archive
# must equal the paper archive 83e1e0fe (native library unchanged), gofmt/vet, unit + race tests with opt and avx.
set -uo pipefail
R=$WORK; FI=$R/opt-lib/fi-cal; ART=$ARTIFACT
E=$R/exp3; B=$E/build; L=$E/logs; mkdir -p $B $L
say(){ echo "[$(date '+%F %T')] $*"; }
GOENV_I=(env -i HOME="$HOME" USER="$USER" PATH=/usr/local/go/bin:/opt/gcc-13.3/bin:/usr/bin:/bin
  GOTOOLCHAIN=local GOENV=off GOFLAGS= GOAMD64=v1 GOOS=linux GOARCH=amd64 GOEXPERIMENT=
  CGO_ENABLED=1 CC=/opt/gcc-13.3/bin/gcc "CGO_CFLAGS=-O2 -g -D__BLST_PORTABLE__"
  "CGO_CFLAGS_ALLOW=(-m(bmi2|adx|avx512(f|dq|bw|vl|ifma))|-mtune=native|-z|noexecstack|-fwrapv)")
( cd $FI && git log --oneline -1 && git status --short ) > $B/source.txt; cat $B/source.txt
( cd $FI && export ARTIFACT=$ART && python3 scripts/build_prysm4.py --output-dir $B > $L/build-prod.out 2>&1 ); say "build_prysm4 rc=$?"; tail -3 $L/build-prod.out
ARCHIVE=$FI/build/go/libavxpos4_vms8.a; DIGEST=$(sha256sum $ARCHIVE | cut -d' ' -f1); say "archive $DIGEST"
[ "$DIGEST" = 83e1e0fe4cdd228eaef6dd89ab8c8c8d133fcea73c550cd5c9d9cf00c91fe6fd ] || { say "ERROR archive differs from the paper archive"; exit 1; }
[ "$(nm --defined-only $B/prysm-blst-production.test | grep -c "avxpos4_archive_${DIGEST}")" -ge 1 ] && say "marker ok" || { say "ERROR marker"; exit 1; }
cd $FI/integration/prysm
"${GOENV_I[@]}" sh -c 'gofmt -l crypto/bls/blst; go vet ./crypto/bls/blst/ ./crypto/bls/blst/avxbridge/' > $L/vet.log 2>&1; say "gofmt/vet rc=$? $(wc -l < $L/vet.log) lines"; cat $L/vet.log | head
LDFLAGS="-linkmode=external -extldflags=-Wl,--defsym,avxpos4_archive_${DIGEST}=0"
"${GOENV_I[@]}" sh -c "go test -ldflags='$LDFLAGS' -count=1 -run 'TestChooseMAVBatchWorkersCalibrated|TestMAVPlanSizes' ./crypto/bls/blst/avxbridge/" > $L/test-avxbridge.log 2>&1; say "avxbridge tests rc=$?"; tail -2 $L/test-avxbridge.log
for be in opt avx; do
  ( cd crypto/bls/blst && PRYSM_BLS_BACKEND=$be GOMAXPROCS=4 $B/prysm-blst-production.test -test.run 'TestWorkerCalibration_' -test.count 1 -test.v ) > $L/test-cal-$be.log 2>&1; say "calibration tests $be rc=$? $(grep -c -- '--- PASS' $L/test-cal-$be.log) pass $(grep -c -- '--- FAIL' $L/test-cal-$be.log) fail"
done
"${GOENV_I[@]}" sh -c "go test -race -ldflags='$LDFLAGS' -c -o $B/prysm-blst-race.test ./crypto/bls/blst" > $L/build-race.log 2>&1; say "race build rc=$?"
( cd crypto/bls/blst && PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 $B/prysm-blst-race.test -test.run 'TestWorkerCalibration_(Small|TablePreservesVerdicts)' -test.count 1 -test.v ) > $L/test-cal-race.log 2>&1; say "race tests rc=$? races=$(grep -c 'DATA RACE' $L/test-cal-race.log)"
# whole package under calibrate (opt): every existing test with the calibrated policy active
( cd crypto/bls/blst && PRYSM_BLS_BACKEND=opt PRYSM_AVX_BATCH_WORKERS=calibrate GOMAXPROCS=4 $B/prysm-blst-production.test -test.count 1 ) > $L/test-pkg-calibrate.log 2>&1; say "package tests (calibrate) rc=$? $(tail -1 $L/test-pkg-calibrate.log)"
( cd crypto/bls/blst && PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 $B/prysm-blst-production.test -test.count 1 ) > $L/test-pkg-default.log 2>&1; say "package tests (default) rc=$? $(tail -1 $L/test-pkg-default.log)"
sha256sum $B/*.test $ARCHIVE | tee $B/binaries.sha256
say "BUILD EXP3 DONE"
