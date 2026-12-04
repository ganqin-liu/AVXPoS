#ifndef AVXPOS4_VMS8_PREMILLER_H
#define AVXPOS4_VMS8_PREMILLER_H
#include "avxpos4_vms8.h"
/* Same-binary control: new decode/subgroup/hash/pmul, reference pairing. */
BLST_ERROR avxpos4_vms8_premiller_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms8_premiller_finalverify(const blst_pairing *);
#endif
