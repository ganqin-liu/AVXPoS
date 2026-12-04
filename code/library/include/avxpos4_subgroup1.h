#ifndef AVXPOS4_SUBGROUP1_H
#define AVXPOS4_SUBGROUP1_H
#include "avxpos4_point1.h"
/* One on-curve native point1; normalized components [0,2p). Returns 0/1.
 * Infinity is accepted. No on-curve/input-range test; NULL returns 0. */
uint8_t avxpos4_r52_g1_jac1_subgroup(const avxpos4_g1_jac1 *);
uint8_t avxpos4_r52_g2_jac1_subgroup(const avxpos4_g2_jac1 *);
#endif
