#include "avxpos4.h"
#include "avxpos4_vms8.h"
#include "decompress8_internal.h"
#include "optimization_config.h"
#include <immintrin.h>
#include <string.h>

typedef __m512i V;
#define ZERO _mm512_setzero_si512()
#define SET(x) _mm512_set1_epi64((long long)(x))
#define MASK SET(UINT64_C(0xfffffffffffff))
#define LOAD(p) _mm512_loadu_si512((const void *)(p))
#define STORE(p,x) _mm512_storeu_si512((void *)(p),(x))
#define ADD(a,b) _mm512_add_epi64((a),(b))
#define SUB(a,b) _mm512_sub_epi64((a),(b))
#define AND(a,b) _mm512_and_si512((a),(b))
#define SHR(a,n) _mm512_srli_epi64((a),(n))
#define SHL(a,n) _mm512_slli_epi64((a),(n))

extern void avxpos4_r52_fp_8x1_mul_base_lk_carry_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp_8x1_sqr_symmetric_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
#define FP_MUL(o,a,b) avxpos4_r52_fp_8x1_mul_base_lk_carry_separate((o),(a),(b))
#define FP_SQR(o,a) avxpos4_r52_fp_8x1_sqr_symmetric_comba_separate((o),(a),(a))
#define FP2_MUL(o,a,b) avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate((o),(a),(b))
#define FP2_SQR(o,a) avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate((o),(a),(a))

static void fp_square_repeat(uint64_t a[64], unsigned n)
{
    for (unsigned i=0; i<n; ++i) FP_SQR(a,a);
}

#include "generated/decompress8_data.h"

/* All helpers operate on normalized digits. Linear operations preserve
 * [0,2p); subtraction borrows are bounded by one, sums by one radix carry.
 * p,2p,4p < 2^416, so no top carry is discarded. */
static void fp_subtract_if_ge(uint64_t out[64],const uint64_t in[64],const uint64_t modulus[8])
{
    V original[8],trial[8],borrow=ZERO;
    for (unsigned i=0; i<8; ++i) {
        original[i]=LOAD(in+8*i);
        V t=SUB(SUB(original[i],SET(modulus[i])),borrow);
        borrow=SHR(t,63);trial[i]=AND(t,MASK);
    }
    __mmask8 take=_mm512_cmpeq_epi64_mask(borrow,ZERO);
    for (unsigned i=0; i<8; ++i)
        STORE(out+8*i,_mm512_mask_blend_epi64(take,original[i],trial[i]));
}

static void fp_canonical(uint64_t out[64],const uint64_t in[64])
{ fp_subtract_if_ge(out,in,dc_p); }

static void fp_add(uint64_t out[64],const uint64_t a[64],const uint64_t b[64])
{
    uint64_t sum[64];V carry=ZERO;
    for (unsigned i=0; i<8; ++i) {
        V d=ADD(ADD(LOAD(a+8*i),LOAD(b+8*i)),carry);
        carry=SHR(d,52);STORE(sum+8*i,AND(d,MASK));
    }
    fp_subtract_if_ge(out,sum,dc_2p);
}

static void fp_sub(uint64_t out[64],const uint64_t a[64],const uint64_t b[64])
{
    V d[8],borrow=ZERO,carry=ZERO;
    for (unsigned i=0; i<8; ++i) {
        V t=SUB(SUB(LOAD(a+8*i),LOAD(b+8*i)),borrow);
        borrow=SHR(t,63);d[i]=AND(t,MASK);
    }
    V negative=SUB(ZERO,borrow);
    for (unsigned i=0; i<8; ++i) {
        V t=ADD(ADD(d[i],AND(negative,SET(dc_2p[i]))),carry);
        carry=SHR(t,52);STORE(out+8*i,AND(t,MASK));
    }
    /* Negative subtraction is represented modulo 2^416 until the 2p
     * correction. Its final carry is deliberately discarded. */
}

static void fp_neg(uint64_t out[64],const uint64_t in[64])
{
    const uint64_t zero[64]={0};fp_sub(out,zero,in);
}

static __mmask8 fp_zero(const uint64_t a[64])
{
    __mmask8 z=0xff,p=0xff;
    for (unsigned i=0; i<8; ++i) {
        V x=LOAD(a+8*i);
        z&=_mm512_cmpeq_epi64_mask(x,ZERO);
        p&=_mm512_cmpeq_epi64_mask(x,SET(dc_p[i]));
    }
    return z|p;
}

static __mmask8 fp_equal(const uint64_t a[64],const uint64_t b[64])
{
    uint64_t difference[64];fp_sub(difference,a,b);return fp_zero(difference);
}

static __mmask8 fp2_equal(const uint64_t a[128],const uint64_t b[128])
{ return fp_equal(a,b)&fp_equal(a+64,b+64); }

static void fp_select(uint64_t out[64],const uint64_t a[64],const uint64_t b[64],__mmask8 choose_b)
{
    for (unsigned i=0; i<8; ++i)
        STORE(out+8*i,_mm512_mask_blend_epi64(choose_b,LOAD(a+8*i),LOAD(b+8*i)));
}

