#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"
PRYSM_ROOT="$REPO_ROOT/prysm-develop"

TRACE_ROOT="${TRACE_ROOT:?set TRACE_ROOT to the mainnet-trace deployment directory}"
GO_BIN="${GO_BIN:-/usr/local/go/bin/go}"
OUTPUT_BIN="${OUTPUT_BIN:-$TRACE_ROOT/bin/beacon-chain-trace}"

if [[ -z "${CC_BIN:-}" ]]; then
  if [[ -x /opt/gcc-13.3/bin/gcc ]]; then
    CC_BIN=/opt/gcc-13.3/bin/gcc
  else
    CC_BIN="$(command -v gcc || true)"
  fi
fi

if [[ ! -x "$GO_BIN" ]]; then
  echo "Go binary is not executable: $GO_BIN" >&2
  exit 2
fi
if [[ -z "$CC_BIN" || ! -x "$CC_BIN" ]]; then
  echo "C compiler is not executable: $CC_BIN" >&2
  exit 2
fi

mkdir -p "$(dirname -- "$OUTPUT_BIN")"

echo "Building instrumented Prysm beacon node"
echo "Go: $("$GO_BIN" version)"
echo "C compiler: $("$CC_BIN" --version | head -n 1)"
echo "Output: $OUTPUT_BIN"

cd "$PRYSM_ROOT"
CC="$CC_BIN" \
CGO_ENABLED=1 \
CGO_CFLAGS_ALLOW='.*' \
"$GO_BIN" build -trimpath -o "$OUTPUT_BIN" ./cmd/beacon-chain

"$OUTPUT_BIN" --version
