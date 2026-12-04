#ifndef AVXPOS4_WEIGHTED_SUM8_INTERNAL_H
#define AVXPOS4_WEIGHTED_SUM8_INTERNAL_H
#include "avxpos4_sum8.h"
/* Public mode control: 0 progressively narrows 4->2->1, 1 keeps eight
 * lanes for all three ADDs. Same native contract; mode is 0 or 1. */
void avxpos4_r52_g2_sum8_mode(avxpos4_g2_jac1 *,const avxpos4_g2_jac8 *,unsigned);
int avxpos4_p2_affine_pmul_sum8_mode(blst_p2 *,const blst_p2_affine [8],
    const uint8_t *const [8],size_t,unsigned);
#endif
