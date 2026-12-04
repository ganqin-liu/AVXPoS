#include "batch_avx.h"

typedef __mmask8 mask8_t;

void vec4x2_to_p1_2x(blst_p1_2x *r, const fp_4x2w pa, const fp_4x2w paz)
{
    __m512i xy64[3], zz64[3];
    uint64_t tmp[8];
    blst_p1 *dst = *r;
    int i;

    conv_48to64_fp_4x2w(xy64, pa);
    conv_48to64_fp_4x2w(zz64, paz);

    for (i = 0; i < 3; i++)
    {
        _mm512_storeu_si512((void *)tmp, xy64[i]);
        dst[0].y.l[i] = tmp[0];
        dst[0].y.l[i + 3] = tmp[1];
        dst[1].y.l[i] = tmp[2];
        dst[1].y.l[i + 3] = tmp[3];
        dst[0].x.l[i] = tmp[4];
        dst[0].x.l[i + 3] = tmp[5];
        dst[1].x.l[i] = tmp[6];
        dst[1].x.l[i + 3] = tmp[7];

        _mm512_storeu_si512((void *)tmp, zz64[i]);
        dst[0].z.l[i] = tmp[4];
        dst[0].z.l[i + 3] = tmp[5];
        dst[1].z.l[i] = tmp[6];
        dst[1].z.l[i + 3] = tmp[7];
    }
}
void p1_2x_to_vec4x2(fp_4x2w r, fp_4x2w rz, const blst_p1_2x *p)
{
    __m512i xy64[3], zz64[3];
    const blst_p1 *src = *p;
    int i;

    for (i = 0; i < 3; i++)
    {
        xy64[i] = VSET(src[1].x.l[i + 3], src[1].x.l[i],
                       src[0].x.l[i + 3], src[0].x.l[i],
                       src[1].y.l[i + 3], src[1].y.l[i],
                       src[0].y.l[i + 3], src[0].y.l[i]);
        zz64[i] = VSET(src[1].z.l[i + 3], src[1].z.l[i],
                       src[0].z.l[i + 3], src[0].z.l[i],
                       src[1].z.l[i + 3], src[1].z.l[i],
                       src[0].z.l[i + 3], src[0].z.l[i]);
    }

    conv_64to48_fp_4x2w(r, xy64);
    conv_64to48_fp_4x2w(rz, zz64);
}

static void blstp1_pair_to_pointe1_2x_local(pointe1_2x *out, const blst_p1 in[2])
{
    blst_p1_2x tmp;
    memcpy(tmp, in, sizeof(tmp));
    p1_2x_to_vec4x2(out->xy, out->zz, &tmp);
}

static void pointe1_2x_to_blstp1_pair_local(blst_p1 out[2], const pointe1_2x *in)
{
    blst_p1_2x tmp;
    vec4x2_to_p1_2x(&tmp, in->xy, in->zz);
    memcpy(out, tmp, sizeof(tmp));
}

static inline void fp_4x2_to_8x1(fp_8x1w r, const fp_4x2w a, const fp_4x2w b)
{
    fp2_4x2x1w t1, t2;
    const __m512i m0 = VSET(7, 5, 3, 1, 7, 5, 3, 1);
    const __m512i m1 = VSET(6, 4, 2, 0, 6, 4, 2, 0);
    perm_var_hl(&t1[0], a, m1);
    perm_var_hl(&t1[4], a, m0);
    perm_var_hl(&t2[0], b, m1);
    perm_var_hl(&t2[4], b, m0);
    blend_0x0F(r, t1, t2);
}

static inline void fp_8x1_to_4x2(fp_4x2w r1, fp_4x2w r2, const fp_8x1w a)
{
    fp_4x2w t1, t2;
    const __m512i m0 = VSET(7, 7, 6, 6, 5, 5, 4, 4);
    const __m512i m1 = VSET(3, 3, 2, 2, 1, 1, 0, 0);
    perm_var_hl(r1, &a[0], m0);
    perm_var_hl(r2, &a[0], m1);
    perm_var_hl(t1, &a[4], m0);
    perm_var_hl(t2, &a[4], m1);
    blend_0x55_hl(r1, t1, r1);
    blend_0x55_hl(r2, t2, r2);
}

