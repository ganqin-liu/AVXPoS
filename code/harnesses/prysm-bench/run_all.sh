#!/usr/bin/env bash
# Experiment 1 re-run on the revision library (measured Miller grouping and tail widths): every i3 API-level table/figure of the paper, re-measured with the optimized
# implementation (opt) against Prysm's blst backend, plus the C-level API table.
# Protocol = the paper's Intel protocol ($WORK/intel_gobench.sh, intel_cbench.sh) as re-implemented
# for prebuilt binaries in run-20261106/prysm-r52/bench_lib.sh (idle wait, conditions, MHz sampler, turbo).
# Groups: gate, capi (turbo OFF, cycles), mainpaths-noturbo, small-noturbo, then turbo ON: mainpaths, small,
# singleworker1, workers, failurepath.
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh   # wait_idle conditions mhz_sampler bench turbo
E=$WORK/exp1-rev
RAW=$E/raw; mkdir -p $RAW
B=$E/build
PROD=$B/prysm-blst-production.test
PKG=$B/prysm-bls-pkg-production.test
BLSTDIR=$E/src/fi/integration/prysm/crypto/bls/blst
MAIN='RealVerifyPath_BackendCompare$'
SMALL='BenchmarkVerifyMultipleSignatures_SmallBatches$'
SINGLE='Benchmark(FastAggregateVerify_Scale50To500|VerifyMultipleSignatures_Scale50To500)$'
FAIL='BenchmarkSignatureBatchFailurePath$'
GRP=${1:-gate,capi,sched,noturbo,mainpaths,small,singleworker1,workers,failurepath}
echo "EXP1 START $(date) groups=$GRP"

case ",$GRP," in *,gate,*)
  echo "########## correctness gate ##########"
  SIX='^Test(PublicKey_Aggregate|AggregateVerify|FastAggregateVerify|Eth2FastAggregateVerify|AggregateVerify_CompressedSignatures|MultipleSignatureVerification)$'
  for be in opt blst; do
    ( cd $BLSTDIR && PRYSM_BLS_BACKEND=$be GOMAXPROCS=4 $PROD -test.run "$SIX" -test.v > $RAW/gate-six-$be.log 2>&1 )
    echo "six/$be rc=$? pass=$(grep -c '^--- PASS' $RAW/gate-six-$be.log) fail=$(grep -c '^--- FAIL' $RAW/gate-six-$be.log)"
  done
  ( cd $E/src/fi/integration/prysm/crypto/bls && PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 $PKG -test.run '^Test' -test.v > $RAW/gate-pkg-opt.log 2>&1 )
  echo "crypto/bls opt rc=$? pass=$(grep -c '^--- PASS' $RAW/gate-pkg-opt.log) fail=$(grep -c '^--- FAIL' $RAW/gate-pkg-opt.log)"
  if grep -q '^--- FAIL' $RAW/gate-*.log; then echo "GATE FAILED - stopping"; exit 1; fi;; esac

case ",$GRP," in *,capi,*)
  echo "########## C-level API, turbo OFF, pinned to CPU 1, 3 alternating rounds ##########"
  turbo off
  for r in 1 2 3; do
    wait_idle; conditions capi-r$r >> $RAW/capi.conditions
    ( cd $WORK/avxpos3 && taskset -c 1 ./coreverifyalignbench > $RAW/capi-paperbin-r$r.log 2>&1 ); echo "paper binary r$r rc=$?"
    taskset -c 1 $B/bench_capi_opt > $RAW/capi-opt-r$r.log 2>&1; echo "opt bench r$r rc=$?"
  done;; esac

case ",$GRP," in *,sched,*)
  echo "########## Miller grouping n=1..64 (all paths and the revised scheduler), turbo OFF, CPU 1 ##########"
  turbo off; wait_idle; conditions sched >> $RAW/sched.conditions
  SCHED_NMIN=1 SCHED_NMAX=64 SCHED_WINDOW=0 taskset -c 1 $E/sched/sched_bench --iter 1200 --rounds 3 > $RAW/sched.csv 2>&1; echo "sched rc=$?";; esac

case ",$GRP," in *,noturbo,*)
  echo "########## turbo OFF: main paths and small batches ##########"
  turbo off
  for be in blst opt; do bench mainpaths-noturbo "$PROD" $be "$MAIN" 5 3s; done
  for be in opt blst; do bench small-noturbo "$PROD" $be "$SMALL" 5 3s; done;; esac

turbo on
case ",$GRP," in *,mainpaths,*)
  echo "########## main paths, turbo ON ##########"
  for be in blst opt; do bench mainpaths "$PROD" $be "$MAIN" 5 3s; done;; esac
case ",$GRP," in *,small,*)
  echo "########## small VMS batches, turbo ON ##########"
  for be in opt blst; do bench small "$PROD" $be "$SMALL" 5 3s; done;; esac
case ",$GRP," in *,singleworker1,*)
  echo "########## single worker (paper: PRYSM_AVX_BATCH_WORKERS=1 and PRYSM_AVX_AFFINE_AGG_WORKERS=1) ##########"
  bench singleworker1 "$PROD" opt "$SINGLE" 5 3s PRYSM_AVX_BATCH_WORKERS=1 PRYSM_AVX_AFFINE_AGG_WORKERS=1
  bench singleworker1 "$PROD" blst "$SINGLE" 5 3s;; esac
case ",$GRP," in *,workers,*)
  echo "########## FAV n=512 worker sensitivity (PRYSM_AVX_AFFINE_AGG_WORKERS), 5 x 1 s ##########"
  for w in 1 2 3 4 5 6 7 8 12 16 24 32; do
    bench workers-w$w "$PROD" opt 'RealVerifyPath_BackendCompare$/backend=opt/FAV/n=512$' 5 1s PRYSM_AVX_AFFINE_AGG_WORKERS=$w
  done;; esac
case ",$GRP," in *,failurepath,*)
  echo "########## invalid-batch failure path ##########"
  for be in opt blst; do bench failurepath "$PKG" $be "$FAIL" 5 3s; done;; esac
turbo on
echo "EXP1 DONE $(date)"
