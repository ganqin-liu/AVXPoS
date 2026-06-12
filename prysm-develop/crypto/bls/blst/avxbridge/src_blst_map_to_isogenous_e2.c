/* Minimal avxbridge compat object for hash_to_g2_2x.
 * Exports map_to_isogenous_E2 without pulling full blst server.o.
 */
#include "point.h"
#include "fields.h"
#include "ec_mult.h"

#define div_by_2_fp(ret, a) div_by_2_mod_384((ret), (a), BLS12_381_P)
#define blst_fp_sqrt avxbridge_unused_blst_fp_sqrt
#define blst_fp_is_square avxbridge_unused_blst_fp_is_square
#define blst_fp2_sqrt avxbridge_unused_blst_fp2_sqrt
#define blst_fp2_is_square avxbridge_unused_blst_fp2_is_square
#include "sqrt.c"
#undef blst_fp_sqrt
#undef blst_fp_is_square
#undef blst_fp2_sqrt
#undef blst_fp2_is_square
#undef div_by_2_fp

/*
 * y^2 = x^3 + A'*x + B', isogenous one
 */
static const vec384x Aprime_E2 = {/* 240*i */
                                  {0},
                                  {TO_LIMB_T(0xe53a000003135242), TO_LIMB_T(0x01080c0fdef80285),
                                   TO_LIMB_T(0xe7889edbe340f6bd), TO_LIMB_T(0x0b51375126310601),
                                   TO_LIMB_T(0x02d6985717c744ab), TO_LIMB_T(0x1220b4e979ea5467)}};
static const vec384x Bprime_E2 = {/* 1012 + 1012*i */
                                  {TO_LIMB_T(0x22ea00000cf89db2), TO_LIMB_T(0x6ec832df71380aa4),
                                   TO_LIMB_T(0x6e1b94403db5a66e), TO_LIMB_T(0x75bf3c53a79473ba),
                                   TO_LIMB_T(0x3dd3a569412c0a34), TO_LIMB_T(0x125cdb5e74dc4fd1)},
                                  {TO_LIMB_T(0x22ea00000cf89db2), TO_LIMB_T(0x6ec832df71380aa4),
                                   TO_LIMB_T(0x6e1b94403db5a66e), TO_LIMB_T(0x75bf3c53a79473ba),
                                   TO_LIMB_T(0x3dd3a569412c0a34), TO_LIMB_T(0x125cdb5e74dc4fd1)}};

