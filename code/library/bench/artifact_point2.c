/* Typed adapters to the read-only artifact, kept out of the public library. */
#include "batch_avx.h"
_Static_assert(sizeof(pointe1_2x)==64*sizeof(uint64_t),"R48 G1 two-point size");
_Static_assert(sizeof(pointe2_2x)==128*sizeof(uint64_t),"R48 G2 two-point size");

#define ADD(G,OP,FN,TYPE) \
void avxpos4_bench_p2_r48_g##G##_##OP(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ FN((TYPE *)out,(const TYPE *)a,(const TYPE *)b); }
#define DOUBLE(G,FN,TYPE) \
void avxpos4_bench_p2_r48_g##G##_double(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)b;FN((TYPE *)out,(const TYPE *)a); }
ADD(1,add,pointe1_dadd_2x,pointe1_2x)
ADD(1,add_unequal,pointe1_add_2x,pointe1_2x)
DOUBLE(1,pointe1_double_2x,pointe1_2x)
ADD(2,add,pointe2_dadd_2x,pointe2_2x)
ADD(2,add_unequal,pointe2_add_2x,pointe2_2x)
DOUBLE(2,pointe2_double_2x,pointe2_2x)

void avxpos4_bench_p2_r48_g1_from(uint64_t *out,const uint64_t *in)
{
    pointe1_2x *p=(pointe1_2x *)out;
    p1_2x_to_vec4x2(p->xy,p->zz,(const blst_p1_2x *)in);
}
void avxpos4_bench_p2_r48_g1_to(uint64_t *out,const uint64_t *in)
{
    const pointe1_2x *p=(const pointe1_2x *)in;
    vec4x2_to_p1_2x((blst_p1_2x *)out,p->xy,p->zz);
}
void avxpos4_bench_p2_r48_g2_from(uint64_t *out,const uint64_t *in)
{
    pointe2_2x *p=(pointe2_2x *)out;
    p2_2x_to_vec4x2x1(p->xy,p->zz,(const blst_p2_2x *)in);
}
void avxpos4_bench_p2_r48_g2_to(uint64_t *out,const uint64_t *in)
{
    const pointe2_2x *p=(const pointe2_2x *)in;
    vec4x2x1_to_p2_2x((blst_p2_2x *)out,p->xy,p->zz);
}
