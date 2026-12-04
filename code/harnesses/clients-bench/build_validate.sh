#!/usr/bin/env bash
# Revision (2026-11-13): Lighthouse v8.2.1 and Grandine 2.0.6 adapters rebuilt against the revision library
# (opt-lib/fi @ 36d61b9, archive sha256 3b24c15a...). Copies of both client trees under src/; the adapter files are
# exactly the published anonymous-package patch (AVXPOS_LIB=opt). Mirrors earlier port-r52/scripts/{lh,gr}_{tests,release}_r52.sh.
# CPU heavy: never run concurrently with a timed benchmark.
set -uo pipefail
export PATH=$HOME/.cargo/bin:$PATH
R=$WORK/clients-bench-r52
P=$R/port; BIN=$R/bin; LH=$R/src/lighthouse; GR=$R/src/grandine
RB=$WORK
D=$RB/lighthouse/client-path
AP=$RB/earlier-package/earlier-package/code/client-archive
export AVXPOS_ROOT=$ARTIFACT
export AVXPOS_LIB=opt AVXPOS_OPT_LIB=$P/native/libavxpos4_opt.a AVXPOS4_INCLUDE=$P/native/include
export RUST_BACKTRACE=1 CARGO_NET_RETRY=10 CARGO_NET_GIT_FETCH_WITH_CLI=true
mkdir -p $P/logs $P/bin $BIN
run() { local name=$1; shift; local log=$P/logs/$name; { echo "# date: $(date -Is)"; echo "# rustc: $(rustc --version)"; echo "# env: AVXPOS_LIB=$AVXPOS_LIB AVXPOS_OPT_LIB=$AVXPOS_OPT_LIB AVXPOS4_INCLUDE=$AVXPOS4_INCLUDE"; echo "+ $*"; } > "$log"; "$@" >> "$log" 2>&1; local rc=$?; echo "EXIT_CODE=$rc" >> "$log"; echo "$(date -Is) $name EXIT_CODE=$rc"; return $rc; }
echo "start $(date -Is) uptime: $(uptime)"
{ echo "date: $(date -Is)"; echo "host: $(hostname) $(uname -r)"; grep -m1 'model name' /proc/cpuinfo; echo "gcc (system cc): $(cc --version | head -1)"
  (cd $LH && echo "rustc lighthouse: $(rustc --version) / $(cargo --version)"); (cd $GR && echo "rustc grandine: $(rustc --version)")
  echo "base-backend HEAD: $(git -C $AVXPOS_ROOT rev-parse HEAD) status: [$(git -C $AVXPOS_ROOT status --porcelain | head -3)]"
  echo "opt-lib/fi HEAD: $(git -C $LIBRARY rev-parse HEAD)"
  cat $P/native/SHA256SUMS; } > $P/logs/02-environment.txt

########## Lighthouse (debug tests) ##########
cd "$LH" || exit 1
run 10-lh-clean-debug.log cargo clean --locked --offline -p avxpos_backend -p bls
run 11-lh-test-avxpos_backend-opt.log cargo test --locked --offline -p avxpos_backend
run 12-lh-test-bls-avxpos-opt.log cargo test --locked --offline -p bls --features avxpos
mkdir -p crypto/avxpos_backend/tests; cp $AP/lighthouse-opt_differential.rs crypto/avxpos_backend/tests/opt_differential.rs
run 47-lh-opt-differential-test.log cargo test --locked --offline -p avxpos_backend --test opt_differential -- --nocapture
rm -f crypto/avxpos_backend/tests/opt_differential.rs; rmdir crypto/avxpos_backend/tests 2>/dev/null
for d in target/debug/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; cat "$d/output"; }; done > $P/logs/13-lh-debug-build-script-output.txt

