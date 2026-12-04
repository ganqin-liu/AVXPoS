/* Two-point E-prime/isogeny formulas. The full map uses four useful SWU
 * inputs from two messages; all subsequent stages stay in native R52. */
#include "hash2_internal.h"
#include "hash4_internal.h"
#include "decompress2_internal.h"
#include "subgroup2_internal.h"
#include "point2_internal.h"
#include "optimization_config.h"
#include "generated/hash2_data.h"
#define M P2_FP2_MUL
#define S P2_FP2_SQR
#define SOP P2_FP2_SOP
#define add p2v_add
#define sub p2v_sub
#define neg p2v_neg
#define iszero p2c_zero
#define select_field p2c_select

static void select_point(p2_g2_xyz *out,const p2_g2_xyz *a,const p2_g2_xyz *b,uint8_t choose_b)
{
    p2c_select(out->x,a->x,b->x,choose_b);p2c_select(out->y,a->y,b->y,choose_b);p2c_select(out->z,a->z,b->z,choose_b);
}
/* RFC sgn0 is canonical ordinary real-first parity, unlike compressed G2
 * encoding's imaginary-first lexicographic sign. */
static uint8_t sgn0(const uint64_t a[32])
{
    uint64_t re[16],im[16];p2c_split(re,im,a);
    P2_FP_MUL(re,re,p2f_raw_one);P2_FP_MUL(im,im,p2f_raw_one);p2f_canonical(re,re);p2f_canonical(im,im);
    __m128i r=_mm_loadu_si128((const __m128i *)(const void *)re),s=_mm_loadu_si128((const __m128i *)(const void *)im);
    uint8_t rb=(uint8_t)_mm_test_epi64_mask(r,_mm_set1_epi64x(1));
    uint8_t ib=(uint8_t)_mm_test_epi64_mask(s,_mm_set1_epi64x(1));
    return (uint8_t)(rb|(p2f_zero(re)&ib));
}

void avxpos4_r52_g2_reduce_uniform2(uint64_t u0[32],uint64_t u1[32],const unsigned char uniform[2][256])
{
    uint64_t parts[4][16];
    for (unsigned c=0;c<4;++c) {
        uint64_t lo[16]={0},hi[16]={0},t[16];
        for (unsigned lane=0;lane<2;++lane) for (unsigned byte=0;byte<32;++byte) {
            unsigned bit=8*byte,index=bit/52,shift=bit%52;
            uint64_t l=uniform[lane][64*c+63-byte],h=uniform[lane][64*c+31-byte];
            lo[2*index+lane]|=(l<<shift)&UINT64_C(0xfffffffffffff);
            hi[2*index+lane]|=(h<<shift)&UINT64_C(0xfffffffffffff);
            if (shift>44) { lo[2*(index+1)+lane]|=l>>(52-shift);hi[2*(index+1)+lane]|=h>>(52-shift); }
        }
        P2_FP_MUL(t,lo,p2f_rr);P2_FP_MUL(parts[c],hi,hc_rr256);p2f_add(parts[c],t,parts[c]);
    }
    p2c_join(u0,parts[0],parts[1]);p2c_join(u1,parts[2],parts[3]);
}

static void swu_xyz(p2_g2_xyz *out,const uint64_t u[32],unsigned mode)
{
    uint64_t uu[32],zuu[32],t[32],x1n[32],x2n[32],xd[32],z2[32],gxd[32],gx1[32],a[32],y[32],y2[32],negative[32];
    S(uu,u);M(zuu,hc_z,uu);S(t,zuu);add(t,t,zuu);
    add(x1n,hc_one,t);M(x1n,x1n,hc_b);M(x2n,zuu,x1n);
    M(xd,hc_minus_a,t);select_field(xd,xd,hc_za,iszero(xd));
    S(z2,xd);M(gxd,xd,z2);
    if (mode==2) SOP(gx1,x1n,x1n,hc_a,z2);
    else { S(gx1,x1n);M(t,hc_a,z2);add(gx1,gx1,t); }
    if (mode) SOP(gx1,gx1,x1n,hc_b,gxd);
    else { M(gx1,gx1,x1n);M(t,hc_b,gxd);add(gx1,gx1,t); }
    S(a,gxd);M(t,gx1,gxd);M(a,a,t);
    __mmask8 square=avxpos4_r52_fp2_2_recip_sqrt_fallback(y,a,hc_recip_z3,hc_norm,hc_norm_power);
    M(y,y,t);M(y2,y,uu);M(y2,y2,u);
    select_field(x1n,x2n,x1n,square);select_field(y,y2,y,square);
    neg(negative,y);select_field(y,y,negative,sgn0(u)^sgn0(y));
    p2_g2_xyz result;M(result.x,x1n,xd);M(result.y,y,gxd);memcpy(result.z,xd,sizeof(xd));*out=result;
}

