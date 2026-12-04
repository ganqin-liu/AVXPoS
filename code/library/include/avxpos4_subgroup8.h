#ifndef AVXPOS4_SUBGROUP8_H
#define AVXPOS4_SUBGROUP8_H
#include "avxpos4_jacobian8.h"

/* Native R52 eight-way subgroup predicates, one result bit per lane.
 * Input must be ON the respective curve. No on-curve validation is done.
 * All Jacobian component/digit/alias contracts apply: normalized [0,2p),
 * R=2^416, 8 limbs, uint64_t alignment. Input is never modified.
 * Infinity (Z==0 mod p, arbitrary X/Y) belongs to both subgroups and passes.
 * The affine VMS wrappers separately reject infinity. Null returns 0.
 * No representation conversion or CPU dispatch in these native predicates.
 */
uint8_t avxpos4_r52_g1_jac8_subgroup(const avxpos4_g1_jac8 *in);
uint8_t avxpos4_r52_g2_jac8_subgroup(const avxpos4_g2_jac8 *in);
#endif
