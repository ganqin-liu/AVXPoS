#!/usr/bin/env bash
# Build the dudect harness against the rebuilt (bit-identical to production) revision archive.
set -euo pipefail
W=$WORK/ct-audit
ART=$ARTIFACT
cd $W/dudect
/opt/gcc-13.3/bin/gcc -O2 -std=gnu11 -march=native -Wall -Wextra -isystem $ART/bindings ct_dudect.c \
  $W/build/prod/libavxpos4_vms8.a $ART/libblst.a -lm -o ct_dudect
sha256sum ct_dudect ct_dudect.c $W/build/prod/libavxpos4_vms8.a $ART/libblst.a
