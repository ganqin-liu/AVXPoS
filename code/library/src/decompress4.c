#include "avxpos4_frontend4.h"
#include "decompress4_internal.h"
#include "field4_internal.h"
#include "generated/frontend4_power.h"

static void sqrt_candidate(uint64_t out[32],const uint64_t in[32])
{ uint64_t q[32];f4_pow_p_minus_3_over_4(q,in);F4_MUL(out,in,q); }

uint8_t avxpos4_r52_fp4_sqrt(uint64_t out[32],const uint64_t in[32])
{
    uint64_t root[32],square[32];sqrt_candidate(root,in);F4_SQR(square,root);
    uint8_t valid=f4_equal(square,in);f4_keep(out,root,valid);return valid;
}

static void norm(uint64_t out[32],const uint64_t in[64])
{
    uint64_t re[32],im[32];f2_split(re,im,in);
    F4_SQR(re,re);F4_SQR(im,im);f4_add(out,re,im);
}

static uint8_t sqrt_from_norm(uint64_t out[64],const uint64_t in[64],const uint64_t h[32])
{
    uint64_t re[32],im[32],t[32],other[32],q[32],root[64],square[64],negative[64],rotated[64];
    f2_split(re,im,in);f4_add(t,re,h);f4_sub(other,re,h);
    f4_select(t,t,other,f4_zero(t));f4_half(t,t);
    f4_pow_p_minus_3_over_4(q,t);F4_MUL(re,t,q);f4_half(im,im);F4_MUL(im,im,q);
    f2_join(root,re,im);F2_SQR(square,root);f8_neg(negative,in);
    uint8_t rotate=f2_equal(square,negative),valid=(uint8_t)(f2_equal(square,in)|rotate);
    /* i*(re+i*im)=-im+i*re. Its square is minus the original square. */
    f4_neg(im,im);f2_join(rotated,im,re);f2_select(root,root,rotated,rotate);
    f2_keep(out,root,valid);return valid;
}

uint8_t avxpos4_r52_fp2_4_sqrt(uint64_t out[64],const uint64_t in[64])
{
    uint64_t n[32],h[32];norm(n,in);sqrt_candidate(h,n);
    return sqrt_from_norm(out,in,h);
}

uint8_t avxpos4_r52_fp2_4_recip_sqrt_fallback(uint64_t out[64],const uint64_t in[64],
    const uint64_t nonresidue[64],const uint64_t norm_nonresidue[32],const uint64_t norm_power[32])
{
    uint64_t n[32],q[32],h[32],t[32],adjusted[64],root[64],re[32],im[32];
    norm(n,in);f4_pow_p_minus_3_over_4(q,n);F4_MUL(h,n,q);F4_SQR(t,h);
    uint8_t square=f4_equal(t,n);
    F2_MUL(adjusted,in,nonresidue);f2_select(adjusted,adjusted,in,square);
    F4_MUL(t,n,norm_nonresidue);f4_select(n,t,n,square);
    F4_MUL(t,q,norm_power);f4_select(q,t,q,square);F4_MUL(h,n,q);
    (void)sqrt_from_norm(root,adjusted,h);
    f2_split(re,im,root);F4_MUL(re,re,q);F4_MUL(im,im,q);f4_neg(im,im);f2_join(out,re,im);
    return square;
}

/* Exactly 48 bytes, ordinary integer, flags removed only from wire c1. */
static int parse(uint64_t out[32],unsigned lane,const uint8_t in[48],int strip_flags)
{
    uint64_t words[6]={0},digits[8],borrow=0;
    for (unsigned i=0;i<48;++i) {
        uint64_t byte=in[47-i];if (strip_flags && i==47) byte&=0x1f;
        words[i/8]|=byte<<(8*(i%8));
    }
    for (unsigned i=0;i<8;++i) {
        unsigned word=52*i/64,shift=52*i%64;uint64_t d=words[word]>>shift;
        if (shift && word+1<6) d|=words[word+1]<<(64-shift);
        digits[i]=d&UINT64_C(0xfffffffffffff);borrow=(digits[i]-f4_p[i]-borrow)>>63;
    }
    if (!borrow) return 0;
    for (unsigned i=0;i<8;++i) out[4*i+lane]=digits[i];
    return 1;
}

