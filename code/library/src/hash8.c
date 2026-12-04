#include "hash8_internal.h"
#include "optimization_config.h"
#include "decompress8_internal.h"
#include "subgroup8_internal.h"
#include <immintrin.h>
#include <string.h>

extern void avxpos4_r52_fp_8x1_mul_base_lk_carry_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p8_r52_fp2_sop_outer_karatsuba_comba_separate(uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *);
#define M1 avxpos4_r52_fp_8x1_mul_base_lk_carry_separate
#define M avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate
#define S(o,a) avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate((o),(a),(a))
#define SOP avxpos4_p8_r52_fp2_sop_outer_karatsuba_comba_separate
#include "generated/hash8_data.h"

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

/* Every arithmetic boundary here has normalized components in [0,2p).
 * The existing point SOP consumer admits [0,256p), so this is conservative. */
static void fp_correct(uint64_t *o,const uint64_t *a,const uint64_t modulus[8])
{
    V x[8],d[8],borrow=ZERO;
    for (unsigned i=0;i<8;++i) {
        x[i]=LOAD(a+8*i);V t=SUB(SUB(x[i],SET(modulus[i])),borrow);
        borrow=SHR(t,63);d[i]=AND(t,MASK);
    }
    __mmask8 take=_mm512_cmpeq_epi64_mask(borrow,ZERO);
    for (unsigned i=0;i<8;++i) STORE(o+8*i,_mm512_mask_blend_epi64(take,x[i],d[i]));
}
static void fp_add(uint64_t *o,const uint64_t *a,const uint64_t *b)
{
    uint64_t t[64];V carry=ZERO;
    for (unsigned i=0;i<8;++i) {
        V d=ADD(ADD(LOAD(a+8*i),LOAD(b+8*i)),carry);carry=SHR(d,52);STORE(t+8*i,AND(d,MASK));
    }
    fp_correct(o,t,hc_2p);
}
static void fp_sub(uint64_t *o,const uint64_t *a,const uint64_t *b)
{
    V d[8],borrow=ZERO,carry=ZERO;
    for (unsigned i=0;i<8;++i) {
        V t=SUB(SUB(LOAD(a+8*i),LOAD(b+8*i)),borrow);borrow=SHR(t,63);d[i]=AND(t,MASK);
    }
    V neg=SUB(ZERO,borrow);
    for (unsigned i=0;i<8;++i) {
        V t=ADD(ADD(d[i],AND(neg,SET(hc_2p[i]))),carry);carry=SHR(t,52);STORE(o+8*i,AND(t,MASK));
    }
}
static void add(uint64_t *o,const uint64_t *a,const uint64_t *b)
{ fp_add(o,a,b);fp_add(o+64,a+64,b+64); }
static void sub(uint64_t *o,const uint64_t *a,const uint64_t *b)
{ fp_sub(o,a,b);fp_sub(o+64,a+64,b+64); }
static void neg(uint64_t *o,const uint64_t *a)
{ const uint64_t zero[128]={0};sub(o,zero,a); }
static __mmask8 fp_zero(const uint64_t *a)
{
    __mmask8 z=255,p=255;
    for (unsigned i=0;i<8;++i) { V d=LOAD(a+8*i);z&=_mm512_cmpeq_epi64_mask(d,ZERO);p&=_mm512_cmpeq_epi64_mask(d,SET(hc_p[i])); }
    return z|p;
}
static __mmask8 iszero(const uint64_t *a)
{ return fp_zero(a)&fp_zero(a+64); }
static void select_field(uint64_t *o,const uint64_t *a,const uint64_t *b,__mmask8 choose_b)
{
    for (unsigned i=0;i<16;++i) STORE(o+8*i,_mm512_mask_blend_epi64(choose_b,LOAD(a+8*i),LOAD(b+8*i)));
}
static void select_point(avxpos4_g2_jac8 *o,const avxpos4_g2_jac8 *a,const avxpos4_g2_jac8 *b,__mmask8 choose_b)
{ select_field(o->x,a->x,b->x,choose_b);select_field(o->y,a->y,b->y,choose_b);select_field(o->z,a->z,b->z,choose_b); }
static __mmask8 sgn0(const uint64_t *a)
{
    uint64_t re[64],im[64];M1(re,a,hc_raw_one);M1(im,a+64,hc_raw_one);
    fp_correct(re,re,hc_p);fp_correct(im,im,hc_p);
    __mmask8 re_zero=fp_zero(re);
    __mmask8 re_bit=_mm512_test_epi64_mask(LOAD(re),SET(1)),im_bit=_mm512_test_epi64_mask(LOAD(im),SET(1));
    return re_bit|(re_zero&im_bit);
}

void avxpos4_r52_g2_reduce_uniform8(uint64_t u0[128],uint64_t u1[128],const unsigned char uniform[8][256])
{
    for (unsigned component=0;component<4;++component) {
        uint64_t lo[64]={0},hi[64]={0},t[64];
        for (unsigned lane=0;lane<8;++lane) for (unsigned byte=0;byte<32;++byte) {
            unsigned bit=8*byte,index=bit/52,shift=bit%52;
            uint64_t l=uniform[lane][64*component+63-byte],h=uniform[lane][64*component+31-byte];
            lo[8*index+lane]|=(l<<shift)&UINT64_C(0xfffffffffffff);
            hi[8*index+lane]|=(h<<shift)&UINT64_C(0xfffffffffffff);
            if (shift>44) { lo[8*(index+1)+lane]|=l>>(52-shift);hi[8*(index+1)+lane]|=h>>(52-shift); }
        }
        uint64_t *out=(component<2?u0:u1)+64*(component%2);
        M1(t,lo,hc_rr);M1(out,hi,hc_rr256);fp_add(out,t,out);
    }
}

