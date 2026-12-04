/* Typed adapters to the read-only artifact, kept out of the public library. */
#include "batch_avx.h"

#define ADD(G,OP,FN,TYPE) \
void avxpos4_bench_r48_g##G##_##OP(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ FN((TYPE *)out,(const TYPE *)a,(const TYPE *)b); }
#define DOUBLE(G,FN,TYPE) \
void avxpos4_bench_r48_g##G##_double(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)b;FN((TYPE *)out,(const TYPE *)a); }
ADD(1,add,pointe1_dadd_4x,pointe1_4x)
ADD(1,add_unequal,pointe1_add_4x,pointe1_4x)
DOUBLE(1,pointe1_double_4x,pointe1_4x)
ADD(2,add,pointe2_dadd_4x,pointe2_4x)
ADD(2,add_unequal,pointe2_add_4x,pointe2_4x)
DOUBLE(2,pointe2_double_4x,pointe2_4x)

void avxpos4_bench_r48_g1_from(uint64_t *out,const uint64_t *in)
{
    pointe1_4x *p=(pointe1_4x *)out;
    p1_4x_to_vec8x1(p->xy,p->zz,(const blst_p1_4x *)in);
}
void avxpos4_bench_r48_g1_to(uint64_t *out,const uint64_t *in)
{
    const pointe1_4x *p=(const pointe1_4x *)in;
    vec8x1_to_p1_4x((blst_p1_4x *)out,p->xy,p->zz);
}
void avxpos4_bench_r48_g2_from(uint64_t *out,const uint64_t *in)
{
    pointe2_4x *p=(pointe2_4x *)out;
    p2_4x_to_vec4x2x1(p->x,p->y,p->z,(const blst_p2_4x *)in);
}
void avxpos4_bench_r48_g2_to(uint64_t *out,const uint64_t *in)
{
    const pointe2_4x *p=(const pointe2_4x *)in;
    vec4x2x1_to_p2_4x((blst_p2_4x *)out,p->x,p->y,p->z);
}