static void isogenous_add_xyz(p2_g2_xyz *out,const p2_g2_xyz *a,const p2_g2_xyz *b)
{
    uint64_t z1[32],z2[32],u[32],v[32],h[32],r[32],sx[32],dr[32],t0[32],t1[32],t2[32];
    p2_g2_xyz result;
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

static void mul_add(uint64_t out[32],const uint64_t a[32],const uint64_t b[32],
    const uint64_t c[32],const uint64_t d[32],unsigned mode)
{
    if (mode) SOP(out,a,b,c,d);
    else { uint64_t t[32],s[32];M(t,a,b);M(s,c,d);add(out,t,s); }
}

static void isogeny_xyz(p2_g2_xyz *out,const p2_g2_xyz *in,unsigned mode)
{
    uint64_t z2[32],z4[32],z6[32],z3[32],xn[32],xd[32],yn[32],yd[32],t[32];
    p2_g2_xyz result;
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

void avxpos4_r52_g2_swu2(avxpos4_g2_jac2 *out,const uint64_t u[32],unsigned mode)
{ p2_g2_xyz result;swu_xyz(&result,u,mode);p2_g2_pack(out,&result); }
void avxpos4_r52_g2_isogenous_add2(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *a,const avxpos4_g2_jac2 *b)
{
    p2_g2_xyz x,y,result;p2_g2_unpack(&x,a);p2_g2_unpack(&y,b);
    isogenous_add_xyz(&result,&x,&y);p2_g2_pack(out,&result);
}
void avxpos4_r52_g2_isogeny2(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in,unsigned mode)
{
    p2_g2_xyz x,result;p2_g2_unpack(&x,in);isogeny_xyz(&result,&x,mode);p2_g2_pack(out,&result);
}
void avxpos4_r52_g2_clear_cofactor2(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in)
{
    avxpos4_g2_jac2 t0,t1,result;
#if AVXPOS4_OPT_COFACTOR_PSI
    avxpos4_r52_g2_jac2_psi(&t1,in);avxpos4_g2_jac2_double(&result,&t1);
    avxpos4_r52_g2_jac2_psi(&result,&result);p2_g2_neg(&t0,in);p2_g2_neg(&t1,&t1);
#else
    avxpos4_g2_jac2_double(&result,in);
    avxpos4_r52_g2_jac2_psi(&result,&result);avxpos4_r52_g2_jac2_psi(&result,&result);
    p2_g2_neg(&t0,in);avxpos4_r52_g2_jac2_psi(&t1,&t0);
#endif
    avxpos4_g2_jac2_add(&result,&result,&t0);avxpos4_g2_jac2_add(&result,&result,&t1);
    avxpos4_r52_g2_jac2_mul_abs_x(&t0,in);
    avxpos4_g2_jac2_add(&t0,&t0,in);avxpos4_g2_jac2_add(&t0,&t0,&t1);
    avxpos4_r52_g2_jac2_mul_abs_x(&t1,&t0);avxpos4_g2_jac2_add(out,&result,&t1);
}
void avxpos4_r52_g2_map2_mode(avxpos4_g2_jac2 *out,const uint64_t u0[32],const uint64_t u1[32],unsigned swu,unsigned iso)
{
    /* Four useful images [u00,u10,u01,u11], as in actual old hash2.
     * E' ADD pairs (0,2)/(1,3); its doubling term includes A*Z^4. */
    uint64_t inputs[64];avxpos4_g2_jac4 images;p2_g2_xyz p,q;
    for (unsigned j=0;j<8;++j) {
        memcpy(inputs+8*j,u0+4*j,4*sizeof(uint64_t));
        memcpy(inputs+8*j+4,u1+4*j,4*sizeof(uint64_t));
    }
    avxpos4_r52_g2_swu4(&images,inputs,swu);
    for (unsigned xyz=0;xyz<3;++xyz) {
        const uint64_t *a=xyz==0?images.x:xyz==1?images.y:images.z;
        uint64_t *x=xyz==0?p.x:xyz==1?p.y:p.z,*y=xyz==0?q.x:xyz==1?q.y:q.z;
        for (unsigned j=0;j<8;++j) {
            memcpy(x+4*j,a+8*j,4*sizeof(uint64_t));memcpy(y+4*j,a+8*j+4,4*sizeof(uint64_t));
        }
    }
    isogenous_add_xyz(&p,&p,&q);isogeny_xyz(&p,&p,iso);
    avxpos4_g2_jac2 packed;p2_g2_pack(&packed,&p);avxpos4_r52_g2_clear_cofactor2(out,&packed);
}
void avxpos4_r52_g2_map2(avxpos4_g2_jac2 *out,const uint64_t u0[32],const uint64_t u1[32])
{ avxpos4_r52_g2_map2_mode(out,u0,u1,1,1); }
