#include "avxpos4_frontend2.h"
#include "decompress2_internal.h"
#include "point2_internal.h"
#include "generated/frontend2_power.h"

static void sqrt_candidate(uint64_t out[16],const uint64_t in[16])
{ uint64_t q[16];p2f_pow_p_minus_3_over_4(q,in);P2_FP_MUL(out,in,q); }

uint8_t avxpos4_r52_fp2lane_sqrt(uint64_t out[16],const uint64_t in[16])
{
    uint64_t root[16],square[16];sqrt_candidate(root,in);P2_FP_SQR(square,root);
    uint8_t valid=p2f_equal(square,in);p2f_keep(out,root,valid);return valid;
}

static void norm(uint64_t out[16],const uint64_t in[32])
{
    uint64_t re[16],im[16];p2c_split(re,im,in);
    P2_FP_SQR(re,re);P2_FP_SQR(im,im);p2f_add(out,re,im);
}

static uint8_t sqrt_from_norm(uint64_t out[32],const uint64_t in[32],const uint64_t h[16])
{
    uint64_t re[16],im[16],t[16],other[16],q[16],root[32],square[32],negative[32],rotated[32];
    p2c_split(re,im,in);p2f_add(t,re,h);p2f_sub(other,re,h);
    p2f_select(t,t,other,p2f_zero(t));p2f_half(t,t);
    p2f_pow_p_minus_3_over_4(q,t);P2_FP_MUL(re,t,q);p2f_half(im,im);P2_FP_MUL(im,im,q);
    p2c_join(root,re,im);P2_FP2_SQR(square,root);p2v_neg(negative,in);
    uint8_t rotate=p2c_equal(square,negative),valid=(uint8_t)(p2c_equal(square,in)|rotate);
    /* i*(re+i*im)=-im+i*re. Its square is minus the original square. */
    p2f_neg(im,im);p2c_join(rotated,im,re);p2c_select(root,root,rotated,rotate);
    p2c_keep(out,root,valid);return valid;
}

uint8_t avxpos4_r52_fp2_2_sqrt(uint64_t out[32],const uint64_t in[32])
{
    uint64_t n[16],h[16];norm(n,in);sqrt_candidate(h,n);
    return sqrt_from_norm(out,in,h);
}

uint8_t avxpos4_r52_fp2_2_recip_sqrt_fallback(uint64_t out[32],const uint64_t in[32],
    const uint64_t nonresidue[32],const uint64_t norm_nonresidue[16],const uint64_t norm_power[16])
{
    uint64_t n[16],q[16],h[16],t[16],adjusted[32],root[32],re[16],im[16];
    norm(n,in);p2f_pow_p_minus_3_over_4(q,n);P2_FP_MUL(h,n,q);P2_FP_SQR(t,h);
    uint8_t square=p2f_equal(t,n);
    P2_FP2_MUL(adjusted,in,nonresidue);p2c_select(adjusted,adjusted,in,square);
    P2_FP_MUL(t,n,norm_nonresidue);p2f_select(n,t,n,square);
    P2_FP_MUL(t,q,norm_power);p2f_select(q,t,q,square);P2_FP_MUL(h,n,q);
    (void)sqrt_from_norm(root,adjusted,h);
    p2c_split(re,im,root);P2_FP_MUL(re,re,q);P2_FP_MUL(im,im,q);p2f_neg(im,im);p2c_join(out,re,im);
    return square;
}

/* Exactly 48 bytes, ordinary integer, flags removed only from wire c1. */
static int parse(uint64_t out[16],unsigned lane,const uint8_t in[48],int strip_flags)
{
    uint64_t words[6]={0},digits[8],borrow=0;
    for (unsigned i=0;i<48;++i) {
        uint64_t byte=in[47-i];if (strip_flags && i==47) byte&=0x1f;
        words[i/8]|=byte<<(8*(i%8));
    }
    for (unsigned i=0;i<8;++i) {
        unsigned word=52*i/64,shift=52*i%64;uint64_t d=words[word]>>shift;
        if (shift && word+1<6) d|=words[word+1]<<(64-shift);
        digits[i]=d&UINT64_C(0xfffffffffffff);borrow=(digits[i]-p2f_p[i]-borrow)>>63;
    }
    if (!borrow) return 0;
    for (unsigned i=0;i<8;++i) out[2*i+lane]=digits[i];
    return 1;
}

static uint8_t sign(const uint64_t in[16])
{
    uint64_t standard[16];P2_FP_MUL(standard,in,p2f_raw_one);p2f_canonical(standard,standard);
    __mmask8 greater=0,equal=0x03;
    for (int i=7;i>=0;--i) {
        __m128i d=_mm_loadu_si128((const __m128i *)(const void *)(standard+2*(unsigned)i));
        __m128i half=_mm_set1_epi64x((long long)p2f_half_p[i]);
        greater|=equal&_mm_cmpgt_epu64_mask(d,half);equal&=_mm_cmpeq_epi64_mask(d,half);
    }
    return (uint8_t)greater;
}

uint64_t avxpos4_r52_g2_uncompress2(avxpos4_g2_jac2 *out,uint8_t *finite_mask,const uint8_t *in,size_t n)
{
    if (!out || !finite_mask || !in || n==0 || n>2) return 0;
    uint64_t re[16]={0},im[16]={0},x[32],y[32],rhs[32],negative[32];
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
    P2_FP_MUL(re,re,p2f_rr);P2_FP_MUL(im,im,p2f_rr);p2c_join(x,re,im);
    P2_FP2_SQR(rhs,x);P2_FP2_MUL(rhs,rhs,x);p2v_add(rhs,rhs,p2c_four);
    uint8_t valid=avxpos4_r52_fp2_2_sqrt(y,rhs);
    if ((valid&finite)!=finite) return 0;
    p2c_split(re,im,y);uint8_t iz=p2f_zero(im);
    uint8_t actual=(uint8_t)((sign(im)&~iz)|(sign(re)&iz));
    p2v_neg(negative,y);p2c_select(y,y,negative,(uint8_t)((actual^wanted)&finite));
    p2c_keep(x,x,finite);p2c_keep(y,y,finite);
    p2_g2_xyz point;memcpy(point.x,x,sizeof(x));memcpy(point.y,y,sizeof(y));
    p2c_keep(point.z,p2c_one,finite);p2_g2_pack(out,&point);
    *finite_mask=(uint8_t)finite;return 1;
}

uint64_t avxpos4_p2s_uncompress_batch2_v2x(blst_p2_affine *out,const uint8_t *in,size_t n)
{
    if (!out) return 0;
    avxpos4_g2_jac2 packed;uint8_t finite;p2_g2_xyz point;
    if (!avxpos4_r52_g2_uncompress2(&packed,&finite,in,n)) return 0;
    p2_g2_unpack(&point,&packed);const uint64_t *x=point.x,*y=point.y;
    blst_p2_affine result[2];uint64_t mont[2][2][6];
    p2c_to_mont384(mont,x);
    for (unsigned lane=0;lane<n;++lane) memcpy(&result[lane].x,mont[lane],sizeof(result[lane].x));
    p2c_to_mont384(mont,y);
    for (unsigned lane=0;lane<n;++lane) memcpy(&result[lane].y,mont[lane],sizeof(result[lane].y));
    memcpy(out,result,n*sizeof(*out));return 1;
}