########## Lighthouse (release bench + beacon_chain_tests) ##########
export LIBCLANG_PATH=$D/libclang/extracted/libclang-18.1.1.data/platlib/clang/native
export BINDGEN_EXTRA_CLANG_ARGS="-isystem $D/libclang/resource-include"
run 30-lh-clean-release.log cargo clean --release --locked --offline -p avxpos_backend -p bls
run 31-lh-build-release-avxpos-opt.log cargo build --locked --offline --release -p bls --example signature_set_bench --features avxpos && cp -v target/release/examples/signature_set_bench "$BIN/signature_set_bench-avxpos-rev"
run 32-lh-build-release-blst.log cargo build --locked --offline --release -p bls --example signature_set_bench --no-default-features --features supranational && cp -v target/release/examples/signature_set_bench "$P/bin/signature_set_bench-blst-rebuild"
nm "$BIN/signature_set_bench-avxpos-rev" | grep -E ' T (avxpos4_vms8_(accumulate|commit|finalverify)|avxpos4_vms8_[a-z]+|avxpos_lighthouse_[a-z_]+|pairing_finalverify_vec|pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec|avxpos_from_mont_384|from_mont_384)$' > $P/logs/33-lh-bench-opt-nm.txt; cat $P/logs/33-lh-bench-opt-nm.txt
LIGHTHOUSE_BLS_BENCH_SIZES=1,5 LIGHTHOUSE_BLS_BENCH_MS=20 "$BIN/signature_set_bench-avxpos-rev" | cut -d, -f1-3 > $P/logs/34-lh-bench-opt-smoke.txt 2>&1; echo "smoke rc=$?"; cat $P/logs/34-lh-bench-opt-smoke.txt
for d in target/release/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; grep -E 'rustc-link|AVXPOS|avxpos4' "$d/output"; }; done > $P/logs/35-lh-release-build-script-output.txt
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
if [ -n "$TB" ] && [ -x "$TB" ]; then
  cp -v "$TB" "$P/bin/beacon_chain_tests-avxpos-rev"; sha256sum "$TB" "$P/bin/beacon_chain_tests-avxpos-rev" | tee -a $P/logs/37-lh-beacon-chain-test-binary.txt
  nm "$TB" | grep -E ' [TtDd] (avxpos4_vms8_(accumulate|commit|finalverify)|avxpos4_vms8_[a-z]+|avxpos_lighthouse_[a-z_]+|pairing_finalverify_vec|pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec|avxpos_from_mont_384|avxpos_sgn0_pty_mont_384x?|from_mont_384|sgn0_pty_mont_384x?)$' | sort > $P/logs/38-lh-beacon-chain-nm.txt; cat $P/logs/38-lh-beacon-chain-nm.txt
  mapfile -t TESTS < "$D/scripts/tests.txt"
  { echo "# date: $(date -Is)"; echo "+ (cd beacon_node/beacon_chain && $TB --exact ${TESTS[*]})"; } > $P/logs/39-lh-beacon-chain-run-opt.log
  ( cd "$LH/beacon_node/beacon_chain" && CARGO_MANIFEST_DIR="$LH/beacon_node/beacon_chain" CARGO_PKG_NAME=beacon_chain "$TB" --exact "${TESTS[@]}" ) >> $P/logs/39-lh-beacon-chain-run-opt.log 2>&1; rc=$?
  echo "EXIT_CODE=$rc" >> $P/logs/39-lh-beacon-chain-run-opt.log; echo "$(date -Is) 39 EXIT_CODE=$rc"; grep 'test result' $P/logs/39-lh-beacon-chain-run-opt.log
fi
unset LIBCLANG_PATH BINDGEN_EXTRA_CLANG_ARGS

