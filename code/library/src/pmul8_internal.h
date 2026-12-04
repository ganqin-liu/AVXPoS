#ifndef AVXPOS4_PMUL8_INTERNAL_H
#define AVXPOS4_PMUL8_INTERNAL_H
#include "avxpos4_pmul8.h"
void avxpos4_pmul8_pack(uint64_t *,const void *,unsigned);
void avxpos4_pmul8_unpack(void *,const uint64_t *,unsigned);
/* Same contract; public comparison window in [3,6]. */
int avxpos4_r52_g1_pmul8_window(avxpos4_g1_jac8 *,const avxpos4_g1_jac8 *,
    const uint8_t *const [8],size_t,unsigned);
int avxpos4_r52_g2_pmul8_window(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,
    const uint8_t *const [8],size_t,unsigned);
#endif
