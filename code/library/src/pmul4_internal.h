#ifndef AVXPOS4_PMUL4_INTERNAL_H
#define AVXPOS4_PMUL4_INTERNAL_H
#include "avxpos4_pmul4.h"
/* Public experimental controls: window 3..6, scan 0/1. No coefficient-
 * dependent schedule choice. Other input/output contracts as above. */
int avxpos4_r52_g1_pmul4_mode(avxpos4_g1_jac4 *,const avxpos4_g1_jac4 *,const uint8_t *const [4],size_t,unsigned,unsigned);
int avxpos4_r52_g2_pmul4_mode(avxpos4_g2_jac4 *,const avxpos4_g2_jac4 *,const uint8_t *const [4],size_t,unsigned,unsigned);
int avxpos4_p1_affine_pmul4_mode(blst_p1 [4],const blst_p1_affine [4],const uint8_t *const [4],size_t,unsigned,unsigned);
int avxpos4_p2_affine_pmul4_mode(blst_p2 [4],const blst_p2_affine [4],const uint8_t *const [4],size_t,unsigned,unsigned);
/* Internal transport and complete reduction; all buffers disjoint except
 * exact sum out==in. Four outputs represent the same sum; Jacobian words may differ. */
void avxpos4_pmul4_pack(uint64_t *,const void *,unsigned);
void avxpos4_r52_g2_sum4(avxpos4_g2_jac4 *,const avxpos4_g2_jac4 *);
int avxpos4_p2_affine_pmul_sum4_mode(blst_p2 *,const blst_p2_affine [4],const uint8_t *const [4],size_t,unsigned,unsigned);
#endif
