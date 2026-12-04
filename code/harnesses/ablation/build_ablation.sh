#!/usr/bin/env bash
# Build every binary the revision ablation needs (CPU heavy; never during a timed run):
#   build/prysm-blst-trace.test (build_prysm4.py --trace), build/pb_opt (pb_r52.c renamed, revision archive),
#   build/prysm-blst-{ablwrap,ablwrap-trace,stagewrap}.test (build_wrap.sh). Production ELF = exp1-rev's.
set -euo pipefail
R=$WORK; A=$R/ablation; FI=$R/opt-lib/fi; ART=$ARTIFACT
GCC=/opt/gcc-13.3/bin/gcc
cd $FI; git log -1 --format='%H %s' > $A/build/source.txt
ARTIFACT=$ART python3 scripts/build_prysm4.py --trace --output-dir $A/build
# pb_opt: earlier pb_r52.c (avxpos4 results/pairing-bench-20261107/src) with avxpos4 -> avxpos4, same flags as build-record.json
PBSRC=$WORK/field-impl/results/pairing-bench-20261107/src
mkdir -p $A/build/pbsrc; sed 's/avxpos4/avxpos4/g' $PBSRC/pb_r52.c > $A/build/pbsrc/pb_opt.c
cp $PBSRC/pb_common.h $A/build/pbsrc/; cp $WORK/field-impl/results/table13-r52-20261106/src/t13_common.h $A/build/pbsrc/
PROF=$(python3 -I -c "import json;print(json.load(open('$FI/build/go/native-profile.json'))['directory'])")
cd $FI; $GCC -Iinclude -Isrc -I$A/build/pbsrc -isystem $ART/bindings -O3 -std=c11 -Wall -Wextra -Werror -march=x86-64 -mtune=native \
  -mavx2 -mbmi2 -madx -mavx512f -mavx512dq -mavx512bw -mavx512vl -mavx512ifma -fwrapv -fomit-frame-pointer -ffunction-sections \
  -fdata-sections -fPIC -mavx512f -mavx512dq -mavx512vl -mavx512ifma -Wno-unused-function $A/build/pbsrc/pb_opt.c \
  $PROF/libavxpos4_vms8.a $ART/libblst.a -lgmp -Wl,--gc-sections -o $A/build/pb_opt
sha256sum $PROF/libavxpos4_vms8.a
$A/build/pb_opt --check 2>&1 | tail -3 || true
bash $A/build_wrap.sh
PT_SHA=$(sha256sum $A/build/prysm-blst-trace.test | cut -d' ' -f1); PB_SHA=$(sha256sum $A/build/pb_opt | cut -d' ' -f1)
sed -i "s#^PT_SHA=.*#PT_SHA=$PT_SHA#; s#^PB_SHA=.*#PB_SHA=$PB_SHA#" $A/run_ablation.sh
grep -n '^P_SHA\|^PT_SHA\|^PB_SHA' $A/run_ablation.sh
sha256sum $A/build/*.test $A/build/pb_opt $FI/build/go/libavxpos4_vms8.a | tee $A/build/binaries.sha256
echo ABLATION BUILD DONE