void avxpos4_r52_g2_swu8(avxpos4_g2_jac8 *out,const uint64_t u[128],unsigned mode)
{
    uint64_t uu[128],zuu[128],t[128],x1n[128],x2n[128],xd[128],z2[128],gxd[128],gx1[128],a[128],y[128],y2[128],negative[128];
    S(uu,u);M(zuu,hc_z,uu);S(t,zuu);add(t,t,zuu);
    add(x1n,hc_one,t);M(x1n,x1n,hc_b);M(x2n,zuu,x1n);
    M(xd,hc_minus_a,t);select_field(xd,xd,hc_za,iszero(xd));
    S(z2,xd);M(gxd,xd,z2);
    if (mode==2) SOP(gx1,x1n,x1n,hc_a,z2);
    else { S(gx1,x1n);M(t,hc_a,z2);add(gx1,gx1,t); }
    if (mode) SOP(gx1,gx1,x1n,hc_b,gxd);
    else { M(gx1,gx1,x1n);M(t,hc_b,gxd);add(gx1,gx1,t); }
    S(a,gxd);M(t,gx1,gxd);M(a,a,t);
    __mmask8 square=avxpos4_r52_fp2_8_recip_sqrt_fallback(y,a,hc_recip_z3,hc_norm,hc_norm_power);
    M(y,y,t);M(y2,y,uu);M(y2,y2,u);
    select_field(x1n,x2n,x1n,square);select_field(y,y2,y,square);
    neg(negative,y);select_field(y,y,negative,sgn0(u)^sgn0(y));
    avxpos4_g2_jac8 result;M(result.x,x1n,xd);M(result.y,y,gxd);memcpy(result.z,xd,sizeof(xd));*out=result;
}

void avxpos4_r52_g2_isogenous_add8(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *a,const avxpos4_g2_jac8 *b)
{
    uint64_t z1[128],z2[128],u[128],v[128],h[128],r[128],sx[128],dr[128],t0[128],t1[128],t2[128];
    avxpos4_g2_jac8 result;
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

static void mul_add(uint64_t out[128],const uint64_t a[128],const uint64_t b[128],
    const uint64_t c[128],const uint64_t d[128],unsigned mode)
{
    if (mode) SOP(out,a,b,c,d);
    else { uint64_t t[128],s[128];M(t,a,b);M(s,c,d);add(out,t,s); }
}

void avxpos4_r52_g2_isogeny8(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in,unsigned mode)
{
    uint64_t z2[128],z4[128],z6[128],z3[128],xn[128],xd[128],yn[128],yd[128],t[128];
    avxpos4_g2_jac8 result;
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

void avxpos4_r52_g2_clear_cofactor8(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in)
{
    avxpos4_g2_jac8 t0,t1,result;
#if AVXPOS4_OPT_COFACTOR_PSI
    /* psi is a homomorphism on the full curve: psi(2 psi(P))=2 psi^2(P).
     * Preserve psi(P) for the second term; all later joins stay complete. */
    avxpos4_r52_g2_jac8_psi(&t1,in);
    (void)avxpos4_g2_jac8_double(&result,&t1,52);
    avxpos4_r52_g2_jac8_psi(&result,&result);
    t0=*in;neg(t0.y,t0.y);neg(t1.y,t1.y);
#else
    (void)avxpos4_g2_jac8_double(&result,in,52);
    avxpos4_r52_g2_jac8_psi(&result,&result);avxpos4_r52_g2_jac8_psi(&result,&result);
    t0=*in;neg(t0.y,t0.y);avxpos4_r52_g2_jac8_psi(&t1,&t0);
#endif
    (void)avxpos4_g2_jac8_add(&result,&result,&t0,52);(void)avxpos4_g2_jac8_add(&result,&result,&t1,52);
    avxpos4_r52_g2_jac8_mul_abs_x(&t0,in);
    (void)avxpos4_g2_jac8_add(&t0,&t0,in,52);(void)avxpos4_g2_jac8_add(&t0,&t0,&t1,52);
    avxpos4_r52_g2_jac8_mul_abs_x(&t1,&t0);(void)avxpos4_g2_jac8_add(out,&result,&t1,52);
}

void avxpos4_r52_g2_map8_mode(avxpos4_g2_jac8 *out,const uint64_t u0[128],const uint64_t u1[128],unsigned swu,unsigned iso)
{
    avxpos4_g2_jac8 p,q;
    avxpos4_r52_g2_swu8(&p,u0,swu);avxpos4_r52_g2_swu8(&q,u1,swu);
    avxpos4_r52_g2_isogenous_add8(&p,&p,&q);avxpos4_r52_g2_isogeny8(&p,&p,iso);
    avxpos4_r52_g2_clear_cofactor8(out,&p);
}
void avxpos4_r52_g2_map8(avxpos4_g2_jac8 *out,const uint64_t u0[128],const uint64_t u1[128])
{ avxpos4_r52_g2_map8_mode(out,u0,u1,1,1); }
