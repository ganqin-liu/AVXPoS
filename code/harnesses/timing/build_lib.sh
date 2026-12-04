#!/usr/bin/env bash
# Rebuild the revision archive in the ct-audit copy with the exact production (build_prysm4.py) profile.
set -euo pipefail
W=$WORK/ct-audit
ART=$ARTIFACT
ISA="-march=x86-64 -mtune=native -mavx2 -mbmi2 -madx -mavx512f -mavx512dq -mavx512bw -mavx512vl -mavx512ifma -fwrapv -fomit-frame-pointer -ffunction-sections -fdata-sections -fPIC"
cd $W/fi
env -i HOME="$HOME" USER="$USER" PATH=/usr/local/go/bin:/opt/gcc-13.3/bin:/usr/bin:/bin \
 make -j2 BUILD=$W/build/prod CC=/opt/gcc-13.3/bin/gcc AR=/usr/bin/ar PYTHON=/usr/bin/python3 CPPFLAGS=-Iinclude \
  "CFLAGS=-O3 -std=c11 -Wall -Wextra -Werror $ISA" "SIMD_FLAGS=-mavx512f -mavx512dq -mavx512vl -mavx512ifma" \
  "NATIVE_FLAGS=$ISA" BLST_ROOT=$ART ARTIFACT_ROOT=$ART $W/build/prod/libavxpos4_vms8.a
sha256sum $W/build/prod/libavxpos4_vms8.a $LIBRARY/build/go/libavxpos4_vms8.a
echo BUILD_DONE