########## Grandine (debug tests + release bench) ##########
export LIBCLANG_PATH=$WORK/survey-clones/deb$HOME/usr/lib/llvm-14/lib
export BINDGEN_EXTRA_CLANG_ARGS="-isystem $WORK/survey-clones/deb$HOME/usr/lib/llvm-14/lib/clang/14.0.0/include"
TLS=(--config 'http.ssl-version.max="tlsv1.2"' --config 'http.ssl-version.min="tlsv1.2"')
cd "$GR" || exit 1
run 20-gr-clean-debug.log cargo clean "${TLS[@]}" --offline -p avxpos_backend -p bls-blst
run 21-gr-test-avxpos_backend-opt.log cargo test "${TLS[@]}" --offline -p avxpos_backend -- --nocapture
run 22-gr-test-bls-blst-avxpos-opt.log cargo test "${TLS[@]}" --offline -p bls-blst --features avxpos -- --nocapture
[ -e consensus-spec-tests ] && { echo "consensus-spec-tests already exists; not touching"; PRE=1; } || { (cd $GR && bash $WORK/clients-bench-r52/scripts/make_dummy_spec_test_dirs.sh); PRE=0; }
run 23-gr-test-helper_functions-avxpos-opt.log cargo test "${TLS[@]}" --offline -p helper_functions --features bls/blst,bls/avxpos multi_verifier
[ "$PRE" = 0 ] && rm -rf consensus-spec-tests && echo "removed dummy consensus-spec-tests"
for d in target/debug/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; cat "$d/output"; }; done > $P/logs/24-gr-debug-build-script-output.txt
run 40-gr-clean-release.log cargo clean "${TLS[@]}" --offline --release -p avxpos_backend -p bls-blst
run 41-gr-build-release-avxpos-opt.log cargo build "${TLS[@]}" --offline --release -p bls-blst --example multi_verify_bench --features avxpos && cp -v target/release/examples/multi_verify_bench "$BIN/multi_verify_bench-avxpos-rev"
run 42-gr-build-release-blst.log cargo build "${TLS[@]}" --offline --release -p bls-blst --example multi_verify_bench && cp -v target/release/examples/multi_verify_bench "$P/bin/multi_verify_bench-blst-rebuild"
nm "$BIN/multi_verify_bench-avxpos-rev" | grep -E ' T (avxpos4_vms8_(accumulate|commit|finalverify)|avxpos4_vms8_[a-z]+|avxpos_grandine_[a-z_]+|pairing_finalverify_vec|pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec|avxpos_from_mont_384|from_mont_384)$' > $P/logs/43-gr-bench-opt-nm.txt; cat $P/logs/43-gr-bench-opt-nm.txt
GRANDINE_BLS_BENCH_SIZES=1,5 GRANDINE_BLS_BENCH_MS=20 "$BIN/multi_verify_bench-avxpos-rev" | cut -d, -f1-3 > $P/logs/44-gr-bench-opt-smoke.txt 2>&1
GRANDINE_BLS_BENCH_SIZES=3 GRANDINE_BLS_BENCH_MS=20 GRANDINE_BLS_BENCH_SIGNERS=3 "$BIN/multi_verify_bench-avxpos-rev" | cut -d, -f1-3 >> $P/logs/44-gr-bench-opt-smoke.txt 2>&1; cat $P/logs/44-gr-bench-opt-smoke.txt
for d in target/release/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; grep -E 'rustc-link|avxpos4' "$d/output"; }; done > $P/logs/45-gr-release-build-script-output.txt

########## gdb entry counts on the bench binaries (sizes 1,5,17, 2 workers) ##########
sed -e 's/avxpos4_vms8_/avxpos4_vms8_/g' $RB/port-r52/scripts/gdb-count-r52.gdb > $P/gdb-count-opt.gdb
( LIGHTHOUSE_BLS_BENCH_SIZES=1,5,17 LIGHTHOUSE_BLS_BENCH_MS=30 LIGHTHOUSE_AVXPOS_WORKERS=2 gdb -q -batch -x $P/gdb-count-opt.gdb --args "$BIN/signature_set_bench-avxpos-rev" ) > $P/logs/46-lh-bench-opt-gdb-counts.txt 2>&1
( GRANDINE_BLS_BENCH_SIZES=1,5,17 GRANDINE_BLS_BENCH_MS=30 GRANDINE_AVXPOS_WORKERS=2 gdb -q -batch -x $P/gdb-count-opt.gdb --args "$BIN/multi_verify_bench-avxpos-rev" ) > $P/logs/48-gr-bench-opt-gdb-counts.txt 2>&1
########## blst baselines: the earlier prebuilt binaries (identical to clients-bench-r52) ##########
cp -v $RB/lighthouse/bin/signature_set_bench-blst $BIN/signature_set_bench-blst
cp -v $RB/grandine/bin/multi_verify_bench-blst $BIN/multi_verify_bench-blst
cp -v $RB/lighthouse/bin-r52/signature_set_bench-avxpos-r52 $BIN/signature_set_bench-avxpos-r52
cp -v $RB/grandine/bin-r52/multi_verify_bench-avxpos-r52 $BIN/multi_verify_bench-avxpos-r52
( cd $BIN && sha256sum * > SHA256SUMS; cat SHA256SUMS ); sha256sum $P/bin/* | tee $P/logs/49-rebuild-sha256.txt
echo "ALL_DONE $(date -Is)"
