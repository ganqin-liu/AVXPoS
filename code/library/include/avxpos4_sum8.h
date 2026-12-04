#ifndef AVXPOS4_SUM8_H
#define AVXPOS4_SUM8_H
#include "avxpos4_pmul8.h"
#include "avxpos4_point1.h"
#include "avxpos4_vms8.h"
/* Complete sum of eight native R52 Jacobian G2 points, in the selected
 * point1 layout. All on-curve points including torsion/infinity accepted;
 * normalized [0,2p) input/output. Disjoint buffers. No validation/dispatch. */
void avxpos4_r52_g2_sum8(avxpos4_g2_jac1 *,const avxpos4_g2_jac8 *);
/* Eight independent fixed-schedule scalar products, then complete native
 * reduction and one R384 export. Same affine/nbits contract as pmul8:
 * nbits=0 means unweighted sum, NULL scalar lane means zero otherwise.
 * Returns -1 for NULL points/output or nbits>512, leaving output unchanged.
 * Buffers disjoint; no CPU/on-curve/subgroup validation. */
int avxpos4_p2_affine_pmul_sum8(blst_p2 *,const blst_p2_affine [8],
    const uint8_t *const [8],size_t);
#endif
