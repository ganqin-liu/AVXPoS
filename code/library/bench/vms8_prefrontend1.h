#ifndef AVXPOS4_VMS8_PREFRONTEND1_H
#define AVXPOS4_VMS8_PREFRONTEND1_H
#include "avxpos4_vms8.h"
/* Immediate prior mixed route: R52 8/4/2 stages and original singleton,
 * complete G2 context sums, batch affine hash and inherited R48 pairing. */
BLST_ERROR avxpos4_vms8_prefrontend1_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms8_prefrontend1_finalverify(const blst_pairing *);
void avxpos4_vms8_prefrontend1_commit(blst_pairing *);
int avxpos4_vms8_prefrontend1_finalverify_with_gt(const blst_pairing *,const blst_fp12 *);
uint64_t avxpos4_p1_affine_groupcheck1_reference(const blst_p1_affine *);
uint64_t avxpos4_p2_affine_groupcheck1_reference(const blst_p2_affine *);
void avxpos4_p1_affine_pmul1_reference(blst_p1 *,const blst_p1_affine *,const uint8_t *,size_t);
void avxpos4_p2_affine_pmul1_reference(blst_p2 *,const blst_p2_affine *,const uint8_t *,size_t);
#endif
