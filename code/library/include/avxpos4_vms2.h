#ifndef AVXPOS4_VMS2_H
#define AVXPOS4_VMS2_H
#include "avxpos4_vms8.h"
/* Same public/context contract as VMS8; frontend subbatches have at most
 * two useful inputs. Newly split singleton tails from original 3/5/7 cases
 * retain finite-only G1/G2 subgroup predicates. Genuine singleton tails
 * preserve the inherited scalar behavior. Normalize G1 and invoke shared
 * Miller over chunks up to 64 through the R52 adapter; R52 finalverify
 * runs once per completed context.
 * Complete G2 sum and context accumulation handle opposite points. */
BLST_ERROR avxpos4_vms2_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms2_finalverify(const blst_pairing *);
void avxpos4_vms2_commit(blst_pairing *);
int avxpos4_vms2_finalverify_with_gt(const blst_pairing *,const blst_fp12 *);
#endif