static void fp_keep(uint64_t out[64],const uint64_t a[64],__mmask8 keep)
{
    for (unsigned i=0; i<8; ++i) STORE(out+8*i,_mm512_maskz_mov_epi64(keep,LOAD(a+8*i)));
}

static void fp_half(uint64_t out[64],const uint64_t in[64])
{
    uint64_t canonical[64];V d[8],carry=ZERO;
    fp_canonical(canonical,in);
    V odd=SUB(ZERO,AND(LOAD(canonical),SET(1)));
    for (unsigned i=0; i<8; ++i) {
        V t=ADD(ADD(LOAD(canonical+8*i),AND(odd,SET(dc_p[i]))),carry);
        carry=SHR(t,52);d[i]=AND(t,MASK);
    }
    for (unsigned i=0; i<8; ++i) {
        V next=i+1<8?d[i+1]:ZERO;
        STORE(out+8*i,_mm512_or_si512(SHR(d[i],1),SHL(AND(next,SET(1)),51)));
    }
}

static void fp_sqrt_candidate(uint64_t out[64],const uint64_t in[64])
{
    uint64_t q[64];fp_pow_p_minus_3_over_4(q,in);FP_MUL(out,in,q);
}

uint8_t avxpos4_r52_fp8_sqrt(uint64_t out[64],const uint64_t in[64])
{
    uint64_t root[64],square[64];
    fp_sqrt_candidate(root,in);FP_SQR(square,root);
    __mmask8 valid=fp_equal(square,in);fp_keep(out,root,valid);return (uint8_t)valid;
}

static uint8_t fp2_sqrt_from_norm(uint64_t out[128],const uint64_t in[128],const uint64_t h[64])
{
    uint64_t t[64],other[64],q[64],root[128],square[128],negative[128],rotated[128];
    fp_add(t,in,h);fp_sub(other,in,h);
    fp_select(t,t,other,fp_zero(t));fp_half(t,t);
    fp_pow_p_minus_3_over_4(q,t);
    FP_MUL(root,t,q);fp_half(other,in+64);FP_MUL(root+64,other,q);
    FP2_SQR(square,root);
    fp_neg(negative,in);fp_neg(negative+64,in+64);
    __mmask8 rotate=fp2_equal(square,negative);
#if AVXPOS4_OPT_SQRT_VERIFY
    /* If the root is rotated by i, its square is -square. Reuse the
     * original square for both cases, including zero and failure lanes. */
    __mmask8 valid=fp2_equal(square,in)|rotate;
#endif
    /* i*(u+vi)=-v+ui. For square inputs root^2 is either in or -in. */
    fp_neg(rotated,root+64);memcpy(rotated+64,root,64*sizeof(uint64_t));
    fp_select(root,root,rotated,rotate);fp_select(root+64,root+64,rotated+64,rotate);
#if !AVXPOS4_OPT_SQRT_VERIFY
    FP2_SQR(square,root);
    __mmask8 valid=fp2_equal(square,in);
#endif
    fp_keep(out,root,valid);fp_keep(out+64,root+64,valid);return (uint8_t)valid;
}

uint8_t avxpos4_r52_fp2_8_sqrt(uint64_t out[128],const uint64_t in[128])
{
    uint64_t norm[64],h[64];
    FP_SQR(norm,in);FP_SQR(h,in+64);fp_add(norm,norm,h);
    fp_sqrt_candidate(h,norm);
    return fp2_sqrt_from_norm(out,in,h);
}

uint8_t avxpos4_r52_fp2_8_recip_sqrt_fallback(uint64_t out[128],const uint64_t in[128],
    const uint64_t nonresidue[128],const uint64_t norm_nonresidue[64],const uint64_t norm_power[64])
{
    uint64_t n[64],q[64],h[64],t[64],adjusted[128],root[128];
    FP_SQR(n,in);FP_SQR(t,in+64);fp_add(n,n,t);
    fp_pow_p_minus_3_over_4(q,n);FP_MUL(h,n,q);FP_SQR(t,h);
    __mmask8 square=fp_equal(t,n);
    /* Multiplicativity of the fixed exponent adjusts the first chain
     * without running it again. Norm(nonresidue) is a nonsquare. */
    FP2_MUL(adjusted,in,nonresidue);
    fp_select(adjusted,adjusted,in,square);fp_select(adjusted+64,adjusted+64,in+64,square);
    FP_MUL(t,n,norm_nonresidue);fp_select(n,t,n,square);
    FP_MUL(t,q,norm_power);fp_select(q,t,q,square);
    FP_MUL(h,n,q);
    (void)fp2_sqrt_from_norm(root,adjusted,h);
    /* q^2=1/Norm(adjusted) for nonzero inputs. Conjugation gives a
     * reciprocal square root, up to an irrelevant sign. Zero maps to 0. */
    FP_MUL(out,root,q);FP_MUL(out+64,root+64,q);fp_neg(out+64,out+64);
    return (uint8_t)square;
}

