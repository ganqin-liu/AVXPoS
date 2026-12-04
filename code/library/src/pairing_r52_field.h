#ifndef AVXPOS4_PAIRING_R52_FIELD_H
#define AVXPOS4_PAIRING_R52_FIELD_H
#include "pairing_r52_internal.h"
#include "field1_internal.h"

/* All linear operations reduce modulo 2p. Multiplication/square inputs
 * therefore stay within the existing kernels' documented bounds; no new
 * delayed reduction or sum-of-products bound is assumed here. */
static inline void f2_add(r52_fp2 *o,const r52_fp2 *a,const r52_fp2 *b)
{ p1f_add(o->v,a->v,b->v); }
static inline void f2_sub(r52_fp2 *o,const r52_fp2 *a,const r52_fp2 *b)
{ p1f_sub(o->v,a->v,b->v); }
static inline void f2_neg(r52_fp2 *o,const r52_fp2 *a)
{ p1f_neg(o->v,a->v); }
static inline void f2_mul(r52_fp2 *o,const r52_fp2 *a,const r52_fp2 *b)
{ P1_FP2_MUL(o->v,a->v,b->v); }
static inline void f2_sqr(r52_fp2 *o,const r52_fp2 *a)
{ P1_FP2_SQR(o->v,a->v); }
static inline void f2_conj(r52_fp2 *o,const r52_fp2 *a)
{ p1c_conjugate(o->v,a->v); }
static inline void f2_one(r52_fp2 *o)
{ memcpy(o->v,p1c_one,sizeof(o->v)); }
static inline void f2_xi(r52_fp2 *o,const r52_fp2 *a)
{
    r52_fp2 swapped,sum,diff;
    for (unsigned i=0;i<8;++i) {
        __m128i x=_mm_loadu_si128((const __m128i *)(const void *)(a->v+2*i));
        _mm_storeu_si128((__m128i *)(void *)(swapped.v+2*i),_mm_shuffle_epi32(x,0x4e));
    }
    f2_add(&sum,a,&swapped);f2_sub(&diff,a,&swapped);
    for (unsigned i=0;i<8;++i) {
        __m128i d=_mm_loadu_si128((const __m128i *)(const void *)(diff.v+2*i));
        __m128i s=_mm_loadu_si128((const __m128i *)(const void *)(sum.v+2*i));
        _mm_storeu_si128((__m128i *)(void *)(o->v+2*i),_mm_mask_blend_epi64(2,d,s));
    }
}
static inline void f2_double(r52_fp2 *o,const r52_fp2 *a)
{ f2_add(o,a,a); }
static inline void f2_triple(r52_fp2 *o,const r52_fp2 *a)
{ r52_fp2 t;f2_double(&t,a);f2_add(o,&t,a); }
static inline void f2_octuple(r52_fp2 *o,const r52_fp2 *a)
{ f2_double(o,a);f2_double(o,o);f2_double(o,o); }
#endif
