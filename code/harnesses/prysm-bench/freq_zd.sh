#!/usr/bin/env bash
# Effective clock of VerifyMultipleSignatures n=1000 (turbo on, GOMAXPROCS=4) for opt and blst, on the revision library.
# Busy-weighted APERF/MPERF frequency (freq_sampler.py) over each 10 s benchmark process; 3 alternating rounds.
# Runs after the window sweep (serialized).
set -uo pipefail
source $WORK/prysm-r52/bench_lib.sh
E=$WORK/exp1-rev; F=$E/freq-zd; mkdir -p $F
PROD=$E/build/prysm-blst-production.test
BLSTDIR=$E/src/fi/integration/prysm/crypto/bls/blst
say(){ echo "[$(date '+%F %T')] $*"; }
say "waiting for window sweep"
until grep -q "WINDOW ZD DONE\|ERROR" $E/window_zd.out 2>/dev/null; do sleep 60; done
while pgrep -f "[s]ched_bench" >/dev/null; do sleep 30; done
turbo on; export GOMAXPROCS=4
for r in 1 2 3; do for be in opt blst; do
  wait_idle; conditions "freq-$be-r$r" >> $F/conditions
  python3 -I $F/freq_sampler.py > $F/$be-r$r.freq & sp=$!
  ( cd $BLSTDIR && PRYSM_BLS_BACKEND=$be $PROD -test.run '^$' -test.bench "RealVerifyPath_BackendCompare\$/backend=$be/MAV/n=1000\$" -test.benchtime 10s -test.count 1 -test.v > $F/$be-r$r.log 2>&1 )
  kill -TERM $sp; wait $sp
  say "$be r$r $(cat $F/$be-r$r.freq) $(grep -o '[0-9]* ns/op' $F/$be-r$r.log)"
done; done
say "FREQ ZD DONE"
