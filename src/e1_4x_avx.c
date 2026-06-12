#include "batch_avx.h"
typedef __mmask8 mask8_t;
void vec8x1_to_p1_4x(blst_p1_4x *r, const fp_8x1w pa, const fp_8x1w paz)
{
    __m512i xy64[SWORDS], zz64[SWORDS];
    uint64_t tmp[8];
    blst_p1 *dst = *r;
    int i;

    conv_48to64_fp_8x1w(xy64, pa);
    conv_48to64_fp_8x1w(zz64, paz);

    for (i = 0; i < SWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, xy64[i]);
        dst[0].y.l[i] = tmp[0];
        dst[1].y.l[i] = tmp[1];
        dst[2].y.l[i] = tmp[2];
        dst[3].y.l[i] = tmp[3];
        dst[0].x.l[i] = tmp[4];
        dst[1].x.l[i] = tmp[5];
        dst[2].x.l[i] = tmp[6];
        dst[3].x.l[i] = tmp[7];

        _mm512_storeu_si512((void *)tmp, zz64[i]);
        dst[0].z.l[i] = tmp[4];
        dst[1].z.l[i] = tmp[5];
        dst[2].z.l[i] = tmp[6];
        dst[3].z.l[i] = tmp[7];
    }
}
void p1_4x_to_vec8x1(fp_8x1w r, fp_8x1w rz, const blst_p1_4x *p)
{
    __m512i xy64[SWORDS], zz64[SWORDS];
    const blst_p1 *src = *p;
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        xy64[i] = VSET(src[3].x.l[i], src[2].x.l[i], src[1].x.l[i], src[0].x.l[i],
                       src[3].y.l[i], src[2].y.l[i], src[1].y.l[i], src[0].y.l[i]);
        zz64[i] = VSET(src[3].z.l[i], src[2].z.l[i], src[1].z.l[i], src[0].z.l[i],
                       src[3].z.l[i], src[2].z.l[i], src[1].z.l[i], src[0].z.l[i]);
    }

    conv_64to48_fp_8x1w(r, xy64);
    conv_64to48_fp_8x1w(rz, zz64);
}

