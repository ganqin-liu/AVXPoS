#ifndef AVXPOS4_HASH4_INTERNAL_H
#define AVXPOS4_HASH4_INTERNAL_H
#include "avxpos4_hash4.h"
/* Comparison/stage entries: same native field representation. SWU outputs
 * E': y²=x³+240i*x+1012(1+i). Modes 0/1/2 match the eight-way formulas;
 * default one SWU SOP, nine isogeny SOPs. Point stages allow exact aliases. */
void avxpos4_r52_g2_swu4(avxpos4_g2_jac4 *,const uint64_t [64],unsigned);
void avxpos4_r52_g2_isogenous_add4(avxpos4_g2_jac4 *,const avxpos4_g2_jac4 *,const avxpos4_g2_jac4 *);
void avxpos4_r52_g2_isogeny4(avxpos4_g2_jac4 *,const avxpos4_g2_jac4 *,unsigned);
void avxpos4_r52_g2_clear_cofactor4(avxpos4_g2_jac4 *,const avxpos4_g2_jac4 *);
void avxpos4_r52_g2_map4_mode(avxpos4_g2_jac4 *,const uint64_t [64],const uint64_t [64],unsigned,unsigned);
void avxpos4_r52_g2_reduce_uniform4(uint64_t [64],uint64_t [64],const unsigned char [4][256]);
void avxpos4_r52_g2_hash_to_field4(uint64_t [64],uint64_t [64],const unsigned char *const [4],const size_t [4],
    const unsigned char *,size_t,const unsigned char *const [4],const size_t [4]);
#endif
