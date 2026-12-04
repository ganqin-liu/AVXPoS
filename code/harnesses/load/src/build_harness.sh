#!/bin/bash
# Build the two harness test binaries (and optionally the beacon-chain node binary)
# from a COPY of the AVXPoS 4.0 opt integration tree, with the patches applied.
#   usage: build_harness.sh <avxpos4-copy-root> <harness-src-dir> <patches-dir> <out-dir> [beacon]
# Environment mirrors scripts/build_prysm4.py (environment()); the native archive
# must already exist (python3 scripts/build_prysm4.py --library-only).
set -euo pipefail
A=$(readlink -f "$1"); SRC=$(readlink -f "$2"); PATCHES=$(readlink -f "$3"); OUT=$(readlink -f -m "$4"); BEACON="${5:-}"
P=$A/integration/prysm
mkdir -p "$OUT"
for p in 0002-flush-interval-env.patch 0003-trace-queue-wait-fields.patch; do
  if patch -p1 -d "$P" --dry-run -R -s -f < "$PATCHES/$p" >/dev/null 2>&1; then echo "already applied: $p"
  else patch -p1 -d "$P" < "$PATCHES/$p"; fi
done
cp "$SRC/pollution_harness_test.go" "$P/beacon-chain/sync/"
cp "$SRC/polluter_scoring_test.go" "$P/beacon-chain/p2p/"
GCC=$(python3 -c "import re;print(re.search(r\"^GCC = '([^']+)'\", open('$A/scripts/build_prysm4.py').read(), re.M).group(1))")
export PATH="/usr/local/go/bin:$(dirname "$GCC"):/usr/bin:/bin" GOTOOLCHAIN=local GOENV=off GOFLAGS= GOAMD64=v1 GOOS=linux GOARCH=amd64 GOEXPERIMENT= \
  CGO_ENABLED=1 CC="$GCC" CGO_CFLAGS='-O2 -g -D__BLST_PORTABLE__' \
  CGO_CFLAGS_ALLOW='(-m(bmi2|adx|avx512(f|dq|bw|vl|ifma))|-mtune=native|-z|noexecstack|-fwrapv)'
ARCHIVE=$A/build/go/libavxpos4_vms8.a
[[ -f "$ARCHIVE" ]] || { echo "native archive missing: $ARCHIVE (run build_prysm4.py --library-only)"; exit 2; }
DIGEST=$(sha256sum "$ARCHIVE" | cut -d' ' -f1)
LDFLAGS="-linkmode=external -extldflags=-Wl,--defsym,avxpos4_archive_${DIGEST}=0"
cd "$P"
echo "go: $(go version)  cc: $($GCC --version | head -1)  archive: $DIGEST"
test -z "$(gofmt -l beacon-chain/sync/pollution_harness_test.go beacon-chain/p2p/polluter_scoring_test.go beacon-chain/sync/batch_verifier.go crypto/bls/trace/trace.go)"
( time go test -c -o "$OUT/sync-harness.test" -ldflags="$LDFLAGS" ./beacon-chain/sync ) 2>&1
( time go test -c -o "$OUT/p2p-scoring.test" -ldflags="$LDFLAGS" ./beacon-chain/p2p ) 2>&1
for b in sync-harness.test p2p-scoring.test; do
  count=$(nm --defined-only "$OUT/$b" | grep -c "avxpos4_archive_$DIGEST" || true)   # grep -c reads all input (no SIGPIPE under pipefail)
  [[ "$count" -ge 1 ]] || { echo "link marker missing in $b"; exit 3; }
done
if [[ "$BEACON" == beacon ]]; then
  ( cd "$A" && time python3 scripts/build_prysm4.py --beacon --skip-library --output-dir "$OUT/beacon" ) 2>&1
fi
sha256sum "$OUT"/*.test "$ARCHIVE" > "$OUT/build.sha256"; cat "$OUT/build.sha256"
echo BUILD DONE
