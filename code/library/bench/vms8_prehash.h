#ifndef AVXPOS4_VMS8_PREHASH_H
#define AVXPOS4_VMS8_PREHASH_H
#include "avxpos4_vms8.h"
/* Prior route for same-binary stage attribution: new decode/subgroup,
 * original hash-to-curve. Linked only into benchmarks. */
BLST_ERROR avxpos4_vms8_prehash_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms8_prehash_finalverify(const blst_pairing *);
#endif
