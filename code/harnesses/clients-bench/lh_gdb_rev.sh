#!/usr/bin/env bash
# Revision copy of earlier port-r52/scripts/post_bench.sh part (1): gdb entry counts on the UNMODIFIED revision
# Lighthouse beacon_chain_tests binary (port/bin/beacon_chain_tests-avxpos-rev) for the same 3 client-path tests.
set -uo pipefail
CB=$WORK/clients-bench-r52; P=$CB/port; LH=$CB/src/lighthouse
BIN=$P/bin/beacon_chain_tests-avxpos-rev
{
  echo "# date: $(date -Is)"; echo "# binary: $BIN sha256 $(sha256sum $BIN | cut -d' ' -f1)"
  for t in block_verification::invalid_signature_attestation attestation_verification::aggregated_gossip_verification sync_committee_verification::aggregated_gossip_verification; do
    echo "===== BEGIN $t"
    ( cd "$LH/beacon_node/beacon_chain" && CARGO_MANIFEST_DIR="$LH/beacon_node/beacon_chain" CARGO_PKG_NAME=beacon_chain gdb -q -batch -x "$P/gdb-count-opt.gdb" --args "$BIN" --exact "$t" 2>&1 \
      | grep -E "^test |test result|breakpoint already hit|^[0-9]+ +breakpoint|exited|panicked" )
    echo "===== END $t"
  done
} > $P/logs/50-lh-beacon-chain-gdb-opt.log 2>&1
echo "gdb counts done $(date -Is)"
