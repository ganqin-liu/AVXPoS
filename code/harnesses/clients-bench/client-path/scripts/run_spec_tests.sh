#!/bin/bash
# consensus-spec-tests v1.7.0-alpha.4 (minimal preset) through Grandine's own spec-test runners.
# Usage: run_spec_tests.sh <avxpos|control> <crate> <build|list|run|run-sig> [extra filters...]
#   crate = transition_functions | fork_choice_control
# Prerequisite: <tree>/consensus-spec-tests/tests -> extracted minimal fixtures (+ empty dummy
# dirs for globs without fixtures; see fill_dummy_spec_globs.py). Only filtered tests run.
set -u
MODE=$1; CRATE=$2; STEP=$3; shift 3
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
case $CRATE in
  transition_functions)
    FILTERS=(_minimal_sanity_consensus_spec_tests_tests_minimal_ _minimal_finality_consensus_spec_tests_tests_minimal_ _minimal_random_consensus_spec_tests_tests_minimal_)
    SIG_FILTERS=(invalid_incorrect_block_sig invalid_incorrect_proposer_index_sig invalid_all_zeroed_sig) ;;
  fork_choice_control)
    FILTERS=(_minimal_on_block_consensus _minimal_ex_ante_consensus _minimal_get_head_consensus _minimal_reorg_consensus _minimal_withholding_consensus _minimal_on_merge_block_consensus _deposit_with_reorg_minimal_consensus extra_tests::)
    SIG_FILTERS=() ;;
  *) echo "bad crate"; exit 2 ;;
esac
[ $# -gt 0 ] && FILTERS=("$@") && SIG_FILTERS=("$@")
echo "+ [$MODE/$CRATE/$STEP] start $(date '+%F %T') rustc=$(rustc --version) features=$FEAT"
T0=$(date +%s)
# fork_choice_control has no direct `bls`/`kzg_utils` dependency, so both are co-selected to apply
# the backend features by cargo feature unification, as the `grandine` binary crate does with its
# default features ["bls/blst", "kzg_utils/blst"] (KZG stays on rust-kzg-blst in both modes).
EXTRA=(); [ "$CRATE" = fork_choice_control ] && EXTRA=(-p bls -p kzg_utils) && FEAT="$FEAT,kzg_utils/blst"
BASE=(cargo test "${TLS[@]}" --offline -p "$CRATE" "${EXTRA[@]}" --features "$FEAT" --lib)
echo "+ command: ${BASE[*]}"
case $STEP in
  build) "${BASE[@]}" --no-run 2>&1; RC=$? ;;
  list) "${BASE[@]}" -- --list "${FILTERS[@]}" 2>&1; RC=$? ;;
  run) AVXPOS_TRACE=1 "${BASE[@]}" -- --nocapture "${FILTERS[@]}" 2>&1; RC=$? ;;
  run-sig) AVXPOS_TRACE=1 "${BASE[@]}" -- --nocapture --test-threads=1 "${SIG_FILTERS[@]}" 2>&1; RC=$? ;;
  *) echo "bad step"; exit 2 ;;
esac
echo "EXIT_CODE=$RC"
echo "+ [$MODE/$CRATE/$STEP] end $(date '+%F %T') elapsed_s=$(( $(date +%s) - T0 ))"
