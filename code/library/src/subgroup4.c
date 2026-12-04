#include "avxpos4_frontend4.h"
#include "subgroup4_internal.h"
#include "field4_internal.h"

/* Cross products compare Jacobian points without inversions, including
 * arbitrary infinity X/Y. Every temporary is normalized [0,2p). */
static uint8_t equal_projective(const uint64_t *a,const uint64_t *b,unsigned group)
{
    unsigned n=32*group;
    avxpos4_fn mul=group==1?avxpos4_p4_g1vl_comba_mul:avxpos4_p4_g2packed_os_mul;
    avxpos4_fn sqr=group==1?avxpos4_p4_g1vl_comba_sqr:avxpos4_p4_g2packed_os_sqr;
    uint8_t (*zero)(const uint64_t *)=group==1?f4_zero:f2_zero;
    uint8_t (*equal)(const uint64_t *,const uint64_t *)=group==1?f4_equal:f2_equal;
    uint64_t z1[64],z2[64],lx[64],rx[64],ly[64],ry[64],t[64];
    sqr(z1,a+2*n,a+2*n);sqr(z2,b+2*n,b+2*n);
    mul(lx,a,z2);mul(rx,b,z1);
    mul(t,z2,b+2*n);mul(ly,a+n,t);mul(t,z1,a+2*n);mul(ry,b+n,t);
    uint8_t ai=zero(a+2*n),bi=zero(b+2*n);
    return (uint8_t)(((ai&bi)|((uint8_t)~(ai|bi)&equal(lx,rx)&equal(ly,ry)))&0x0f);
}

void avxpos4_r52_g1_jac4_mul_abs_x(avxpos4_g1_jac4 *out,const avxpos4_g1_jac4 *in)
{
    avxpos4_g1_jac4 base=*in;avxpos4_g1_jac4_double(out,&base);
    for (unsigned j=0;j<5;++j) {
        /* Finite equal points are possible at k=12 and k=230901736800256
         * for order-11 and order-3 points on the full curve. */
        if (j==1 || j==4) avxpos4_g1_jac4_add(out,out,&base);
        else avxpos4_g1_jac4_add_unequal(out,out,&base);
        for (unsigned i=0;i<f4_doublings[j];++i) avxpos4_g1_jac4_double(out,out);
    }
}

void avxpos4_r52_g2_jac4_mul_abs_x(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in)
{
    avxpos4_g2_jac4 base=*in;avxpos4_g2_jac4_double(out,&base);
    for (unsigned j=0;j<5;++j) {
        /* gcd(k-1,#E2)=1 at every join. Infinity is still needed at
         * k=104 for order-13 points; the unequal API handles it. */
        avxpos4_g2_jac4_add_unequal(out,out,&base);
        for (unsigned i=0;i<f4_doublings[j];++i) avxpos4_g2_jac4_double(out,out);
    }
}

void avxpos4_r52_g2_jac4_psi(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in)
{
    avxpos4_g2_jac4 result;
    f2_conjugate(result.x,in->x);f2_conjugate(result.y,in->y);f2_conjugate(result.z,in->z);
    F2_MUL(result.x,result.x,f2_psi_x);F2_MUL(result.y,result.y,f2_psi_y);*out=result;
}

uint8_t avxpos4_r52_g1_jac4_subgroup(const avxpos4_g1_jac4 *in)
{
    if (!in) return 0;
    avxpos4_g1_jac4 scaled,endo=*in;
    avxpos4_r52_g1_jac4_mul_abs_x(&scaled,in);avxpos4_r52_g1_jac4_mul_abs_x(&scaled,&scaled);
    f4_neg(scaled.y,scaled.y);F4_MUL(endo.x,in->x,f4_beta2);
    return equal_projective((const uint64_t *)&scaled,(const uint64_t *)&endo,1);
}

uint8_t avxpos4_r52_g2_jac4_subgroup(const avxpos4_g2_jac4 *in)
{
    if (!in) return 0;
    avxpos4_g2_jac4 scaled,endo;
    avxpos4_r52_g2_jac4_mul_abs_x(&scaled,in);f8_neg(scaled.y,scaled.y);
    avxpos4_r52_g2_jac4_psi(&endo,in);
    return equal_projective((const uint64_t *)&scaled,(const uint64_t *)&endo,2);
}

uint64_t avxpos4_p1_affines_groupcheck_batch4(const blst_p1_affine *in,size_t n)
{
    if (!in || n==0 || n>4) return 0;
    avxpos4_g1_jac4 packed;uint64_t x[4][6]={{0}},y[4][6]={{0}};uint8_t finite=0;
    for (unsigned i=0;i<n;++i) {
        memcpy(x[i],&in[i].x,sizeof(x[i]));memcpy(y[i],&in[i].y,sizeof(y[i]));
        uint64_t nonzero=0;for (unsigned j=0;j<6;++j) nonzero|=x[i][j]|y[i][j];
        if (nonzero) finite|=(uint8_t)(1u<<i);
    }
    avxpos4_fp4_from_mont384(packed.x,(const uint64_t (*)[6])x);
    avxpos4_fp4_from_mont384(packed.y,(const uint64_t (*)[6])y);f4_keep(packed.z,f4_one,finite);
    uint8_t wanted=(uint8_t)((1u<<n)-1);
    return (avxpos4_r52_g1_jac4_subgroup(&packed)&finite&wanted)==wanted;
}

uint64_t avxpos4_p2_affines_groupcheck_batch4(const blst_p2_affine *in,size_t n)
{
    if (!in || n==0 || n>4) return 0;
    avxpos4_g2_jac4 packed;uint64_t x[4][2][6]={{{0}}},y[4][2][6]={{{0}}};uint8_t finite=0;
    for (unsigned i=0;i<n;++i) {
        memcpy(x[i],&in[i].x,sizeof(x[i]));memcpy(y[i],&in[i].y,sizeof(y[i]));
        uint64_t nonzero=0;
        for (unsigned c=0;c<2;++c) for (unsigned j=0;j<6;++j) nonzero|=x[i][c][j]|y[i][c][j];
        if (nonzero) finite|=(uint8_t)(1u<<i);
    }
    f2_from_mont384(packed.x,(const uint64_t (*)[2][6])x);f2_from_mont384(packed.y,(const uint64_t (*)[2][6])y);
    f2_keep(packed.z,f2_one,finite);uint8_t wanted=(uint8_t)((1u<<n)-1);
    return (avxpos4_r52_g2_jac4_subgroup(&packed)&finite&wanted)==wanted;
}
