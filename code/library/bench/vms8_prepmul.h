#ifndef AVXPOS4_VMS8_PREPMUL_H
#define AVXPOS4_VMS8_PREPMUL_H
#include "avxpos4_vms8.h"
/* Same-binary control: new decode/subgroup/hash, reference pmul. */
BLST_ERROR avxpos4_vms8_prepmul_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms8_prepmul_finalverify(const blst_pairing *);
void avxpos4_p1_affine_pmul8_reference(blst_p1 [8],const blst_p1_affine [8],const uint8_t *const [8],size_t);
void avxpos4_p2_affine_pmul8_reference(blst_p2 [8],const blst_p2_affine [8],const uint8_t *const [8],size_t);
#endif