static inline void fp_8x1_to_4x2_h(fp_4x2w r1, const fp_8x1w a)
{
    fp_4x2w t1;
    const __m512i m0 = VSET(7, 7, 6, 6, 5, 5, 4, 4);
    perm_var_hl(r1, &a[0], m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}

static inline void fp_8x1_to_4x2_0(fp_4x2w r1, const fp_8x1w a)
{
    fp_4x2w t1;
    const __m512i m0 = VSET(1, 1, 0, 0, 1, 1, 0, 0);
    perm_var_hl(r1, a, m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}

static inline void fp_8x1_to_4x2_31(fp_4x2w r1, const fp_8x1w a)
{
    fp_4x2w t1;
    const __m512i m0 = VSET(7, 7, 6, 6, 3, 3, 2, 2);
    perm_var_hl(r1, &a[0], m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}

static inline void mul_by_3_fp_8x1w_local(fp_8x1w r, const fp_8x1w a)
{
    fp_8x1w t;

    add_fp_8x1w(t, a, a);
    add_fp_8x1w(r, t, a);
}

static inline mask8_t is_zero_fp_8x1w_local(const fp_8x1w a)
{
    __m512i accum = a[0];

    for (int i = 1; i < NWORDS; i++)
        accum = _mm512_or_si512(accum, a[i]);

    return _mm512_cmpeq_epu64_mask(accum, _mm512_setzero_si512());
}

static inline mask8_t point_zero_mask_fp_4x2w_local(const fp_4x2w a)
{
    __m512i accum = _mm512_or_si512(a[0], a[1]);
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    accum = _mm512_or_si512(accum, a[2]);
    accum = _mm512_or_si512(accum, a[3]);
    nz_mask = _mm512_test_epi64_mask(accum, accum);

    if ((nz_mask & 0x33) == 0)
        zero_mask |= 0x33;
    if ((nz_mask & 0xCC) == 0)
        zero_mask |= 0xCC;

    return zero_mask;
}

static inline void select_fp_8x1w_local(fp_8x1w out, const fp_8x1w true_val,
                                        const fp_8x1w false_val, mask8_t mask)
{
    for (int i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void select_fp_4x2w_local(fp_4x2w out, const fp_4x2w true_val,
                                        const fp_4x2w false_val, mask8_t mask)
{
    for (int i = 0; i < VWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

void pointe1_add_2x(pointe1_2x *r, const pointe1_2x *p1, const pointe1_2x *p2)
{
    fp_8x1w a, b;
    fp_8x1w t1, t2, t3, t4, t5, t6;
    fp_4x2w t8, t9, t10, t11, t12;
    mask8_t p1inf, p2inf;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 7, 6, 5, 4, 1, 0);
    const __m512i m3 = VSET(7, 6, 3, 2, 3, 2, 5, 4);
    const __m512i m4 = VSET(3, 2, 7, 6, 5, 4, 7, 6);
    const __m512i m5 = VSET(5, 4, 7, 6, 5, 4, 3, 2);
    const __m512i m6 = VSET(5, 4, 7, 6, 7, 6, 5, 4);
    const __m512i m7 = VSET(7, 6, 7, 6, 7, 6, 7, 6);

    fp_4x2_to_8x1(a, p1->xy, p1->zz);
    fp_4x2_to_8x1(b, p2->xy, p2->zz);

    p1inf = point_zero_mask_fp_4x2w_local(p1->zz);
    p2inf = point_zero_mask_fp_4x2w_local(p2->zz);

    perm_var(t1, a, m2);
    perm_var(t2, b, m3);
    blend_0xC0(t3, t2, t1);
    blend_0x30(t4, t1, t2);
    mul_fp_8x1w(t3, t3, t4); // 1. zz1=z1^2 | zz2=z2^2 | u1=y1*z2 | v1=y2*z1

    perm_var(t5, t3, m4);
    blend_0x30(t4, t5, t1);
    blend_0xC0(t4, t4, t2);
    mul_fp_8x1w(t4, t4, t3); // 2. s1=x2*zz1 | t1=x1*zz2 | u2=u1*zz2 | v2=v1*zz1

    perm_var(t6, t4, m5);
    saas_fp2_4x2x1w(t5, t4, t6); // 3. t2=s1-t1 | u3=s1+t1 | .. | s2=v2-u2
    fp_8x1_to_4x2_0(t8, t5);

    perm_var(t1, t5, m6);
    blend_0x30(t2, t5, t1);
    blend_0x0C(t2, t2, a);
    perm_var(t4, t4, m3);
    blend_0x30(t4, t2, t4);
    blend_0x0C(t4, t4, b);
    mul_fp_8x1w(t4, t4, t2); // 5. t3=t2^2 | u4=u2*t2 | z3=z1*z2 | s3=s2*s2
    fp_8x1_to_4x2_0(t9, t4);

    perm_var(t2, t4, m7);
    blend_0x0C(t2, t2, t1);
    blend_0xC0(t6, t4, t6);
    blend_0x03(t6, t6, t1);
    mul_fp_8x1w(t6, t6, t2); // 6. u5=t1*t3 | s4=u4*t3 | z3=z3*t2 | x3=u3*t3

    fp_8x1_to_4x2(t10, t11, t6); // u5 | s4   z3 | x3
    sub_fp_4x2w(t9, t9, t11);    // 7. .. | x3=s3-x3

    perm_var_hl(t9, t9, m0);
    sblr_fp_4x2w(t12, t10, t9); // 8. y3=u5-x3 | ..

    mul_fp_4x2w(t12, t8, t12); // 9. y3=y3*s2 | ..

    perm_var_hl(t12, t12, m0);
    sub_fp_4x2w(t12, t12, t10); // 10. .. | y3=y3-s4

    blend_0x0F_hl(t12, t9, t12);
    perm_var_hl(t11, t11, m1);

    select_fp_4x2w_local(t12, p1->xy, t12, p2inf);
    select_fp_4x2w_local(t11, p1->zz, t11, p2inf);
    select_fp_4x2w_local(r->xy, p2->xy, t12, p1inf);
    select_fp_4x2w_local(r->zz, p2->zz, t11, p1inf);
}

void pointe1_double_2x(pointe1_2x *r, const pointe1_2x *p)
{
    fp_4x2w t1, t2, t3, t4, sw;
    fp_8x1w t5, t6, t7;
    const __m512i m0 = VSET(3, 2, 7, 6, 5, 4, 5, 4);
    const __m512i m1 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);

    adlr_fp_4x2w(t1, p->xy, p->zz); // 1. .. | z3=y1+z1

    blend_0x0F_hl(t1, p->zz, t1); // z1 | z3
    fp_4x2_to_8x1(t5, p->xy, t1); // x1 | y1 | z1 | z3
    sqr_fp_8x1w(t7, t5);          // 2. t1=x1^2 | s1=y1^2 | zz=z1^2 | z3=(y1+z1)^2

    perm_var(t6, t7, m0);
    blend_0xC0(t6, t6, t5);
    blend_0x03(t5, t6, t7);
    aaas_fp2_4x2x1w(t5, t5, t6); // 3. t2=2x1 | s2=2x1^2 | w2=2y1^2 | z3=z3-s1

    fp_8x1_to_4x2(t1, t2, t5);    // t2 | s2     w2 | z3
    fp_8x1_to_4x2_31(t3, t7);     // t1 | zz
    perm_var_hl(t4, t1, m1);      // s2 | t2
    blend_0x0F_hl(r->zz, t4, t2); // s2 | z3
    as_fp2_2x2x2w(r->zz, r->zz, t3);
    // add_fp_4x2w(sw, r->zz, t3);
    // sub_fp_4x2w(t3, r->zz, t3);
    // blend_0x0F_hl(r->zz, sw, t3); // 4. s2=s2+t1 | z3=z3-zz

    blend_0x0F_hl(t1, r->zz, t4); // s2 | t2
    perm_var_hl(t2, t2, m1);      // .. | w2
    blend_0x0F_hl(sw, t1, t2);    // s2 | w2
    mul_fp_4x2w(t1, t1, sw);      // 5. t3=s2*s2 | s3=t2*w2

    add_fp_4x2w(t2, t1, t1); // 6. .. | s4=2s3

    perm_var_hl(t3, t2, m1);
    sub_fp_4x2w(r->xy, t1, t3); // 7. x3=t3-s4 | ..

    perm_var_hl(t4, t1, m1);
    sblr_fp_4x2w(t4, t4, r->xy); // 8. t4=s3-x3 | ..

    blend_0x0F_hl(t4, t4, sw);
    mul_fp_4x2w(sw, sw, t4); // 9. y3=s2*t4 | s4=w2*w2

    add_fp_4x2w(t1, sw, sw); // 10. .. | s4=2s4

    perm_var_hl(sw, sw, m1);
    sub_fp_4x2w(t1, sw, t1); // 11. .. | y3=y3-s4

    blend_0x0F_hl(r->xy, r->xy, t1);
    perm_var_hl(r->zz, r->zz, m2);
}

void pointe1_dadd_2x(pointe1_2x *r, const pointe1_2x *p1, const pointe1_2x *p2)
{
    fp_8x1w a, b;
    fp_8x1w t1, t2, t3, t4, t5, t6, t7, t8, addh, dblh, addr, dblr;
    fp_4x2w xy, zt, tt2, tt3, tt4, tt5;
    mask8_t p1inf, p2inf, doa;
    const __m512i m0 = VSET(3, 2, 5, 4, 7, 6, 3, 2);
    const __m512i m1 = VSET(5, 4, 3, 2, 7, 6, 7, 6);
    const __m512i m2 = VSET(7, 6, 5, 4, 5, 4, 7, 6);
    const __m512i m3 = VSET(1, 0, 5, 4, 5, 4, 3, 2);
    const __m512i m4 = VSET(0, 1, 7, 6, 4, 5, 6, 7);
    const __m512i m5 = VSET(3, 2, 3, 2, 3, 2, 3, 2);
    const __m512i m6 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m7 = VSET(3, 2, 3, 2, 7, 6, 3, 2);
    const __m512i mh = VSET(7, 6, 7, 6, 7, 6, 7, 6);

    fp_4x2_to_8x1(a, p1->xy, p1->zz);
    fp_4x2_to_8x1(b, p2->xy, p2->zz);

    p1inf = point_zero_mask_fp_4x2w_local(p1->zz);
    p2inf = point_zero_mask_fp_4x2w_local(p2->zz);

    perm_var(t1, a, m0);
    perm_var(t2, b, m7);
    blend_0x33(t3, t1, t2);
    blend_0x30(dblh, t1, t2);
    mul_fp_8x1w(t4, t3, dblh); // 1. t1=z1^2 | s1=z2^2 | w1=x1^2 | z3=z1*z2

    perm_var(t1, b, m1);
    blend_0x03(t3, dblh, t1);
    perm_var(t2, t4, m2);
    blend_0x0F(t2, a, t2);
    blend_0xC0(t2, t2, t1);
    mul_fp_8x1w(t2, t2, t3); // 2. ar=y2*z1 | t2=y1*z2 | w2=x1*z2^2 | ah=x2*z1^2

    blend_0x0F(t1, b, t4);
    perm_var(t1, t1, m1);
    perm_1032(t6, t2);
    blend_0x0F(t5, t1, t6);
    blend_0x0F(t1, t1, t2);
    aaas_fp2_4x2x1w(t1, t1, t5); // 3. dh=2y1 | dr=2x1^2 | asx=ah+w2 | ah=ah-w2

    blend_0x0F(dblh, t1, dblh); // dh | .. | x1 | z1
    blend_0x33(addh, t2, t4);   // .. | .. | w2 | z3
    perm_var(t7, t1, m3);       // ah | .. | dr | asx
    blend_0x0F(addh, t7, addh); // ah | .. | w2 | z3
    perm_var(t8, addh, mh);
    doa = is_zero_fp_8x1w_local(t8);
    select_fp_8x1w_local(addh, dblh, addh, doa); // H | .. | x3 | z3

    perm_var(t5, addh, m1);
    blend_0x0F(dblh, t4, t5);
    blend_0x33(t6, dblh, addh);
    blend_0x0F(t6, t2, t6);
    mul_fp_8x1w(t6, t6, dblh); // 4. ar=ar*t1 | t3=t2*s1 | hh=H*H | z3=z3*H
    fp_8x1_to_4x2_0(zt, t6);

    perm_var(t3, t6, m4);
    blend_0x33(addr, a, t3);
    blend_0x0F(addr, addr, t4);
    blend_0x33(dblr, a, t6);
    blend_0x0F(dblr, dblr, t7);
    asaa_fp2_4x2x1w(dblr, addr, dblr); // 5. dsx=2x1 | ar=ar-t3 | dr=dr+w1=3x1^2 | ..

    perm_var(t4, dblr, m2);
    blend_0x33(dblr, dblr, t4);
    blend_0x0F(dblr, a, dblr);
    blend_0xC0(dblr, dblr, t1);
    blend_0x30(addr, t7, t6);
    blend_0x0C(addr, addr, t4);
    select_fp_8x1w_local(addr, dblr, addr, doa); // h` | s | r | sx

    perm_var(t4, t6, m5);
    blend_0x0C(t4, t4, addr);
    blend_0x30(dblh, addr, t5);
    mul_fp_8x1w(t4, t4, dblh); // 6. R=h`*hh | y3=x3*hh | x3=r*r | h=hh*sx

    perm_var(t1, addr, m0);
    fp_8x1_to_4x2(tt2, tt3, t4); // tt2 R | y3   tt3 x3 | h
    fp_8x1_to_4x2_h(tt4, t1);    // r | s

    perm_var_hl(tt5, tt3, m6);
    sub_fp_4x2w(xy, tt3, tt5); // 7. x3=x3-h | ..

    perm_var_hl(tt5, tt2, m6);
    sblr_fp_4x2w(zt, tt5, xy); // 8. y3= y3-x3 | ..

    blend_0x0F_hl(zt, zt, tt5); // y3 | R
    mul_fp_4x2w(tt4, tt4, zt);  // 9. y3=y3*r | R=R*s

    perm_var_hl(tt5, tt4, m6);
    sub_fp_4x2w(tt4, tt5, tt4); // 10. .. | y3=y3-R

    blend_0x0F_hl(xy, xy, tt4);
    fp_8x1_to_4x2_0(zt, t6);
    select_fp_4x2w_local(xy, p1->xy, xy, p2inf);
    select_fp_4x2w_local(zt, p1->zz, zt, p2inf);
    select_fp_4x2w_local(r->xy, p2->xy, xy, p1inf);
    select_fp_4x2w_local(r->zz, p2->zz, zt, p1inf);
}

static void pointe1_neg_y_2x_local(pointe1_2x *out, const pointe1_2x *in)
{
    fp_4x2w zero, neg;

    vec_zero(zero, sizeof(zero));
    sub_fp_4x2w(neg, zero, in->xy);
    select_fp_4x2w_local(out->xy, neg, in->xy, 0x0F);
    vec_copy(out->zz, in->zz, sizeof(out->zz));
}

static void pointe1_sigma_2x_local(pointe1_2x *out, const pointe1_2x *in)
{
    static const vec384 beta = {
        TO_LIMB_T(0xcd03c9e48671f071), TO_LIMB_T(0x5dab22461fcda5d2),
        TO_LIMB_T(0x587042afd3851b95), TO_LIMB_T(0x8eb60ebe01bacb9e),
        TO_LIMB_T(0x03f97d6e83d050d2), TO_LIMB_T(0x18f0206554638741)};
    uint64_t active[NWORDS];
    vec384 zin, zout;

    vec_copy(out->xy, in->xy, sizeof(out->xy));
    vec_zero(out->zz, sizeof(out->zz));

    for (int lane = 0; lane < 2; lane++)
    {
        const int xch = 4 + 2 * lane;
        const int ych = 0 + 2 * lane;

        get_channel_4x2w(active, in->zz, xch);
        conv_active_to_u64_mont48_mpi(zin, active);
        mul_fp(zout, zin, beta);
        conv_u64_mont48_to_active_mpi(active, zout);
        set_channel_4x2w(out->zz, active, xch);
        set_channel_4x2w(out->zz, active, ych);
    }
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

static void pointe1_times_minus_z_2x_local(pointe1_2x *out, const pointe1_2x *in)
{
    blst_p1 tmp[2];

    pointe1_double_2x(out, in);
    pointe1_dadd_2x(out, out, in);
    for (size_t n = 2; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 3; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 9; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 32; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 15; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_double_2x(out, out);
    pointe1_2x_to_blstp1_pair_local(tmp, out);
    blstp1_pair_to_pointe1_2x_local(out, tmp);
}

static mask8_t pointe1_is_inf_mask_2x_local(const pointe1_2x *p)
{
    return point_zero_mask_fp_4x2w_local(p->zz);
}

static mask8_t pointe1_eq_proj_mask_2x_local(const pointe1_2x *a, const pointe1_2x *b)
{
    fp_4x2w z1z1, z2z2, t0, t1, lx, rx, ly, ry, lhs, rhs, diff;
    mask8_t ainf, binf, both_inf, finite_eq;

    sqr_fp_4x2w(z1z1, a->zz);
    sqr_fp_4x2w(z2z2, b->zz);

    mul_fp_4x2w(lx, a->xy, z2z2);
    mul_fp_4x2w(rx, b->xy, z1z1);

    mul_fp_4x2w(t0, z2z2, b->zz);
    mul_fp_4x2w(t1, z1z1, a->zz);
    mul_fp_4x2w(ly, a->xy, t0);
    mul_fp_4x2w(ry, b->xy, t1);

    select_fp_4x2w_local(lhs, ly, lx, 0x0F);
    select_fp_4x2w_local(rhs, ry, rx, 0x0F);
    sub_fp_4x2w(diff, lhs, rhs);

    ainf = pointe1_is_inf_mask_2x_local(a);
    binf = pointe1_is_inf_mask_2x_local(b);
    both_inf = ainf & binf;
    finite_eq = (mask8_t)(~(ainf | binf)) & point_zero_mask_fp_4x2w_local(diff);

    return both_inf | finite_eq;
}

static mask8_t subgroup_test_g1_pointe1_2x_local(const pointe1_2x *in)
{
    pointe1_2x mz, mz2;
    blst_p1 pin_pair[2], lhs[2], rhs[2];
    mask8_t mask = 0;

    pointe1_2x_to_blstp1_pair_local(pin_pair, in);
    pointe1_times_minus_z_2x_local(&mz, in);
    pointe1_times_minus_z_2x_local(&mz2, &mz);
    pointe1_2x_to_blstp1_pair_local(lhs, &mz2);

    for (int lane = 0; lane < 2; lane++)
    {
        blst_p1_cneg(&lhs[lane], 1);
        sigma_blstp1_local(&rhs[lane], &pin_pair[lane]);
        sigma_blstp1_local(&rhs[lane], &rhs[lane]);
        blst_p1_from_jacobian(&lhs[lane], &lhs[lane]);
        blst_p1_from_jacobian(&rhs[lane], &rhs[lane]);
        if (blst_p1_is_equal(&lhs[lane], &rhs[lane]))
            mask |= (mask8_t)(lane == 0 ? 0x33 : 0xCC);
    }

    return mask;
}

bool_t groupcheck_g1_2x(const blst_p1 in[2], uint8_t out_mask[2])
{
    pointe1_2x vin;
    mask8_t subgroup_mask;
    mask8_t inf_mask;
    mask8_t ok_mask;

    blstp1_pair_to_pointe1_2x_local(&vin, in);
    subgroup_mask = subgroup_test_g1_pointe1_2x_local(&vin);
    inf_mask = pointe1_is_inf_mask_2x_local(&vin);
    ok_mask = subgroup_mask & (mask8_t)(~inf_mask);

    if (out_mask != NULL)
    {
        out_mask[0] = (uint8_t)(((ok_mask & 0x33) == 0x33) ? 1 : 0);
        out_mask[1] = (uint8_t)(((ok_mask & 0xCC) == 0xCC) ? 1 : 0);
    }

    return (bool_t)(ok_mask == 0xFF);
}

static inline void select_pointe1_2x_local(pointe1_2x *out, const pointe1_2x *true_val,
                                           const pointe1_2x *false_val, mask8_t mask)
{
    select_fp_4x2w_local(out->xy, true_val->xy, false_val->xy, mask);
    select_fp_4x2w_local(out->zz, true_val->zz, false_val->zz, mask);
}

static limb_t get_wval_2x_local(const byte *d, size_t off, size_t bits)
{
    size_t top = off + bits - 1;
    limb_t ret;

    ret = ((limb_t)d[top / 8] << 8) | d[off / 8];
    return ret >> (off % 8);
}

static limb_t booth_encode_2x_local(limb_t wval, size_t sz)
{
    limb_t mask = 0 - (wval >> sz);

    wval = (wval + 1) >> 1;
    wval = (wval ^ mask) - mask;
    return wval;
}

#ifndef POINTE1_2X_WBITS
#define POINTE1_2X_WBITS WINDOWSIZEGLV
#endif
#define POINTE1_2X_WMASK ((1u << POINTE1_2X_WBITS) - 1u)
#define POINTE1_2X_WTABLE (1u << (POINTE1_2X_WBITS - 1))

static inline uint32_t ct_eq_u8_bit_2x_local(uint8_t a, uint8_t b)
{
    uint32_t x = (uint32_t)(uint8_t)(a ^ b);
    return ((x - 1u) >> 31) & 1u;
}

static mask8_t mask_eq_u8_2x_local(const uint8_t v[2], uint8_t target)
{
    static const mask8_t lane_masks[2] = {0x33u, 0xCCu};
    mask8_t m = 0;

    for (int lane = 0; lane < 2; lane++)
        m |= (mask8_t)(lane_masks[lane] & (mask8_t)(0u - ct_eq_u8_bit_2x_local(v[lane], target)));
    return m;
}

static mask8_t pointe1_2x_gather_booth_w5_local(pointe1_2x *out,
                                                const pointe1_2x table[POINTE1_2X_WTABLE],
                                                const limb_t booth_idx[2])
{
    uint8_t abs_idx[2];
    mask8_t sign_mask = 0;
    pointe1_2x neg;
    static const mask8_t lane_masks[2] = {0x33u, 0xCCu};

    for (int lane = 0; lane < 2; lane++)
    {
        abs_idx[lane] = (uint8_t)(booth_idx[lane] & POINTE1_2X_WMASK);
        sign_mask |= (mask8_t)(lane_masks[lane] &
                               (mask8_t)(0u - ((booth_idx[lane] >> POINTE1_2X_WBITS) & 1u)));
    }

    *out = table[0];
    for (int i = 2; i <= POINTE1_2X_WTABLE; i++)
    {
        mask8_t m = mask_eq_u8_2x_local(abs_idx, (uint8_t)i);
        select_pointe1_2x_local(out, &table[i - 1], out, m);
    }

    pointe1_neg_y_2x_local(&neg, out);
    select_pointe1_2x_local(out, &neg, out, sign_mask);
    return mask_eq_u8_2x_local(abs_idx, 0);
}

static void pointe1_2x_precompute_w5_local(pointe1_2x row[POINTE1_2X_WTABLE], const pointe1_2x *point)
{
    size_t i, j;

    row[0] = *point;
    pointe1_double_2x(&row[1], point);
    for (i = 2, j = 1; i < POINTE1_2X_WTABLE; i += 2, j++)
    {
        pointe1_add_2x(&row[i], &row[j], &row[j - 1]);
        pointe1_double_2x(&row[i + 1], &row[j]);
    }
}

void pointe1_2x_mult_w5(pointe1_2x *out, const pointe1_2x *in,
                        const byte *scalars[2], size_t bits)
{
    static const byte zero_scalar[32] = {0};
    limb_t booth[2];
    limb_t wmask;
    size_t j, window;
    pointe1_2x sum, row;
    pointe1_2x table[POINTE1_2X_WTABLE];
    mask8_t ret_is_inf, row_is_inf, sum_is_inf;

    if (bits == 0)
    {
        *out = *in;
        for (int i = 0; i < VWORDS; i++)
            out->zz[i] = _mm512_setzero_si512();
        return;
    }

    pointe1_2x_precompute_w5_local(table, in);

    window = bits % POINTE1_2X_WBITS;
    wmask = ((limb_t)1 << (window + 1)) - 1;
    bits -= window;
    for (int lane = 0; lane < 2; lane++)
    {
        const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
        limb_t w = bits ? get_wval_2x_local(s, bits - 1, window + 1)
                        : ((limb_t)s[0] << 1);
        booth[lane] = booth_encode_2x_local(w & wmask, POINTE1_2X_WBITS);
    }
    ret_is_inf = pointe1_2x_gather_booth_w5_local(out, table, booth);

    while (bits > 0)
    {
        for (j = 0; j < POINTE1_2X_WBITS; j++)
            pointe1_double_2x(out, out);

        window = POINTE1_2X_WBITS;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        for (int lane = 0; lane < 2; lane++)
        {
            const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
            limb_t w = bits ? get_wval_2x_local(s, bits - 1, window + 1)
                            : ((limb_t)s[0] << 1);
            booth[lane] = booth_encode_2x_local(w & wmask, POINTE1_2X_WBITS);
        }

        row_is_inf = pointe1_2x_gather_booth_w5_local(&row, table, booth);
        pointe1_dadd_2x(&sum, out, &row);
        {
            mask8_t ret_was_inf = ret_is_inf;
            mask8_t row_was_inf = row_is_inf;
            mask8_t both_non_inf = (mask8_t)(~(ret_was_inf | row_was_inf));

            select_pointe1_2x_local(out, &sum, out, both_non_inf);
            sum_is_inf = pointe1_is_inf_mask_2x_local(out);
            select_pointe1_2x_local(out, &row, out, (mask8_t)(ret_was_inf & ~row_was_inf));
            ret_is_inf = (mask8_t)((ret_was_inf & row_was_inf) | (both_non_inf & sum_is_inf));
        }
    }

    for (int i = 0; i < VWORDS; i++)
        out->zz[i] = _mm512_mask_mov_epi64(out->zz[i], ret_is_inf, _mm512_setzero_si512());
}
