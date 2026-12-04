#ifndef AVXPOS4_PMUL1_INTERNAL_H
#define AVXPOS4_PMUL1_INTERNAL_H
#include "avxpos4_pmul1.h"
#include "pmul1_config.h"
/* Controls: public window 3..6, scan 0/1; invalid mode leaves out unchanged. */
int avxpos4_r52_g1_pmul1_mode(avxpos4_g1_jac1 *,const avxpos4_g1_jac1 *,const uint8_t *,size_t,unsigned,unsigned);
int avxpos4_r52_g2_pmul1_mode(avxpos4_g2_jac1 *,const avxpos4_g2_jac1 *,const uint8_t *,size_t,unsigned,unsigned);
int avxpos4_p1_affine_pmul1_mode(blst_p1 *,const blst_p1_affine *,const uint8_t *,size_t,unsigned,unsigned);
int avxpos4_p2_affine_pmul1_mode(blst_p2 *,const blst_p2_affine *,const uint8_t *,size_t,unsigned,unsigned);
/* Canonical R384 Jacobian -> Jacobian. Mathematical native zero semantics;
 * exact alias allowed. Used after the route's legacy affine import. */
int avxpos4_p1_pmul1_mont384(blst_p1 *,const blst_p1 *,const uint8_t *,size_t);
int avxpos4_p2_pmul1_mont384(blst_p2 *,const blst_p2 *,const uint8_t *,size_t);
#endif
