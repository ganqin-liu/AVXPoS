#ifndef AVXPOS4_PMUL4_H
#define AVXPOS4_PMUL4_H
#include "avxpos4_point4.h"
#include "avxpos4_frontend4.h"
/* Four independent multiplications on every on-curve input (including
 * torsion and arbitrary Z=0 infinity). R52 native point4 representations.
 * Public nbits in 0..512; little-endian scalars with ceil(nbits/8) readable
 * bytes, ignored unused high bits. NULL scalar array/lane means zero.
 * nbits=0 -> infinity. Fixed Booth windows/full-table scans; no secret
 * table index or scalar-dependent branch. Exact out==in is supported;
 * scalar storage disjoint from output, no partial point overlaps.
 * NULL point/output or invalid nbits -> -1, output unchanged; else 0. */
int avxpos4_r52_g1_pmul4(avxpos4_g1_jac4 *,const avxpos4_g1_jac4 *,const uint8_t *const [4],size_t);
int avxpos4_r52_g2_pmul4(avxpos4_g2_jac4 *,const avxpos4_g2_jac4 *,const uint8_t *const [4],size_t);

/* Fixed four-point canonical R384 affine -> Jacobian boundaries, including
 * conversions. Here nbits=0 means identity/no weighting, matching the
 * affine stage convention, unlike the native zero-bit scalar above.
 * Inputs/output disjoint; same invalid-argument return convention. */
int avxpos4_p1_affine_pmul4(blst_p1 [4],const blst_p1_affine [4],const uint8_t *const [4],size_t);
int avxpos4_p2_affine_pmul4(blst_p2 [4],const blst_p2_affine [4],const uint8_t *const [4],size_t);
/* G2 complete weighted sum. Same input/bit-length contract as affine pmul4,
 * including nbits=0 meaning unweighted sum. Exports one R384 Jacobian. */
int avxpos4_p2_affine_pmul_sum4(blst_p2 *,const blst_p2_affine [4],const uint8_t *const [4],size_t);
#endif
