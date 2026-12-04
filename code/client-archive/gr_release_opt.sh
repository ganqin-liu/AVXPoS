#!/usr/bin/env bash
# Grandine release bench binaries: avxpos with the opt variant, plus a blst rebuild for the hash check.
set -uo pipefail
P=$WORK/port-opt
BIN=$WORK/grandine/bin-opt
GR=$GRANDINE
export AVXPOS_ROOT=$ARTIFACT CARGO_NET_RETRY=10 CARGO_NET_GIT_FETCH_WITH_CLI=true
export AVXPOS_LIB=opt
export AVXPOS_OPT_LIB=$P/native/libavxpos4_opt.a
export AVXPOS4_INCLUDE=$P/native/include
TLS=(--config 'http.ssl-version.max="tlsv1.2"' --config 'http.ssl-version.min="tlsv1.2"')
cd "$GR" || exit 1
run() { local name=$1; shift; local log=$P/logs/$name; { echo "# date: $(date -Is)"; echo "# rustc: $(rustc --version)"; echo "# env: AVXPOS_LIB=$AVXPOS_LIB AVXPOS_OPT_LIB=$AVXPOS_OPT_LIB AVXPOS4_INCLUDE=$AVXPOS4_INCLUDE"; echo "+ $*"; } > "$log"; "$@" >> "$log" 2>&1; local rc=$?; echo "EXIT_CODE=$rc" >> "$log"; echo "$(date -Is) $name EXIT_CODE=$rc"; return $rc; }
run 40-gr-clean-release.log cargo clean "${TLS[@]}" --offline --release -p avxpos_backend -p bls-blst
if run 41-gr-build-release-avxpos-opt.log cargo build "${TLS[@]}" --offline --release -p bls-blst --example multi_verify_bench --features avxpos; then
  cp -v target/release/examples/multi_verify_bench "$BIN/multi_verify_bench-avxpos-opt"
fi
if run 42-gr-build-release-blst.log cargo build "${TLS[@]}" --offline --release -p bls-blst --example multi_verify_bench; then
  cp -v target/release/examples/multi_verify_bench "$BIN/multi_verify_bench-blst"
fi
sha256sum "$BIN"/* > "$BIN/SHA256SUMS"; cat "$BIN/SHA256SUMS"
nm "$BIN/multi_verify_bench-avxpos-opt" | grep -E ' T (avxpos4_vms8_(accumulate|commit|finalverify)|avxpos_grandine_[a-z_]+|pairing_finalverify_vec|pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec|avxpos_from_mont_384|from_mont_384)$' > $P/logs/43-gr-bench-opt-nm.txt; cat $P/logs/43-gr-bench-opt-nm.txt
GRANDINE_BLS_BENCH_SIZES=1,5 GRANDINE_BLS_BENCH_MS=20 "$BIN/multi_verify_bench-avxpos-opt" | cut -d, -f1-3 > $P/logs/44-gr-bench-opt-smoke.txt 2>&1; echo "smoke rc=$?"; cat $P/logs/44-gr-bench-opt-smoke.txt
GRANDINE_BLS_BENCH_SIZES=3 GRANDINE_BLS_BENCH_MS=20 GRANDINE_BLS_BENCH_SIGNERS=3 "$BIN/multi_verify_bench-avxpos-opt" | cut -d, -f1-3 >> $P/logs/44-gr-bench-opt-smoke.txt 2>&1; echo "smoke16 rc=$?"
for d in target/release/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; grep -E 'rustc-link|avxpos4' "$d/output"; }; done > $P/logs/45-gr-release-build-script-output.txt
echo ALL_DONE
