#!/usr/bin/env bash
# i3 (local host) build — run ONLY when the i3 is otherwise idle (no benchmark workflow running).
# Copies the read-only avxpos4 tree into a work directory, rebuilds the native opt archive ON THE i3
# (scripts/build_prysm4.py --library-only, gcc 13.3 at /opt/gcc-13.3, -mtune=native on the i3),
# applies the two patches, installs the harness tests and builds:
#   i3-work/build/sync-harness.test, p2p-scoring.test, build/beacon/prysm-beacon-chain-opt
set -euo pipefail
LH=$WORK/load-harness
W="${I3_WORK:-$LH/i3-work}"
mkdir -p "$W" "$LH/logs"
rsync -a --exclude build --exclude results --exclude .git --exclude __pycache__ $LIBRARY/ "$W/avxpos4/"
cd "$W/avxpos4"
( time python3 scripts/build_prysm4.py --library-only ) 2>&1 | tee "$LH/logs/i3-01-native-library.log"
bash "$LH/src/build_harness.sh" "$W/avxpos4" "$LH/src" "$LH/patches" "$W/build" beacon 2>&1 | tee "$LH/logs/i3-02-build-harness.log"
"$W/build/beacon/prysm-beacon-chain-opt" --version | tee "$LH/logs/i3-03-beacon-version.log"
sha256sum "$W/build/"*.test "$W/build/beacon/prysm-beacon-chain-opt" "$W/avxpos4/build/go/libavxpos4_vms8.a" | tee "$W/build/i3-build.sha256"
echo "I3 BUILD DONE"
