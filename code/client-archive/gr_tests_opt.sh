#!/usr/bin/env bash
# Grandine adapter / bls-blst / helper_functions tests with the opt library variant (AVXPOS_LIB=opt).
set -uo pipefail
P=$WORK/port-opt
GR=$GRANDINE
export AVXPOS_ROOT=$ARTIFACT CARGO_NET_RETRY=10 CARGO_NET_GIT_FETCH_WITH_CLI=true
export AVXPOS_LIB=opt
export AVXPOS_OPT_LIB=$P/native/libavxpos4_opt.a
export AVXPOS4_INCLUDE=$P/native/include
export LIBCLANG_PATH=$WORK/survey-clones/deb$HOME/usr/lib/llvm-14/lib
export BINDGEN_EXTRA_CLANG_ARGS="-isystem $WORK/survey-clones/deb$HOME/usr/lib/llvm-14/lib/clang/14.0.0/include"
TLS=(--config 'http.ssl-version.max="tlsv1.2"' --config 'http.ssl-version.min="tlsv1.2"')
cd "$GR" || exit 1
run() { local name=$1; shift; local log=$P/logs/$name; { echo "# date: $(date -Is)"; echo "# rustc: $(rustc --version)"; echo "# env: AVXPOS_LIB=$AVXPOS_LIB AVXPOS_OPT_LIB=$AVXPOS_OPT_LIB AVXPOS4_INCLUDE=$AVXPOS4_INCLUDE"; echo "+ $*"; } > "$log"; "$@" >> "$log" 2>&1; local rc=$?; echo "EXIT_CODE=$rc" >> "$log"; echo "$(date -Is) $name EXIT_CODE=$rc"; return $rc; }
echo "uptime: $(uptime)"
run 20-gr-clean-debug.log cargo clean "${TLS[@]}" --offline -p avxpos_backend -p bls-blst
run 21-gr-test-avxpos_backend-opt.log cargo test "${TLS[@]}" --offline -p avxpos_backend -- --nocapture
run 22-gr-test-bls-blst-avxpos-opt.log cargo test "${TLS[@]}" --offline -p bls-blst --features avxpos -- --nocapture
[ -e consensus-spec-tests ] && { echo "consensus-spec-tests already exists; not touching"; PRE=1; } || { bash $WORK/grandine/scripts/make_dummy_spec_test_dirs.sh; PRE=0; }
run 23-gr-test-helper_functions-avxpos-opt.log cargo test "${TLS[@]}" --offline -p helper_functions --features bls/blst,bls/avxpos multi_verifier
[ "$PRE" = 0 ] && rm -rf consensus-spec-tests && echo "removed dummy consensus-spec-tests"
for d in target/debug/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q 'avxpos4_opt' "$d/output" && { echo "== $d/output"; cat "$d/output"; }; done > $P/logs/24-gr-debug-build-script-output.txt
git status --porcelain > $P/logs/25-gr-git-status-after-tests.txt
echo ALL_DONE
