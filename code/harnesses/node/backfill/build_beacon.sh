#!/usr/bin/env bash
# Zen 5 beacon for the backfill run: revision library 9a12bfa (git archive from the i3 opt-lib), built on this host.
set -euo pipefail
N=$WORK_ZEN5/node-T2; export ARTIFACT=$WORK_ZEN5/base-backend
cd $N/avxpos4; python3 scripts/build_prysm4.py --library-only
bash $N/harness/lh/src/build_harness.sh $N/avxpos4 $N/harness/lh/src $N/harness/lh/patches $N/out beacon
sha256sum $N/avxpos4/build/go/libavxpos4_vms8.a $N/out/beacon/prysm-beacon-chain-opt
echo BUILD DONE
