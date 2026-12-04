#ifndef AVXPOS4_HASH1_INTERNAL_H
#define AVXPOS4_HASH1_INTERNAL_H
#include "avxpos4_hash1.h"
/* Isogeny accepts E': y^2=x^3+240i*x+1012(1+i); cofactor accepts a=0
 * target curve. Normalized [0,2p), exact aliases. iso mode 0 separate,
 * mode 1 nine SOPs. No other target-curve point formula accepts E'. */
void avxpos4_r52_g2_isogeny1(avxpos4_g2_jac1 *,const avxpos4_g2_jac1 *,unsigned);
void avxpos4_r52_g2_clear_cofactor1(avxpos4_g2_jac1 *,const avxpos4_g2_jac1 *);
/* Scalar front half and one-import/export back half, for stage controls. */
void avxpos4_g2_hash_to_eprime1(blst_p2 *,const unsigned char *,size_t,
    const unsigned char *,size_t,const unsigned char *,size_t);
void avxpos4_g2_hash_backend1(blst_p2 *,const blst_p2 *);
/* Full one-message controls: scalar SWU (0), SWU2/R384 join (1), or
 * SWU2/native E-prime join and one final export (2). Same public contract. */
void avxpos4_hash_to_g2_1x_mode(blst_p2 *,const unsigned char *,size_t,
    const unsigned char *,size_t,const unsigned char *,size_t,unsigned);
#endif
