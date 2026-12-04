/* Adapters only; original artifact remains read-only. */
#include "batch_avx.h"
_Static_assert(sizeof(pointe1_2x2w)==32*sizeof(uint64_t),"R48 G1 one-point size");
_Static_assert(sizeof(pointe2_2x2x2w)==64*sizeof(uint64_t),"R48 G2 one-point size");
#define ADD(G,OP,FN,TYPE) \
void avxpos4_bench_p1_r48_g##G##_##OP(uint64_t *o,const uint64_t *a,const uint64_t *b) \
{ FN((TYPE *)o,(const TYPE *)a,(const TYPE *)b); }
#define DOUBLE(G,FN,TYPE) \
void avxpos4_bench_p1_r48_g##G##_double(uint64_t *o,const uint64_t *a,const uint64_t *b) \
{ (void)b;FN((TYPE *)o,(const TYPE *)a); }
ADD(1,add,pointe1_dadd_v1,pointe1_2x2w)
ADD(1,add_unequal,pointe1_add_v1,pointe1_2x2w)
DOUBLE(1,pointe1_double_v1,pointe1_2x2w)
ADD(2,add,pointe2_dadd_v3,pointe2_2x2x2w)
ADD(2,add_unequal,pointe2_add_v3,pointe2_2x2x2w)
DOUBLE(2,pointe2_double_v3,pointe2_2x2x2w)
void avxpos4_bench_p1_r48_g1_from(uint64_t *out,const uint64_t *in)
{
    pointe1_2x2w *p=(pointe1_2x2w *)out;
    p1_to_vec2x2(p->xy,p->zz,(const blst_p1 *)in);
}
void avxpos4_bench_p1_r48_g1_to(uint64_t *out,const uint64_t *in)
{
    const pointe1_2x2w *p=(const pointe1_2x2w *)in;
    vec2x2_to_p1((blst_p1 *)out,p->xy,p->zz);
}
void avxpos4_bench_p1_r48_g2_from(uint64_t *out,const uint64_t *in)
{
    pointe2_2x2x2w *p=(pointe2_2x2x2w *)out;
    p2_to_vec2x2x2(p->xy,p->zz,(const blst_p2 *)in);
}
void avxpos4_bench_p1_r48_g2_to(uint64_t *out,const uint64_t *in)
{
    const pointe2_2x2x2w *p=(const pointe2_2x2x2w *)in;
    vec2x2x2_to_p2((blst_p2 *)out,p->xy,p->zz);
}
void avxpos4_bench_p1_r48_g1_scalar_double(uint64_t *out,const uint64_t *a,const uint64_t *b)
{
    blst_p1 t;(void)b;
    avxpos4_bench_p1_r48_g1_to((uint64_t *)&t,a);blst_p1_double(&t,&t);
    avxpos4_bench_p1_r48_g1_from(out,(const uint64_t *)&t);
}
/* Exact default one-point G1 ADD+nDBL structure from e1ops_avx.c:
 * R48 ADD, one export, n scalar doubles, one reimport. The unequal
 * variant is a separately labeled comparison with the same storage. */
void avxpos4_bench_p1_r48_g1_scalar_chain(uint64_t *out,const uint64_t *b,unsigned n,int unequal)
{
    blst_p1 t;
    if (unequal) avxpos4_bench_p1_r48_g1_add_unequal(out,out,b);
    else avxpos4_bench_p1_r48_g1_add(out,out,b);
    avxpos4_bench_p1_r48_g1_to((uint64_t *)&t,out);
    for (unsigned i=0;i<n;++i) blst_p1_double(&t,&t);
    avxpos4_bench_p1_r48_g1_from(out,(const uint64_t *)&t);
}
