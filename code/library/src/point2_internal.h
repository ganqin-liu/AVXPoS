#ifndef AVXPOS4_POINT2_INTERNAL_H
#define AVXPOS4_POINT2_INTERNAL_H
#include "field2_internal.h"

/* Coordinate-plane intermediates for endomorphisms and E' hash formulas.
 * These are Jacobian XYZ, NOT the similarly shaped public homogeneous type.
 * Repacking stays in R52; disjoint buffers, no field arithmetic. */
typedef struct { uint64_t x[16],y[16],z[16]; } p2_g1_xyz;
typedef struct { uint64_t x[32],y[32],z[32]; } p2_g2_xyz;
static inline void p2_g1_unpack(p2_g1_xyz *out,const avxpos4_g1_jac2 *in)
{
    for (unsigned j=0;j<8;++j) {
        __m256i xy=_mm256_loadu_si256((const __m256i *)(const void *)(in->xy+4*j));
        _mm_storeu_si128((__m128i *)(void *)(out->y+2*j),_mm256_castsi256_si128(xy));
        _mm_storeu_si128((__m128i *)(void *)(out->x+2*j),_mm256_extracti128_si256(xy,1));
        _mm_storeu_si128((__m128i *)(void *)(out->z+2*j),_mm_loadu_si128((const __m128i *)(const void *)(in->zz+4*j)));
    }
}
static inline void p2_g1_pack(avxpos4_g1_jac2 *out,const p2_g1_xyz *in)
{
    for (unsigned j=0;j<8;++j) {
        __m128i x=_mm_loadu_si128((const __m128i *)(const void *)(in->x+2*j));
        __m128i y=_mm_loadu_si128((const __m128i *)(const void *)(in->y+2*j));
        __m128i z=_mm_loadu_si128((const __m128i *)(const void *)(in->z+2*j));
        _mm256_storeu_si256((__m256i *)(void *)(out->xy+4*j),_mm256_inserti128_si256(_mm256_castsi128_si256(y),x,1));
        _mm256_storeu_si256((__m256i *)(void *)(out->zz+4*j),_mm256_broadcast_i64x2(z));
    }
}
static inline void p2_g2_unpack(p2_g2_xyz *out,const avxpos4_g2_jac2 *in)
{
    for (unsigned j=0;j<8;++j) {
        __m512i xy=_mm512_loadu_si512(in->xy+8*j);
        _mm256_storeu_si256((__m256i *)(void *)(out->y+4*j),_mm512_castsi512_si256(xy));
        _mm256_storeu_si256((__m256i *)(void *)(out->x+4*j),_mm512_extracti64x4_epi64(xy,1));
        _mm256_storeu_si256((__m256i *)(void *)(out->z+4*j),_mm256_loadu_si256((const __m256i *)(const void *)(in->zz+8*j)));
    }
}
static inline void p2_g2_pack(avxpos4_g2_jac2 *out,const p2_g2_xyz *in)
{
    for (unsigned j=0;j<8;++j) {
        __m256i x=_mm256_loadu_si256((const __m256i *)(const void *)(in->x+4*j));
        __m256i y=_mm256_loadu_si256((const __m256i *)(const void *)(in->y+4*j));
        __m256i z=_mm256_loadu_si256((const __m256i *)(const void *)(in->z+4*j));
        _mm512_storeu_si512(out->xy+8*j,_mm512_inserti64x4(_mm512_castsi256_si512(y),x,1));
        _mm512_storeu_si512(out->zz+8*j,_mm512_broadcast_i64x4(z));
    }
}
static inline void p2_g1_neg(avxpos4_g1_jac2 *out,const avxpos4_g1_jac2 *in)
{
    avxpos4_g1_jac2 result=*in;uint64_t neg[32];p2v_neg(neg,in->xy);
    p2v_select(result.xy,in->xy,neg,0x03);*out=result;
}
static inline void p2_g2_neg(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in)
{
    avxpos4_g2_jac2 result=*in;uint64_t neg[64];p2w_neg(neg,in->xy);
    p2w_select(result.xy,in->xy,neg,0x0f);*out=result;
}
#endif
