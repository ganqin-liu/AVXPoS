#ifndef AVXPOS4_SUBGROUP2_H
#define AVXPOS4_SUBGROUP2_H
#include "avxpos4_point2.h"

/* Two-point native R52 Jacobian predicates: one result bit per point in
 * the LOW TWO bits. ON-CURVE input required; no curve validation.
 * Normalized [0,2p) component representatives, uint64 alignment; input is
 * unchanged. Any Z==0 with arbitrary X/Y is infinity and passes; the
 * affine frontend wrappers separately reject infinity. NULL -> 0.
 * G1/G2 paired-product layouts from avxpos4_point2.h. */
uint8_t avxpos4_r52_g1_jac2_subgroup(const avxpos4_g1_jac2 *in);
uint8_t avxpos4_r52_g2_jac2_subgroup(const avxpos4_g2_jac2 *in);
#endif
