/* Four-point port of the existing hash8 projective formulas. Field layout,
 * sign extraction and uniform reduction are native to four useful points. */
#include "hash4_internal.h"
#include "decompress4_internal.h"
#include "subgroup4_internal.h"
#include "field4_internal.h"
#include "optimization_config.h"
#include "generated/hash4_data.h"
#define M F2_MUL
#define S F2_SQR
#define SOP F2_SOP
#define add f8_add
#define sub f8_sub
#define neg f8_neg
#define iszero f2_zero
#define select_field f2_select

static void select_point(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *a,const avxpos4_g2_jac4 *b,uint8_t choose_b)
{
    f2_select(out->x,a->x,b->x,choose_b);f2_select(out->y,a->y,b->y,choose_b);f2_select(out->z,a->z,b->z,choose_b);
}
/* RFC sgn0 is canonical ordinary real-first parity, unlike compressed G2
 * encoding's imaginary-first lexicographic sign. */
static uint8_t sgn0(const uint64_t a[64])
{
    uint64_t re[32],im[32];f2_split(re,im,a);
    F4_MUL(re,re,f4_raw_one);F4_MUL(im,im,f4_raw_one);f4_canonical(re,re);f4_canonical(im,im);
    __m256i r=_mm256_loadu_si256((const __m256i *)(const void *)re),s=_mm256_loadu_si256((const __m256i *)(const void *)im);
    uint8_t rb=(uint8_t)_mm256_test_epi64_mask(r,_mm256_set1_epi64x(1));
    uint8_t ib=(uint8_t)_mm256_test_epi64_mask(s,_mm256_set1_epi64x(1));
    return (uint8_t)(rb|(f4_zero(re)&ib));
}

void avxpos4_r52_g2_reduce_uniform4(uint64_t u0[64],uint64_t u1[64],const unsigned char uniform[4][256])
{
    uint64_t parts[4][32];
    for (unsigned c=0;c<4;++c) {
        uint64_t lo[32]={0},hi[32]={0},t[32];
        for (unsigned lane=0;lane<4;++lane) for (unsigned byte=0;byte<32;++byte) {
            unsigned bit=8*byte,index=bit/52,shift=bit%52;
            uint64_t l=uniform[lane][64*c+63-byte],h=uniform[lane][64*c+31-byte];
            lo[4*index+lane]|=(l<<shift)&UINT64_C(0xfffffffffffff);
            hi[4*index+lane]|=(h<<shift)&UINT64_C(0xfffffffffffff);
            if (shift>44) { lo[4*(index+1)+lane]|=l>>(52-shift);hi[4*(index+1)+lane]|=h>>(52-shift); }
        }
        F4_MUL(t,lo,f4_rr);F4_MUL(parts[c],hi,hc_rr256);f4_add(parts[c],t,parts[c]);
    }
    f2_join(u0,parts[0],parts[1]);f2_join(u1,parts[2],parts[3]);
}

void avxpos4_r52_g2_swu4(avxpos4_g2_jac4 *out,const uint64_t u[64],unsigned mode)
{
    uint64_t uu[64],zuu[64],t[64],x1n[64],x2n[64],xd[64],z2[64],gxd[64],gx1[64],a[64],y[64],y2[64],negative[64];
    S(uu,u);M(zuu,hc_z,uu);S(t,zuu);add(t,t,zuu);
    add(x1n,hc_one,t);M(x1n,x1n,hc_b);M(x2n,zuu,x1n);
    M(xd,hc_minus_a,t);select_field(xd,xd,hc_za,iszero(xd));
    S(z2,xd);M(gxd,xd,z2);
    if (mode==2) SOP(gx1,x1n,x1n,hc_a,z2);
    else { S(gx1,x1n);M(t,hc_a,z2);add(gx1,gx1,t); }
    if (mode) SOP(gx1,gx1,x1n,hc_b,gxd);
    else { M(gx1,gx1,x1n);M(t,hc_b,gxd);add(gx1,gx1,t); }
    S(a,gxd);M(t,gx1,gxd);M(a,a,t);
    __mmask8 square=avxpos4_r52_fp2_4_recip_sqrt_fallback(y,a,hc_recip_z3,hc_norm,hc_norm_power);
    M(y,y,t);M(y2,y,uu);M(y2,y2,u);
    select_field(x1n,x2n,x1n,square);select_field(y,y2,y,square);
    neg(negative,y);select_field(y,y,negative,sgn0(u)^sgn0(y));
    avxpos4_g2_jac4 result;M(result.x,x1n,xd);M(result.y,y,gxd);memcpy(result.z,xd,sizeof(xd));*out=result;
}

