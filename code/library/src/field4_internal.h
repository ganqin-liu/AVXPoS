#ifndef AVXPOS4_FIELD4_INTERNAL_H
#define AVXPOS4_FIELD4_INTERNAL_H
#include "avxpos4_point4.h"
#include <immintrin.h>
#include <string.h>

/* Four Fp: [limb][point]. Four Fp2: [limb][point][real,imag].
 * All linear helper operands/results: normalized R52 [0,2p).
 * Same-layout arithmetic supports exact aliases, not partial overlap.
 * Split/join and R384 conversions require disjoint input/output buffers. */
extern void avxpos4_p4_g1vl_comba_mul(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p4_g1vl_comba_sqr(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p4_g2packed_os_mul(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p4_g2packed_os_sqr(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p4_g2packed_os_sop(uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *);
#define F4_MUL(o,a,b) avxpos4_p4_g1vl_comba_mul((o),(a),(b))
#define F4_SQR(o,a) avxpos4_p4_g1vl_comba_sqr((o),(a),(a))
#define F2_MUL(o,a,b) avxpos4_p4_g2packed_os_mul((o),(a),(b))
#define F2_SQR(o,a) avxpos4_p4_g2packed_os_sqr((o),(a),(a))
#define F2_SOP(o,a,b,c,d) avxpos4_p4_g2packed_os_sop((o),(a),(b),(c),(d))
#include "generated/frontend4_data.h"
#include "generated/frontend4_linear.h"

static inline uint8_t f2_expand_mask(uint8_t mask)
{
    unsigned out=0;
    for (unsigned i=0;i<4;++i) out|=((mask>>i)&1u)*3u<<(2*i);
    return (uint8_t)out;
}
static inline uint8_t f2_fold_mask(uint8_t mask)
{
    unsigned out=0;
    mask=(uint8_t)(mask&(mask>>1));
    for (unsigned i=0;i<4;++i) out|=((mask>>(2*i))&1u)<<i;
    return (uint8_t)out;
}
static inline uint8_t f2_zero(const uint64_t a[64])
{ return f2_fold_mask(f8_zero(a)); }
static inline uint8_t f2_equal(const uint64_t a[64],const uint64_t b[64])
{ return f2_fold_mask(f8_equal(a,b)); }
static inline void f2_select(uint64_t out[64],const uint64_t a[64],const uint64_t b[64],uint8_t choose_b)
{ f8_select(out,a,b,f2_expand_mask(choose_b)); }
static inline void f2_keep(uint64_t out[64],const uint64_t a[64],uint8_t keep)
{ f8_keep(out,a,f2_expand_mask(keep)); }
static inline void f2_conjugate(uint64_t out[64],const uint64_t a[64])
{ uint64_t neg[64];f8_neg(neg,a);f8_select(out,a,neg,0xaa); }
static inline void f2_split(uint64_t re[32],uint64_t im[32],const uint64_t in[64])
{
    const __m512i index=_mm512_setr_epi64(0,2,4,6,1,3,5,7);
    for (unsigned i=0;i<8;++i) {
        __m512i a=_mm512_permutexvar_epi64(index,_mm512_loadu_si512(in+8*i));
        _mm256_storeu_si256((__m256i *)(void *)(re+4*i),_mm512_castsi512_si256(a));
        _mm256_storeu_si256((__m256i *)(void *)(im+4*i),_mm512_extracti64x4_epi64(a,1));
    }
}
static inline void f2_join(uint64_t out[64],const uint64_t re[32],const uint64_t im[32])
{
    const __m512i index=_mm512_setr_epi64(0,4,1,5,2,6,3,7);
    for (unsigned i=0;i<8;++i) {
        __m256i r=_mm256_loadu_si256((const __m256i *)(const void *)(re+4*i));
        __m256i s=_mm256_loadu_si256((const __m256i *)(const void *)(im+4*i));
        __m512i a=_mm512_inserti64x4(_mm512_castsi256_si512(r),s,1);
        _mm512_storeu_si512(out+8*i,_mm512_permutexvar_epi64(index,a));
    }
}
static inline void f4_half(uint64_t out[32],const uint64_t in[32])
{
    uint64_t canonical[32];__m256i d[8],carry=_mm256_setzero_si256();
    const __m256i mask=_mm256_set1_epi64x(UINT64_C(0xfffffffffffff));
    f4_canonical(canonical,in);
    __m256i odd=_mm256_sub_epi64(_mm256_setzero_si256(),_mm256_and_si256(_mm256_loadu_si256((const __m256i *)(const void *)canonical),_mm256_set1_epi64x(1)));
    for (unsigned i=0;i<8;++i) {
        __m256i a=_mm256_loadu_si256((const __m256i *)(const void *)(canonical+4*i));
        __m256i t=_mm256_add_epi64(_mm256_add_epi64(a,_mm256_and_si256(odd,_mm256_set1_epi64x((long long)f4_p[i]))),carry);
        carry=_mm256_srli_epi64(t,52);d[i]=_mm256_and_si256(t,mask);
    }
    for (unsigned i=0;i<8;++i) {
        __m256i next=i<7?d[i+1]:_mm256_setzero_si256();
        __m256i bit=_mm256_slli_epi64(_mm256_and_si256(next,_mm256_set1_epi64x(1)),51);
        _mm256_storeu_si256((__m256i *)(void *)(out+4*i),_mm256_or_si256(_mm256_srli_epi64(d[i],1),bit));
    }
}
/* Packed conversion has eight real components, not eight point instances. */
static inline void f2_from_mont384(uint64_t out[64],const uint64_t in[4][2][6])
{ (void)avxpos4_from_mont384(out,(const uint64_t (*)[6])in,52); }
static inline void f2_to_mont384(uint64_t out[4][2][6],const uint64_t in[64])
{ (void)avxpos4_to_mont384((uint64_t (*)[6])out,in,52); }
#endif
