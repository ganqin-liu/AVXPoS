#!/usr/bin/env bash
# Revision copy of earlier port-r52/scripts/gr_clientpath_r52.sh: Grandine client-path layers A/B/C (factory client-path
# test, consensus-spec-tests transition_functions incl. signature cases, fork_choice_control) with the REVISION library
# (AVXPOS_LIB=opt, libavxpos4_opt.a from archive 3b24c15a...), on the COPY of the Grandine tree (src/grandine).
# Helper scripts are copies of earlier grandine/client-path/scripts with the tree path repointed; spec fixtures are a
# copy of earlier spec-tests/v1.7.0-alpha.4 (dummy glob dirs are created in the copy only). Correctness only.
set -uo pipefail
R=$WORK; CB=$WORK/clients-bench-r52
P=$CB/port; G=$R/grandine; GR=$CB/src/grandine; L=$P/logs; CP=$CB/client-path
export AVXPOS_LIB=opt AVXPOS_OPT_LIB=$P/native/libavxpos4_opt.a AVXPOS4_INCLUDE=$P/native/include
TLS=(--config 'http.ssl-version.max="tlsv1.2"' --config 'http.ssl-version.min="tlsv1.2"')
. $HOME/.cargo/env; command -v cargo rustc || exit 1
mkdir -p $CP/scripts
for f in run_client_path_tests.sh run_spec_tests.sh instrument.py summarize_traces.sh fill_dummy_spec_globs.py; do
  sed "s#$GRANDINE#$GR#g" $G/client-path/scripts/$f > $CP/scripts/$f; done
cp $G/client-path/avxpos_client_path.rs $CP/
[ -d $CP/spec-tests/v1.7.0-alpha.4 ] || { mkdir -p $CP/spec-tests && cp -a $R/spec-tests/v1.7.0-alpha.4 $CP/spec-tests/; }
cd "$GR" || exit 1
step() { local name=$1; shift; { echo "# date: $(date -Is)"; echo "# env: AVXPOS_LIB=$AVXPOS_LIB AVXPOS_OPT_LIB=$AVXPOS_OPT_LIB"; echo "+ $*"; } > "$L/$name"; "$@" >> "$L/$name" 2>&1; local rc=$?; echo "SCRIPT_RC=$rc" >> "$L/$name"; echo "$(date -Is) $name rc=$rc $(grep -m1 -oE "EXIT_CODE=[0-9]+" "$L/$name") $(grep -m1 -oE 'test result: [^;]*; [0-9]+ failed' "$L/$name")"; }
echo "start $(date -Is)"
( cd $P/native && sha256sum -c SHA256SUMS ) || { echo "archive hash mismatch"; exit 1; }
[ -e consensus-spec-tests ] || [ -e factory/tests ] && { echo "temp dirs already present; abort"; exit 1; }
git status --porcelain > $L/60-gr-cp-git-status-before.txt
git diff HEAD | sha256sum > $L/60-gr-cp-diff-sha-before.txt
mkdir consensus-spec-tests && ln -s $CP/spec-tests/v1.7.0-alpha.4/tests consensus-spec-tests/tests
python3 -I $CP/scripts/fill_dummy_spec_globs.py $CP/spec-tests/v1.7.0-alpha.4 kzg_utils/src bls/src transition_functions/src fork_choice_control/src > $L/60-gr-cp-dummy-dirs.log 2>&1
mkdir factory/tests && cp $CP/avxpos_client_path.rs factory/tests/
python3 -I $CP/scripts/instrument.py > $L/60-gr-cp-instrument.log 2>&1 || { echo "instrument failed"; exit 1; }
cargo clean "${TLS[@]}" --offline -p avxpos_backend > $L/60-gr-cp-clean.log 2>&1
step 61-gr-cp-A-build.log bash $CP/scripts/run_client_path_tests.sh avxpos build
step 62-gr-cp-A-run.log   bash $CP/scripts/run_client_path_tests.sh avxpos run
step 63-gr-cp-B-build.log bash $CP/scripts/run_spec_tests.sh avxpos transition_functions build
step 64-gr-cp-B-list.log  bash $CP/scripts/run_spec_tests.sh avxpos transition_functions list
step 65-gr-cp-B-run.log   bash $CP/scripts/run_spec_tests.sh avxpos transition_functions run
step 66-gr-cp-B-runsig.log bash $CP/scripts/run_spec_tests.sh avxpos transition_functions run-sig
step 67-gr-cp-C-build.log bash $CP/scripts/run_spec_tests.sh avxpos fork_choice_control build
step 68-gr-cp-C-list.log  bash $CP/scripts/run_spec_tests.sh avxpos fork_choice_control list
step 69-gr-cp-C-run.log   bash $CP/scripts/run_spec_tests.sh avxpos fork_choice_control run
{ for d in target/debug/build/avxpos_backend-*/; do [ -f "$d/output" ] && grep -q avxpos4_opt "$d/output" && { echo "== $d/output"; cat "$d/output"; }; done
  for f in 61-gr-cp-A-build.log 63-gr-cp-B-build.log 67-gr-cp-C-build.log; do
    for b in $(grep -oE 'target/debug/deps/[A-Za-z0-9_-]+' $L/$f | sort -u); do
      echo "== $f $b"; nm "$b" 2>/dev/null | grep -cE ' T (avxpos4_vms8_accumulate|avxpos4_vms8_finalverify|avxpos_grandine_accumulate_range|avxpos_grandine_finalverify)$'
      nm "$b" 2>/dev/null | grep -E ' T (avxpos4_vms8_accumulate|avxpos4_vms8_finalverify|avxpos_grandine_accumulate_range|avxpos_grandine_finalverify)$'
    done; done; } > $L/70-gr-cp-opt-linkage.txt 2>&1
{ echo "## layer A"; bash $CP/scripts/summarize_traces.sh $L/62-gr-cp-A-run.log $R/logs/grandine-client-path-control-run.log
  echo "## layer B"; bash $CP/scripts/summarize_traces.sh $L/65-gr-cp-B-run.log $R/logs/grandine-spec-tf-control-run.log
  echo "## layer B sig cases"; bash $CP/scripts/summarize_traces.sh $L/66-gr-cp-B-runsig.log $R/logs/grandine-spec-tf-control-runsig.log
  echo "## layer C"; bash $CP/scripts/summarize_traces.sh $L/69-gr-cp-C-run.log $R/logs/grandine-spec-fcc-control-run.log; } > $L/71-gr-cp-trace-summary.txt 2>&1
