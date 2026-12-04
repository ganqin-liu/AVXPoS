#ifndef AVXPOS4_PMUL2_INTERNAL_H
#define AVXPOS4_PMUL2_INTERNAL_H
#include "avxpos4_pmul2.h"
#include "pmul2_config.h"
/* Public experimental controls: window 3..6, scan 0/1. No coefficient-
 * dependent schedule choice. Other input/output contracts as above. */
int avxpos4_r52_g1_pmul2_mode(avxpos4_g1_jac2 *,const avxpos4_g1_jac2 *,const uint8_t *const [2],size_t,unsigned,unsigned);
int avxpos4_r52_g2_pmul2_mode(avxpos4_g2_jac2 *,const avxpos4_g2_jac2 *,const uint8_t *const [2],size_t,unsigned,unsigned);
int avxpos4_p1_affine_pmul2_mode(blst_p1 [2],const blst_p1_affine [2],const uint8_t *const [2],size_t,unsigned,unsigned);
int avxpos4_p2_affine_pmul2_mode(blst_p2 [2],const blst_p2_affine [2],const uint8_t *const [2],size_t,unsigned,unsigned);
/* Internal transport and complete reduction; all buffers disjoint except
 * exact sum out==in. Two outputs represent the same sum; Jacobian words may differ. */
void avxpos4_pmul2_pack(uint64_t *,const void *,unsigned);
void avxpos4_r52_g2_sum2(avxpos4_g2_jac2 *,const avxpos4_g2_jac2 *);
int avxpos4_p2_affine_pmul_sum2_mode(blst_p2 *,const blst_p2_affine [2],const uint8_t *const [2],size_t,unsigned,unsigned);
#endif