void map_to_isogenous_E2(POINTonE2 *p, const vec384x u)
{
  static const vec384x minus_A = {
      {0},
      {TO_LIMB_T(0xd4c4fffffcec5869), TO_LIMB_T(0x1da3f3eed25bfd79),
       TO_LIMB_T(0x7fa833c5136fff67), TO_LIMB_T(0x59261433cd540cbd),
       TO_LIMB_T(0x48450f5f2b84682c), TO_LIMB_T(0x07e05d00bf959233)}};
  static const vec384x Z = {/* -2 - i */
                            {TO_LIMB_T(0x87ebfffffff9555c), TO_LIMB_T(0x656fffe5da8ffffa),
                             TO_LIMB_T(0x0fd0749345d33ad2), TO_LIMB_T(0xd951e663066576f4),
                             TO_LIMB_T(0xde291a3d41e980d3), TO_LIMB_T(0x0815664c7dfe040d)},
                            {TO_LIMB_T(0x43f5fffffffcaaae), TO_LIMB_T(0x32b7fff2ed47fffd),
                             TO_LIMB_T(0x07e83a49a2e99d69), TO_LIMB_T(0xeca8f3318332bb7a),
                             TO_LIMB_T(0xef148d1ea0f4c069), TO_LIMB_T(0x040ab3263eff0206)}};
  static const vec384x recip_ZZZ = {/* 1/(Z^3) */
                                    {TO_LIMB_T(0x65018f5c28f598eb), TO_LIMB_T(0xe6020417f022d916),
                                     TO_LIMB_T(0xd6327313288369c7), TO_LIMB_T(0x622ded8eb447156f),
                                     TO_LIMB_T(0xe52a2aee72c2a01f), TO_LIMB_T(0x089812fb8481ffe4)},
                                    {TO_LIMB_T(0x2574eb851eb8619f), TO_LIMB_T(0xdba2e97912925604),
                                     TO_LIMB_T(0x67e495a909e7a18e), TO_LIMB_T(0xdf2da23b8145b8f7),
                                     TO_LIMB_T(0xcf5d3728310ebf6d), TO_LIMB_T(0x11be446236f4c116)}};
  static const vec384x magic_ZZZ = {/* 1/Z^3 = a + b*i */
                                    /* a^2 + b^2 */
                                    {TO_LIMB_T(0xaa7eb851eb8508e0), TO_LIMB_T(0x1c54fdf360989374),
                                     TO_LIMB_T(0xc87f2fc6e716c62e), TO_LIMB_T(0x0124aefb1f9efea7),
                                     TO_LIMB_T(0xb2f8be63e844865c), TO_LIMB_T(0x08b47f775a7ef35a)},
                                    /* (a^2 + b^2)^((P-3)/4) */
                                    {TO_LIMB_T(0xe4132bbd838cf70a), TO_LIMB_T(0x01d769ac83772c19),
                                     TO_LIMB_T(0xa83dd6e974c22e45), TO_LIMB_T(0xbc8ec3e777b08dff),
                                     TO_LIMB_T(0xc035c2042ecf5da3), TO_LIMB_T(0x073929e97f0850bf)}};
  static const vec384x ZxA = {/* 240 - 480*i */
                              {TO_LIMB_T(0xe53a000003135242), TO_LIMB_T(0x01080c0fdef80285),
                               TO_LIMB_T(0xe7889edbe340f6bd), TO_LIMB_T(0x0b51375126310601),
                               TO_LIMB_T(0x02d6985717c744ab), TO_LIMB_T(0x1220b4e979ea5467)},
                              {TO_LIMB_T(0xa989fffff9d8b0d2), TO_LIMB_T(0x3b47e7dda4b7faf3),
                               TO_LIMB_T(0xff50678a26dffece), TO_LIMB_T(0xb24c28679aa8197a),
                               TO_LIMB_T(0x908a1ebe5708d058), TO_LIMB_T(0x0fc0ba017f2b2466)}};
  vec384x uu, tv2, tv4, x2n, gx1, gxd, y2;
#if 0
    vec384x xn, x1n, xd, y, y1, Zuu;
#else
#define xn p->X
#define y p->Y
#define xd p->Z
#define x1n xn
#define y1 y
#define Zuu x2n
#endif
#define sgn0_fp2(a) (sgn0_pty_mont_384x((a), BLS12_381_P, p0) & 1)
  bool_t e1, e2;

  /*
   * as per map_to_curve() from poc/sswu_opt.sage at
   * https://github.com/cfrg/draft-irtf-cfrg-hash-to-curve
   * with 9mod16 twists...
   */
  /* x numerator variants                                             */
  sqr_fp2(uu, u);                     /* uu = u^2                     */
  mul_fp2(Zuu, Z, uu);                /* Zuu = Z * uu                 */
  sqr_fp2(tv2, Zuu);                  /* tv2 = Zuu^2                  */
  add_fp2(tv2, tv2, Zuu);             /* tv2 = tv2 + Zuu              */
  add_fp2(x1n, tv2, BLS12_381_Rx.p2); /* x1n = tv2 + 1                */
  mul_fp2(x1n, x1n, Bprime_E2);       /* x1n = x1n * B                */
  mul_fp2(x2n, Zuu, x1n);             /* x2n = Zuu * x1n              */

  /* x denumenator                                                    */
  mul_fp2(xd, minus_A, tv2);               /* xd = -A * tv2                */
  e1 = vec_is_zero(xd, sizeof(xd));        /* e1 = xd == 0                 */
  vec_select(xd, ZxA, xd, sizeof(xd), e1); /*              # If xd == 0, set xd = Z*A */

  /* y numerators variants                                            */
  sqr_fp2(tv2, xd);             /* tv2 = xd^2                   */
  mul_fp2(gxd, xd, tv2);        /* gxd = xd^3                   */
  mul_fp2(tv2, Aprime_E2, tv2); /* tv2 = A * tv2                */
  sqr_fp2(gx1, x1n);            /* gx1 = x1n^2                  */
  add_fp2(gx1, gx1, tv2);       /* gx1 = gx1 + tv2      # x1n^2 + A*xd^2 */
  mul_fp2(gx1, gx1, x1n);       /* gx1 = gx1 * x1n      # x1n^3 + A*x1n*xd^2 */
  mul_fp2(tv2, Bprime_E2, gxd); /* tv2 = B * gxd                */
  add_fp2(gx1, gx1, tv2);       /* gx1 = gx1 + tv2      # x1^3 + A*x1*xd^2 + B*xd^3 */
  sqr_fp2(tv4, gxd);            /* tv4 = gxd^2                  */
  mul_fp2(tv2, gx1, gxd);       /* tv2 = gx1 * gxd              */
  mul_fp2(tv4, tv4, tv2);       /* tv4 = tv4 * tv2      # gx1*gxd^3 */
  e2 = recip_sqrt_fp2(y1, tv4,  /* y1 = tv4^c1          # (gx1*gxd^3)^((p^2-9)/16) */
                      recip_ZZZ, magic_ZZZ);
  mul_fp2(y1, y1, tv2); /* y1 = y1 * tv2        # gx1*gxd*y1 */
  mul_fp2(y2, y1, uu);  /* y2 = y1 * uu                 */
  mul_fp2(y2, y2, u);   /* y2 = y2 * u                  */

  /* choose numerators                                                */
  vec_select(xn, x1n, x2n, sizeof(xn), e2); /* xn = e2 ? x1n : x2n  */
  vec_select(y, y1, y2, sizeof(y), e2);     /* y  = e2 ? y1 : y2    */

  e1 = sgn0_fp2(u);
  e2 = sgn0_fp2(y);
  cneg_fp2(y, y, e1 ^ e2); /* fix sign of y                */
                           /* return (xn, xd, y, 1)        */

  /* convert (xn, xd, y, 1) to Jacobian projective coordinates        */
  mul_fp2(p->X, xn, xd); /* X = xn * xd                  */
  mul_fp2(p->Y, y, gxd); /* Y = y * xd^3                 */
#ifndef xd
  vec_copy(p->Z, xd, sizeof(xd)); /* Z = xd                       */
#else
#undef xn
#undef y
#undef xd
#undef x1n
#undef y1
#undef Zuu
#undef tv4
#endif
#undef sgn0_fp2
}
