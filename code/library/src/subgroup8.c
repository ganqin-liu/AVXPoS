#include "avxpos4_subgroup8.h"
#include "avxpos4_vms8.h"
#include "subgroup8_internal.h"
#include <immintrin.h>
#include <string.h>

extern void avxpos4_r52_fp_8x1_mul_base_lk_carry_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp_8x1_sqr_symmetric_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
#define M1 avxpos4_r52_fp_8x1_mul_base_lk_carry_separate
#define S1 avxpos4_r52_fp_8x1_sqr_symmetric_comba_separate
#define M2 avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate
#define S2 avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate
#include "generated/subgroup8_data.h"

typedef __m512i V;
#define ZERO _mm512_setzero_si512()
#define SET(x) _mm512_set1_epi64((long long)(x))
#define LOAD(p) _mm512_loadu_si512((const void *)(p))
#define STORE(p,x) _mm512_storeu_si512((void *)(p),(x))

/* Normalized [0,2p) subtraction, corrected modulo 2p. Negative temporary
 * values wrap in 2^416; only that wrap carry is discarded after correction. */
static void fp_sub(uint64_t out[64],const uint64_t a[64],const uint64_t b[64])
{
    V d[8],borrow=ZERO,carry=ZERO,mask=SET(UINT64_C(0xfffffffffffff));
    for (unsigned i=0;i<8;++i) {
        V t=_mm512_sub_epi64(_mm512_sub_epi64(LOAD(a+8*i),LOAD(b+8*i)),borrow);
        borrow=_mm512_srli_epi64(t,63);d[i]=_mm512_and_si512(t,mask);
    }
    V negative=_mm512_sub_epi64(ZERO,borrow);
    for (unsigned i=0;i<8;++i) {
        V t=_mm512_add_epi64(_mm512_add_epi64(d[i],_mm512_and_si512(negative,SET(sg_2p[i]))),carry);
        carry=_mm512_srli_epi64(t,52);STORE(out+8*i,_mm512_and_si512(t,mask));
    }
}
static void fp_neg(uint64_t out[64],const uint64_t a[64])
{ const uint64_t zero[64]={0};fp_sub(out,zero,a); }
static uint8_t fp_zero(const uint64_t a[64])
{
    __mmask8 z=0xff,p=0xff;
    for (unsigned i=0;i<8;++i) {
        V d=LOAD(a+8*i);z&=_mm512_cmpeq_epi64_mask(d,ZERO);p&=_mm512_cmpeq_epi64_mask(d,SET(sg_p[i]));
    }
    return (uint8_t)(z|p);
}
static uint8_t fp_equal(const uint64_t a[64],const uint64_t b[64])
{ uint64_t d[64];fp_sub(d,a,b);return fp_zero(d); }
static uint8_t field_zero(const uint64_t *a,unsigned components)
{ return components==1?fp_zero(a):(uint8_t)(fp_zero(a)&fp_zero(a+64)); }
static uint8_t field_equal(const uint64_t *a,const uint64_t *b,unsigned components)
{ return components==1?fp_equal(a,b):(uint8_t)(fp_equal(a,b)&fp_equal(a+64,b+64)); }

/* Equal projective points, including arbitrary infinity sentinels. Both
 * inputs have normalized [0,2p) components, as do every M/S result. */
static uint8_t equal_projective(const uint64_t *a,const uint64_t *b,unsigned components)
{
    unsigned n=64*components;
    avxpos4_fn mul=components==1?M1:M2,sqr=components==1?S1:S2;
    uint64_t z1[128],z2[128],lx[128],rx[128],ly[128],ry[128],t[128];
    sqr(z1,a+2*n,a+2*n);sqr(z2,b+2*n,b+2*n);
    mul(lx,a,z2);mul(rx,b,z1);
    mul(t,z2,b+2*n);mul(ly,a+n,t);
    mul(t,z1,a+2*n);mul(ry,b+n,t);
    uint8_t ai=field_zero(a+2*n,components),bi=field_zero(b+2*n,components);
    return (uint8_t)((ai&bi)|((uint8_t)~(ai|bi)&field_equal(lx,rx,components)&field_equal(ly,ry,components)));
}

void avxpos4_r52_g1_jac8_mul_abs_x(avxpos4_g1_jac8 *out,const avxpos4_g1_jac8 *in)
{
    avxpos4_g1_jac8 base=*in;
    (void)avxpos4_g1_jac8_double(out,&base,52);
    for (unsigned j=0;j<5;++j) {
        /* At k=12 and k=230901736800256, kP can equal P for finite
         * order-11/order-3 inputs. Other joins have gcd(k-1,#E1)=1. */
        if (j==1 || j==4) (void)avxpos4_g1_jac8_add(out,out,&base,52);
        else (void)avxpos4_g1_jac8_add_unequal(out,out,&base,52);
        for (unsigned i=0;i<sg_doublings[j];++i) (void)avxpos4_g1_jac8_double(out,out,52);
    }
}
void avxpos4_r52_g2_jac8_mul_abs_x(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in)
{
    avxpos4_g2_jac8 base=*in;
    (void)avxpos4_g2_jac8_double(out,&base,52);
    for (unsigned j=0;j<5;++j) {
        /* Every join has gcd(k-1,#E2)=1. The unequal kernel still
         * handles infinity, including the k=104 order-13 case. */
        (void)avxpos4_g2_jac8_add_unequal(out,out,&base,52);
        for (unsigned i=0;i<sg_doublings[j];++i) (void)avxpos4_g2_jac8_double(out,out,52);
    }
}

