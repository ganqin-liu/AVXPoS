#ifndef AVXPOS4_VMS8_PREFRONTEND2_H
#define AVXPOS4_VMS8_PREFRONTEND2_H
#include "avxpos4_vms8.h"
/* Immediately preceding mixed route: R52 eight-point stages plus Clang
 * R48 pairing, with original four-point stages and G2 summation. */
BLST_ERROR avxpos4_vms8_prefrontend2_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms8_prefrontend2_finalverify(const blst_pairing *);
void avxpos4_vms8_prefrontend2_commit(blst_pairing *);
int avxpos4_vms8_prefrontend2_finalverify_with_gt(const blst_pairing *,const blst_fp12 *);
#endif
