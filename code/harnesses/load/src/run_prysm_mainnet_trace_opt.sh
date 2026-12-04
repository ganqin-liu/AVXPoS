#!/usr/bin/env bash
set -euo pipefail

TRACE_ROOT="${TRACE_ROOT:?set TRACE_ROOT to the mainnet-trace deployment directory}"
CHECKPOINT_SYNC_URL="${CHECKPOINT_SYNC_URL:?set CHECKPOINT_SYNC_URL to a verified mainnet checkpoint provider}"
BEACON_BIN="${BEACON_BIN:-$TRACE_ROOT/bin/beacon-chain-trace}"
JWT_SECRET="${JWT_SECRET:-$TRACE_ROOT/jwt.hex}"
PRYSM_DATADIR="${PRYSM_DATADIR:-$TRACE_ROOT/data/prysm}"
EXECUTION_ENDPOINT="${EXECUTION_ENDPOINT:-http://127.0.0.1:8551}"
TRACE_BACKEND="${TRACE_BACKEND:-blst}"
TRACE_LABEL="${TRACE_LABEL:-mainnet-default-subnets}"
TRACE_FILE="${TRACE_FILE:-$TRACE_ROOT/traces/${TRACE_BACKEND}-${TRACE_LABEL}.jsonl}"
TRACE_BUFFER="${TRACE_BUFFER:-65536}"
TRACE_FLUSH_INTERVAL="${TRACE_FLUSH_INTERVAL:-1s}"

case "$TRACE_BACKEND" in
  blst|avx|opt) ;;
  *)
    echo "TRACE_BACKEND must be blst, avx or opt, got: $TRACE_BACKEND" >&2
    exit 2
    ;;
esac

if [[ ! -x "$BEACON_BIN" ]]; then
  echo "Instrumented beacon binary is not executable: $BEACON_BIN" >&2
  exit 2
fi
if [[ ! -s "$JWT_SECRET" ]]; then
  echo "JWT secret is missing or empty: $JWT_SECRET" >&2
  exit 2
fi

mkdir -p "$PRYSM_DATADIR" "$(dirname -- "$TRACE_FILE")"

echo "Backend: $TRACE_BACKEND"
echo "Trace: $TRACE_FILE"
echo "Checkpoint provider: $CHECKPOINT_SYNC_URL"
echo "Primary traces should use Prysm's default subnet policy."

export PRYSM_BLS_BACKEND="$TRACE_BACKEND"
export PRYSM_BLS_TRACE_FILE="$TRACE_FILE"
export PRYSM_BLS_TRACE_BUFFER="$TRACE_BUFFER"
export PRYSM_BLS_TRACE_FLUSH_INTERVAL="$TRACE_FLUSH_INTERVAL"

exec "$BEACON_BIN" \
  --mainnet \
  --accept-terms-of-use \
  --datadir "$PRYSM_DATADIR" \
  --execution-endpoint "$EXECUTION_ENDPOINT" \
  --jwt-secret "$JWT_SECRET" \
  --checkpoint-sync-url "$CHECKPOINT_SYNC_URL" \
  --grpc-gateway-host 127.0.0.1 \
  --grpc-gateway-port 3500 \
  --monitoring-host 127.0.0.1 \
  --monitoring-port 8080 \
  "$@"
