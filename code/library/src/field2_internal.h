#ifndef AVXPOS4_FIELD2_INTERNAL_H
#define AVXPOS4_FIELD2_INTERNAL_H
#include "avxpos4_point2.h"
#include "avxpos4_point4.h"
#include <immintrin.h>
#include <string.h>

/* Two Fp [limb][point] and two Fp2 [limb][point][real,imag].
 * Normalized R52 [0,2p); arithmetic supports exact aliases. Split/join
 * and low-level R384 transports use disjoint buffers. */
extern void avxpos4_p2_g1vl_comba_mul(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p2_g1vl_comba_sqr(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p2_g2packed_os_mul(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p2_g2packed_os_sqr(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p2_g2packed_os_sop(uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *);
#define P2_FP_MUL(o,a,b) avxpos4_p2_g1vl_comba_mul((o),(a),(b))
#define P2_FP_SQR(o,a) avxpos4_p2_g1vl_comba_sqr((o),(a),(a))
#define P2_FP2_MUL(o,a,b) avxpos4_p2_g2packed_os_mul((o),(a),(b))
#define P2_FP2_SQR(o,a) avxpos4_p2_g2packed_os_sqr((o),(a),(a))
#define P2_FP2_SOP(o,a,b,c,d) avxpos4_p2_g2packed_os_sop((o),(a),(b),(c),(d))
#include "generated/frontend2_data.h"
#include "generated/frontend2_linear.h"

static inline uint8_t p2c_expand_mask(uint8_t mask)
{ return (uint8_t)((mask&1)*3+((mask>>1)&1)*12); }
static inline uint8_t p2c_fold_mask(uint8_t mask)
{ unsigned a=mask&(mask>>1);return (uint8_t)((a&1)|((a>>1)&2)); }
static inline uint8_t p2c_zero(const uint64_t a[32])
{ return p2c_fold_mask(p2v_zero(a)); }
static inline uint8_t p2c_equal(const uint64_t a[32],const uint64_t b[32])
{ return p2c_fold_mask(p2v_equal(a,b)); }
static inline void p2c_select(uint64_t out[32],const uint64_t a[32],const uint64_t b[32],uint8_t mask)
{ p2v_select(out,a,b,p2c_expand_mask(mask)); }
static inline void p2c_keep(uint64_t out[32],const uint64_t a[32],uint8_t mask)
{ p2v_keep(out,a,p2c_expand_mask(mask)); }
static inline void p2c_conjugate(uint64_t out[32],const uint64_t a[32])
{ uint64_t neg[32];p2v_neg(neg,a);p2v_select(out,a,neg,0x0a); }
static inline void p2c_split(uint64_t re[16],uint64_t im[16],const uint64_t in[32])
{
    for (unsigned i=0;i<8;++i) {
        __m256i a=_mm256_permutex_epi64(_mm256_loadu_si256((const __m256i *)(const void *)(in+4*i)),0xd8);
        _mm_storeu_si128((__m128i *)(void *)(re+2*i),_mm256_castsi256_si128(a));
        _mm_storeu_si128((__m128i *)(void *)(im+2*i),_mm256_extracti128_si256(a,1));
    }
}
static inline void p2c_join(uint64_t out[32],const uint64_t re[16],const uint64_t im[16])
{
    for (unsigned i=0;i<8;++i) {
        __m128i r=_mm_loadu_si128((const __m128i *)(const void *)(re+2*i));
        __m128i s=_mm_loadu_si128((const __m128i *)(const void *)(im+2*i));
        __m256i a=_mm256_inserti128_si256(_mm256_castsi128_si256(r),s,1);
        _mm256_storeu_si256((__m256i *)(void *)(out+4*i),_mm256_permutex_epi64(a,0xd8));
    }
}
static inline void p2f_half(uint64_t out[16],const uint64_t in[16])
{
    uint64_t canonical[16];__m128i d[8],carry=_mm_setzero_si128();
    const __m128i mask=_mm_set1_epi64x(UINT64_C(0xfffffffffffff));p2f_canonical(canonical,in);
    __m128i odd=_mm_sub_epi64(_mm_setzero_si128(),_mm_and_si128(_mm_loadu_si128((const __m128i *)(const void *)canonical),_mm_set1_epi64x(1)));
    for (unsigned i=0;i<8;++i) {
        __m128i a=_mm_loadu_si128((const __m128i *)(const void *)(canonical+2*i));
        __m128i t=_mm_add_epi64(_mm_add_epi64(a,_mm_and_si128(odd,_mm_set1_epi64x((long long)p2f_p[i]))),carry);
        carry=_mm_srli_epi64(t,52);d[i]=_mm_and_si128(t,mask);
    }
    for (unsigned i=0;i<8;++i) {
        __m128i next=i<7?d[i+1]:_mm_setzero_si128();
        __m128i bit=_mm_slli_epi64(_mm_and_si128(next,_mm_set1_epi64x(1)),51);
        _mm_storeu_si128((__m128i *)(void *)(out+2*i),_mm_or_si128(_mm_srli_epi64(d[i],1),bit));
    }
}
static inline void p2c_from_mont384(uint64_t out[32],const uint64_t in[2][2][6])
{ avxpos4_fp4_from_mont384(out,(const uint64_t (*)[6])in); }
static inline void p2c_to_mont384(uint64_t out[2][2][6],const uint64_t in[32])
{ avxpos4_fp4_to_mont384((uint64_t (*)[6])out,in); }
#endif
