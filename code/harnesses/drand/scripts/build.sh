#!/usr/bin/env bash
# Revision build: opt harness against the revision archive (opt-lib/fi @ 36d61b9, sha256 3b24c15a...); the blst
# harness binary is the earlier one (stock blst v0.3.16), copied unchanged.
set -euo pipefail
D=$WORK/drand; FI=$LIBRARY; ART=$ARTIFACT
CC=/opt/gcc-13.3/bin/gcc
CF="-O2 -std=gnu11 -Wall -Wextra -march=native"
$CC $CF -DOPT -I$FI/include -I$ART/bindings -o $D/bin/drand_bench_opt $D/src/drand_bench.c \
    $FI/build/go/libavxpos4_vms8.a $ART/libblst.a -lpthread -lm -Wl,--gc-sections
sha256sum $D/bin/drand_bench_blst $WORK/drand/bin/drand_bench_blst $D/bin/drand_bench_opt $FI/build/go/libavxpos4_vms8.a $ART/libblst.a > $D/bin/SHA256SUMS
cat $D/bin/SHA256SUMS
