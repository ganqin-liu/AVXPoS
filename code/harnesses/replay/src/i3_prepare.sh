#!/bin/bash
# i3 (local host) preparation for the timing run. Run ONLY when the i3 is quiet
# (no other benchmark workflow). Everything is built from a COPY of the opt tree;
# the native library is rebuilt here (the opt build fingerprints /proc/cpuinfo and
# compiles with -mtune=native, so a Zen 5 archive is never reused).
#   bash i3_prepare.sh            # copy tree, patch, pull inputs from Zen 5, build
set -euo pipefail
SRC=$WORK/replay-harness/src
W=${REPLAY_ROOT:-$WORK/replay-harness/build-replay}
A=$W/avxpos4
P=$A/integration/prysm
mkdir -p $W/logs $W/patches $W/orig $W/inputs $W/results $W/work
# 1. fresh copy of the opt tree (read-only original is never edited or built in place)
rsync -a --delete --exclude build --exclude results --exclude experiments $LIBRARY/ $A/
# 2. toolchain paths: the unpatched scripts already point at /opt/gcc-13.3/bin/gcc, /usr/local/go/bin
#    and ARTIFACT=$ARTIFACT, which exist on the i3 (read-only use).
test -x /opt/gcc-13.3/bin/gcc && test -x /usr/local/go/bin/go
# 3. replay hooks + harness + extractor
for f in beacon-chain/blockchain/receive_block.go beacon-chain/blockchain/process_block.go beacon-chain/blockchain/forkchoice_update_execution.go beacon-chain/blockchain/head.go; do mkdir -p $W/orig/$(dirname $f); cp -p $P/$f $W/orig/$f; done
python3 $SRC/apply_hooks.py $P
: > $W/patches/0002-replay-hooks.patch
for f in beacon-chain/blockchain/receive_block.go beacon-chain/blockchain/process_block.go beacon-chain/blockchain/forkchoice_update_execution.go beacon-chain/blockchain/head.go; do diff -u $W/orig/$f $P/$f >> $W/patches/0002-replay-hooks.patch || true; done
diff -u /dev/null $P/beacon-chain/blockchain/replay_hooks.go >> $W/patches/0002-replay-hooks.patch || true
cp $SRC/blockchain/replay_harness_test.go $P/beacon-chain/blockchain/
mkdir -p $P/cmd/replay-extract && cp $SRC/replay-extract/main.go $P/cmd/replay-extract/main.go
# 4. fixed inputs (same bytes as validated on Zen 5; verify the manifest hash afterwards)
test -L $W/inputs/window  # revision: symlink to the read-only earlier inputs ($WORK/build/replay/inputs/window)
sha256sum $W/inputs/window/manifest.json $W/inputs/window/origin-state.ssz | tee $W/inputs/sha256.txt
# 5. build (native archive rebuilt on this CPU, then the Go test binary)
nice -n 5 python3 $SRC/build_replay.py --avxpos4 $A --output-dir $W/build 2>&1 | tee $W/logs/build.log
python3 -c "import json;r=json.load(open('$W/build/build-replay.json'));print('native profile',r['native_profile_sha256'][:12]);print('\n'.join(l for l in r['tuning_cpu'] if l.startswith('model name')))"
