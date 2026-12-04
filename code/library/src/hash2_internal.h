#ifndef AVXPOS4_HASH2_INTERNAL_H
#define AVXPOS4_HASH2_INTERNAL_H
#include "avxpos4_hash2.h"
/* Comparison/stage entries: same native field representation. SWU outputs
 * E': y²=x³+240i*x+1012(1+i). Modes 0/1/2 match the eight-way formulas;
 * default one SWU SOP, nine isogeny SOPs. Point stages allow exact aliases. */
void avxpos4_r52_g2_swu2(avxpos4_g2_jac2 *,const uint64_t [32],unsigned);
void avxpos4_r52_g2_isogenous_add2(avxpos4_g2_jac2 *,const avxpos4_g2_jac2 *,const avxpos4_g2_jac2 *);
void avxpos4_r52_g2_isogeny2(avxpos4_g2_jac2 *,const avxpos4_g2_jac2 *,unsigned);
void avxpos4_r52_g2_clear_cofactor2(avxpos4_g2_jac2 *,const avxpos4_g2_jac2 *);
void avxpos4_r52_g2_map2_mode(avxpos4_g2_jac2 *,const uint64_t [32],const uint64_t [32],unsigned,unsigned);
void avxpos4_r52_g2_reduce_uniform2(uint64_t [32],uint64_t [32],const unsigned char [2][256]);
void avxpos4_r52_g2_hash_to_field2(uint64_t [32],uint64_t [32],const unsigned char *const [2],const size_t [2],
    const unsigned char *,size_t,const unsigned char *const [2],const size_t [2]);
#endif
