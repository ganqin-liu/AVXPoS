/* One-message R52 degree-3 isogeny and target-curve cofactor chain. */
#include "hash1_internal.h"
#include "subgroup1_internal.h"
#include "point1_internal.h"
#include "optimization_config.h"
#define M P1_FP2_MUL
#define S P1_FP2_SQR
#define SOP P1_FP2_SOP
#define add p1f_add

static void mul_add(uint64_t out[16],const uint64_t a[16],const uint64_t b[16],
    const uint64_t c[16],const uint64_t d[16],unsigned mode)
{
    if (mode) SOP(out,a,b,c,d);
    else { uint64_t t[16],s[16];M(t,a,b);M(s,c,d);add(out,t,s); }
}

static void isogeny_xyz(p1_g2_xyz *out,const p1_g2_xyz *in,unsigned mode)
{
    uint64_t z2[16],z4[16],z6[16],z3[16],xn[16],xd[16],yn[16],yd[16],t[16];
    p1_g2_xyz result;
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

void avxpos4_r52_g2_isogeny1(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in,unsigned mode)
{
    p1_g2_xyz x,result;p1_g2_unpack(&x,in);isogeny_xyz(&result,&x,mode);p1_g2_pack(out,&result);
}
void avxpos4_r52_g2_clear_cofactor1(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in)
{
    avxpos4_g2_jac1 t0,t1,result;
#if AVXPOS4_OPT_COFACTOR_PSI
    avxpos4_r52_g2_jac1_psi(&t1,in);avxpos4_g2_jac1_double(&result,&t1);
    avxpos4_r52_g2_jac1_psi(&result,&result);p1_g2_neg(&t0,in);p1_g2_neg(&t1,&t1);
#else
    avxpos4_g2_jac1_double(&result,in);
    avxpos4_r52_g2_jac1_psi(&result,&result);avxpos4_r52_g2_jac1_psi(&result,&result);
    p1_g2_neg(&t0,in);avxpos4_r52_g2_jac1_psi(&t1,&t0);
#endif
    avxpos4_g2_jac1_add(&result,&result,&t0);avxpos4_g2_jac1_add(&result,&result,&t1);
    avxpos4_r52_g2_jac1_mul_abs_x(&t0,in);
    avxpos4_g2_jac1_add(&t0,&t0,in);avxpos4_g2_jac1_add(&t0,&t0,&t1);
    avxpos4_r52_g2_jac1_mul_abs_x(&t1,&t0);avxpos4_g2_jac1_add(out,&result,&t1);
}
