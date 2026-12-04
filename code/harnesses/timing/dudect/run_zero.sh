#!/usr/bin/env bash
# Zero-digit diagnosis (2026-11-15): which coefficient property drives the fixed-vs-random timing difference
# of the 8-lane kernels? Serial, pinned to CPU 1, PROBE=20000 (amplifies the effect, see results_diag/probe_*).
set -uo pipefail
cd $WORK/ct-audit/dudect
W=$WORK/ct-audit; ART=$ARTIFACT
mkdir -p results_zero
/opt/gcc-13.3/bin/gcc -O2 -std=gnu11 -march=native -Wall -Wextra -isystem $ART/bindings ct_dudect_zero.c \
  $W/build/prod/libavxpos4_vms8.a $ART/libblst.a -lm -o ct_dudect_zero || { echo BUILD_FAILED; exit 1; }
sha256sum ct_dudect_zero ct_dudect_zero.c > results_zero/build.sha256
run(){ local name=$1 k=$2 g0=$3 g1=$4 n=$5; echo "== $name $k GEN0=$g0 GEN1=$g1 traces=$n $(date -u +%T)"
  GEN0=$g0 GEN1=$g1 PROBE=20000 TRACES=$n taskset -c 1 ./ct_dudect_zero $k > results_zero/$name.txt 2>&1; echo "rc=$? $(grep -E '^kernel n=|^probe  n=|^gen0' results_zero/$name.txt | tr '\n' ' ')"; }
if [[ ${SMOKE:-0} == 1 ]]; then
  for g in fixdef fixnz fixz rnd rndnz rndtop1 rndtop0; do GEN0=$g GEN1=$g TRACES=2000 taskset -c 1 ./ct_dudect_zero g1_8 | grep -E "gen0|result"; done; exit 0; fi
run z1_g1_8 g1_8 fixdef rndtop1 1000000
run z2_g1_8 g1_8 fixnz  rndnz   1000000
run z3_g1_8 g1_8 rndtop0 rndtop1 1000000
run z4_g1_8 g1_8 fixz   fixnz   1000000
run z1_g2_8 g2_8 fixdef rndtop1 1000000
run z2_g2_8 g2_8 fixnz  rndnz   1000000
run z3_g2_8 g2_8 rndtop0 rndtop1 1000000
echo ZERO_DONE