static inline void select_fp_8x1w_local(fp_8x1w out, const fp_8x1w true_val,
                                        const fp_8x1w false_val, mask8_t mask)
{
    for (int i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void pointe1_4x_vec_select(fp_8x1w r, const fp_8x1w pa, const fp_8x1w pb,
                                         fp_8x1w rz, const fp_8x1w paz, const fp_8x1w pbz,
                                         mask8_t sel_a)
{
    select_fp_8x1w_local(r, pa, pb, sel_a);
    select_fp_8x1w_local(rz, paz, pbz, sel_a);
}

static inline mask8_t is_zero_vec8(const fp_8x1w a)
{
    __m512i accum = a[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    for (int i = 1; i < NWORDS; i++)
        accum = _mm512_or_si512(accum, a[i]);

    nz_mask = _mm512_test_epi64_mask(accum, accum);
    for (int lane = 0; lane < 4; lane++)
    {
        const mask8_t lane_mask = (mask8_t)((1u << lane) | (1u << (lane + 4)));
        if ((nz_mask & lane_mask) == 0)
            zero_mask |= lane_mask;
    }

    return zero_mask;
}

static inline mask8_t vec_check_high8_zero(const fp_8x1w v)
{
    __m512i accum = v[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    for (int i = 1; i < NWORDS; i++)
        accum = _mm512_or_si512(accum, v[i]);

    nz_mask = _mm512_test_epi64_mask(accum, accum);
    for (int lane = 0; lane < 4; lane++)
    {
        if ((nz_mask & (mask8_t)(1u << lane)) == 0)
            zero_mask |= (mask8_t)((1u << lane) | (1u << (lane + 4)));
    }

    return zero_mask;
}

void pointe1_dadd_4x(pointe1_4x *r, const pointe1_4x *pa, const pointe1_4x *pb)
{
    fp_8x1w t1, t2, t3, t4, s1, u1, dblsxh, dblr, addsxh, addr, rt;
    mask8_t p1inf, p2inf, doa;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);
    p1inf = is_zero_vec8(pa->zz);
    p2inf = is_zero_vec8(pb->zz);

    adlr_fp_8x1w(dblsxh, pa->xy, pa->xy); // 1. sx | h
    blend_0x0F(t1, pa->xy, pa->zz);       // x1 | z1
    blend_0x0F(t2, pa->xy, pb->zz);       // x1 | z2

    mul_fp_8x1w(rt, t1, t2); // 2. x1^2 | z1*z2

    adlr_fp_8x1w(dblr, rt, rt); // 3. r=2*x1^2 | ..

    blend_0x0F(t3, pa->zz, pb->zz); // p1z | p2z
    sqr_fp_8x1w(t3, t3);            // 4. z1^2 | z2^2

    perm_var(t2, pb->xy, m0);       // y2 | x2
    blend_0x0F(t1, t2, pb->zz);     // y2 | z2
    blend_0x0F(t4, pa->zz, pa->xy); // z1 | y1
    mul_fp_8x1w(s1, t1, t4);        // 5. z1y2  |  y1z2

    mul_fp_8x1w(s1, s1, t3); // 6. s2=z1^3*y2  | s1=y1*z2^3

    perm_var(t2, pa->xy, m0);   // y1 |x1
    blend_0x0F(u1, pb->xy, t2); // x2 | x1
    mul_fp_8x1w(t1, u1, t3);    // 7. u2=X2*Z1^2  | u1=X1*Z2^2

    perm_var(u1, t1, m0);            // u1 | u2
    aass_fp2_4x2x1w(addsxh, u1, t1); // 8.sx | h sx=u2+u1 h=u2-u1

    perm_var(t1, s1, m0);          // s1 | s2
    blend_0x0F(t2, rt, t1);        // x1^2 | s2
    blend_0x0F(t1, dblr, s1);      // 2*x1^2 | s1
    aass_fp2_4x2x1w(addr, t2, t1); // 9.r = 3*x1^2 | r =s2-s1

    perm_var(dblr, addr, m0); // .. | 3*x1^2

    // if u2-u1=0 dbl else add
    doa = vec_check_high8_zero(addsxh);
    pointe1_4x_vec_select(addsxh, dblsxh, addsxh, addr, dblr, addr, doa);
    select_fp_8x1w_local(rt, pa->zz, rt, doa);
    select_fp_8x1w_local(s1, pa->xy, s1, doa);
    select_fp_8x1w_local(u1, pa->xy, u1, doa);

    perm_var(t1, addsxh, m0); // h | sx
    blend_0x0F(t1, t1, addr); // h | r
    sqr_fp_8x1w(t1, t1);      // 10. h^2 | r^2

    perm_var(t2, t1, m1);        // h^2 | h^2
    mul_fp_8x1w(t2, addsxh, t2); // 11. h^2*sx | h^3

    blend_0x0F(rt, u1, rt);     // u1 | z1z2
    blend_0x0F(t3, t1, addsxh); // h^2 | h
    mul_fp_8x1w(rt, rt, t3);    // 12. h^2*u1 | z3=h*z1z2

    perm_var(t1, t1, m0);    // r^2 | r^2
    sub_fp_8x1w(t1, t1, t2); // 13. x3=r^2-h^2*sx |..

    sblr_fp_8x1w(t3, rt, t1); // 14. h^2*u1-x3 |..

    blend_0x0F(s1, t3, s1);  // h^2*u1-x3 | s1
    perm_var(t4, addr, m0);  // r |  ..
    blend_0x0F(t2, t4, t2);  // r |  h^3
    mul_fp_8x1w(t3, s1, t2); // 15. r*(h^2*u1-x3) | h^3*s1

    perm_var(t2, t3, m0);    // h^3*s1 | r*(h^2*u1-x3)
    sub_fp_8x1w(t2, t2, t3); // 16. .. | y3=r*(h^2*u1-x3)-h^3*s1
    blend_0x0F(t1, t1, t2);  // x3 | y3
    perm_var(rt, rt, m2);    // z3 | z3

    pointe1_4x_vec_select(t1, pa->xy, t1, rt, pa->zz, rt, p2inf);
    pointe1_4x_vec_select(r->xy, pb->xy, t1, r->zz, pb->zz, rt, p1inf);
}
void pointe1_add_4x(pointe1_4x *r, const pointe1_4x *pa, const pointe1_4x *pb)
{
    fp_8x1w t1, t2, t3, t4, s1, u1, z1z2, z2z1, jv, h, rr;
    mask8_t p1inf, p2inf;
    p1inf = is_zero_vec8(pa->zz);
    p2inf = is_zero_vec8(pb->zz);
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);

    blend_0x0F(t4, pa->zz, pb->zz); // z1 | z2
    sqr_fp_8x1w(z1z2, t4);          // 1.z1^2 | z2^2

    mul_fp_8x1w(t4, z1z2, t4); // 2.z1^3 | z2^3

    perm_var(t3, pb->xy, m0);   // y2 | x2
    blend_0x0F(t2, t3, pa->xy); // y2 | y1
    mul_fp_8x1w(jv, t2, t4);    // 3.s2=y2*z1^3 | s1=y1*z2^3

    perm_var(z2z1, z1z2, m0);   // z2^2 | z1^2
    blend_0x0F(t1, pa->xy, t3); // x1 | x2
    mul_fp_8x1w(u1, z2z1, t1);  // 4.u1=x1*z2^2 | u2=x2*z1^2

    perm_var(s1, jv, m0);    // s1 | s2
    perm_var(t2, u1, m0);    // u2 | u1
    blend_0x0F(t3, t2, s1);  // u2 | s2
    blend_0x0F(t4, u1, jv);  // u1 | s1
    sblr_fp_8x1w(h, t3, t4); // 5.h=u2-u1 | s2-s1

    add_fp_8x1w(rr, h, h); // 6.2h | r=2*(s2-s1)

    sqr_fp_8x1w(t4, rr); // 7. i=(2h)^2 | r^2

    perm_var(t3, t4, m1);    // i | i
    blend_0x0F(t2, h, t2);   // h | u1
    mul_fp_8x1w(jv, t3, t2); // 8.j=h*i | v=u1*i

    perm_var(t3, t4, m0);        // r^2 | i
    blend_0x0F(t3, t3, pa->zz);  // r^2 | z1
    blend_0x0F(t2, jv, pb->zz);  // j | z2
    ssaa_fp2_4x2x1w(t4, t3, t2); // 9. r^2-j | z1+z2

    blend_0x0F(t1, t2, t4);  // j | z1+z2
    blend_0x0F(s1, s1, t4);  // s1 | z1+z2
    mul_fp_8x1w(t3, s1, t1); // 10. s1*j | (z1+z2)^2

    blend_0x0F(t4, t4, t3);   // r^2-j |(z1+z2)^2
    perm_var(t1, jv, m0);     // v | j
    blend_0x0F(t1, t1, z2z1); // v | z1^2
    sub_fp_8x1w(s1, t4, t1);  // 11. r^2-j-v | (z1+z2)^2-z1^2

    blend_0x0F(t1, t1, z1z2); // v | z2^2
    sub_fp_8x1w(s1, s1, t1);  // 12. x3=r^2-j-2v | (z1+z2)^2-z1^2-z2^2

    sblr_fp_8x1w(t1, t1, s1); // 13.v-x3 | ..

    blend_0x0F(t1, t1, s1);  // v-x3 | (z1+z2)^2-z1^2-z2^2
    perm_var(t1, t1, m0);    // (z1+z2)^2-z1^2-z2^2 | v-x3
    blend_0x0F(t2, h, rr);   // h | r
    mul_fp_8x1w(t1, t1, t2); // 14.z3=((z1+z2)^2-z1^2-z2^2)*h | r*(v-x3)

    perm_var(t3, t3, m0); // .. | s1*j
    sub_fp_8x1w(t2, t1, t3);
    sub_fp_8x1w(t2, t2, t3); // 16. .. | y3=r*(v-x3)-2*s1*j

    blend_0x0F(s1, s1, t2); // x3 | y3
    perm_var(t1, t1, m1);   // z3 | z3
    pointe1_4x_vec_select(s1, pa->xy, s1, t1, pa->zz, t1, p2inf);
    pointe1_4x_vec_select(r->xy, pb->xy, s1, r->zz, pb->zz, t1, p1inf);
}
void pointe1_double_4x(pointe1_4x *r, const pointe1_4x *pa)
{
    fp_8x1w t1, t2, t3, t4, t5, t6, c;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);

    sqr_fp_8x1w(t1, pa->xy); // 1.a=x^2 |  b=y^2

    perm_var(t2, t1, m0);       // b | a
    blend_0x0F(t3, pa->xy, t2); // x1 | a
    adlr_fp_8x1w(t4, t2, t3);   // 2. x1+b | 2a

    blend_0x0F(t5, t4, t1); // x1+b | b
    sqr_fp_8x1w(c, t5);     // 3. (x1+b)^2 | c=b^2

    blend_0x0F(t2, c, t4);       // (x1+b)^2 | 2a
    perm_var(t1, t1, m1);        // a | a
    ssaa_fp2_4x2x1w(t3, t2, t1); // 4. (x1+b)^2-a | e=3a

    perm_var(c, c, m2);        // c | c
    blend_0x0F(t6, t3, c);     //(x1+b)^2-a | c
    ssaa_fp2_4x2x1w(c, t6, c); // 5.(x1+b)^2-a-c | 2c

    add_fp_8x1w(c, c, c); // 6.d=2*((x1+b)^2-a-c) | 4c

    sqr_fp_8x1w(t2, t3); // 7. .. | f=e^2

    perm_var(t4, t2, m0);       // f | ..
    blend_0x0F(t4, t4, c);      // f | 4c
    ssaa_fp2_4x2x1w(t4, t4, c); // 8.f-d | 8c

    blend_0x0F(t1, t4, pa->zz); // f-d | z1
    blend_0x0F(c, c, pa->zz);   // d | z1
    ssaa_fp2_4x2x1w(t2, t1, c); // 9.x3=f-2d | 2*z1

    sblr_fp_8x1w(t5, c, t2); // 10.d-x3 | ..

    perm_var(t3, t3, m0);       //  e | ..
    blend_0x0F(t5, t5, t2);     // d-x3 | 2*z1
    blend_0x0F(t3, t3, pa->xy); // e | y1
    mul_fp_8x1w(r->zz, t3, t5); // 11. e*(d-x3) | z3=2*z1*y1

    perm_var(t1, r->zz, m0); // .. | e*(d-x3)
    sub_fp_8x1w(t3, t1, t4); // 12. .. | y3=e*(d-x3)-8c

    blend_0x0F(r->xy, t2, t3);  // x3 | y3
    perm_var(r->zz, r->zz, m2); // z3 | z3
}

static void blstp1_quad_to_pointe1_4x_local(pointe1_4x *out, const blst_p1 in[4])
{
    blst_p1_4x tmp;

    memcpy(tmp, in, sizeof(tmp));
    vec_zero(out, sizeof(*out));
    p1_4x_to_vec8x1(out->xy, out->zz, &tmp);
}

static void pointe1_4x_to_blstp1_quad_local(blst_p1 out[4], const pointe1_4x *in)
{
    blst_p1_4x tmp;

    vec8x1_to_p1_4x(&tmp, in->xy, in->zz);
    memcpy(out, tmp, sizeof(tmp));
}

static void sigma_blstp1_local(blst_p1 *out, const blst_p1 *in)
{
    static const vec384 beta = {
        TO_LIMB_T(0xcd03c9e48671f071), TO_LIMB_T(0x5dab22461fcda5d2),
        TO_LIMB_T(0x587042afd3851b95), TO_LIMB_T(0x8eb60ebe01bacb9e),
        TO_LIMB_T(0x03f97d6e83d050d2), TO_LIMB_T(0x18f0206554638741)};

    vec_copy(out, in, sizeof(*out));
    mul_fp(out->z.l, in->z.l, beta);
}

static void pointe1_times_minus_z_4x_local(pointe1_4x *out, const pointe1_4x *in)
{
    blst_p1 tmp[4];

    pointe1_double_4x(out, in);
    pointe1_dadd_4x(out, out, in);
    for (size_t n = 2; n > 0; n--)
        pointe1_double_4x(out, out);

    pointe1_dadd_4x(out, out, in);
    for (size_t n = 3; n > 0; n--)
        pointe1_double_4x(out, out);

    pointe1_dadd_4x(out, out, in);
    for (size_t n = 9; n > 0; n--)
        pointe1_double_4x(out, out);

    pointe1_dadd_4x(out, out, in);
    for (size_t n = 32; n > 0; n--)
        pointe1_double_4x(out, out);

    pointe1_dadd_4x(out, out, in);
    for (size_t n = 15; n > 0; n--)
        pointe1_double_4x(out, out);

    pointe1_double_4x(out, out);
    pointe1_4x_to_blstp1_quad_local(tmp, out);
    blstp1_quad_to_pointe1_4x_local(out, tmp);
}

static mask8_t pointe1_is_inf_mask_4x_local(const pointe1_4x *p)
{
    return is_zero_vec8(p->zz);
}

static mask8_t subgroup_test_g1_pointe1_4x_local(const pointe1_4x *in)
{
    pointe1_4x mz, mz2;
    blst_p1 pin_quad[4], lhs[4], rhs[4];
    mask8_t mask = 0;

    pointe1_4x_to_blstp1_quad_local(pin_quad, in);
    pointe1_times_minus_z_4x_local(&mz, in);
    pointe1_times_minus_z_4x_local(&mz2, &mz);
    pointe1_4x_to_blstp1_quad_local(lhs, &mz2);

    for (int lane = 0; lane < 4; lane++)
    {
        blst_p1_cneg(&lhs[lane], 1);
        sigma_blstp1_local(&rhs[lane], &pin_quad[lane]);
        sigma_blstp1_local(&rhs[lane], &rhs[lane]);
        blst_p1_from_jacobian(&lhs[lane], &lhs[lane]);
        blst_p1_from_jacobian(&rhs[lane], &rhs[lane]);
        if (blst_p1_is_equal(&lhs[lane], &rhs[lane]))
            mask |= (mask8_t)((1u << lane) | (1u << (lane + 4)));
    }

    return mask;
}

bool_t groupcheck_g1_4x(const blst_p1 in[4], uint8_t out_mask[4])
{
    pointe1_4x vin;
    mask8_t subgroup_mask;
    mask8_t inf_mask;
    mask8_t ok_mask;

    blstp1_quad_to_pointe1_4x_local(&vin, in);
    subgroup_mask = subgroup_test_g1_pointe1_4x_local(&vin);
    inf_mask = pointe1_is_inf_mask_4x_local(&vin);
    ok_mask = subgroup_mask & (mask8_t)(~inf_mask);

    if (out_mask != NULL)
    {
        for (int lane = 0; lane < 4; lane++)
        {
            const mask8_t lane_mask = (mask8_t)((1u << lane) | (1u << (lane + 4)));
            out_mask[lane] = (uint8_t)(((ok_mask & lane_mask) == lane_mask) ? 1 : 0);
        }
    }

    return (bool_t)(ok_mask == 0xFF);
}

static inline void select_pointe1_4x_local(pointe1_4x *out, const pointe1_4x *true_val,
                                           const pointe1_4x *false_val, mask8_t mask)
{
    select_fp_8x1w_local(out->xy, true_val->xy, false_val->xy, mask);
    select_fp_8x1w_local(out->zz, true_val->zz, false_val->zz, mask);
}

static void pointe1_neg_y_4x_local(pointe1_4x *out, const pointe1_4x *in)
{
    fp_8x1w zero, neg;

    vec_zero(zero, sizeof(zero));
    sub_fp_8x1w(neg, zero, in->xy);
    select_fp_8x1w_local(out->xy, neg, in->xy, 0x0F);
    vec_copy(out->zz, in->zz, sizeof(out->zz));
}

static limb_t get_wval_4x_local(const byte *d, size_t off, size_t bits)
{
    size_t top = off + bits - 1;
    limb_t ret;

    ret = ((limb_t)d[top / 8] << 8) | d[off / 8];
    return ret >> (off % 8);
}

static limb_t booth_encode_4x_local(limb_t wval, size_t sz)
{
    limb_t mask = 0 - (wval >> sz);

    wval = (wval + 1) >> 1;
    wval = (wval ^ mask) - mask;
    return wval;
}

#ifndef POINTE1_4X_WBITS
#define POINTE1_4X_WBITS WINDOWSIZEGLV
#endif
#define POINTE1_4X_WMASK ((1u << POINTE1_4X_WBITS) - 1u)
#define POINTE1_4X_WTABLE (1u << (POINTE1_4X_WBITS - 1))

static inline uint32_t ct_eq_u8_bit_4x_local(uint8_t a, uint8_t b)
{
    uint32_t x = (uint32_t)(uint8_t)(a ^ b);
    return ((x - 1u) >> 31) & 1u;
}

static mask8_t mask_eq_u8_4x_local(const uint8_t v[4], uint8_t target)
{
    mask8_t m = 0;

    for (int lane = 0; lane < 4; lane++)
    {
        mask8_t lane_mask = (mask8_t)((1u << lane) | (1u << (lane + 4)));
        m |= (mask8_t)(lane_mask & (mask8_t)(0u - ct_eq_u8_bit_4x_local(v[lane], target)));
    }
    return m;
}

static mask8_t pointe1_4x_gather_booth_w5_local(pointe1_4x *out,
                                                const pointe1_4x table[POINTE1_4X_WTABLE],
                                                const limb_t booth_idx[4])
{
    uint8_t abs_idx[4];
    mask8_t sign_mask = 0;
    pointe1_4x neg;

    for (int lane = 0; lane < 4; lane++)
    {
        mask8_t lane_mask = (mask8_t)((1u << lane) | (1u << (lane + 4)));
        abs_idx[lane] = (uint8_t)(booth_idx[lane] & POINTE1_4X_WMASK);
        sign_mask |= (mask8_t)(lane_mask & (mask8_t)(0u - ((booth_idx[lane] >> POINTE1_4X_WBITS) & 1u)));
    }

    *out = table[0];
    for (int i = 2; i <= POINTE1_4X_WTABLE; i++)
    {
        mask8_t m = mask_eq_u8_4x_local(abs_idx, (uint8_t)i);
        select_pointe1_4x_local(out, &table[i - 1], out, m);
    }

    pointe1_neg_y_4x_local(&neg, out);
    select_pointe1_4x_local(out, &neg, out, sign_mask);
    return mask_eq_u8_4x_local(abs_idx, 0);
}

static void pointe1_4x_precompute_w5_local(pointe1_4x row[POINTE1_4X_WTABLE], const pointe1_4x *point)
{
    size_t i, j;

    row[0] = *point;
    pointe1_double_4x(&row[1], point);
    for (i = 2, j = 1; i < POINTE1_4X_WTABLE; i += 2, j++)
    {
        pointe1_add_4x(&row[i], &row[j], &row[j - 1]);
        pointe1_double_4x(&row[i + 1], &row[j]);
    }
}

void pointe1_4x_mult_w5(pointe1_4x *out, const pointe1_4x *in,
                        const byte *scalars[4], size_t bits)
{
    static const byte zero_scalar[32] = {0};
    limb_t booth[4];
    limb_t wmask;
    size_t j, window;
    pointe1_4x sum, row;
    pointe1_4x table[POINTE1_4X_WTABLE];
    mask8_t ret_is_inf, row_is_inf, sum_is_inf;

    if (bits == 0)
    {
        *out = *in;
        for (int i = 0; i < NWORDS; i++)
            out->zz[i] = _mm512_setzero_si512();
        return;
    }

    pointe1_4x_precompute_w5_local(table, in);

    window = bits % POINTE1_4X_WBITS;
    wmask = ((limb_t)1 << (window + 1)) - 1;
    bits -= window;
    for (int lane = 0; lane < 4; lane++)
    {
        const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
        limb_t w = bits ? get_wval_4x_local(s, bits - 1, window + 1)
                        : ((limb_t)s[0] << 1);
        booth[lane] = booth_encode_4x_local(w & wmask, POINTE1_4X_WBITS);
    }
    ret_is_inf = pointe1_4x_gather_booth_w5_local(out, table, booth);

    while (bits > 0)
    {
        for (j = 0; j < POINTE1_4X_WBITS; j++)
            pointe1_double_4x(out, out);

        window = POINTE1_4X_WBITS;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        for (int lane = 0; lane < 4; lane++)
        {
            const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
            limb_t w = bits ? get_wval_4x_local(s, bits - 1, window + 1)
                            : ((limb_t)s[0] << 1);
            booth[lane] = booth_encode_4x_local(w & wmask, POINTE1_4X_WBITS);
        }

        row_is_inf = pointe1_4x_gather_booth_w5_local(&row, table, booth);
        pointe1_dadd_4x(&sum, out, &row);
        {
            mask8_t ret_was_inf = ret_is_inf;
            mask8_t row_was_inf = row_is_inf;
            mask8_t both_non_inf = (mask8_t)(~(ret_was_inf | row_was_inf));

            select_pointe1_4x_local(out, &sum, out, both_non_inf);
            sum_is_inf = pointe1_is_inf_mask_4x_local(out);
            select_pointe1_4x_local(out, &row, out, (mask8_t)(ret_was_inf & ~row_was_inf));
            ret_is_inf = (mask8_t)((ret_was_inf & row_was_inf) | (both_non_inf & sum_is_inf));
        }
    }

    for (int i = 0; i < NWORDS; i++)
        out->zz[i] = _mm512_mask_mov_epi64(out->zz[i], ret_is_inf, _mm512_setzero_si512());
}
