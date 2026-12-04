#ifndef AVXPOS4_FRONTEND1_COMPAT_H
#define AVXPOS4_FRONTEND1_COMPAT_H
#include "avxpos4_frontend1.h"
/* Preserve actual legacy singleton affine sentinel and static wrapper
 * semantics. These are route adapters, distinct from the strict APIs. */
uint64_t avxpos4_p1_affine_groupcheck1_compat(const blst_p1_affine *);
uint64_t avxpos4_p2_affine_groupcheck1_compat(const blst_p2_affine *);
void avxpos4_p1_affine_pmul1_compat(blst_p1 *,const blst_p1_affine *,const uint8_t *,size_t);
void avxpos4_p2_affine_pmul1_compat(blst_p2 *,const blst_p2_affine *,const uint8_t *,size_t);
#endif
