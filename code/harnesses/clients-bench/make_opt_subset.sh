#!/usr/bin/env bash
# Revision copy of the published code/client-archive/make_opt_subset.sh: build port/native/libavxpos4_opt.a =
# the revision Prysm archive (opt-lib/fi build/go/libavxpos4_vms8.a, commit 36d61b9, sha256 3b24c15a...) MINUS the
# 18 VMS_REFERENCE_UNITS members compiled from the artifact src/*.c (the Rust adapters compile those themselves).
# ar only; nothing is compiled; read-only on opt-lib.
set -euo pipefail
FI=$LIBRARY
SRC=$FI/build/go/libavxpos4_vms8.a
EXPECT=83e1e0fe4cdd228eaef6dd89ab8c8c8d133fcea73c550cd5c9d9cf00c91fe6fd
OUT=$WORK/clients-bench-r52/port/native
EXCL="fp12_avx.o fp_2x2_avx.o fp_4x2_avx.o fp_8x1_avx.o fp_avx_utils.o e2ops_avx.o e1ops_avx.o fp12_tower.o e1batch_avx.o e1_2x_avx.o e1_4x_avx.o e2_2x_avx.o e2_4x_avx.o e2batch_avx.o aggregate_avx.o fp12_2x_avx.o fp12_4x2_avx.o fp12_8x1_avx.o"
got=$(sha256sum "$SRC" | cut -d" " -f1)
[ "$got" = "$EXPECT" ] || { echo "archive hash $got != $EXPECT"; exit 1; }
mkdir -p "$OUT/include"
cp -p "$SRC" "$OUT/libavxpos4_vms8.a"
cp -p $FI/build/go/native-profile.json "$OUT/native-profile.json"
cp -p $FI/include/avxpos4_vms8.h "$OUT/include/avxpos4_vms8.h"
( cd $FI && git log -1 --format="%H %s" ) > "$OUT/source-commit.txt"
tmp=$(mktemp -d); trap "rm -rf $tmp" EXIT
ar t "$OUT/libavxpos4_vms8.a" > "$tmp/all.txt"
printf "%s\n" $EXCL > "$tmp/excl.txt"
grep -vxF -f "$tmp/excl.txt" "$tmp/all.txt" > "$tmp/keep.txt"
[ "$(wc -l < "$tmp/all.txt")" -eq 135 ] && [ "$(wc -l < "$tmp/keep.txt")" -eq 117 ] || { echo "unexpected member count"; exit 1; }
[ -z "$(sort "$tmp/all.txt" | uniq -d)" ] || { echo "duplicate member names"; exit 1; }
(cd "$tmp" && ar x "$OUT/libavxpos4_vms8.a" && rm -f "$OUT/libavxpos4_opt.a.tmp" && ar rcsD "$OUT/libavxpos4_opt.a.tmp" $(cat keep.txt))
mv "$OUT/libavxpos4_opt.a.tmp" "$OUT/libavxpos4_opt.a"
cp "$tmp/keep.txt" "$OUT/libavxpos4_opt.members.txt"
defs=$(nm --defined-only "$OUT/libavxpos4_opt.a" 2>/dev/null | awk "NF==3{print \$3}")
for s in from_mont_384 sgn0_pty_mont_384 sgn0_pty_mont_384x pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec pairing_finalverify_vec avx_pairing_new_ctx; do
  ! grep -qx "$s" <<<"$defs" || { echo "subset unexpectedly defines $s"; exit 1; }
done
for s in avxpos4_vms8_accumulate avxpos4_vms8_commit avxpos4_vms8_finalverify; do
  grep -qx "$s" <<<"$defs" || { echo "subset lacks $s"; exit 1; }
done
(cd "$OUT" && sha256sum libavxpos4_vms8.a libavxpos4_opt.a include/avxpos4_vms8.h native-profile.json > SHA256SUMS)
cat "$OUT/SHA256SUMS"; echo "PASS subset archive"
