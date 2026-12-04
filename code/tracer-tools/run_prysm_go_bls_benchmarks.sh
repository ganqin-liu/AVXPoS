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
BACKENDS="${BACKENDS:-$BACKEND}"
BENCH_REGEX="${BENCH_REGEX:-Benchmark(FastAggregateVerify_Scale50To500|VerifyMultipleSignatures_Scale50To500|VerifyMultipleSignatures_SmallBatches|FastAggregateVerify_GOMAXPROCS1To32_N512|VerifyMultipleSignatures_GOMAXPROCS1To32_N256|FastAggregateVerify_AVXWorkers1To32_N512|VerifyMultipleSignatures_AVXWorkers1To32_N256|RealVerifyPath_BackendCompare|SingleVerifyAligned)$}"
BENCHTIME="${BENCHTIME:-3s}"
COUNT="${COUNT:-3}"
RUN_REGEX="${RUN_REGEX:-^$}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out/go-bench}"
CLEAN_CACHE="${CLEAN_CACHE:-1}"
COMPILE_FIRST="${COMPILE_FIRST:-1}"
TIMESTAMP="$(date +%Y%m%d-%H%M%S)"
TEST_BIN="${TEST_BIN:-$OUT_DIR/blst-bench.test}"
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

if command -v nproc >/dev/null 2>&1; then
  DEFAULT_PROCS="$(nproc)"
else
  DEFAULT_PROCS=1
fi
export GOMAXPROCS="${GOMAXPROCS:-$DEFAULT_PROCS}"

echo "root: $ROOT_DIR"
echo "prysm: $PRYSM_DIR"
echo "go: $("$GO_BIN" version)"
echo "package: $PKG"
echo "backends: $BACKENDS"
echo "gomaxprocs: $GOMAXPROCS"
echo "p1 width-one vector doubling: ${P1_DBLVEC:-default}"

cd "$PRYSM_DIR"

if [[ "$#" -gt 0 ]]; then
  bench_args=("$@")
else
  bench_args=(-run "$RUN_REGEX" -bench "$BENCH_REGEX" -benchtime "$BENCHTIME" -count "$COUNT" -benchmem -v)
fi

read -r -a backend_list <<< "$BACKENDS"
if [[ "${#backend_list[@]}" -eq 0 ]]; then
  echo "no backends configured" >&2
  exit 1
fi

for backend in "${backend_list[@]}"; do
  export PRYSM_BLS_BACKEND="$backend"
  if [[ -n "${LOG_FILE:-}" && "${#backend_list[@]}" -eq 1 ]]; then
    log_file="$LOG_FILE"
  else
    log_file="$OUT_DIR/bls-bench-$backend-$TIMESTAMP.log"
  fi

  echo "== backend: $PRYSM_BLS_BACKEND =="
  echo "log: $log_file"

  if [[ "$CLEAN_CACHE" == "1" ]]; then
    echo "== go clean -cache =="
    "$GO_BIN" clean -cache
  fi

  if [[ "$COMPILE_FIRST" == "1" ]]; then
    echo "== go test -c =="
    "$GO_BIN" test -c "$PKG" -o "$TEST_BIN"
  fi

  echo "== go test ${bench_args[*]} =="
  "$GO_BIN" test "$PKG" "${bench_args[@]}" | tee "$log_file"
done
