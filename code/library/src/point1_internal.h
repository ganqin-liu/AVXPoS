#ifndef AVXPOS4_POINT1_INTERNAL_H
#define AVXPOS4_POINT1_INTERNAL_H
#include "field1_internal.h"
/* XYZ intermediates stay in R52. G1 duplicates each component, G2 has
 * exactly one real/imaginary pair. Repacking requires disjoint buffers. */
typedef struct { uint64_t x[16],y[16],z[16]; } p1_g1_xyz;
typedef struct { uint64_t x[16],y[16],z[16]; } p1_g2_xyz;
static inline void p1_g1_unpack(p1_g1_xyz *out,const avxpos4_g1_jac1 *in)
{
    for (unsigned j=0;j<8;++j) {
        __m128i xy=_mm_loadu_si128((const __m128i *)(const void *)(in->xy+2*j));
        __m128i z=_mm_loadu_si128((const __m128i *)(const void *)(in->zz+2*j));
        _mm_storeu_si128((__m128i *)(void *)(out->x+2*j),_mm_unpackhi_epi64(xy,xy));
        _mm_storeu_si128((__m128i *)(void *)(out->y+2*j),_mm_unpacklo_epi64(xy,xy));
        _mm_storeu_si128((__m128i *)(void *)(out->z+2*j),_mm_unpacklo_epi64(z,z));
    }
}
static inline void p1_g1_pack(avxpos4_g1_jac1 *out,const p1_g1_xyz *in)
{
    for (unsigned j=0;j<8;++j) {
        __m128i x=_mm_loadu_si128((const __m128i *)(const void *)(in->x+2*j));
        __m128i y=_mm_loadu_si128((const __m128i *)(const void *)(in->y+2*j));
        __m128i z=_mm_loadu_si128((const __m128i *)(const void *)(in->z+2*j));
        _mm_storeu_si128((__m128i *)(void *)(out->xy+2*j),_mm_unpacklo_epi64(y,x));
        _mm_storeu_si128((__m128i *)(void *)(out->zz+2*j),_mm_unpacklo_epi64(z,z));
    }
}
static inline void p1_g2_unpack(p1_g2_xyz *out,const avxpos4_g2_jac1 *in)
{
    for (unsigned j=0;j<8;++j) {
        __m256i xy=_mm256_loadu_si256((const __m256i *)(const void *)(in->xy+4*j));
        _mm_storeu_si128((__m128i *)(void *)(out->y+2*j),_mm256_castsi256_si128(xy));
        _mm_storeu_si128((__m128i *)(void *)(out->x+2*j),_mm256_extracti128_si256(xy,1));
        _mm_storeu_si128((__m128i *)(void *)(out->z+2*j),_mm_loadu_si128((const __m128i *)(const void *)(in->zz+4*j)));
    }
}
static inline void p1_g2_pack(avxpos4_g2_jac1 *out,const p1_g2_xyz *in)
{
    for (unsigned j=0;j<8;++j) {
        __m128i x=_mm_loadu_si128((const __m128i *)(const void *)(in->x+2*j));
        __m128i y=_mm_loadu_si128((const __m128i *)(const void *)(in->y+2*j));
        __m128i z=_mm_loadu_si128((const __m128i *)(const void *)(in->z+2*j));
        _mm256_storeu_si256((__m256i *)(void *)(out->xy+4*j),_mm256_inserti128_si256(_mm256_castsi128_si256(y),x,1));
        _mm256_storeu_si256((__m256i *)(void *)(out->zz+4*j),_mm256_broadcast_i64x2(z));
    }
}
static inline void p1_g1_neg(avxpos4_g1_jac1 *out,const avxpos4_g1_jac1 *in)
{
    avxpos4_g1_jac1 result=*in;uint64_t neg[16];p1f_neg(neg,in->xy);
    p1f_select(result.xy,in->xy,neg,1);*out=result;
}
static inline void p1_g2_neg(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in)
{
    avxpos4_g2_jac1 result=*in;uint64_t neg[32];p1v_neg(neg,in->xy);
    p1v_select(result.xy,in->xy,neg,3);*out=result;
}
#endif
