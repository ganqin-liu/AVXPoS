#!/bin/bash
# Client-path validation of the AVXPoS backend in Grandine 2.0.6 (correctness only, no timing).
# Usage: run_client_path_tests.sh <avxpos|control> <build|run>
#   avxpos : --features bls/avxpos  (implies bls/blst; AVXPoS branch compiled in)
#   control: --features bls/blst    (unpatched multi_verify body; blst only)
# The temporary test file is copied into factory/tests/ by the caller (see CLIENT-PATH.md).
set -u
MODE=$1; STEP=$2
cd $WORK/clients-bench-r52/src/grandine || exit 1
export AVXPOS_ROOT=$ARTIFACT CARGO_NET_RETRY=10 CARGO_NET_GIT_FETCH_WITH_CLI=true
export LIBCLANG_PATH=$WORK/survey-clones/deb$HOME/usr/lib/llvm-14/lib
export BINDGEN_EXTRA_CLANG_ARGS="-isystem $WORK/survey-clones/deb$HOME/usr/lib/llvm-14/lib/clang/14.0.0/include"
TLS=(--config 'http.ssl-version.max="tlsv1.2"' --config 'http.ssl-version.min="tlsv1.2"')
case $MODE in
  avxpos) FEAT=bls/avxpos ;;
  control) FEAT=bls/blst ;;
  *) echo "bad mode"; exit 2 ;;
esac
echo "+ [$MODE/$STEP] start $(date '+%F %T') rustc=$(rustc --version) features=$FEAT"
T0=$(date +%s)
if [ "$STEP" = build ]; then
  cargo test "${TLS[@]}" --offline -p factory --features "$FEAT" --test avxpos_client_path --no-run 2>&1
  RC=$?
else
  AVXPOS_TRACE=1 cargo test "${TLS[@]}" --offline -p factory --features "$FEAT" --test avxpos_client_path -- --nocapture --test-threads=1 2>&1
  RC=$?
fi
echo "EXIT_CODE=$RC"
echo "+ [$MODE/$STEP] end $(date '+%F %T') elapsed_s=$(( $(date +%s) - T0 ))"