uint8_t avxpos4_r52_g1_jac8_subgroup(const avxpos4_g1_jac8 *in)
{
    if (!in) return 0;
    avxpos4_g1_jac8 scaled,endo=*in;
    avxpos4_r52_g1_jac8_mul_abs_x(&scaled,in);
    avxpos4_r52_g1_jac8_mul_abs_x(&scaled,&scaled);
    fp_neg(scaled.y,scaled.y);
    /* Legacy sigma scales Z by beta. Its square is equivalent to
     * X*=beta^2 with Y and Z unchanged, since beta^3=1. */
    M1(endo.x,in->x,sg_beta2);
    return equal_projective((const uint64_t *)&scaled,(const uint64_t *)&endo,1);
}
uint8_t avxpos4_r52_g2_jac8_subgroup(const avxpos4_g2_jac8 *in)
{
    if (!in) return 0;
    avxpos4_g2_jac8 scaled,endo=*in;
    avxpos4_r52_g2_jac8_mul_abs_x(&scaled,in);
    fp_neg(scaled.y,scaled.y);fp_neg(scaled.y+64,scaled.y+64);
    avxpos4_r52_g2_jac8_psi(&endo,in);
    return equal_projective((const uint64_t *)&scaled,(const uint64_t *)&endo,2);
}

void avxpos4_r52_g2_jac8_psi(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in)
{
    avxpos4_g2_jac8 result=*in;
    fp_neg(result.x+64,result.x+64);fp_neg(result.y+64,result.y+64);fp_neg(result.z+64,result.z+64);
    M2(result.x,result.x,sg_psi_x);M2(result.y,result.y,sg_psi_y);*out=result;
}

static void set_z(uint64_t out[64],uint8_t finite)
{
    for (unsigned j=0;j<8;++j) STORE(out+8*j,_mm512_maskz_mov_epi64(finite,LOAD(sg_one+8*j)));
}

uint64_t avxpos4_p1_affines_groupcheck_batch8(const blst_p1_affine *in,size_t n)
{
    if (!in || n==0 || n>8) return 0;
    avxpos4_g1_jac8 packed;uint8_t finite=0;
    uint64_t x[8][6]={{0}},y[8][6]={{0}};
    for (unsigned i=0;i<n;++i) {
        uint64_t nonzero=0;
        memcpy(x[i],in[i].x.l,sizeof(x[i]));memcpy(y[i],in[i].y.l,sizeof(y[i]));
        for (unsigned j=0;j<6;++j) nonzero|=x[i][j]|y[i][j];
        if (nonzero) finite|=(uint8_t)(1u<<i);
    }
    (void)avxpos4_from_mont384(packed.x,x,52);(void)avxpos4_from_mont384(packed.y,y,52);set_z(packed.z,finite);
    uint8_t wanted=(uint8_t)((1u<<n)-1);
    return (avxpos4_r52_g1_jac8_subgroup(&packed)&finite&wanted)==wanted;
}
uint64_t avxpos4_p2_affines_groupcheck_batch8(const blst_p2_affine *in,size_t n)
{
    if (!in || n==0 || n>8) return 0;
    avxpos4_g2_jac8 packed;uint8_t finite=0;
    uint64_t mont[4][8][6]={{{0}}};
    for (unsigned i=0;i<n;++i) {
        uint64_t nonzero=0;
        for (unsigned c=0;c<2;++c) {
            memcpy(mont[c][i],in[i].x.fp[c].l,sizeof(mont[c][i]));
            memcpy(mont[2+c][i],in[i].y.fp[c].l,sizeof(mont[2+c][i]));
            for (unsigned j=0;j<6;++j) nonzero|=mont[c][i][j]|mont[2+c][i][j];
        }
        if (nonzero) finite|=(uint8_t)(1u<<i);
    }
    for (unsigned c=0;c<2;++c) {
        (void)avxpos4_from_mont384(packed.x+64*c,mont[c],52);
        (void)avxpos4_from_mont384(packed.y+64*c,mont[2+c],52);
    }
    set_z(packed.z,finite);memset(packed.z+64,0,64*sizeof(uint64_t));
    uint8_t wanted=(uint8_t)((1u<<n)-1);
    return (avxpos4_r52_g2_jac8_subgroup(&packed)&finite&wanted)==wanted;
}
