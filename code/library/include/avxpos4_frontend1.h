#ifndef AVXPOS4_FRONTEND1_H
#define AVXPOS4_FRONTEND1_H
#include <stddef.h>
#include <stdint.h>
#include "blst.h"
/* One on-curve canonical R384 affine point. Returns 1 for a finite
 * subgroup member; 0 for infinity/nonmember/NULL. No on-curve check.
 * Finite X=0 is distinguished from affine (X,Y)=(0,0) infinity. */
uint64_t avxpos4_p1_affine_groupcheck1(const blst_p1_affine *);
uint64_t avxpos4_p2_affine_groupcheck1(const blst_p2_affine *);
#endif