python3 -I $CP/scripts/instrument.py --remove > $L/72-gr-cp-remove.log 2>&1
echo "AVXPOS_TRACE count: sig=$(grep -c AVXPOS_TRACE bls/bls-blst/src/signature.rs) lib=$(grep -c AVXPOS_TRACE bls/avxpos_backend/src/lib.rs)" >> $L/72-gr-cp-remove.log
step 73-gr-cp-A-clean-run.log bash $CP/scripts/run_client_path_tests.sh avxpos run
step 74-gr-cp-B-clean-run.log bash $CP/scripts/run_spec_tests.sh avxpos transition_functions run
step 75-gr-cp-B-clean-runsig.log bash $CP/scripts/run_spec_tests.sh avxpos transition_functions run-sig
step 76-gr-cp-C-clean-run.log bash $CP/scripts/run_spec_tests.sh avxpos fork_choice_control run
rm factory/tests/avxpos_client_path.rs && rmdir factory/tests
rm consensus-spec-tests/tests && rmdir consensus-spec-tests
git status --porcelain > $L/77-gr-cp-git-status-after.txt
git diff HEAD | sha256sum > $L/77-gr-cp-diff-sha-after.txt
diff $L/60-gr-cp-git-status-before.txt $L/77-gr-cp-git-status-after.txt > /dev/null && echo "git status unchanged" || echo "git status CHANGED"
diff $L/60-gr-cp-diff-sha-before.txt $L/77-gr-cp-diff-sha-after.txt > /dev/null && echo "tree diff unchanged" || echo "tree diff CHANGED"
echo "ALL_DONE $(date -Is)"
