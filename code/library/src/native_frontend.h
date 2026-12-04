#ifndef AVXPOS4_NATIVE_FRONTEND_H
#define AVXPOS4_NATIVE_FRONTEND_H
#include "avxpos4_vms8.h"
/* One actual mixed-route ncase (1..8). Retains native R52 state from
 * compressed G2 decode through subgroup/pmul/reduction, and from affine
 * G1 import through subgroup/pmul. Same legacy check and error order:
 * decode -> signature subgroup -> PK subgroup. Already-on-curve canonical
 * PKs required. The singleton preserves the X-only infinity sentinel.
 * n contiguous scalars64, n signatures96, and n public keys; no tail reads.
 * Writes n R384 G1 products and one R384 G2 sum only on success. Buffers
 * disjoint; no context mutation, CPU dispatch, message hash or pairing.
 * native_sum8=0 is the export-eight/complete-BLST-reduction control. */
BLST_ERROR avxpos4_vms_native_frontend(blst_p1 *,blst_p2 *,
    const blst_p1_affine *,size_t,const uint8_t *,size_t,
    const uint8_t *,size_t,unsigned native_sum8);
#endif
