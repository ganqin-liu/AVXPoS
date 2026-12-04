#ifndef AVXPOS4_PMUL1_H
#define AVXPOS4_PMUL1_H
#include "avxpos4_point1.h"
#include "avxpos4_frontend1.h"
/* One on-curve point, including torsion/infinity. Native point1 R52.
 * Little-endian scalar, ceil(nbits/8) readable bytes; nbits 0..512.
 * High unused bits ignored; NULL scalar means zero; nbits=0 -> infinity.
 * Fixed Booth window/full-table scan. Exact out==in allowed. No partial
 * overlap; scalar disjoint from output. No CPU/range/curve validation.
 * NULL point/output or invalid nbits -> -1 with output unchanged; else 0. */
int avxpos4_r52_g1_pmul1(avxpos4_g1_jac1 *,const avxpos4_g1_jac1 *,const uint8_t *,size_t);
int avxpos4_r52_g2_pmul1(avxpos4_g2_jac1 *,const avxpos4_g2_jac1 *,const uint8_t *,size_t);
/* Canonical R384 affine -> Jacobian, disjoint input/output. nbits=0 means
 * unweighted input (unlike native); NULL scalar with nbits>0 means zero. */
int avxpos4_p1_affine_pmul1(blst_p1 *,const blst_p1_affine *,const uint8_t *,size_t);
int avxpos4_p2_affine_pmul1(blst_p2 *,const blst_p2_affine *,const uint8_t *,size_t);
#endif
