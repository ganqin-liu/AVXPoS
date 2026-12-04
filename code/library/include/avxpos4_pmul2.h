#ifndef AVXPOS4_PMUL2_H
#define AVXPOS4_PMUL2_H
#include "avxpos4_point2.h"
#include "avxpos4_frontend2.h"
/* Two independent multiplications on every on-curve input (including
 * torsion and arbitrary Z=0 infinity). R52 native point2 representations.
 * Public nbits in 0..512; little-endian scalars with ceil(nbits/8) readable
 * bytes, ignored unused high bits. NULL scalar array/lane means zero.
 * nbits=0 -> infinity. Fixed Booth windows/full-table scans; no secret
 * table index or scalar-dependent branch. Exact out==in is supported;
 * scalar storage disjoint from output, no partial point overlaps.
 * NULL point/output or invalid nbits -> -1, output unchanged; else 0. */
int avxpos4_r52_g1_pmul2(avxpos4_g1_jac2 *,const avxpos4_g1_jac2 *,const uint8_t *const [2],size_t);
int avxpos4_r52_g2_pmul2(avxpos4_g2_jac2 *,const avxpos4_g2_jac2 *,const uint8_t *const [2],size_t);

/* Fixed two-point canonical R384 affine -> Jacobian boundaries, including
 * conversions. Here nbits=0 means identity/no weighting, matching the
 * affine stage convention, unlike the native zero-bit scalar above.
 * Inputs/output disjoint; same invalid-argument return convention. */
int avxpos4_p1_affine_pmul2(blst_p1 [2],const blst_p1_affine [2],const uint8_t *const [2],size_t);
int avxpos4_p2_affine_pmul2(blst_p2 [2],const blst_p2_affine [2],const uint8_t *const [2],size_t);
/* G2 complete weighted sum. Same input/bit-length contract as affine pmul2,
 * including nbits=0 meaning unweighted sum. Exports one R384 Jacobian. */
int avxpos4_p2_affine_pmul_sum2(blst_p2 *,const blst_p2_affine [2],const uint8_t *const [2],size_t);
#endif
