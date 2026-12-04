#include "avxpos4_frontend1.h"
#include "subgroup1_internal.h"
#include "point1_internal.h"

/* XYZ intermediates, no inversion. Inputs are not the public fused layout. */
static uint8_t equal_projective(const uint64_t *a,const uint64_t *b,unsigned group)
{
    unsigned n=16;
    avxpos4_fn mul=group==1?avxpos4_p2_g1vl_comba_mul:avxpos4_p1_g2single_comba_mul;
    avxpos4_fn sqr=group==1?avxpos4_p2_g1vl_comba_sqr:avxpos4_p1_g2single_comba_sqr;
    uint8_t (*zero)(const uint64_t *)=group==1?p1f_zero:p1c_zero;
    uint8_t (*equal)(const uint64_t *,const uint64_t *)=group==1?p1f_equal:p1c_equal;
    uint64_t z1[16],z2[16],lx[16],rx[16],ly[16],ry[16],t[16];
    sqr(z1,a+2*n,a+2*n);sqr(z2,b+2*n,b+2*n);
    mul(lx,a,z2);mul(rx,b,z1);
    mul(t,z2,b+2*n);mul(ly,a+n,t);mul(t,z1,a+2*n);mul(ry,b+n,t);
    uint8_t ai=zero(a+2*n),bi=zero(b+2*n);
    return (uint8_t)(((ai&bi)|((uint8_t)~(ai|bi)&equal(lx,rx)&equal(ly,ry)))&0x01);
}
void avxpos4_r52_g1_jac1_mul_abs_x(avxpos4_g1_jac1 *out,const avxpos4_g1_jac1 *in)
{
    avxpos4_g1_jac1 base=*in;avxpos4_g1_jac1_double(out,&base);
    for (unsigned j=0;j<5;++j) {
        /* Full-curve order-11/order-3 inputs can be equal at these joins. */
        if (j==1 || j==4) avxpos4_g1_jac1_add(out,out,&base);
        else avxpos4_g1_jac1_add_unequal(out,out,&base);
        for (unsigned i=0;i<p1f_doublings[j];++i) avxpos4_g1_jac1_double(out,out);
    }
}
void avxpos4_r52_g2_jac1_mul_abs_x(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in)
{
    avxpos4_g2_jac1 base=*in;avxpos4_g2_jac1_double(out,&base);
    for (unsigned j=0;j<5;++j) {
        /* Unequal supports the order-13 intermediate infinity. */
        avxpos4_g2_jac1_add_unequal(out,out,&base);
        for (unsigned i=0;i<p1f_doublings[j];++i) avxpos4_g2_jac1_double(out,out);
    }
}
void avxpos4_r52_g2_jac1_psi(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in)
{
    p1_g2_xyz p;p1_g2_unpack(&p,in);
    p1c_conjugate(p.x,p.x);p1c_conjugate(p.y,p.y);p1c_conjugate(p.z,p.z);
    P1_FP2_MUL(p.x,p.x,p1c_psi_x);P1_FP2_MUL(p.y,p.y,p1c_psi_y);p1_g2_pack(out,&p);
}
uint8_t avxpos4_r52_g1_jac1_subgroup(const avxpos4_g1_jac1 *in)
{
    if (!in) return 0;
    avxpos4_g1_jac1 scaled;p1_g1_xyz a,b;
    avxpos4_r52_g1_jac1_mul_abs_x(&scaled,in);avxpos4_r52_g1_jac1_mul_abs_x(&scaled,&scaled);
    p1_g1_unpack(&a,&scaled);p1_g1_unpack(&b,in);
    p1f_neg(a.y,a.y);P1_FP_MUL(b.x,b.x,p1f_beta2);
    return equal_projective((const uint64_t *)&a,(const uint64_t *)&b,1);
}
uint8_t avxpos4_r52_g2_jac1_subgroup(const avxpos4_g2_jac1 *in)
{
    if (!in) return 0;
    avxpos4_g2_jac1 scaled,endo;p1_g2_xyz a,b;
    avxpos4_r52_g2_jac1_mul_abs_x(&scaled,in);avxpos4_r52_g2_jac1_psi(&endo,in);
    p1_g2_unpack(&a,&scaled);p1_g2_unpack(&b,&endo);p1f_neg(a.y,a.y);
    return equal_projective((const uint64_t *)&a,(const uint64_t *)&b,2);
}
uint64_t avxpos4_p1_affine_groupcheck1(const blst_p1_affine *in)
{
    if (!in) return 0;
    blst_p1 p;avxpos4_g1_jac1 native;blst_p1_from_affine(&p,in);
    avxpos4_point1_from_mont384((uint64_t *)&native,(const uint64_t *)&p,avxpos4_point1_select(1,"jacobian","add"));
    return !blst_p1_is_inf(&p) && avxpos4_r52_g1_jac1_subgroup(&native);
}
uint64_t avxpos4_p2_affine_groupcheck1(const blst_p2_affine *in)
{
    if (!in) return 0;
    blst_p2 p;avxpos4_g2_jac1 native;blst_p2_from_affine(&p,in);
    avxpos4_point1_from_mont384((uint64_t *)&native,(const uint64_t *)&p,avxpos4_point1_select(2,"jacobian","add"));
    return !blst_p2_is_inf(&p) && avxpos4_r52_g2_jac1_subgroup(&native);
}
