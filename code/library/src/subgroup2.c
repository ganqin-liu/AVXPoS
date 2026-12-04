#include "avxpos4_frontend2.h"
#include "subgroup2_internal.h"
#include "point2_internal.h"

/* XYZ intermediates, no inversion. Inputs are not the public fused layout. */
static uint8_t equal_projective(const uint64_t *a,const uint64_t *b,unsigned group)
{
    unsigned n=16*group;
    avxpos4_fn mul=group==1?avxpos4_p2_g1vl_comba_mul:avxpos4_p2_g2packed_os_mul;
    avxpos4_fn sqr=group==1?avxpos4_p2_g1vl_comba_sqr:avxpos4_p2_g2packed_os_sqr;
    uint8_t (*zero)(const uint64_t *)=group==1?p2f_zero:p2c_zero;
    uint8_t (*equal)(const uint64_t *,const uint64_t *)=group==1?p2f_equal:p2c_equal;
    uint64_t z1[32],z2[32],lx[32],rx[32],ly[32],ry[32],t[32];
    sqr(z1,a+2*n,a+2*n);sqr(z2,b+2*n,b+2*n);
    mul(lx,a,z2);mul(rx,b,z1);
    mul(t,z2,b+2*n);mul(ly,a+n,t);mul(t,z1,a+2*n);mul(ry,b+n,t);
    uint8_t ai=zero(a+2*n),bi=zero(b+2*n);
    return (uint8_t)(((ai&bi)|((uint8_t)~(ai|bi)&equal(lx,rx)&equal(ly,ry)))&0x03);
}
void avxpos4_r52_g1_jac2_mul_abs_x(avxpos4_g1_jac2 *out,const avxpos4_g1_jac2 *in)
{
    avxpos4_g1_jac2 base=*in;avxpos4_g1_jac2_double(out,&base);
    for (unsigned j=0;j<5;++j) {
        /* Full-curve order-11/order-3 inputs can be equal at these joins. */
        if (j==1 || j==4) avxpos4_g1_jac2_add(out,out,&base);
        else avxpos4_g1_jac2_add_unequal(out,out,&base);
        for (unsigned i=0;i<p2f_doublings[j];++i) avxpos4_g1_jac2_double(out,out);
    }
}
void avxpos4_r52_g2_jac2_mul_abs_x(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in)
{
    avxpos4_g2_jac2 base=*in;avxpos4_g2_jac2_double(out,&base);
    for (unsigned j=0;j<5;++j) {
        /* Unequal supports the order-13 intermediate infinity. */
        avxpos4_g2_jac2_add_unequal(out,out,&base);
        for (unsigned i=0;i<p2f_doublings[j];++i) avxpos4_g2_jac2_double(out,out);
    }
}
void avxpos4_r52_g2_jac2_psi(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in)
{
    p2_g2_xyz p;p2_g2_unpack(&p,in);
    p2c_conjugate(p.x,p.x);p2c_conjugate(p.y,p.y);p2c_conjugate(p.z,p.z);
    P2_FP2_MUL(p.x,p.x,p2c_psi_x);P2_FP2_MUL(p.y,p.y,p2c_psi_y);p2_g2_pack(out,&p);
}
uint8_t avxpos4_r52_g1_jac2_subgroup(const avxpos4_g1_jac2 *in)
{
    if (!in) return 0;
    avxpos4_g1_jac2 scaled;p2_g1_xyz a,b;
    avxpos4_r52_g1_jac2_mul_abs_x(&scaled,in);avxpos4_r52_g1_jac2_mul_abs_x(&scaled,&scaled);
    p2_g1_unpack(&a,&scaled);p2_g1_unpack(&b,in);
    p2f_neg(a.y,a.y);P2_FP_MUL(b.x,b.x,p2f_beta2);
    return equal_projective((const uint64_t *)&a,(const uint64_t *)&b,1);
}
uint8_t avxpos4_r52_g2_jac2_subgroup(const avxpos4_g2_jac2 *in)
{
    if (!in) return 0;
    avxpos4_g2_jac2 scaled,endo;p2_g2_xyz a,b;
    avxpos4_r52_g2_jac2_mul_abs_x(&scaled,in);avxpos4_r52_g2_jac2_psi(&endo,in);
    p2_g2_unpack(&a,&scaled);p2_g2_unpack(&b,&endo);p2v_neg(a.y,a.y);
    return equal_projective((const uint64_t *)&a,(const uint64_t *)&b,2);
}
uint64_t avxpos4_p1_affines_groupcheck_batch2(const blst_p1_affine *in,size_t n)
{
    if (!in || !n || n>2) return 0;
    p2_g1_xyz p;avxpos4_g1_jac2 packed;
    uint64_t x[2][6]={{0}},y[2][6]={{0}};uint8_t finite=0;
    for (unsigned i=0;i<n;++i) {
        memcpy(x[i],&in[i].x,sizeof(x[i]));memcpy(y[i],&in[i].y,sizeof(y[i]));
        uint64_t nonzero=0;for (unsigned j=0;j<6;++j) nonzero|=x[i][j]|y[i][j];
        if (nonzero) finite|=(uint8_t)(1u<<i);
    }
    avxpos4_fp2lane_from_mont384(p.x,(const uint64_t (*)[6])x);
    avxpos4_fp2lane_from_mont384(p.y,(const uint64_t (*)[6])y);p2f_keep(p.z,p2f_one,finite);
    p2_g1_pack(&packed,&p);uint8_t wanted=(uint8_t)((1u<<n)-1);
    return (avxpos4_r52_g1_jac2_subgroup(&packed)&finite&wanted)==wanted;
}
uint64_t avxpos4_p2_affines_groupcheck_batch2(const blst_p2_affine *in,size_t n)
{
    if (!in || !n || n>2) return 0;
    p2_g2_xyz p;avxpos4_g2_jac2 packed;
    uint64_t x[2][2][6]={{{0}}},y[2][2][6]={{{0}}};uint8_t finite=0;
    for (unsigned i=0;i<n;++i) {
        memcpy(x[i],&in[i].x,sizeof(x[i]));memcpy(y[i],&in[i].y,sizeof(y[i]));
        uint64_t nonzero=0;
        for (unsigned c=0;c<2;++c) for (unsigned j=0;j<6;++j) nonzero|=x[i][c][j]|y[i][c][j];
        if (nonzero) finite|=(uint8_t)(1u<<i);
    }
    p2c_from_mont384(p.x,(const uint64_t (*)[2][6])x);p2c_from_mont384(p.y,(const uint64_t (*)[2][6])y);
    p2c_keep(p.z,p2c_one,finite);p2_g2_pack(&packed,&p);uint8_t wanted=(uint8_t)((1u<<n)-1);
    return (avxpos4_r52_g2_jac2_subgroup(&packed)&finite&wanted)==wanted;
}
