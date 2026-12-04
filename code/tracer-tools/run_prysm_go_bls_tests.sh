#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PRYSM_DIR="$ROOT_DIR/prysm-develop"

if [[ ! -d "$PRYSM_DIR" ]]; then
  echo "prysm-develop not found under $ROOT_DIR" >&2
  exit 1
fi

if [[ -n "${GO_BIN:-}" ]]; then
  :
elif [[ -x /usr/local/go/bin/go ]]; then
  GO_BIN=/usr/local/go/bin/go
else
  GO_BIN="$(command -v go || true)"
fi

if [[ -z "${GO_BIN:-}" ]]; then
  echo "go binary not found" >&2
  exit 1
fi

PKG="${PKG:-./crypto/bls/blst}"
BACKEND="${PRYSM_BLS_BACKEND:-avx}"
RUN_REGEX="${RUN_REGEX:-Test(PublicKey_Aggregate|AggregateVerify|FastAggregateVerify|Eth2FastAggregateVerify|AggregateVerify_CompressedSignatures|MultipleSignatureVerification)$}"
COUNT="${COUNT:-1}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out/go-test}"
TEST_BIN="${TEST_BIN:-$OUT_DIR/blst.test}"
CLEAN_CACHE="${CLEAN_CACHE:-1}"
COMPILE_ONLY="${COMPILE_ONLY:-0}"
P1_DBLVEC="${P1_DBLVEC:-}"

mkdir -p "$OUT_DIR"

export CGO_CFLAGS_ALLOW="${CGO_CFLAGS_ALLOW:-.*}"
if [[ -n "$P1_DBLVEC" ]]; then
  if [[ "$P1_DBLVEC" != "0" && "$P1_DBLVEC" != "1" ]]; then
    echo "P1_DBLVEC must be 0 or 1" >&2
    exit 1
  fi
  export CGO_CFLAGS="${CGO_CFLAGS:-} -DPOINTE1_1X_DBLVEC=$P1_DBLVEC"
fi
export PRYSM_BLS_BACKEND="$BACKEND"

echo "root: $ROOT_DIR"
echo "prysm: $PRYSM_DIR"
echo "go: $("$GO_BIN" version)"
echo "package: $PKG"
echo "backend: $PRYSM_BLS_BACKEND"
echo "p1 width-one vector doubling: ${P1_DBLVEC:-default}"
echo "test bin: $TEST_BIN"

cd "$PRYSM_DIR"

if [[ "$CLEAN_CACHE" == "1" ]]; then
  echo "== go clean -cache =="
  "$GO_BIN" clean -cache
fi

echo "== go test -c =="
"$GO_BIN" test -c "$PKG" -o "$TEST_BIN"

if [[ "$COMPILE_ONLY" == "1" ]]; then
  echo "compile only complete"
  exit 0
fi

if [[ "$#" -gt 0 ]]; then
  test_args=("$@")
else
  test_args=(-run "$RUN_REGEX" -count "$COUNT" -v)
fi

echo "== go test ${test_args[*]} =="
"$GO_BIN" test "$PKG" "${test_args[@]}"