static uint8_t sign(const uint64_t in[32])
{
    uint64_t standard[32];F4_MUL(standard,in,f4_raw_one);f4_canonical(standard,standard);
    __mmask8 greater=0,equal=0x0f;
    for (int i=7;i>=0;--i) {
        __m256i d=_mm256_loadu_si256((const __m256i *)(const void *)(standard+4*(unsigned)i));
        __m256i half=_mm256_set1_epi64x((long long)f4_half_p[i]);
        greater|=equal&_mm256_cmpgt_epu64_mask(d,half);equal&=_mm256_cmpeq_epi64_mask(d,half);
    }
    return (uint8_t)greater;
}

uint64_t avxpos4_r52_g2_uncompress4(avxpos4_g2_jac4 *out,uint8_t *finite_mask,const uint8_t *in,size_t n)
{
    if (!out || !finite_mask || !in || n==0 || n>4) return 0;
    uint64_t re[32]={0},im[32]={0},x[64],y[64],rhs[64],negative[64];
    uint8_t finite=0,wanted=0;
    for (unsigned lane=0;lane<n;++lane) {
        const uint8_t *enc=in+96*lane;
        if (!(enc[0]&0x80)) return 0;
        if (enc[0]&0x40) {
            uint8_t nonzero=enc[0]&0x3f;
            for (unsigned j=1;j<96;++j) nonzero|=enc[j];
            if (nonzero) return 0;
            continue;
        }
        if (!parse(im,lane,enc,1) || !parse(re,lane,enc+48,0)) return 0;
        finite|=(uint8_t)(1u<<lane);if (enc[0]&0x20) wanted|=(uint8_t)(1u<<lane);
    }
    if (!finite) { memset(out,0,sizeof(*out));*finite_mask=0;return 1; }
    F4_MUL(re,re,f4_rr);F4_MUL(im,im,f4_rr);f2_join(x,re,im);
    F2_SQR(rhs,x);F2_MUL(rhs,rhs,x);f8_add(rhs,rhs,f2_four);
    uint8_t valid=avxpos4_r52_fp2_4_sqrt(y,rhs);
    if ((valid&finite)!=finite) return 0;
    f2_split(re,im,y);uint8_t iz=f4_zero(im);
    uint8_t actual=(uint8_t)((sign(im)&~iz)|(sign(re)&iz));
    f8_neg(negative,y);f2_select(y,y,negative,(uint8_t)((actual^wanted)&finite));
    f2_keep(x,x,finite);f2_keep(y,y,finite);
    memcpy(out->x,x,sizeof(x));memcpy(out->y,y,sizeof(y));f2_keep(out->z,f2_one,finite);
    *finite_mask=(uint8_t)finite;return 1;
}

uint64_t avxpos4_p2s_uncompress_batch4_v4x(blst_p2_affine *out,const uint8_t *in,size_t n)
{
    if (!out) return 0;
    avxpos4_g2_jac4 point;uint8_t finite;
    if (!avxpos4_r52_g2_uncompress4(&point,&finite,in,n)) return 0;
    const uint64_t *x=point.x,*y=point.y;
    blst_p2_affine result[4];uint64_t mont[4][2][6];
    f2_to_mont384(mont,x);
    for (unsigned lane=0;lane<n;++lane) memcpy(&result[lane].x,mont[lane],sizeof(result[lane].x));
    f2_to_mont384(mont,y);
    for (unsigned lane=0;lane<n;++lane) memcpy(&result[lane].y,mont[lane],sizeof(result[lane].y));
    memcpy(out,result,n*sizeof(*out));return 1;
}
