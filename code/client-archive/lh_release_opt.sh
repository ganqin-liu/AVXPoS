#!/usr/bin/env bash
# Lighthouse release builds with the opt library variant: bench binary + beacon_chain_tests, then the 15 client-path tests and gdb counts.
set -uo pipefail
P=$WORK/port-opt
D=$WORK/lighthouse/client-path
BIN=$WORK/lighthouse/bin-opt
LH=$LIGHTHOUSE
export AVXPOS_ROOT=$ARTIFACT
export AVXPOS_LIB=opt
export AVXPOS_OPT_LIB=$P/native/libavxpos4_opt.a
export AVXPOS4_INCLUDE=$P/native/include
export LIBCLANG_PATH=$D/libclang/extracted/libclang-18.1.1.data/platlib/clang/native
export BINDGEN_EXTRA_CLANG_ARGS="-isystem $D/libclang/resource-include"
export RUST_BACKTRACE=1
cd "$LH" || exit 1
run() { local name=$1; shift; local log=$P/logs/$name; { echo "# date: $(date -Is)"; echo "# env: AVXPOS_LIB=$AVXPOS_LIB AVXPOS_OPT_LIB=$AVXPOS_OPT_LIB AVXPOS4_INCLUDE=$AVXPOS4_INCLUDE"; echo "+ $*"; } > "$log"; "$@" >> "$log" 2>&1; local rc=$?; echo "EXIT_CODE=$rc" >> "$log"; echo "$(date -Is) $name EXIT_CODE=$rc"; return $rc; }
echo "uptime: $(uptime)"
run 30-lh-clean-release.log cargo clean --release --locked --offline -p avxpos_backend -p bls
if run 31-lh-build-release-avxpos-opt.log cargo build --locked --offline --release -p bls --example signature_set_bench --features avxpos; then
  cp -v target/release/examples/signature_set_bench "$BIN/signature_set_bench-avxpos-opt"
fi
if run 32-lh-build-release-blst.log cargo build --locked --offline --release -p bls --example signature_set_bench --no-default-features --features supranational; then
  cp -v target/release/examples/signature_set_bench "$BIN/signature_set_bench-blst"
fi
sha256sum "$BIN"/* > "$BIN/SHA256SUMS"; cat "$BIN/SHA256SUMS"
nm "$BIN/signature_set_bench-avxpos-opt" | grep -E ' T (avxpos4_vms8_(accumulate|commit|finalverify)|avxpos_lighthouse_[a-z_]+|pairing_finalverify_vec|pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec|avxpos_from_mont_384|from_mont_384)$' > $P/logs/33-lh-bench-opt-nm.txt; cat $P/logs/33-lh-bench-opt-nm.txt
LIGHTHOUSE_BLS_BENCH_SIZES=1,5 LIGHTHOUSE_BLS_BENCH_MS=20 "$BIN/signature_set_bench-avxpos-opt" | cut -d, -f1-3 > $P/logs/34-lh-bench-opt-smoke.txt 2>&1; echo "smoke rc=$?"; cat $P/logs/34-lh-bench-opt-smoke.txt
for d in target/release/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; grep -E 'rustc-link|AVXPOS|avxpos4' "$d/output"; }; done > $P/logs/35-lh-release-build-script-output.txt
# beacon_chain_tests (plain cargo test, no linker workaround)
run 36-lh-beacon-chain-build-opt.log cargo test --release --locked --offline -p beacon_chain --features bls/avxpos --test beacon_chain_tests --no-run --message-format=json-render-diagnostics
TB=$(python3 -I -c '
import json,sys
exe=None
for l in open(sys.argv[1]):
    try: m=json.loads(l)
    except Exception: continue
    if m.get("reason")=="compiler-artifact" and m.get("target",{}).get("name")=="beacon_chain_tests" and m.get("executable"): exe=m["executable"]
print(exe or "")' $P/logs/36-lh-beacon-chain-build-opt.log)
echo "test binary: $TB" | tee $P/logs/37-lh-beacon-chain-test-binary.txt
[ -n "$TB" ] && [ -x "$TB" ] || { echo "no test binary"; exit 1; }
cp -v "$TB" "$P/bin/beacon_chain_tests-avxpos-opt"; sha256sum "$TB" "$P/bin/beacon_chain_tests-avxpos-opt" | tee -a $P/logs/37-lh-beacon-chain-test-binary.txt
nm "$TB" | grep -E ' [TtDd] (avxpos4_vms8_(accumulate|commit|finalverify)|avxpos_lighthouse_[a-z_]+|pairing_finalverify_vec|pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec|avxpos_from_mont_384|avxpos_sgn0_pty_mont_384x?|from_mont_384|sgn0_pty_mont_384x?)$' | sort > $P/logs/38-lh-beacon-chain-nm.txt; cat $P/logs/38-lh-beacon-chain-nm.txt
mapfile -t TESTS < "$D/scripts/tests.txt"
{ echo "# date: $(date -Is)"; echo "+ (cd beacon_node/beacon_chain && $TB --exact ${TESTS[*]})"; } > $P/logs/39-lh-beacon-chain-run-opt.log
( cd "$LH/beacon_node/beacon_chain" && CARGO_MANIFEST_DIR="$LH/beacon_node/beacon_chain" CARGO_PKG_NAME=beacon_chain "$TB" --exact "${TESTS[@]}" ) >> $P/logs/39-lh-beacon-chain-run-opt.log 2>&1; rc=$?; echo "EXIT_CODE=$rc" >> $P/logs/39-lh-beacon-chain-run-opt.log; echo "$(date -Is) 39-lh-beacon-chain-run-opt.log EXIT_CODE=$rc"; grep 'test result' $P/logs/39-lh-beacon-chain-run-opt.log
echo ALL_DONE
