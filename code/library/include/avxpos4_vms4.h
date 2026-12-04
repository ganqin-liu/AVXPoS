#ifndef AVXPOS4_VMS4_H
#define AVXPOS4_VMS4_H
#include "avxpos4_vms8.h"
/* Same public/context contract as VMS8, but each frontend subbatch has at
 * most four useful inputs. Existing one/two-point tails retain the reference
 * stages; the new singleton from splitting an old five-item tail keeps the
 * new finite-only G1 subgroup predicate via groupcheck_batch4(...,1).
 * Larger batches still normalize G1 over chunks up to 64 and invoke one
 * scheduled Miller per chunk through the R52 adapter. R52 finalverify
 * runs once per completed context.
 * New complete G2 sum/accumulation handles opposite points correctly. */
BLST_ERROR avxpos4_vms4_accumulate(blst_pairing *,const blst_p1_affine *,size_t,
    const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
int avxpos4_vms4_finalverify(const blst_pairing *);
void avxpos4_vms4_commit(blst_pairing *);
int avxpos4_vms4_finalverify_with_gt(const blst_pairing *,const blst_fp12 *);
#endif
