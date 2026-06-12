#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MAKE_BIN="${MAKE_BIN:-make}"
MAKEFILE="${MAKEFILE:-$ROOT_DIR/makefile}"
BIN="$ROOT_DIR/mavdudect"
OUT="${OUT:-$ROOT_DIR/docs/mav_dudect_report.md}"

export TRACES="${TRACES:-100000}"
export WARMUP="${WARMUP:-1000}"
export N="${N:-8}"
export THRESHOLD="${THRESHOLD:-10.0}"
export SEED="${SEED:-0xdecafbad12345678}"

mkdir -p "$(dirname "$OUT")"

echo "root: $ROOT_DIR"
echo "target: $BIN"
echo "report: $OUT"
echo "TRACES=$TRACES WARMUP=$WARMUP N=$N THRESHOLD=$THRESHOLD SEED=$SEED"

(cd "$ROOT_DIR" && "$MAKE_BIN" -f "$MAKEFILE" mavdudect)

"$BIN" | tee "$OUT"
