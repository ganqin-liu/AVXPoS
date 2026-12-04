#!/usr/bin/env bash
set -euo pipefail

TRACE_ROOT="${TRACE_ROOT:?set TRACE_ROOT to the mainnet-trace deployment directory}"
GETH_BIN="${GETH_BIN:-$TRACE_ROOT/bin/geth}"
GETH_DATADIR="${GETH_DATADIR:-$TRACE_ROOT/data/geth}"
TRACE_BACKEND="${TRACE_BACKEND:-blst}"
TRACE_LABEL="${TRACE_LABEL:-mainnet-default-subnets}"
TRACE_FILE="${TRACE_FILE:-$TRACE_ROOT/traces/${TRACE_BACKEND}-${TRACE_LABEL}.jsonl}"
BEACON_API="${BEACON_API:-http://127.0.0.1:3500}"

echo "Prysm sync status"
curl --fail --silent --show-error "$BEACON_API/eth/v1/node/syncing"
echo

echo "Prysm peer count"
curl --fail --silent --show-error "$BEACON_API/eth/v1/node/peer_count"
echo

if [[ -x "$GETH_BIN" && -S "$GETH_DATADIR/geth.ipc" ]]; then
  echo "Geth sync status"
  "$GETH_BIN" attach "$GETH_DATADIR/geth.ipc" --exec 'eth.syncing'
fi

if [[ -f "$TRACE_FILE" ]]; then
  echo "Trace file"
  stat --format='path=%n bytes=%s modified=%y' "$TRACE_FILE"
  echo "Recent trace events"
  tail -n 3 "$TRACE_FILE"
else
  echo "Trace file not created yet: $TRACE_FILE"
fi
