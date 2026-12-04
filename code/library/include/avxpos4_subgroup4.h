#ifndef AVXPOS4_SUBGROUP4_H
#define AVXPOS4_SUBGROUP4_H
#include "avxpos4_point4.h"

/* Four-point native R52 Jacobian predicates: one result bit per point in
 * the LOW FOUR bits. ON-CURVE input required; no curve validation.
 * Normalized [0,2p) component representatives, uint64 alignment; input is
 * unchanged. Any Z==0 with arbitrary X/Y is infinity and passes; the
 * affine frontend wrappers separately reject infinity. NULL -> 0.
 * G1 VL and G2 adjacent real/imag layouts from avxpos4_point4.h. */
uint8_t avxpos4_r52_g1_jac4_subgroup(const avxpos4_g1_jac4 *in);
uint8_t avxpos4_r52_g2_jac4_subgroup(const avxpos4_g2_jac4 *in);
#endif
