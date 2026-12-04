#ifndef AVXPOS4_VMS8_DECODE_ONLY_H
#define AVXPOS4_VMS8_DECODE_ONLY_H
/* Benchmark control for attribution of the new subgroup stage. This is
 * built separately from the production-facing experimental library. */
#include "avxpos4_vms8.h"
BLST_ERROR avxpos4_vms8_decode_only_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms8_decode_only_finalverify(const blst_pairing *);
#endif
