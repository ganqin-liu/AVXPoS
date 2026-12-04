#!/bin/bash
# Prepare the Zen 5 working copy: re-point the avxpos4 copy at the Zen 5
# toolchain (same edits as the validation track), install the replay hook
# patch, the harness test and the extractor, and record the resulting diffs.
set -euo pipefail
W=$WORK/replay
A=$W/avxpos4
P=$A/integration/prysm
S=$W/src
mkdir -p $W/logs $W/patches $W/orig
cd $A
if ! grep -q "$W/avxpos-artifact" scripts/build_prysm4.py; then
  for f in Makefile scripts/build_prysm4.py scripts/validate_avxpos4.py; do mkdir -p $W/orig/$(dirname $f); cp -p $f $W/orig/$f; done
  sed -i "s#$ARTIFACT#$W/avxpos-artifact#g" Makefile scripts/build_prysm4.py
  sed -i "s#/opt/gcc-13.3/bin/gcc#/usr/bin/gcc#g; s#/opt/gcc-13.3/bin:##g" Makefile scripts/build_prysm4.py
  sed -i "s#'make', '-j2'#'make', '-j8'#g" scripts/build_prysm4.py scripts/validate_avxpos4.py
  : > $W/patches/0001-zen5-paths.patch
  for f in Makefile scripts/build_prysm4.py scripts/validate_avxpos4.py; do diff -u $W/orig/$f $A/$f >> $W/patches/0001-zen5-paths.patch || true; done
fi
# replay hooks (idempotent) + record the diff against the pristine files
for f in beacon-chain/blockchain/receive_block.go beacon-chain/blockchain/process_block.go beacon-chain/blockchain/forkchoice_update_execution.go beacon-chain/blockchain/head.go; do
  [ -f $W/orig/$f ] || { mkdir -p $W/orig/$(dirname $f); cp -p $P/$f $W/orig/$f; }
done
python3 $S/apply_hooks.py $P
: > $W/patches/0002-replay-hooks.patch
for f in beacon-chain/blockchain/receive_block.go beacon-chain/blockchain/process_block.go beacon-chain/blockchain/forkchoice_update_execution.go beacon-chain/blockchain/head.go; do diff -u $W/orig/$f $P/$f >> $W/patches/0002-replay-hooks.patch || true; done
diff -u /dev/null $P/beacon-chain/blockchain/replay_hooks.go >> $W/patches/0002-replay-hooks.patch || true
cp $S/blockchain/replay_harness_test.go $P/beacon-chain/blockchain/
mkdir -p $P/cmd/replay-extract && cp $S/replay-extract/main.go $P/cmd/replay-extract/main.go
export PATH=/usr/local/go/bin:/usr/bin:/bin
gofmt -l $P/beacon-chain/blockchain/replay_harness_test.go $P/beacon-chain/blockchain/replay_hooks.go $P/cmd/replay-extract/main.go && echo "gofmt clean"
echo "setup done; patches: $(wc -l < $W/patches/0001-zen5-paths.patch) + $(wc -l < $W/patches/0002-replay-hooks.patch) lines"
