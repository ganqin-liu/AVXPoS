#!/usr/bin/env bash
# Beacon node for the live windows, built from the revision library (opt-lib/fi HEAD) exactly like the load-harness beacon:
# copy the tree, build the native archive (build_prysm4.py --library-only), apply the published 0002/0003 patches, go build.
set -euo pipefail
export ARTIFACT=$ARTIFACT   # read only (blst sources)
R=$WORK; N=$R/node-T1; W=$N/build-9a12bfa
echo "commit $(git -C $R/opt-lib/fi rev-parse HEAD)"
rsync -a --exclude build --exclude results --exclude .git --exclude __pycache__ $R/opt-lib/fi/ $W/avxpos4/
cd $W/avxpos4; python3 scripts/build_prysm4.py --library-only
bash $R/load-harness/src/build_harness.sh $W/avxpos4 $R/load-harness/src $R/load-harness/patches $W/out beacon
cp $W/out/beacon/prysm-beacon-chain-opt $N/i3/bin-opt/
sha256sum $W/avxpos4/build/go/libavxpos4_vms8.a $N/i3/bin-opt/prysm-beacon-chain-opt
echo BUILD DONE