void avxpos4_r52_g2_isogenous_add4(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *a,const avxpos4_g2_jac4 *b)
{
    uint64_t z1[64],z2[64],u[64],v[64],h[64],r[64],sx[64],dr[64],t0[64],t1[64],t2[64];
    avxpos4_g2_jac4 result;
    __mmask8 ai=iszero(a->z),bi=iszero(b->z);
    S(z1,a->z);S(z2,b->z);M(u,a->x,z2);M(h,b->x,z1);
    M(v,a->y,b->z);M(v,v,z2);M(r,b->y,a->z);M(r,r,z1);M(result.z,a->z,b->z);
    add(sx,u,h);sub(h,h,u);sub(r,r,v);
    __mmask8 doubling=iszero(h)&iszero(r);
    S(dr,a->x);add(t0,dr,dr);add(dr,dr,t0);S(t0,z1);M(t0,hc_a,t0);add(dr,dr,t0);
    select_field(u,u,a->x,doubling);select_field(v,v,a->y,doubling);select_field(result.z,result.z,a->z,doubling);
    add(t0,a->y,a->y);select_field(h,h,t0,doubling);select_field(r,r,dr,doubling);
    add(t0,a->x,a->x);select_field(sx,sx,t0,doubling);
    M(result.z,result.z,h);S(t0,h);S(result.x,r);M(t1,t0,sx);sub(result.x,result.x,t1);
    M(t1,t0,h);M(t2,t0,u);sub(t2,t2,result.x);neg(t1,t1);SOP(result.y,r,t2,t1,v);
    select_point(&result,&result,a,bi);select_point(&result,&result,b,ai);*out=result;
}

static void mul_add(uint64_t out[64],const uint64_t a[64],const uint64_t b[64],
    const uint64_t c[64],const uint64_t d[64],unsigned mode)
{
    if (mode) SOP(out,a,b,c,d);
    else { uint64_t t[64],s[64];M(t,a,b);M(s,c,d);add(out,t,s); }
}

void avxpos4_r52_g2_isogeny4(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in,unsigned mode)
{
    uint64_t z2[64],z4[64],z6[64],z3[64],xn[64],xd[64],yn[64],yd[64],t[64];
    avxpos4_g2_jac4 result;
    S(z2,in->z);S(z4,z2);M(z6,z4,z2);
    mul_add(xn,hc_xn3,in->x,hc_xn2,z2,mode);
    mul_add(xn,xn,in->x,hc_xn1,z4,mode);mul_add(xn,xn,in->x,hc_xn0,z6,mode);
    M(t,hc_xd1,z2);add(xd,in->x,t);mul_add(xd,xd,in->x,hc_xd0,z4,mode);M(xd,xd,z2);
    mul_add(yn,hc_yn3,in->x,hc_yn2,z2,mode);
    mul_add(yn,yn,in->x,hc_yn1,z4,mode);mul_add(yn,yn,in->x,hc_yn0,z6,mode);M(yn,yn,in->y);
    M(t,hc_yd2,z2);add(yd,in->x,t);
    mul_add(yd,yd,in->x,hc_yd1,z4,mode);mul_add(yd,yd,in->x,hc_yd0,z6,mode);
    M(z3,z2,in->z);M(yd,yd,z3);
    M(result.z,xd,yd);M(result.x,xn,yd);M(result.x,result.x,result.z);
    S(result.y,result.z);M(result.y,result.y,xd);M(result.y,result.y,yn);*out=result;
}

void avxpos4_r52_g2_clear_cofactor4(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in)
{
    avxpos4_g2_jac4 t0,t1,result;
#if AVXPOS4_OPT_COFACTOR_PSI
    /* psi is a homomorphism on the full curve: psi(2 psi(P))=2 psi^2(P).
     * Preserve psi(P) for the second term; all later joins stay complete. */
    avxpos4_r52_g2_jac4_psi(&t1,in);
    (void)avxpos4_g2_jac4_double(&result,&t1);
    avxpos4_r52_g2_jac4_psi(&result,&result);
    t0=*in;neg(t0.y,t0.y);neg(t1.y,t1.y);
#else
    (void)avxpos4_g2_jac4_double(&result,in);
    avxpos4_r52_g2_jac4_psi(&result,&result);avxpos4_r52_g2_jac4_psi(&result,&result);
    t0=*in;neg(t0.y,t0.y);avxpos4_r52_g2_jac4_psi(&t1,&t0);
#endif
    (void)avxpos4_g2_jac4_add(&result,&result,&t0);(void)avxpos4_g2_jac4_add(&result,&result,&t1);
    avxpos4_r52_g2_jac4_mul_abs_x(&t0,in);
    (void)avxpos4_g2_jac4_add(&t0,&t0,in);(void)avxpos4_g2_jac4_add(&t0,&t0,&t1);
    avxpos4_r52_g2_jac4_mul_abs_x(&t1,&t0);(void)avxpos4_g2_jac4_add(out,&result,&t1);
}

void avxpos4_r52_g2_map4_mode(avxpos4_g2_jac4 *out,const uint64_t u0[64],const uint64_t u1[64],unsigned swu,unsigned iso)
{
    avxpos4_g2_jac4 p,q;
    avxpos4_r52_g2_swu4(&p,u0,swu);avxpos4_r52_g2_swu4(&q,u1,swu);
    avxpos4_r52_g2_isogenous_add4(&p,&p,&q);avxpos4_r52_g2_isogeny4(&p,&p,iso);
    avxpos4_r52_g2_clear_cofactor4(out,&p);
}
void avxpos4_r52_g2_map4(avxpos4_g2_jac4 *out,const uint64_t u0[64],const uint64_t u1[64])
{ avxpos4_r52_g2_map4_mode(out,u0,u1,1,1); }
