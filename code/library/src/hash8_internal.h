#ifndef AVXPOS4_HASH8_INTERNAL_H
#define AVXPOS4_HASH8_INTERNAL_H
#include "avxpos4_hash8.h"
#include "avxpos4_vms8.h"

/* Test/measurement stage entries. All native fields normalized [0,2p).
 * SWU: E' y^2=x^3+240i*x+1012(1+i); affine sgn0 is real-first parity.
 * mode=0: separate M/S; 1: one SOP; 2: also fuse x1n^2+A'*xd^2.
 * Isogeny: mode=0 separate M+M, mode=1 nine fused SOPs.
 * All point operations below support exact out==in (and out==a/b). */
void avxpos4_r52_g2_swu8(avxpos4_g2_jac8 *,const uint64_t [128],unsigned mode);
void avxpos4_r52_g2_isogeny8(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,unsigned mode);
void avxpos4_r52_g2_isogenous_add8(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *);
void avxpos4_r52_g2_clear_cofactor8(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *);
void avxpos4_r52_g2_map8_mode(avxpos4_g2_jac8 *,const uint64_t [128],const uint64_t [128],unsigned,unsigned);
void avxpos4_r52_g2_hash_to_field8(uint64_t [128],uint64_t [128],
    const unsigned char *const [8],const size_t [8],const unsigned char *,size_t,
    const unsigned char *const [8],const size_t [8]);
void avxpos4_r52_g2_reduce_uniform8(uint64_t [128],uint64_t [128],const unsigned char [8][256]);
/* Comparison controls: xmd8=0 is scalar reference SHA, xmd8=1 the existing
 * vector SHA helper. Both feed the same native R52 field/map path. */
void avxpos4_r52_g2_hash_to_field8_mode(uint64_t [128],uint64_t [128],
    const unsigned char *const [8],const size_t [8],const unsigned char *,size_t,
    const unsigned char *const [8],const size_t [8],unsigned xmd8);
void avxpos4_hash_to_g2_8x_mode(blst_p2 [8],const unsigned char *const [8],const size_t [8],
    const unsigned char *,size_t,const unsigned char *const [8],const size_t [8],unsigned xmd8);
#endif
