#!/usr/bin/env bash
set -euo pipefail

TRACE_ROOT="${TRACE_ROOT:?set TRACE_ROOT to the mainnet-trace deployment directory}"
GETH_BIN="${GETH_BIN:-$TRACE_ROOT/bin/geth}"
JWT_SECRET="${JWT_SECRET:-$TRACE_ROOT/jwt.hex}"
GETH_DATADIR="${GETH_DATADIR:-$TRACE_ROOT/data/geth}"
GETH_CACHE_MB="${GETH_CACHE_MB:-16384}"

if [[ ! -x "$GETH_BIN" ]]; then
  echo "Geth binary is not executable: $GETH_BIN" >&2
  exit 2
fi
if [[ ! -s "$JWT_SECRET" ]]; then
  echo "JWT secret is missing or empty: $JWT_SECRET" >&2
  exit 2
fi

mkdir -p "$GETH_DATADIR"

exec "$GETH_BIN" \
  --datadir "$GETH_DATADIR" \
  --syncmode snap \
  --cache "$GETH_CACHE_MB" \
  --authrpc.addr 127.0.0.1 \
  --authrpc.port 8551 \
  --authrpc.vhosts localhost,127.0.0.1 \
  --authrpc.jwtsecret "$JWT_SECRET" \
  --metrics \
  --metrics.addr 127.0.0.1 \
  --metrics.port 6060 \
  "$@"