/* Parse only the specified 48 bytes, with flag removal only on the first
 * wire component. The six-word intermediate is a standard integer. */
static int fp_parse(uint64_t out[64],unsigned lane,const uint8_t in[48],int strip_flags)
{
    uint64_t words[6]={0},digits[8],borrow=0;
    for (unsigned i=0; i<48; ++i) {
        uint64_t byte=in[47-i];
        if (strip_flags && i==47) byte&=0x1f;
        words[i/8]|=byte<<((i%8)*8);
    }
    for (unsigned i=0; i<8; ++i) {
        unsigned word=52*i/64,shift=52*i%64;
        uint64_t d=words[word]>>shift;
        if (shift && word+1<6) d|=words[word+1]<<(64-shift);
        digits[i]=d&UINT64_C(0xfffffffffffff);
        borrow=(digits[i]-dc_p[i]-borrow)>>63;
    }
    if (!borrow) return 0;
    for (unsigned i=0; i<8; ++i) out[i*8+lane]=digits[i];
    return 1;
}

static __mmask8 fp_sign(const uint64_t in[64])
{
    uint64_t standard[64];FP_MUL(standard,in,dc_raw_one);fp_canonical(standard,standard);
    __mmask8 greater=0,equal=0xff;
    for (int i=7; i>=0; --i) {
        V d=LOAD(standard+8*(unsigned)i),half=SET(dc_half_p[i]);
        greater|=equal&_mm512_cmpgt_epu64_mask(d,half);
        equal&=_mm512_cmpeq_epi64_mask(d,half);
    }
    return greater;
}

uint64_t avxpos4_r52_g2_uncompress8(avxpos4_g2_jac8 *out,uint8_t *finite_mask,const uint8_t *in,size_t n)
{
    if (!out || !finite_mask || !in || n==0 || n>8) return 0;
    uint64_t x[128]={0},rhs[128],y[128],negative[128];
    __mmask8 finite=0,wanted=0;
    for (unsigned lane=0; lane<n; ++lane) {
        const uint8_t *enc=in+96*lane;
        if (!(enc[0]&0x80)) return 0;
        if (enc[0]&0x40) {
            uint8_t nonzero=enc[0]&0x3f;
            for (unsigned j=1; j<96; ++j) nonzero|=enc[j];
            if (nonzero) return 0;
            continue;
        }
        if (!fp_parse(x+64,lane,enc,1) || !fp_parse(x,lane,enc+48,0)) return 0;
        finite|=(__mmask8)(1u<<lane);
        if (enc[0]&0x20) wanted|=(__mmask8)(1u<<lane);
    }
    if (!finite) { memset(out,0,sizeof(*out));*finite_mask=0;return 1; }
    FP_MUL(x,x,dc_rr);FP_MUL(x+64,x+64,dc_rr);
    FP2_SQR(rhs,x);FP2_MUL(rhs,rhs,x);
    fp_add(rhs,rhs,dc_four);fp_add(rhs+64,rhs+64,dc_four);
    __mmask8 valid=avxpos4_r52_fp2_8_sqrt(y,rhs);
    if ((valid&finite)!=finite) return 0;
    __mmask8 imaginary_zero=fp_zero(y+64);
    __mmask8 sign=(fp_sign(y+64)&~imaginary_zero)|(fp_sign(y)&imaginary_zero);
    __mmask8 flip=(sign^wanted)&finite;
    fp_neg(negative,y);fp_neg(negative+64,y+64);
    fp_select(y,y,negative,flip);fp_select(y+64,y+64,negative+64,flip);
    fp_keep(x,x,finite);fp_keep(x+64,x+64,finite);
    fp_keep(y,y,finite);fp_keep(y+64,y+64,finite);

    memcpy(out->x,x,sizeof(x));memcpy(out->y,y,sizeof(y));
    fp_keep(out->z,dc_one,finite);memset(out->z+64,0,64*sizeof(uint64_t));
    *finite_mask=(uint8_t)finite;return 1;
}

uint64_t avxpos4_p2s_uncompress_batch8_v8x(blst_p2_affine *out,const uint8_t *in,size_t n)
{
    if (!out) return 0;
    avxpos4_g2_jac8 point;uint8_t finite;
    if (!avxpos4_r52_g2_uncompress8(&point,&finite,in,n)) return 0;
    const uint64_t *x=point.x,*y=point.y;
    blst_p2_affine result[8];uint64_t mont[8][6];
    for (unsigned coord=0; coord<2; ++coord) for (unsigned component=0; component<2; ++component) {
        const uint64_t *source=(coord?y:x)+64*component;
        (void)avxpos4_to_mont384(mont,source,52);
        for (unsigned lane=0; lane<n; ++lane) {
            blst_fp *field=coord?&result[lane].y.fp[component]:&result[lane].x.fp[component];
            memcpy(field->l,mont[lane],sizeof(mont[lane]));
        }
    }
    memcpy(out,result,n*sizeof(*out));return 1;
}
