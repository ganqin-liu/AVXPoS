#!/usr/bin/env bash
# Lighthouse adapter + bls tests with the opt library variant (AVXPOS_LIB=opt). Correctness only.
set -uo pipefail
P=$WORK/port-opt
LH=$LIGHTHOUSE
export AVXPOS_ROOT=$ARTIFACT
export AVXPOS_LIB=opt
export AVXPOS_OPT_LIB=$P/native/libavxpos4_opt.a
export AVXPOS4_INCLUDE=$P/native/include
export RUST_BACKTRACE=1
cd "$LH" || exit 1
run() { local name=$1; shift; local log=$P/logs/$name; { echo "# date: $(date -Is)"; echo "# env: AVXPOS_LIB=$AVXPOS_LIB AVXPOS_OPT_LIB=$AVXPOS_OPT_LIB AVXPOS4_INCLUDE=$AVXPOS4_INCLUDE"; echo "+ $*"; } > "$log"; "$@" >> "$log" 2>&1; local rc=$?; echo "EXIT_CODE=$rc" >> "$log"; echo "$(date -Is) $name EXIT_CODE=$rc"; return $rc; }
echo "uptime: $(uptime)"
run 10-lh-clean-debug.log cargo clean --locked --offline -p avxpos_backend -p bls
run 11-lh-test-avxpos_backend-opt.log cargo test --locked --offline -p avxpos_backend
run 12-lh-test-bls-avxpos-opt.log cargo test --locked --offline -p bls --features avxpos
for d in target/debug/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; cat "$d/output"; }; done > $P/logs/13-lh-debug-build-script-output.txt
echo ALL_DONE
