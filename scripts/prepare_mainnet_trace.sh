#!/usr/bin/env bash
set -euo pipefail

TRACE_ROOT="${TRACE_ROOT:?set TRACE_ROOT to the mainnet-trace deployment directory}"

umask 077
mkdir -p \
  "$TRACE_ROOT/bin" \
  "$TRACE_ROOT/data/geth" \
  "$TRACE_ROOT/data/prysm" \
  "$TRACE_ROOT/logs" \
  "$TRACE_ROOT/traces"

JWT_SECRET="${JWT_SECRET:-$TRACE_ROOT/jwt.hex}"
if [[ ! -s "$JWT_SECRET" ]]; then
  openssl rand -hex 32 >"$JWT_SECRET"
  chmod 600 "$JWT_SECRET"
  echo "Created JWT secret: $JWT_SECRET"
else
  echo "Reusing JWT secret: $JWT_SECRET"
fi

echo "Prepared trace deployment directory: $TRACE_ROOT"
