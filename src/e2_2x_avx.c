#include "batch_avx.h"
#include "../src_blst/sqrt-addchain.h"

typedef __mmask8 mask8_t;

void vec4x2x1_to_p2_2x(blst_p2_2x *r, const fp2_4x2x1w pa, const fp2_4x2x1w paz)
{
    blst_p2 *dst = *r;
    uint64_t r48[NWORDS];

    for (int lane = 0; lane < 2; lane++)
    {
        get_channel_8x1w(r48, pa, 4 + 2 * lane);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].x.fp[0].l, r48, SWORDS, NWORDS);
        get_channel_8x1w(r48, pa, 5 + 2 * lane);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].x.fp[1].l, r48, SWORDS, NWORDS);

        get_channel_8x1w(r48, pa, 2 * lane);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].y.fp[0].l, r48, SWORDS, NWORDS);
        get_channel_8x1w(r48, pa, 2 * lane + 1);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].y.fp[1].l, r48, SWORDS, NWORDS);

        get_channel_8x1w(r48, paz, 2 * lane);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].z.fp[0].l, r48, SWORDS, NWORDS);
        get_channel_8x1w(r48, paz, 2 * lane + 1);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].z.fp[1].l, r48, SWORDS, NWORDS);
    }
}
void p2_2x_to_vec4x2x1(fp2_4x2x1w r, fp2_4x2x1w rz, const blst_p2_2x *p)
{
    __m512i pa64[SWORDS], pz64[SWORDS];
    const blst_p2 *src = *p;
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        pa64[i] = VSET(src[1].x.fp[1].l[i], src[1].x.fp[0].l[i],
                       src[0].x.fp[1].l[i], src[0].x.fp[0].l[i],
                       src[1].y.fp[1].l[i], src[1].y.fp[0].l[i],
                       src[0].y.fp[1].l[i], src[0].y.fp[0].l[i]);
        pz64[i] = VSET(src[1].z.fp[1].l[i], src[1].z.fp[0].l[i],
                       src[0].z.fp[1].l[i], src[0].z.fp[0].l[i],
                       src[1].z.fp[1].l[i], src[1].z.fp[0].l[i],
                       src[0].z.fp[1].l[i], src[0].z.fp[0].l[i]);
    }

    conv_64to48_fp_8x1w(r, pa64);
    conv_64to48_fp_8x1w(rz, pz64);
}
static inline void select_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w true_val,
                                           const fp2_4x2x1w false_val, mask8_t mask)
{
    for (int i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void pointe2x_vec_select(fp2_4x2x1w r, const fp2_4x2x1w pa, const fp2_4x2x1w pb,
                                       fp2_4x2x1w rz, const fp2_4x2x1w paz, const fp2_4x2x1w pbz,
                                       mask8_t sel_a)
{
    select_fp2_4x2x1w_local(r, pa, pb, sel_a);
    select_fp2_4x2x1w_local(rz, paz, pbz, sel_a);
}

static inline mask8_t is_zero_vec8(__m512i a[8])
{
    __m512i accum = a[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    for (int i = 1; i < NWORDS; i++)
        accum = _mm512_or_si512(accum, a[i]);

    nz_mask = _mm512_test_epi64_mask(accum, accum);

    if ((nz_mask & 0x33) == 0)
        zero_mask |= 0x33;
    if ((nz_mask & 0xCC) == 0)
        zero_mask |= 0xCC;

    return zero_mask;
}

static inline mask8_t vec_check_high8_zero(__m512i v[8])
{
    __m512i accum = v[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    for (int i = 1; i < NWORDS; i++)
        accum = _mm512_or_si512(accum, v[i]);

    nz_mask = _mm512_test_epi64_mask(accum, accum);

    if ((nz_mask & 0x03) == 0)
        zero_mask |= 0x33;
    if ((nz_mask & 0x0C) == 0)
        zero_mask |= 0xCC;

    return zero_mask;
}
void pointe2_dadd_2x(pointe2_2x *r, const pointe2_2x *pa, const pointe2_2x *pb)
{
    fp2_4x2x1w t1, t2, t3, t4, s1, u1, dblsxh, dblr, addsxh, addr, rt;
    mask8_t p1inf, p2inf, doa;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);
    p1inf = is_zero_vec8(pa->zz);
    p2inf = is_zero_vec8(pb->zz);

    add_fp2_4x2x1w(dblsxh, pa->xy, pa->xy); // 1. sx | h
    blend_0x0F(t1, pa->xy, pa->zz);         // x1 | z1
    blend_0x0F(t2, pa->xy, pb->zz);         // x1 | z2

    mul_fp2_4x2x1w(rt, t1, t2); // 2. x1^2 | z1*z2

    add_fp2_4x2x1w(dblr, rt, rt); // 3. r=2*x1^2 | ..

    blend_0x0F(t3, pa->zz, pb->zz); // p1z | p2z
    sqr_fp2_4x2x1w(t3, t3);         // 4. z1^2 | z2^2

    perm_var(t2, pb->xy, m0);       // y2 | x2
    blend_0x0F(t1, t2, pb->zz);     // y2 | z2
    blend_0x0F(t4, pa->zz, pa->xy); // z1 | y1
    mul_fp2_4x2x1w(s1, t1, t4);     // 5. z1y2  |  y1z2

    mul_fp2_4x2x1w(s1, s1, t3); // 6. s2=z1^3*y2  | s1=y1*z2^3

    perm_var(t2, pa->xy, m0);   // y1 |x1
    blend_0x0F(u1, pb->xy, t2); // x2 | x1
    mul_fp2_4x2x1w(t1, u1, t3); // 7. u2=X2*Z1^2  | u1=X1*Z2^2

    perm_var(u1, t1, m0);            // u1 | u2
    aass_fp2_4x2x1w(addsxh, u1, t1); // 8.sx | h sx=u2+u1 h=u2-u1

    perm_var(t1, s1, m0);          // s1 | s2
    blend_0x0F(t2, rt, t1);        // x1^2 | s2
    blend_0x0F(t1, dblr, s1);      // 2*x1^2 | s1
    aass_fp2_4x2x1w(addr, t2, t1); // 9.r = 3*x1^2 | r =s2-s1

    perm_var(dblr, addr, m0); // .. | 3*x1^2

    // if u2-u1=0 dbl else add
    doa = vec_check_high8_zero(addsxh);
    pointe2x_vec_select(addsxh, dblsxh, addsxh, addr, dblr, addr, doa);
    select_fp2_4x2x1w_local(rt, pa->zz, rt, doa);
    select_fp2_4x2x1w_local(s1, pa->xy, s1, doa);
    select_fp2_4x2x1w_local(u1, pa->xy, u1, doa);

    perm_var(t1, addsxh, m0); // h | sx
    blend_0x0F(t1, t1, addr); // h | r
    sqr_fp2_4x2x1w(t1, t1);   // 10. h^2 | r^2

    perm_var(t2, t1, m1);           // h^2 | h^2
    mul_fp2_4x2x1w(t2, addsxh, t2); // 11. h^2*sx | h^3

    blend_0x0F(rt, u1, rt);     // u1 | z1z2
    blend_0x0F(t3, t1, addsxh); // h^2 | h
    mul_fp2_4x2x1w(rt, rt, t3); // 12. h^2*u1 | z3=h*z1z2

    perm_var(t1, t1, m0);       // r^2 | r^2
    sub_fp2_4x2x1w(t1, t1, t2); // 13. x3=r^2-h^2*sx |..

    sblr_fp2_4x2x1w(t3, rt, t1); // 14. h^2*u1-x3 |..

    blend_0x0F(s1, t3, s1);     // h^2*u1-x3 | s1
    perm_var(t4, addr, m0);     // r |  ..
    blend_0x0F(t2, t4, t2);     // r |  h^3
    mul_fp2_4x2x1w(t3, s1, t2); // 15. r*(h^2*u1-x3) | h^3*s1

    perm_var(t2, t3, m0);       // h^3*s1 | r*(h^2*u1-x3)
    sub_fp2_4x2x1w(t2, t2, t3); // 16. .. | y3=r*(h^2*u1-x3)-h^3*s1
    blend_0x0F(t1, t1, t2);     // x3 | y3
    perm_var(rt, rt, m2);       // z3 | z3

    pointe2x_vec_select(t1, pa->xy, t1, rt, pa->zz, rt, p2inf);
    pointe2x_vec_select(r->xy, pb->xy, t1, r->zz, pb->zz, rt, p1inf);
}

void pointe2_add_2x(pointe2_2x *r, const pointe2_2x *pa, const pointe2_2x *pb)
{
    fp2_4x2x1w t1, t2, t3, t4, s1, u1, z1z2, z2z1, jv, h, rr;
    mask8_t p1inf, p2inf;
    p1inf = is_zero_vec8(pa->zz);
    p2inf = is_zero_vec8(pb->zz);
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);

    blend_0x0F(t4, pa->zz, pb->zz); // z1 | z2
    sqr_fp2_4x2x1w(z1z2, t4);       // 1.z1^2 | z2^2

    mul_fp2_4x2x1w(t4, z1z2, t4); // 2.z1^3 | z2^3

    perm_var(t3, pb->xy, m0);   // y2 | x2
    blend_0x0F(t2, t3, pa->xy); // y2 | y1
    mul_fp2_4x2x1w(jv, t2, t4); // 3.s2=y2*z1^3 | s1=y1*z2^3

    perm_var(z2z1, z1z2, m0);     // z2^2 | z1^2
    blend_0x0F(t1, pa->xy, t3);   // x1 | x2
    mul_fp2_4x2x1w(u1, z2z1, t1); // 4.u1=x1*z2^2 | u2=x2*z1^2

    perm_var(s1, jv, m0);      // s1 | s2
    perm_var(t2, u1, m0);      // u2 | u1
    blend_0x0F(t3, t2, s1);    // u2 | s2
    blend_0x0F(t4, u1, jv);    // u1 | s1
    sub_fp2_4x2x1w(h, t3, t4); // 5.h=u2-u1 | s2-s1

    add_fp2_4x2x1w(rr, h, h); // 6.2h | r=2*(s2-s1)

    sqr_fp2_4x2x1w(t4, rr); // 7. i=(2h)^2 | r^2

    perm_var(t3, t4, m1);       // i | i
    blend_0x0F(t2, h, t2);      // h | u1
    mul_fp2_4x2x1w(jv, t3, t2); // 8.j=h*i | v=u1*i

    perm_var(t3, t4, m0);        // r^2 | i
    blend_0x0F(t3, t3, pa->zz);  // r^2 | z1
    blend_0x0F(t2, jv, pb->zz);  // j | z2
    ssaa_fp2_4x2x1w(t4, t3, t2); // 9. r^2-j | z1+z2

    blend_0x0F(t1, t2, t4);     // j | z1+z2
    blend_0x0F(s1, s1, t4);     // s1 | z1+z2
    mul_fp2_4x2x1w(t3, s1, t1); // 10. s1*j | (z1+z2)^2

    blend_0x0F(t4, t4, t3);     // r^2-j |(z1+z2)^2
    perm_var(t1, jv, m0);       // v | j
    blend_0x0F(t1, t1, z2z1);   // v | z1^2
    sub_fp2_4x2x1w(s1, t4, t1); // 11. r^2-j-v | (z1+z2)^2-z1^2

    blend_0x0F(t1, t1, z1z2);   // v | z2^2
    sub_fp2_4x2x1w(s1, s1, t1); // 12. x3=r^2-j-2v | (z1+z2)^2-z1^2-z2^2

    sblr_fp2_4x2x1w(t1, t1, s1); // 13.v-x3 | ..

    blend_0x0F(t1, t1, s1);     // v-x3 | (z1+z2)^2-z1^2-z2^2
    perm_var(t1, t1, m0);       // (z1+z2)^2-z1^2-z2^2 | v-x3
    blend_0x0F(t2, h, rr);      // h | r
    mul_fp2_4x2x1w(t1, t1, t2); // 14.z3=((z1+z2)^2-z1^2-z2^2)*h | r*(v-x3)

    perm_var(t3, t3, m0); // .. | s1*j
    sub_fp2_4x2x1w(t2, t1, t3);
    sub_fp2_4x2x1w(t2, t2, t3); // 16. .. | y3=r*(v-x3)-2*s1*j

    blend_0x0F(s1, s1, t2); // x3 | y3
    perm_var(t1, t1, m1);   // z3 | z3
    pointe2x_vec_select(s1, pa->xy, s1, t1, pa->zz, t1, p2inf);
    pointe2x_vec_select(r->xy, pb->xy, s1, r->zz, pb->zz, t1, p1inf);
}

void pointe2_double_2x(pointe2_2x *r, const pointe2_2x *pa)
{
    fp2_4x2x1w t1, t2, t3, t4, t5, t6, c;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);

    sqr_fp2_4x2x1w(t1, pa->xy); // 1.a=x^2 |  b=y^2

    perm_var(t2, t1, m0);       // b | a
    blend_0x0F(t3, pa->xy, t2); // x1 | a
    add_fp2_4x2x1w(t4, t2, t3); // 2. x1+b | 2a

    blend_0x0F(t5, t4, t1); // x1+b | b
    sqr_fp2_4x2x1w(c, t5);  // 3. (x1+b)^2 | c=b^2

    blend_0x0F(t2, c, t4);       // (x1+b)^2 | 2a
    perm_var(t1, t1, m1);        // a | a
    ssaa_fp2_4x2x1w(t3, t2, t1); // 4. (x1+b)^2-a | e=3a

    perm_var(c, c, m2);        // c | c
    blend_0x0F(t6, t3, c);     //(x1+b)^2-a | c
    ssaa_fp2_4x2x1w(c, t6, c); // 5.(x1+b)^2-a-c | 2c

    add_fp2_4x2x1w(c, c, c); // 6.d=2*((x1+b)^2-a-c) | 4c

    sqr_fp2_4x2x1w(t2, t3); // 7. .. | f=e^2

    perm_var(t4, t2, m0);       // f | ..
    blend_0x0F(t4, t4, c);      // f | 4c
    ssaa_fp2_4x2x1w(t4, t4, c); // 8.f-d | 8c

    blend_0x0F(t1, t4, pa->zz); // f-d | z1
    blend_0x0F(c, c, pa->zz);   // d | z1
    ssaa_fp2_4x2x1w(t2, t1, c); // 9.x3=f-2d | 2*z1

    sblr_fp2_4x2x1w(t5, c, t2); // 10.d-x3 | ..

    perm_var(t3, t3, m0);          //  e | ..
    blend_0x0F(t5, t5, t2);        // d-x3 | 2*z1
    blend_0x0F(t3, t3, pa->xy);    // e | y1
    mul_fp2_4x2x1w(r->zz, t3, t5); // 11. e*(d-x3) | z3=2*z1*y1

    perm_var(t1, r->zz, m0);    // .. | e*(d-x3)
    sub_fp2_4x2x1w(t3, t1, t4); // 12. .. | y3=e*(d-x3)-8c

    blend_0x0F(r->xy, t2, t3);  // x3 | y3
    perm_var(r->zz, r->zz, m2); // z3 | z3
}

static void blstp2_pair_to_pointe2_2x_local(pointe2_2x *out, const blst_p2 in[2])
{
    blst_p2_2x tmp;

    memcpy(tmp, in, sizeof(tmp));
    p2_2x_to_vec4x2x1(out->xy, out->zz, &tmp);
}

static void pointe2_2x_to_blstp2_pair_local(blst_p2 out[2], const pointe2_2x *in)
{
    blst_p2_2x tmp;

    vec4x2x1_to_p2_2x(&tmp, in->xy, in->zz);
    memcpy(out, tmp, sizeof(tmp));
}

static void blstp2_pair_to_pointe2_2x2x2_local(pointe2_2x2x2 *out, const blst_p2 in[2])
{
    fp2_to_vec2x2x2(&out->x, &in[0].x, &in[1].x);
    fp2_to_vec2x2x2(&out->y, &in[0].y, &in[1].y);
    fp2_to_vec2x2x2(&out->z, &in[0].z, &in[1].z);
}

static void pointe2_2x2x2_to_blstp2_pair_local(blst_p2 out[2], const pointe2_2x2x2 *in)
{
    uint64_t active[NWORDS];

    memset(out, 0, 2 * sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
    {
        const int rech = lane == 0 ? 4 : 0;
        const int imch = lane == 0 ? 6 : 2;

        get_channel_4x2w(active, in->x, rech);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[0].l, active);
        get_channel_4x2w(active, in->x, imch);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[1].l, active);

        get_channel_4x2w(active, in->y, rech);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[0].l, active);
        get_channel_4x2w(active, in->y, imch);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[1].l, active);

        get_channel_4x2w(active, in->z, rech);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[0].l, active);
        get_channel_4x2w(active, in->z, imch);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[1].l, active);
    }
}

static void pointe2_2x2x2_to_pointe2_2x_local(pointe2_2x *out, const pointe2_2x2x2 *in)
{
    blst_p2 pair[2];

    pointe2_2x2x2_to_blstp2_pair_local(pair, in);
    blstp2_pair_to_pointe2_2x_local(out, pair);
}

static void pointe2_neg_y_2x_local(pointe2_2x *out, const pointe2_2x *in)
{
    fp2_4x2x1w zero, neg;

    vec_zero(zero, sizeof(zero));
    sub_fp2_4x2x1w(neg, zero, in->xy);
    select_fp2_4x2x1w_local(out->xy, neg, in->xy, 0x0F);
    vec_copy(out->zz, in->zz, sizeof(out->zz));
}

static void pointe2_times_minus_z_2x_local(pointe2_2x *out, const pointe2_2x *in)
{
    pointe2_double_2x(out, in);
    pointe2_dadd_2x(out, out, in);
    for (size_t n = 2; n > 0; n--)
        pointe2_double_2x(out, out);

    pointe2_dadd_2x(out, out, in);
    for (size_t n = 3; n > 0; n--)
        pointe2_double_2x(out, out);

    pointe2_dadd_2x(out, out, in);
    for (size_t n = 9; n > 0; n--)
        pointe2_double_2x(out, out);

    pointe2_dadd_2x(out, out, in);
    for (size_t n = 32; n > 0; n--)
        pointe2_double_2x(out, out);

    pointe2_dadd_2x(out, out, in);
    for (size_t n = 16; n > 0; n--)
        pointe2_double_2x(out, out);
}

static void psi_blstp2_local(blst_p2 *out, const blst_p2 *in)
{
    pointe2_2x2x2w vin, vout;

    p2_to_vec2x2x2(vin.xy, vin.zz, in);
    psi_vec(&vout, &vin);
    vec2x2x2_to_p2(out, vout.xy, vout.zz);
}

static mask8_t pointe2_is_inf_mask_2x_local(const pointe2_2x *p)
{
    return is_zero_vec8(p->zz);
}

static mask8_t subgroup_test_g2_pointe2_2x_local(const pointe2_2x *in)
{
    pointe2_2x mz, lhs;
    blst_p2 pin_pair[2], lhs_pair[2], rhs_pair[2];
    mask8_t mask = 0;

    pointe2_2x_to_blstp2_pair_local(pin_pair, in);
    pointe2_times_minus_z_2x_local(&mz, in);
    pointe2_neg_y_2x_local(&lhs, &mz);
    pointe2_2x_to_blstp2_pair_local(lhs_pair, &lhs);

    for (int lane = 0; lane < 2; lane++)
    {
        psi_blstp2_local(&rhs_pair[lane], &pin_pair[lane]);
        blst_p2_from_jacobian(&lhs_pair[lane], &lhs_pair[lane]);
        blst_p2_from_jacobian(&rhs_pair[lane], &rhs_pair[lane]);
        if (blst_p2_is_equal(&lhs_pair[lane], &rhs_pair[lane]))
            mask |= (mask8_t)(lane == 0 ? 0x33 : 0xCC);
    }

    return mask;
}

bool_t groupcheck_g2_2x(const blst_p2 in[2], uint8_t out_mask[2])
{
    pointe2_2x vin;
    mask8_t subgroup_mask;
    mask8_t inf_mask;
    mask8_t ok_mask;

    blstp2_pair_to_pointe2_2x_local(&vin, in);
    subgroup_mask = subgroup_test_g2_pointe2_2x_local(&vin);
    inf_mask = pointe2_is_inf_mask_2x_local(&vin);
    ok_mask = subgroup_mask & (mask8_t)(~inf_mask);

    if (out_mask != NULL)
    {
        out_mask[0] = (uint8_t)(((ok_mask & 0x33) == 0x33) ? 1 : 0);
        out_mask[1] = (uint8_t)(((ok_mask & 0xCC) == 0xCC) ? 1 : 0);
    }

    return (bool_t)(ok_mask == 0xFF);
}

static inline void select_pointe2_2x_local(pointe2_2x *out, const pointe2_2x *true_val,
                                           const pointe2_2x *false_val, mask8_t mask)
{
    select_fp2_4x2x1w_local(out->xy, true_val->xy, false_val->xy, mask);
    select_fp2_4x2x1w_local(out->zz, true_val->zz, false_val->zz, mask);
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

#ifndef POINTE2_2X_WBITS
#define POINTE2_2X_WBITS WINDOWSIZEGLV
#endif
#define POINTE2_2X_WMASK ((1u << POINTE2_2X_WBITS) - 1u)
#define POINTE2_2X_WTABLE (1u << (POINTE2_2X_WBITS - 1))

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

static mask8_t pointe2_2x_gather_booth_w5_local(pointe2_2x *out,
                                                const pointe2_2x table[POINTE2_2X_WTABLE],
                                                const limb_t booth_idx[2])
{
    uint8_t abs_idx[2];
    mask8_t sign_mask = 0;
    pointe2_2x neg;
    static const mask8_t lane_masks[2] = {0x33u, 0xCCu};

    for (int lane = 0; lane < 2; lane++)
    {
        abs_idx[lane] = (uint8_t)(booth_idx[lane] & POINTE2_2X_WMASK);
        sign_mask |= (mask8_t)(lane_masks[lane] &
                               (mask8_t)(0u - ((booth_idx[lane] >> POINTE2_2X_WBITS) & 1u)));
    }

    *out = table[0];
    for (int i = 2; i <= POINTE2_2X_WTABLE; i++)
    {
        mask8_t m = mask_eq_u8_2x_local(abs_idx, (uint8_t)i);
        select_pointe2_2x_local(out, &table[i - 1], out, m);
    }

    pointe2_neg_y_2x_local(&neg, out);
    select_pointe2_2x_local(out, &neg, out, sign_mask);
    return mask_eq_u8_2x_local(abs_idx, 0);
}

static void pointe2_2x_precompute_w5_local(pointe2_2x row[POINTE2_2X_WTABLE], const pointe2_2x *point)
{
    size_t i, j;

    row[0] = *point;
    pointe2_double_2x(&row[1], point);
    for (i = 2, j = 1; i < POINTE2_2X_WTABLE; i += 2, j++)
    {
        pointe2_add_2x(&row[i], &row[j], &row[j - 1]);
        pointe2_double_2x(&row[i + 1], &row[j]);
    }
}

void pointe2_2x_mult_w5(pointe2_2x *out, const pointe2_2x *in,
                        const byte *scalars[2], size_t bits)
{
    static const byte zero_scalar[32] = {0};
    limb_t booth[2];
    limb_t wmask;
    size_t j, window;
    pointe2_2x sum, row;
    pointe2_2x table[POINTE2_2X_WTABLE];
    mask8_t ret_is_inf, row_is_inf, sum_is_inf;

    if (bits == 0)
    {
        *out = *in;
        for (int i = 0; i < NWORDS; i++)
            out->zz[i] = _mm512_setzero_si512();
        return;
    }

    pointe2_2x_precompute_w5_local(table, in);

    window = bits % POINTE2_2X_WBITS;
    wmask = ((limb_t)1 << (window + 1)) - 1;
    bits -= window;
    for (int lane = 0; lane < 2; lane++)
    {
        const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
        limb_t w = bits ? get_wval_2x_local(s, bits - 1, window + 1)
                        : ((limb_t)s[0] << 1);
        booth[lane] = booth_encode_2x_local(w & wmask, POINTE2_2X_WBITS);
    }
    ret_is_inf = pointe2_2x_gather_booth_w5_local(out, table, booth);

    while (bits > 0)
    {
        for (j = 0; j < POINTE2_2X_WBITS; j++)
            pointe2_double_2x(out, out);

        window = POINTE2_2X_WBITS;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        for (int lane = 0; lane < 2; lane++)
        {
            const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
            limb_t w = bits ? get_wval_2x_local(s, bits - 1, window + 1)
                            : ((limb_t)s[0] << 1);
            booth[lane] = booth_encode_2x_local(w & wmask, POINTE2_2X_WBITS);
        }

        row_is_inf = pointe2_2x_gather_booth_w5_local(&row, table, booth);
        pointe2_dadd_2x(&sum, out, &row);
        {
            mask8_t ret_was_inf = ret_is_inf;
            mask8_t row_was_inf = row_is_inf;
            mask8_t both_non_inf = (mask8_t)(~(ret_was_inf | row_was_inf));

            select_pointe2_2x_local(out, &sum, out, both_non_inf);
            sum_is_inf = pointe2_is_inf_mask_2x_local(out);
            select_pointe2_2x_local(out, &row, out, (mask8_t)(ret_was_inf & ~row_was_inf));
            ret_is_inf = (mask8_t)((ret_was_inf & row_was_inf) | (both_non_inf & sum_is_inf));
        }
    }

    for (int i = 0; i < NWORDS; i++)
        out->zz[i] = _mm512_mask_mov_epi64(out->zz[i], ret_is_inf, _mm512_setzero_si512());
}

static inline void zero_fp_4x2w_local(fp_4x2w out)
{
    vec_zero(out, sizeof(fp_4x2w));
}

static inline void copy_fp_4x2w_local(fp_4x2w out, const fp_4x2w in)
{
    vec_copy(out, in, sizeof(fp_4x2w));
}

static inline void select_fp_4x2w_local(fp_4x2w out, const fp_4x2w true_val,
                                        const fp_4x2w false_val, mask8_t mask)
{
    for (int i = 0; i < VWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void set_const_fp_4x2w_local(fp_4x2w out, const uint64_t c[NWORDS])
{
    for (int ch = 0; ch < 8; ch += 2)
        set_channel_4x2w(out, c, ch);
}

static inline mask8_t is_zero_fp_4x2w_each_local(const fp_4x2w a)
{
    __m512i acc = a[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    for (int i = 1; i < VWORDS; i++)
        acc = _mm512_or_si512(acc, a[i]);

    nz_mask = _mm512_test_epi64_mask(acc, acc);
    for (int ch = 0; ch < 8; ch += 2)
    {
        const mask8_t lane_mask = (mask8_t)(0x3u << ch);
        if ((nz_mask & lane_mask) == 0)
            zero_mask |= lane_mask;
    }

    return zero_mask;
}

static inline mask8_t eq_fp_4x2w_local(const fp_4x2w a, const fp_4x2w b)
{
    fp_4x2w d;

    sub_fp_4x2w(d, a, b);
    return is_zero_fp_4x2w_each_local(d);
}

static inline mask8_t is_zero_fp2_4x2w_local(const fp_4x2w a0, const fp_4x2w a1)
{
    return is_zero_fp_4x2w_each_local(a0) & is_zero_fp_4x2w_each_local(a1);
}

static inline void neg_fp_4x2w_local(fp_4x2w out, const fp_4x2w in)
{
    fp_4x2w zero;

    zero_fp_4x2w_local(zero);
    sub_fp_4x2w(out, zero, in);
}

static inline void select_fp2_4x2w_local(fp_4x2w out0, fp_4x2w out1,
                                         const fp_4x2w true0, const fp_4x2w true1,
                                         const fp_4x2w false0, const fp_4x2w false1,
                                         mask8_t mask)
{
    select_fp_4x2w_local(out0, true0, false0, mask);
    select_fp_4x2w_local(out1, true1, false1, mask);
}

static inline void div_by_2_fp_4x2w_local(fp_4x2w out, const fp_4x2w in)
{
    uint64_t a[NWORDS];
    const uint64_t bmask =
        BMASK;
    const unsigned bradix =
        BRADIX;

    for (int ch = 0; ch < 8; ch += 2)
    {
        uint64_t carry, next_carry;

        get_channel_4x2w(a, in, ch);
        carryp_mpi48(a);

        if (a[0] & 1ULL)
        {
            unsigned __int128 c = 0;
            for (int i = 0; i < NWORDS; i++)
            {
                unsigned __int128 t = (unsigned __int128)a[i] + (unsigned __int128)P48[i] + c;
                a[i] = (uint64_t)t & bmask;
                c = t >> bradix;
            }
        }

        carry = 0;
        for (int i = NWORDS - 1; i >= 0; i--)
        {
            next_carry = a[i] & 1ULL;
            a[i] = (a[i] >> 1) | (carry << (bradix - 1));
            carry = next_carry;
        }

        set_channel_4x2w(out, a, ch);
    }
}

static inline void fp2_mul_4x2w_local(fp_4x2w out0, fp_4x2w out1,
                                      const fp_4x2w a0, const fp_4x2w a1,
                                      const fp_4x2w b0, const fp_4x2w b1)
{
    fp_4x2w t0, t1, t2;

    mul_fp_4x2w(t0, a0, b0);
    mul_fp_4x2w(t1, a1, b1);
    sub_fp_4x2w(out0, t0, t1);
    mul_fp_4x2w(t2, a0, b1);
    mul_fp_4x2w(t1, a1, b0);
    add_fp_4x2w(out1, t2, t1);
}

static inline void fp2_sqr_4x2w_local(fp_4x2w out0, fp_4x2w out1,
                                      const fp_4x2w a0, const fp_4x2w a1)
{
    fp_4x2w t0, t1, t2;

    sqr_fp_4x2w(t0, a0);
    sqr_fp_4x2w(t1, a1);
    sub_fp_4x2w(out0, t0, t1);
    mul_fp_4x2w(t2, a0, a1);
    add_fp_4x2w(out1, t2, t2);
}

static inline void sqr_n_mul_fp_4x2w_local(fp_4x2w out, const fp_4x2w a, size_t count,
                                           const fp_4x2w b)
{
    copy_fp_4x2w_local(out, a);
    while (count--)
        sqr_fp_4x2w(out, out);
    mul_fp_4x2w(out, out, b);
}

static void recip_sqrt_fp_3mod4_4x2_local(fp_4x2w out, const fp_4x2w inp)
{
    typedef fp_4x2w fp4pair_t;

#define sqr(ret, a) sqr_fp_4x2w((ret), (a))
#define mul(ret, a, b) mul_fp_4x2w((ret), (a), (b))
#define sqr_n_mul(ret, a, n, b) sqr_n_mul_fp_4x2w_local((ret), (a), (n), (b))
#define vec_copy(dst, src, size) copy_fp_4x2w_local((dst), (src))
    RECIP_SQRT_MOD_BLS12_381_P(out, inp, fp4pair_t);
#undef vec_copy
#undef sqr_n_mul
#undef mul
#undef sqr
}

static mask8_t recip_sqrt_fp_4x2w_local(fp_4x2w out, const fp_4x2w inp)
{
    fp_4x2w t0, t1;
    mask8_t ret;

    recip_sqrt_fp_3mod4_4x2_local(t0, inp);
    mul_fp_4x2w(t1, t0, inp);
    sqr_fp_4x2w(t1, t1);
    ret = eq_fp_4x2w_local(t1, inp);
    copy_fp_4x2w_local(out, t0);
    return ret;
}

static mask8_t sqrt_align_fp2_4x2w_local(fp_4x2w out0, fp_4x2w out1,
                                         const fp_4x2w ret0, const fp_4x2w ret1,
                                         const fp_4x2w sqrt0, const fp_4x2w sqrt1,
                                         const fp_4x2w inp0, const fp_4x2w inp1)
{
    static const uint64_t sqrt_minus_1[2][NWORDS] = {
        {0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL},
        {0x00000002fffdULL, 0xc40c00027609ULL, 0x58baebf4000bULL, 0x5f48985753c7ULL, 0x585370525745ULL, 0xa256ec6d77ceULL, 0xe4935c071a97ULL, 0x15f65ec3fa80ULL}};
    static const uint64_t sqrt_sqrt_minus_1[2][NWORDS] = {
        {0x585da55c9ad1ULL, 0x86c181833e2fULL, 0x37324294213dULL, 0x382844c88b62ULL, 0x2afd19103e18ULL, 0xac7cf0b992adULL, 0x5ec81d794e4fULL, 0x0bd592fc7d82ULL},
        {0xa7a25aa30fdaULL, 0x2a927e7c7bcfULL, 0xbef1dc17dec1ULL, 0x2f088dd86b4eULL, 0x2087da74d4a7ULL, 0x96cebc1dd1caULL, 0x87d22da25966ULL, 0x0e2b7eedbbfdULL}};
    static const uint64_t sqrt_minus_sqrt_minus_1[2][NWORDS] = {
        {0xa7a25aa30fdaULL, 0x2a927e7c7bcfULL, 0xbef1dc17dec1ULL, 0x2f088dd86b4eULL, 0x2087da74d4a7ULL, 0x96cebc1dd1caULL, 0x87d22da25966ULL, 0x0e2b7eedbbfdULL},
        {0xa7a25aa30fdaULL, 0x2a927e7c7bcfULL, 0xbef1dc17dec1ULL, 0x2f088dd86b4eULL, 0x2087da74d4a7ULL, 0x96cebc1dd1caULL, 0x87d22da25966ULL, 0x0e2b7eedbbfdULL}};
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    fp_4x2w coeff0, coeff1, t0r, t0i, t1r, t1i, c0, c1;
    mask8_t is_sqrt, flag;

    fp2_sqr_4x2w_local(t0r, t0i, sqrt0, sqrt1);

    sub_fp_4x2w(t1r, t0r, inp0);
    sub_fp_4x2w(t1i, t0i, inp1);
    is_sqrt = is_zero_fp2_4x2w_local(t1r, t1i);

    set_const_fp_4x2w_local(coeff0, one48);
    zero_fp_4x2w_local(coeff1);

    add_fp_4x2w(t1r, t0r, inp0);
    add_fp_4x2w(t1i, t0i, inp1);
    flag = is_zero_fp2_4x2w_local(t1r, t1i);
    set_const_fp_4x2w_local(c0, sqrt_minus_1[0]);
    set_const_fp_4x2w_local(c1, sqrt_minus_1[1]);
    select_fp2_4x2w_local(coeff0, coeff1, c0, c1, coeff0, coeff1, flag);
    is_sqrt |= flag;

    sub_fp_4x2w(t1r, t0r, inp1);
    add_fp_4x2w(t1i, t0i, inp0);
    flag = is_zero_fp2_4x2w_local(t1r, t1i);
    set_const_fp_4x2w_local(c0, sqrt_sqrt_minus_1[0]);
    set_const_fp_4x2w_local(c1, sqrt_sqrt_minus_1[1]);
    select_fp2_4x2w_local(coeff0, coeff1, c0, c1, coeff0, coeff1, flag);
    is_sqrt |= flag;

    add_fp_4x2w(t1r, t0r, inp1);
    sub_fp_4x2w(t1i, t0i, inp0);
    flag = is_zero_fp2_4x2w_local(t1r, t1i);
    set_const_fp_4x2w_local(c0, sqrt_minus_sqrt_minus_1[0]);
    set_const_fp_4x2w_local(c1, sqrt_minus_sqrt_minus_1[1]);
    select_fp2_4x2w_local(coeff0, coeff1, c0, c1, coeff0, coeff1, flag);
    is_sqrt |= flag;

    fp2_mul_4x2w_local(out0, out1, ret0, ret1, coeff0, coeff1);
    return is_sqrt;
}

static inline void load_fp2_2x2x2w_from_vec384x_array_local(fp2_2x2x2w out, const vec384x in[2])
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(fp2_2x2x2w));
    for (int lane = 0; lane < 2; lane++)
    {
        const int rech = lane == 0 ? 4 : 0;
        const int imch = lane == 0 ? 6 : 2;

        conv_u64_mont48_to_active_mpi(active, in[lane][0]);
        set_channel_4x2w(out, active, rech);
        conv_u64_mont48_to_active_mpi(active, in[lane][1]);
        set_channel_4x2w(out, active, imch);
    }
}

static inline void set_const_fp2_2x2x2w_local(fp2_2x2x2w out, const uint64_t c[2][NWORDS])
{
    vec_zero(out, sizeof(fp2_2x2x2w));
    set_channel_4x2w(out, c[0], 4);
    set_channel_4x2w(out, c[1], 6);
    set_channel_4x2w(out, c[0], 0);
    set_channel_4x2w(out, c[1], 2);
}

static inline void copy_fp2_2x2x2w_local(fp2_2x2x2w out, const fp2_2x2x2w in)
{
    vec_copy(out, in, sizeof(fp2_2x2x2w));
}

static inline void select_fp2_2x2x2w_local(fp2_2x2x2w out, const fp2_2x2x2w true_val,
                                           const fp2_2x2x2w false_val, mask8_t mask)
{
    for (int i = 0; i < VWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void neg_fp2_2x2x2w_local(fp2_2x2x2w out, const fp2_2x2x2w in)
{
    fp2_2x2x2w zero;

    vec_zero(zero, sizeof(zero));
    sub_fp2_2x2x2w(out, zero, in);
}

static inline mask8_t is_zero_fp2_2x2x2w_local(const fp2_2x2x2w a)
{
    __m512i acc = a[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    for (int i = 1; i < VWORDS; i++)
        acc = _mm512_or_si512(acc, a[i]);

    nz_mask = _mm512_test_epi64_mask(acc, acc);
    if ((nz_mask & 0x0F) == 0)
        zero_mask |= 0x0F;
    if ((nz_mask & 0xF0) == 0)
        zero_mask |= 0xF0;
    return zero_mask;
}

static inline void fp2_2x2x2_to_fp_4x2_pair_local(fp_4x2w re, fp_4x2w im, const fp2_2x2x2w in)
{
    uint64_t active[NWORDS];

    vec_zero(re, sizeof(fp_4x2w));
    vec_zero(im, sizeof(fp_4x2w));
    for (int lane = 0; lane < 2; lane++)
    {
        const int src_re = lane == 0 ? 4 : 0;
        const int src_im = lane == 0 ? 6 : 2;
        const int dst = lane == 0 ? 4 : 0;

        get_channel_4x2w(active, in, src_re);
        set_channel_4x2w(re, active, dst);
        get_channel_4x2w(active, in, src_im);
        set_channel_4x2w(im, active, dst);
    }
}

static inline void fp_4x2_pair_to_fp2_2x2x2_local(fp2_2x2x2w out, const fp_4x2w re,
                                                  const fp_4x2w im)
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(fp2_2x2x2w));
    for (int lane = 0; lane < 2; lane++)
    {
        const int src = lane == 0 ? 4 : 0;
        const int dst_re = lane == 0 ? 4 : 0;
        const int dst_im = lane == 0 ? 6 : 2;

        get_channel_4x2w(active, re, src);
        set_channel_4x2w(out, active, dst_re);
        get_channel_4x2w(active, im, src);
        set_channel_4x2w(out, active, dst_im);
    }
}

static inline mask8_t mask_fp4x2_pairs_to_2x2x2_points_local(mask8_t mask)
{
    mask8_t out = 0;

    if ((mask & 0x03) == 0x03)
        out |= 0x0F;
    if ((mask & 0x30) == 0x30)
        out |= 0xF0;
    return out;
}

static inline void fp2_2x2x2_lane_to_vec384x_local(vec384x out, const fp2_2x2x2w in, int lane)
{
    uint64_t r48[NWORDS];
    const int rech = lane == 0 ? 4 : 0;
    const int imch = lane == 0 ? 6 : 2;
    vec768 wide;

    get_channel_4x2w(r48, in, rech);
    carryp_mpi48(r48);
    conv_48to64_mpi(out[0], r48, SWORDS, NWORDS);
    vec_zero(wide, sizeof(wide));
    vec_copy(wide, out[0], sizeof(vec384));
    redc_fp(out[0], wide);

    get_channel_4x2w(r48, in, imch);
    carryp_mpi48(r48);
    conv_48to64_mpi(out[1], r48, SWORDS, NWORDS);
    vec_zero(wide, sizeof(wide));
    vec_copy(wide, out[1], sizeof(vec384));
    redc_fp(out[1], wide);
}

static inline mask8_t sgn0_fp2_lsb_mask_2x2x2w_local(const fp2_2x2x2w a)
{
    mask8_t mask = 0;

    for (int lane = 0; lane < 2; lane++)
    {
        vec384x t;
        int re_zero;
        limb_t prty;

        fp2_2x2x2_lane_to_vec384x_local(t, a, lane);
        re_zero = vec_is_zero(t[0], sizeof(vec384));
        prty = re_zero ? (t[1][0] & 1) : (t[0][0] & 1);
        if (prty)
            mask |= (mask8_t)(lane == 0 ? 0xF0 : 0x0F);
    }

    return mask;
}

static mask8_t recip_sqrt_fp2_2x2x2w_local(fp2_2x2x2w out, const fp2_2x2x2w inp,
                                           const fp2_2x2x2w recip_ZZZ,
                                           const fp2_2x2x2w magic_ZZZ)
{
    fp_4x2w in0, in1, rec0, rec1, mag0, mag1;
    fp_4x2w aa, bb, cc, za, zc;
    fp_4x2w inp0, inp1, orig0, orig1, t20, t21;
    mask8_t is_sqrt_pairs;

    fp2_2x2x2_to_fp_4x2_pair_local(in0, in1, inp);
    fp2_2x2x2_to_fp_4x2_pair_local(rec0, rec1, recip_ZZZ);
    fp2_2x2x2_to_fp_4x2_pair_local(mag0, mag1, magic_ZZZ);

    sqr_fp_4x2w(aa, in0);
    sqr_fp_4x2w(bb, in1);
    add_fp_4x2w(aa, aa, bb);

    is_sqrt_pairs = recip_sqrt_fp_4x2w_local(cc, aa);

    fp2_mul_4x2w_local(inp0, inp1, in0, in1, rec0, rec1);

    mul_fp_4x2w(za, aa, mag0);
    mul_fp_4x2w(zc, cc, mag1);
    select_fp_4x2w_local(aa, aa, za, is_sqrt_pairs);
    select_fp_4x2w_local(cc, cc, zc, is_sqrt_pairs);
    select_fp2_4x2w_local(inp0, inp1, in0, in1, inp0, inp1, is_sqrt_pairs);

    mul_fp_4x2w(aa, aa, cc);

    sub_fp_4x2w(bb, inp0, aa);
    add_fp_4x2w(aa, inp0, aa);
    select_fp_4x2w_local(aa, bb, aa, is_zero_fp_4x2w_each_local(aa));
    div_by_2_fp_4x2w_local(aa, aa);

    (void)recip_sqrt_fp_4x2w_local(t20, aa);

    div_by_2_fp_4x2w_local(t21, inp1);
    mul_fp_4x2w(t21, t21, t20);
    mul_fp_4x2w(t20, t20, aa);

    copy_fp_4x2w_local(orig0, inp0);
    copy_fp_4x2w_local(orig1, inp1);
    copy_fp_4x2w_local(inp0, t20);
    copy_fp_4x2w_local(inp1, t21);
    (void)sqrt_align_fp2_4x2w_local(t20, t21, inp0, inp1, inp0, inp1, orig0, orig1);

    mul_fp_4x2w(t20, t20, cc);
    mul_fp_4x2w(t21, t21, cc);
    neg_fp_4x2w_local(t21, t21);

    fp_4x2_pair_to_fp2_2x2x2_local(out, t20, t21);
    return mask_fp4x2_pairs_to_2x2x2_points_local(is_sqrt_pairs);
}

void map_to_isogenous_e2_pointe2_2x(pointe2_2x2x2 *out, const vec384x u[2])
{
    static const uint64_t Aprime_E2[2][NWORDS] = {
        {0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL},
        {0x000003135242ULL, 0xdef80285e53aULL, 0xf6bd01080c0fULL, 0xe7889edbe340ULL, 0x375126310601ULL, 0x17c744ab0b51ULL, 0x546702d69857ULL, 0x1220b4e979eaULL}};
    static const uint64_t Bprime_E2[2][NWORDS] = {
        {0x00000cf89db2ULL, 0x71380aa422eaULL, 0xa66e6ec832dfULL, 0x6e1b94403db5ULL, 0x3c53a79473baULL, 0x412c0a3475bfULL, 0x4fd13dd3a569ULL, 0x125cdb5e74dcULL},
        {0x00000cf89db2ULL, 0x71380aa422eaULL, 0xa66e6ec832dfULL, 0x6e1b94403db5ULL, 0x3c53a79473baULL, 0x412c0a3475bfULL, 0x4fd13dd3a569ULL, 0x125cdb5e74dcULL}};
    static const uint64_t minus_A[2][NWORDS] = {
        {0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL},
        {0xfffffcec5869ULL, 0xd25bfd79d4c4ULL, 0xff671da3f3eeULL, 0x7fa833c5136fULL, 0x1433cd540cbdULL, 0x2b84682c5926ULL, 0x923348450f5fULL, 0x07e05d00bf95ULL}};
    static const uint64_t Z[2][NWORDS] = {
        {0xfffffff9555cULL, 0xda8ffffa87ebULL, 0x3ad2656fffe5ULL, 0x0fd0749345d3ULL, 0xe663066576f4ULL, 0x41e980d3d951ULL, 0x040dde291a3dULL, 0x0815664c7dfeULL},
        {0xfffffffcaaaeULL, 0xed47fffd43f5ULL, 0x9d6932b7fff2ULL, 0x07e83a49a2e9ULL, 0xf3318332bb7aULL, 0xa0f4c069eca8ULL, 0x0206ef148d1eULL, 0x040ab3263effULL}};
    static const uint64_t recip_ZZZ[2][NWORDS] = {
        {0x8f5c28f598ebULL, 0xf022d9166501ULL, 0x69c7e6020417ULL, 0xd63273132883ULL, 0xed8eb447156fULL, 0x72c2a01f622dULL, 0xffe4e52a2aeeULL, 0x089812fb8481ULL},
        {0xeb851eb8619fULL, 0x129256042574ULL, 0xa18edba2e979ULL, 0x67e495a909e7ULL, 0xa23b8145b8f7ULL, 0x310ebf6ddf2dULL, 0xc116cf5d3728ULL, 0x11be446236f4ULL}};
    static const uint64_t magic_ZZZ[2][NWORDS] = {
        {0xb851eb8508e0ULL, 0x60989374aa7eULL, 0xc62e1c54fdf3ULL, 0xc87f2fc6e716ULL, 0xaefb1f9efea7ULL, 0xe844865c0124ULL, 0xf35ab2f8be63ULL, 0x08b47f775a7eULL},
        {0x2bbd838cf70aULL, 0x83772c19e413ULL, 0x2e4501d769acULL, 0xa83dd6e974c2ULL, 0xc3e777b08dffULL, 0x2ecf5da3bc8eULL, 0x50bfc035c204ULL, 0x073929e97f08ULL}};
    static const uint64_t ZxA[2][NWORDS] = {
        {0x000003135242ULL, 0xdef80285e53aULL, 0xf6bd01080c0fULL, 0xe7889edbe340ULL, 0x375126310601ULL, 0x17c744ab0b51ULL, 0x546702d69857ULL, 0x1220b4e979eaULL},
        {0xfffff9d8b0d2ULL, 0xa4b7faf3a989ULL, 0xfece3b47e7ddULL, 0xff50678a26dfULL, 0x28679aa8197aULL, 0x5708d058b24cULL, 0x2466908a1ebeULL, 0x0fc0ba017f2bULL}};
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    fp2_2x2x2w vu, uu, tv2, tv4, x2n, gx1, gxd, y2;
    fp2_2x2x2w xn, x1n, xd, y, y1;
    fp2_2x2x2w cA, cB, cMinusA, cZ, cRecipZZZ, cMagicZZZ, cZxA;
    mask8_t m_xd0, m_is_sqrt, m_sgn_u, m_sgn_y;

    load_fp2_2x2x2w_from_vec384x_array_local(vu, u);
    set_const_fp2_2x2x2w_local(cA, Aprime_E2);
    set_const_fp2_2x2x2w_local(cB, Bprime_E2);
    set_const_fp2_2x2x2w_local(cMinusA, minus_A);
    set_const_fp2_2x2x2w_local(cZ, Z);
    set_const_fp2_2x2x2w_local(cRecipZZZ, recip_ZZZ);
    set_const_fp2_2x2x2w_local(cMagicZZZ, magic_ZZZ);
    set_const_fp2_2x2x2w_local(cZxA, ZxA);

    sqr_fp2_2x2x2w(uu, vu);
    mul_fp2_2x2x2w(x2n, cZ, uu);
    sqr_fp2_2x2x2w(tv2, x2n);
    add_fp2_2x2x2w(tv2, tv2, x2n);

    vec_zero(x1n, sizeof(x1n));
    set_channel_4x2w(x1n, one48, 4);
    set_channel_4x2w(x1n, one48, 0);
    adlr_fp2_2x2x2w(x1n, x1n, tv2);
    mul_fp2_2x2x2w(x1n, x1n, cB);
    mul_fp2_2x2x2w(x2n, x2n, x1n);

    mul_fp2_2x2x2w(xd, cMinusA, tv2);
    m_xd0 = is_zero_fp2_2x2x2w_local(xd);
    select_fp2_2x2x2w_local(xd, cZxA, xd, m_xd0);

    sqr_fp2_2x2x2w(tv2, xd);
    mul_fp2_2x2x2w(gxd, xd, tv2);
    mul_fp2_2x2x2w(tv2, cA, tv2);
    sqr_fp2_2x2x2w(gx1, x1n);
    adlr_fp2_2x2x2w(gx1, gx1, tv2);
    mul_fp2_2x2x2w(gx1, gx1, x1n);
    mul_fp2_2x2x2w(tv2, cB, gxd);
    adlr_fp2_2x2x2w(gx1, gx1, tv2);
    sqr_fp2_2x2x2w(tv4, gxd);
    mul_fp2_2x2x2w(tv2, gx1, gxd);
    mul_fp2_2x2x2w(tv4, tv4, tv2);

    m_is_sqrt = recip_sqrt_fp2_2x2x2w_local(y1, tv4, cRecipZZZ, cMagicZZZ);
    mul_fp2_2x2x2w(y1, y1, tv2);
    mul_fp2_2x2x2w(y2, y1, uu);
    mul_fp2_2x2x2w(y2, y2, vu);

    select_fp2_2x2x2w_local(xn, x1n, x2n, m_is_sqrt);
    select_fp2_2x2x2w_local(y, y1, y2, m_is_sqrt);

    m_sgn_u = sgn0_fp2_lsb_mask_2x2x2w_local(vu);
    m_sgn_y = sgn0_fp2_lsb_mask_2x2x2w_local(y);
    neg_fp2_2x2x2w_local(y1, y);
    select_fp2_2x2x2w_local(y, y1, y, m_sgn_u ^ m_sgn_y);

    mul_fp2_2x2x2w(out->x, xn, xd);
    mul_fp2_2x2x2w(out->y, y, gxd);
    copy_fp2_2x2x2w_local(out->z, xd);
}

static void pointe2_psi_2x_local(pointe2_2x *out, const pointe2_2x *in)
{
    fp2_4x2x1w coeff_xy, neg, txy, tzz;
    static const uint64_t zero48[NWORDS] = {0};
    const mask8_t odd_mask = 0xAA;

    vec_zero(coeff_xy, sizeof(coeff_xy));
    set_channel_8x1w(coeff_xy, frobenius_y48, 0);
    set_channel_8x1w(coeff_xy, frobenius_y48i, 1);
    set_channel_8x1w(coeff_xy, frobenius_y48, 2);
    set_channel_8x1w(coeff_xy, frobenius_y48i, 3);
    set_channel_8x1w(coeff_xy, zero48, 4);
    set_channel_8x1w(coeff_xy, frobenius_x48i, 5);
    set_channel_8x1w(coeff_xy, zero48, 6);
    set_channel_8x1w(coeff_xy, frobenius_x48i, 7);

    vec_zero(txy, sizeof(txy));
    sub_fp2_4x2x1w(neg, txy, in->xy);
    select_fp2_4x2x1w_local(txy, neg, in->xy, odd_mask);

    vec_zero(tzz, sizeof(tzz));
    sub_fp2_4x2x1w(neg, tzz, in->zz);
    select_fp2_4x2x1w_local(tzz, neg, in->zz, odd_mask);

    mul_fp2_4x2x1w(out->xy, txy, coeff_xy);
    vec_copy(out->zz, tzz, sizeof(out->zz));
}

void isogeny_map_to_e2_pointe2_2x(pointe2_2x2x2 *out, const blst_p2 in[2])
{
    static const uint64_t isogeny_map_x_num[][2][NWORDS] = {
        {{0x71c71ce05e62ULL, 0x1206393e47f6ULL, 0x71a206dd5707ULL, 0x7c80cd2af3fdULL, 0x03ea9e6cd062ULL, 0xc8d037f60481ULL, 0xea41c54516acULL, 0x13808f550920ULL},
         {0x71c71ce05e62ULL, 0x1206393e47f6ULL, 0x71a206dd5707ULL, 0x7c80cd2af3fdULL, 0x03ea9e6cd062ULL, 0xc8d037f60481ULL, 0xea41c54516acULL, 0x13808f550920ULL}},
        {{0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL},
         {0x5555554c71d0ULL, 0x236aaaa35fe5ULL, 0xf918873fffddULL, 0x6a6b4619b26eULL, 0x888408874945ULL, 0x028cabc521c2ULL, 0x5abd2836cda7ULL, 0x0ac73310a7fdULL}},
        {{0x5555555971c3ULL, 0x1f9eaaae0a0cULL, 0x7997db0c0010ULL, 0xb1fb2f941d79ULL, 0x0742ef416e1cULL, 0xc20556f4d396ULL, 0x393bb70040e2ULL, 0x149d7861e581ULL},
         {0xaaaaaaa638e8ULL, 0x91b55551aff2ULL, 0x7c8c439fffeeULL, 0xb535a30cd937ULL, 0x44420443a4a2ULL, 0x814655e290e1ULL, 0xad5e941b66d3ULL, 0x0563998853feULL}},
        {{0xc71c71c725edULL, 0x7a84e38e40aaULL, 0xabc319095555ULL, 0xd817050a8f41ULL, 0x85d4c87f6fb1ULL, 0xf885d059d864ULL, 0x02d2696eb479ULL, 0x198e1a743280ULL},
         {0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL}}};
    static const uint64_t isogeny_map_x_den[][2][NWORDS] = {
        {{0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL},
         {0xffffff13ab97ULL, 0x1da3ff3e1f3aULL, 0xb208f25bfc61ULL, 0xca3757cb3819ULL, 0x27366f8cec18ULL, 0x6095b0893e64ULL, 0xa95203977bc8ULL, 0x04f69db13f39ULL}},
        {{0x00000027552eULL, 0x434800204476ULL, 0x8b59dcb8009aULL, 0x6f7ee9ce4a6eULL, 0x30b7c0a95bc6ULL, 0xfb1e54b7b103ULL, 0xb4e16140b1fcULL, 0x0381be097f0bULL},
         {0xffffffd8557dULL, 0x6e0bffdf7588ULL, 0x6aca41f3ff64ULL, 0xf7b1e8d2ac42ULL, 0x1acd32dbb6f8ULL, 0x482d581fb374ULL, 0x31b8e9daf5b9ULL, 0x167f53e0ba74ULL}}};
    static const uint64_t isogeny_map_y_num[][2][NWORDS] = {
        {{0xf684bdfc77beULL, 0x3b66d0e296d8ULL, 0x52fdb530e4f4ULL, 0x184a88ff3796ULL, 0x23ecfae804e1ULL, 0xada3eba957cbULL, 0xd5c30fd2e39eULL, 0x08c8055e31c5ULL},
         {0xf684bdfc77beULL, 0x3b66d0e296d8ULL, 0x52fdb530e4f4ULL, 0x184a88ff3796ULL, 0x23ecfae804e1ULL, 0xada3eba957cbULL, 0xd5c30fd2e39eULL, 0x08c8055e31c5ULL}},
        {{0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL},
         {0x71c71c91b406ULL, 0x8b7638fdbf0aULL, 0x5aee4d6d55d2ULL, 0x9d82f98e5f20ULL, 0xa27b1d1a18d5ULL, 0xd2938e86a27aULL, 0x807f02c3b2b2ULL, 0x0c7d13420b09ULL}},
        {{0x555555531c74ULL, 0x48daaaa8d7f9ULL, 0xbe4621cffff7ULL, 0x5a9ad1866c9bULL, 0xa2210221d251ULL, 0xc0a32af14870ULL, 0x56af4a0db369ULL, 0x02b1ccc429ffULL},
         {0xaaaaaaac8e37ULL, 0x68795556e205ULL, 0x37ddfcdc0007ULL, 0x0c96011a8a15ULL, 0xa963f163406eULL, 0x82a881e61c06ULL, 0x8feb010df44cULL, 0x174f45260f80ULL}},
        {{0xbda12f67f35cULL, 0x3327b425a470ULL, 0x678dc0fe38e2ULL, 0xc9d3d0f2c6f0ULL, 0xc9935b5a982eULL, 0xf07467641c55ULL, 0x905427f6c0e2ULL, 0x117c5e6e28aaULL},
         {0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL}}};
    static const uint64_t isogeny_map_y_den[][2][NWORDS] = {
        {{0xfffffa765adfULL, 0x0083fb750162ULL, 0x36118f7bea48ULL, 0x561b3c2259e9ULL, 0x9fc1a9c875d5ULL, 0x0036766011e1ULL, 0x1151ca713efcULL, 0x03c6a03d41daULL},
         {0xfffffa765adfULL, 0x0083fb750162ULL, 0x36118f7bea48ULL, 0x561b3c2259e9ULL, 0x9fc1a9c875d5ULL, 0x0036766011e1ULL, 0x1151ca713efcULL, 0x03c6a03d41daULL}},
        {{0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL, 0x000000000000ULL},
         {0xfffffd3b02c5ULL, 0x58ebfdba5db0ULL, 0x161ad713f523ULL, 0x5ea60761a84dULL, 0x75a34ea6c44aULL, 0x21c1119bbb2cULL, 0xfbf60ac67359ULL, 0x0ee3d913bdacULL}},
        {{0x0000003affc5ULL, 0x64ec003066b1ULL, 0xd106cb1400e7ULL, 0xa73e5eb56fa5ULL, 0xc913a0fe09a9ULL, 0x78ad7f138984ULL, 0x8f5211e10afbULL, 0x05429d0e3e91ULL},
         {0xffffffc4aae6ULL, 0x4c67ffcf534dULL, 0x251d5397ff17ULL, 0xbff273eb870bULL, 0x827152870915ULL, 0xca9e2dc3daf2ULL, 0x5748393a9cbaULL, 0x14be74dbfaeeULL}}};
    pointe2_2x2x2 pin;
    fp2_2x2x2w z2, z4, z6, z3;
    fp2_2x2x2w map0, map1, map2, c;
    fp2_2x2x2w xn, xd, yn, yd;

    blstp2_pair_to_pointe2_2x2x2_local(&pin, in);

    sqr_fp2_2x2x2w(z2, pin.z);
    sqr_fp2_2x2x2w(z4, z2);
    mul_fp2_2x2x2w(z6, z4, z2);

    set_const_fp2_2x2x2w_local(c, isogeny_map_x_num[0]);
    mul_fp2_2x2x2w(map0, c, z6);
    set_const_fp2_2x2x2w_local(c, isogeny_map_x_num[1]);
    mul_fp2_2x2x2w(map1, c, z4);
    set_const_fp2_2x2x2w_local(c, isogeny_map_x_num[2]);
    mul_fp2_2x2x2w(map2, c, z2);
    set_const_fp2_2x2x2w_local(c, isogeny_map_x_num[3]);
    mul_fp2_2x2x2w(xn, pin.x, c);
    adlr_fp2_2x2x2w(xn, xn, map2);
    mul_fp2_2x2x2w(xn, xn, pin.x);
    adlr_fp2_2x2x2w(xn, xn, map1);
    mul_fp2_2x2x2w(xn, xn, pin.x);
    adlr_fp2_2x2x2w(xn, xn, map0);

    set_const_fp2_2x2x2w_local(c, isogeny_map_x_den[0]);
    mul_fp2_2x2x2w(map0, c, z4);
    set_const_fp2_2x2x2w_local(c, isogeny_map_x_den[1]);
    mul_fp2_2x2x2w(map1, c, z2);
    adlr_fp2_2x2x2w(xd, pin.x, map1);
    mul_fp2_2x2x2w(xd, xd, pin.x);
    adlr_fp2_2x2x2w(xd, xd, map0);
    mul_fp2_2x2x2w(xd, xd, z2);

    set_const_fp2_2x2x2w_local(c, isogeny_map_y_num[0]);
    mul_fp2_2x2x2w(map0, c, z6);
    set_const_fp2_2x2x2w_local(c, isogeny_map_y_num[1]);
    mul_fp2_2x2x2w(map1, c, z4);
    set_const_fp2_2x2x2w_local(c, isogeny_map_y_num[2]);
    mul_fp2_2x2x2w(map2, c, z2);
    set_const_fp2_2x2x2w_local(c, isogeny_map_y_num[3]);
    mul_fp2_2x2x2w(yn, pin.x, c);
    adlr_fp2_2x2x2w(yn, yn, map2);
    mul_fp2_2x2x2w(yn, yn, pin.x);
    adlr_fp2_2x2x2w(yn, yn, map1);
    mul_fp2_2x2x2w(yn, yn, pin.x);
    adlr_fp2_2x2x2w(yn, yn, map0);
    mul_fp2_2x2x2w(yn, yn, pin.y);

    set_const_fp2_2x2x2w_local(c, isogeny_map_y_den[0]);
    mul_fp2_2x2x2w(map0, c, z6);
    set_const_fp2_2x2x2w_local(c, isogeny_map_y_den[1]);
    mul_fp2_2x2x2w(map1, c, z4);
    set_const_fp2_2x2x2w_local(c, isogeny_map_y_den[2]);
    mul_fp2_2x2x2w(map2, c, z2);
    adlr_fp2_2x2x2w(yd, pin.x, map2);
    mul_fp2_2x2x2w(yd, yd, pin.x);
    adlr_fp2_2x2x2w(yd, yd, map1);
    mul_fp2_2x2x2w(yd, yd, pin.x);
    adlr_fp2_2x2x2w(yd, yd, map0);
    mul_fp2_2x2x2w(z3, z2, pin.z);
    mul_fp2_2x2x2w(yd, yd, z3);

    mul_fp2_2x2x2w(out->z, xd, yd);
    mul_fp2_2x2x2w(out->x, xn, yd);
    mul_fp2_2x2x2w(out->x, out->x, out->z);

    sqr_fp2_2x2x2w(out->y, out->z);
    mul_fp2_2x2x2w(out->y, out->y, xd);
    mul_fp2_2x2x2w(out->y, out->y, yn);
}
#include "fp12_avx_local.h"

static void fp2_8x1x1_to_4x2x1(fp2_4x2x1w r1, fp2_4x2x1w r2, const fp2_8x1x1w a)
{

    fp2_4x2x1w t1, t2;
    const __m512i m0 = VSET(7, 7, 6, 6, 5, 5, 4, 4);
    const __m512i m1 = VSET(3, 3, 2, 2, 1, 1, 0, 0);
    perm_var(r1, &a[0], m0);
    perm_var(r2, &a[0], m1);
    perm_var(t1, &a[1], m0);
    perm_var(t2, &a[1], m1);
    blend_0x55(r1, t1, r1);
    blend_0x55(r2, t2, r2);
}

static void fp2_8x1x1_to_4x2x1_2(fp2_4x2x1w r1, const fp2_8x1x1w a)
{

    fp2_4x2x1w t1;
    const __m512i m0 = VSET(5, 5, 4, 4, 5, 5, 4, 4);
    perm_var(r1, &a[0], m0);
    perm_var(t1, &a[1], m0);
    blend_0x55(r1, t1, r1);
}

void isogeny_map_to_e2_pointe2_2x_2(pointe2_2x *out, const blst_p2 in[2])
{
    static uint64_t xnum48_0and0i[NWORDS] = {
        0x71C71CE05E62ULL, 0x1206393E47F6ULL, 0x71A206DD5707ULL, 0x7C80CD2AF3FDULL, 0x3EA9E6CD062ULL, 0xC8D037F60481ULL, 0xEA41C54516ACULL, 0x13808F550920ULL};
    static uint64_t zeroo[NWORDS] = {
        0, 0, 0, 0, 0, 0, 0, 0};
    static uint64_t xnum48_1i[NWORDS] = {
        0x5555554C71D0ULL, 0x236AAAA35FE5ULL, 0xF918873FFFDDULL, 0x6A6B4619B26EULL, 0x888408874945ULL, 0x28CABC521C2ULL, 0x5ABD2836CDA7ULL, 0xAC73310A7FDULL};
    static uint64_t xnum48_2[NWORDS] = {
        0x5555555971C3ULL, 0x1F9EAAAE0A0CULL, 0x7997DB0C0010ULL, 0xB1FB2F941D79ULL, 0x742EF416E1CULL, 0xC20556F4D396ULL, 0x393BB70040E2ULL, 0x149D7861E581ULL};
    static uint64_t xnum48_2i[NWORDS] = {
        0xAAAAAAA638E8ULL, 0x91B55551AFF2ULL, 0x7C8C439FFFEEULL, 0xB535A30CD937ULL, 0x44420443A4A2ULL, 0x814655E290E1ULL, 0xAD5E941B66D3ULL, 0x563998853FEULL};
    static uint64_t xnum48_3[NWORDS] = {
        0xC71C71C725EDULL, 0x7A84E38E40AAULL, 0xABC319095555ULL, 0xD817050A8F41ULL, 0x85D4C87F6FB1ULL, 0xF885D059D864ULL, 0x2D2696EB479ULL, 0x198E1A743280ULL};
    static uint64_t xden48_0i[NWORDS] = {
        0xFFFFFF13AB97ULL, 0x1DA3FF3E1F3AULL, 0xB208F25BFC61ULL, 0xCA3757CB3819ULL, 0x27366F8CEC18ULL, 0x6095B0893E64ULL, 0xA95203977BC8ULL, 0x4F69DB13F39ULL};
    static uint64_t xden48_1[NWORDS] = {
        0x27552EULL, 0x434800204476ULL, 0x8B59DCB8009AULL, 0x6F7EE9CE4A6EULL, 0x30B7C0A95BC6ULL, 0xFB1E54B7B103ULL, 0xB4E16140B1FCULL, 0x381BE097F0BULL};
    static uint64_t xden48_1i[NWORDS] = {
        0xFFFFFFD8557DULL, 0x6E0BFFDF7588ULL, 0x6ACA41F3FF64ULL, 0xF7B1E8D2AC42ULL, 0x1ACD32DBB6F8ULL, 0x482D581FB374ULL, 0x31B8E9DAF5B9ULL, 0x167F53E0BA74ULL};
    static uint64_t ynum48_0and0i[NWORDS] = {
        0xF684BDFC77BEULL, 0x3B66D0E296D8ULL, 0x52FDB530E4F4ULL, 0x184A88FF3796ULL, 0x23ECFAE804E1ULL, 0xADA3EBA957CBULL, 0xD5C30FD2E39EULL, 0x8C8055E31C5ULL};
    static uint64_t ynum48_1i[NWORDS] = {
        0x71C71C91B406ULL, 0x8B7638FDBF0AULL, 0x5AEE4D6D55D2ULL, 0x9D82F98E5F20ULL, 0xA27B1D1A18D5ULL, 0xD2938E86A27AULL, 0x807F02C3B2B2ULL, 0xC7D13420B09ULL};
    static uint64_t ynum48_2[NWORDS] = {
        0x555555531C74ULL, 0x48DAAAA8D7F9ULL, 0xBE4621CFFFF7ULL, 0x5A9AD1866C9BULL, 0xA2210221D251ULL, 0xC0A32AF14870ULL, 0x56AF4A0DB369ULL, 0x2B1CCC429FFULL};
    static uint64_t ynum48_2i[NWORDS] = {
        0xAAAAAAAC8E37ULL, 0x68795556E205ULL, 0x37DDFCDC0007ULL, 0xC96011A8A15ULL, 0xA963F163406EULL, 0x82A881E61C06ULL, 0x8FEB010DF44CULL, 0x174F45260F80ULL};
    static uint64_t ynum48_3[NWORDS] = {
        0xBDA12F67F35CULL, 0x3327B425A470ULL, 0x678DC0FE38E2ULL, 0xC9D3D0F2C6F0ULL, 0xC9935B5A982EULL, 0xF07467641C55ULL, 0x905427F6C0E2ULL, 0x117C5E6E28AAULL};
    static uint64_t yden48_0and0i[NWORDS] = {
        0xFFFFFA765ADFULL, 0x83FB750162ULL, 0x36118F7BEA48ULL, 0x561B3C2259E9ULL, 0x9FC1A9C875D5ULL, 0x36766011E1ULL, 0x1151CA713EFCULL, 0x3C6A03D41DAULL};
    static uint64_t yden48_1i[NWORDS] = {
        0xFFFFFD3B02C5ULL, 0x58EBFDBA5DB0ULL, 0x161AD713F523ULL, 0x5EA60761A84DULL, 0x75A34EA6C44AULL, 0x21C1119BBB2CULL, 0xFBF60AC67359ULL, 0xEE3D913BDACULL};
    static uint64_t yden48_2[NWORDS] = {
        0x3AFFC5ULL, 0x64EC003066B1ULL, 0xD106CB1400E7ULL, 0xA73E5EB56FA5ULL, 0xC913A0FE09A9ULL, 0x78AD7F138984ULL, 0x8F5211E10AFBULL, 0x5429D0E3E91ULL};
    static uint64_t yden48_2i[NWORDS] = {
        0xFFFFFFC4AAE6ULL, 0x4C67FFCF534DULL, 0x251D5397FF17ULL, 0xBFF273EB870BULL, 0x827152870915ULL, 0xCA9E2DC3DAF2ULL, 0x5748393A9CBAULL, 0x14BE74DBFAEEULL};
    vec384x zz;
    fp2_8x1x1w xyz, xx, t1, t2, t3, t4, t5, t6, zzp2, zzp1, zzp0;
    uint64_t r48[NWORDS];
    const __m512i m0 = VSET(3, 2, 3, 2, 3, 2, 3, 2);
    const __m512i m1 = VSET(5, 4, 5, 4, 5, 4, 5, 4);
    const __m512i m2 = VSET(7, 6, 7, 6, 7, 6, 7, 6);
    const __m512i m3 = VSET(7, 6, 5, 4, 5, 4, 1, 0);
    const __m512i m4 = VSET(1, 0, 1, 0, 3, 2, 1, 0);
    const __m512i m5 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    conv_u64_mont48_to_active_mpi(r48, &in[0].y.fp[0]);
    set_channel_8x1w(&xyz[0], r48, 6);
    conv_u64_mont48_to_active_mpi(r48, &in[1].y.fp[0]);
    set_channel_8x1w(&xyz[0], r48, 7);
    conv_u64_mont48_to_active_mpi(r48, &in[0].y.fp[1]);
    set_channel_8x1w(&xyz[1], r48, 6);
    conv_u64_mont48_to_active_mpi(r48, &in[1].y.fp[1]);
    set_channel_8x1w(&xyz[1], r48, 7);
    conv_u64_mont48_to_active_mpi(r48, &in[0].x.fp[0]);
    set_channel_8x1w(&xyz[0], r48, 4);
    conv_u64_mont48_to_active_mpi(r48, &in[1].x.fp[0]);
    set_channel_8x1w(&xyz[0], r48, 5);
    conv_u64_mont48_to_active_mpi(r48, &in[0].x.fp[1]);
    set_channel_8x1w(&xyz[1], r48, 4);
    conv_u64_mont48_to_active_mpi(r48, &in[1].x.fp[1]);
    set_channel_8x1w(&xyz[1], r48, 5);

    conv_u64_mont48_to_active_mpi(r48, &in[0].z.fp[0]);
    set_channel_8x1w(&xyz[0], r48, 2);
    set_channel_8x1w(&t2[0], r48, 2);
    conv_u64_mont48_to_active_mpi(r48, &in[1].z.fp[0]);
    set_channel_8x1w(&xyz[0], r48, 3);
    set_channel_8x1w(&t2[0], r48, 3);
    conv_u64_mont48_to_active_mpi(r48, &in[0].z.fp[1]);
    set_channel_8x1w(&xyz[1], r48, 2);
    set_channel_8x1w(&t2[1], r48, 2);
    conv_u64_mont48_to_active_mpi(r48, &in[1].z.fp[1]);
    set_channel_8x1w(&xyz[1], r48, 3);
    set_channel_8x1w(&t2[1], r48, 3);

    set_channel_8x1w(&t2[0], ynum48_3, 6);
    set_channel_8x1w(&t2[0], ynum48_3, 7);
    set_channel_8x1w(&t2[1], zeroo, 6);
    set_channel_8x1w(&t2[1], zeroo, 7);
    set_channel_8x1w(&t2[0], xnum48_3, 4);
    set_channel_8x1w(&t2[0], xnum48_3, 5);
    set_channel_8x1w(&t2[1], zeroo, 4); // t2 ynum3 | xnum3 | z | ..
    set_channel_8x1w(&t2[1], zeroo, 5); // t2 ynum3 | xnum3 | z | ..

    perm_var_dl(xx, xyz, m1);   // x | x | x | x
    blend_0x0F_dl(t1, xx, xyz); // x | x | z | ..
    fp2_mul_8x1(t1, t1, t2);    // 1. yn=x*yn3 | xn=x*xn3 | zzp2=z^2 | ..

    perm_var_dl(zzp2, t1, m0);    // zzp2 | zzp2 | zzp2 | zzp2
    blend_0x0F_dl(t3, zzp2, xyz); // zzp2 | .. | z | ..
    set_channel_8x1w(&t3[0], yden48_2, 4);
    set_channel_8x1w(&t3[0], yden48_2, 5);
    set_channel_8x1w(&t3[1], yden48_2i, 4);
    set_channel_8x1w(&t3[1], yden48_2i, 5);
    set_channel_8x1w(&t3[0], xden48_1, 0);
    set_channel_8x1w(&t3[0], xden48_1, 1);
    set_channel_8x1w(&t3[1], xden48_1i, 0); // zzp2 | yd2 | z | xd1
    set_channel_8x1w(&t3[1], xden48_1i, 1); // zzp2 | yd2 | z | xd1
    fp2_mul_8x1(t2, t3, zzp2);              // 2. zzp1=zzp2^2 | mapyd2=zzp2*yd2 | zt=zzp2*z | mapxd1=zzp2*xd1

    fp2_adlr_8x1(t4, xx, t2); // .. | yd=mapyd2+x | .. | xd=mapxd1+x

    perm_var_dl(zzp1, t2, m2);   // zzp1 | zzp1 | zzp1 | zzp1
    blend_0x33_dl(t4, zzp1, t4); // zzp1 | yd | zzp1 | xd
    blend_0x33_dl(t5, zzp2, xx); // zzp2 | x | .. | x
    set_channel_8x1w(&t5[0], zeroo, 2);
    set_channel_8x1w(&t5[0], zeroo, 3);
    set_channel_8x1w(&t5[1], yden48_1i, 2); // zzp1 | x | yden1 | x
    set_channel_8x1w(&t5[1], yden48_1i, 3); // zzp1 | x | yden1 | x
    fp2_mul_8x1(t4, t4, t5);                // 3. zzp0=zzp1*zzp2 | yd=yd*x | mapyd1=yd1*zzp1 | xd=xd*x

    perm_var_dl(t5, t4, m0);  // mapyd1 | mapyd1 | mapyd1 | mapyd1
    fp2_adlr_8x1(t5, t5, t4); // .. | yd=mapyd1+yd | .. | ..

    set_channel_8x1w(&t5[0], ynum48_2, 6);
    set_channel_8x1w(&t5[0], ynum48_2, 7);
    set_channel_8x1w(&t5[1], ynum48_2i, 6);
    set_channel_8x1w(&t5[1], ynum48_2i, 7);
    set_channel_8x1w(&t5[0], yden48_0and0i, 2);
    set_channel_8x1w(&t5[0], yden48_0and0i, 3);
    set_channel_8x1w(&t5[1], yden48_0and0i, 2);
    set_channel_8x1w(&t5[1], yden48_0and0i, 3);
    set_channel_8x1w(&t5[0], zeroo, 0);
    set_channel_8x1w(&t5[0], zeroo, 1);
    set_channel_8x1w(&t5[1], xden48_0i, 0); // ynum2 | yd | yd0 | xd0
    set_channel_8x1w(&t5[1], xden48_0i, 1); // ynum2 | yd | yd0 | xd0
    perm_var_dl(zzp0, t4, m2);              // zzp0 | zzp0 | zzp0 | zzp0
    blend_0x33_dl(t3, zzp0, zzp1);          // zzp0 | zzp1 | zzp0 | zzp1
    blend_0x0F_dl(t3, xx, t3);              // x | x | zzp0 | zzp1
    blend_0xC0_dl(t3, t3, zzp2);            // zzp2 | x | zzp0 | zzp1
    fp2_mul_8x1(t3, t3, t5);                // 4. mapyn2=zzp2*ynum2 | yd=x*yd | mapyd0=zzp0*yd0 | mapxd0=xd0*zzp1

    perm_var_dl(t5, t3, m0);   // mapyd0 | mapyd0 | mapyd0 | mapyd0
    blend_0xC0_dl(t5, t5, t1); // yn | mapyd0 | mapyd0 | mapyd0
    blend_0x0F_dl(t5, t5, t4); // yn | mapyd0 | .. | xd
    fp2_adlr_8x1(t5, t5, t3);  // yn=yn+mapyn2 | yd=yd+mapyd0 | .. | xd=xd+mapxd0

    set_channel_8x1w(&t5[0], xnum48_2, 2);
    set_channel_8x1w(&t5[0], xnum48_2, 3);
    set_channel_8x1w(&t5[1], xnum48_2i, 2); // yn | yd | xnum2 | xd
    set_channel_8x1w(&t5[1], xnum48_2i, 3); // yn | yd | xnum2 | xd
    perm_var_dl(t6, t2, m0);                // zt | zt | zt | zt
    blend_0x0F_dl(zzp2, t6, zzp2);          // zt | zt | zzp2 | zzp2
    blend_0xC0_dl(zzp2, zzp2, xx);          // x | zt | zzp2 | zzp2
    fp2_mul_8x1(zzp2, zzp2, t5);            // 5. yn=yn*x | yd=yd*zt | mapxn2=zzp2*xnum2 | xd=xd*zzp2

    perm_var_dl(t1, t1, m1);    // xn | xn | xn | xn
    fp2_adlr_8x1(t1, t1, zzp2); // .. | .. | xn=xn+mapxn2 | ..

    perm_var_dl(t6, zzp2, m4); // xd | xd | .. | xd
    blend_0x0F_dl(t6, t6, t1); // .. | xd | xn | ..
    set_channel_8x1w(&t6[0], ynum48_0and0i, 0);
    set_channel_8x1w(&t6[0], ynum48_0and0i, 1);
    set_channel_8x1w(&t6[1], ynum48_0and0i, 0);
    set_channel_8x1w(&t6[1], ynum48_0and0i, 1);
    set_channel_8x1w(&t6[0], zeroo, 6);
    set_channel_8x1w(&t6[0], zeroo, 7);
    set_channel_8x1w(&t6[1], ynum48_1i, 6); // ynum1 | xd | xn | ynum0
    set_channel_8x1w(&t6[1], ynum48_1i, 7); // ynum1 | xd | xn | ynum0
    blend_0x33_dl(t1, xx, zzp0);            //.. | .. | x | zzp0
    blend_0x0F_dl(t1, zzp2, t1);            //.. | yd | x | zzp0
    blend_0xC0_dl(t1, t1, zzp1);            // zzp1 | yd | x | zzp0
    fp2_mul_8x1(t1, t1, t6);                // 6.mapyn1=zzp1*ynum1 | rz=xd*yd | xn=xn*x | mapyn0=zzp0*ynum0

    fp2_adlr_8x1(t2, t1, zzp2); // yn=yn+mapyn1 | .. | .. | ..

    perm_var_dl(t3, t1, m1); // rz | rz | rz | rz
    set_channel_8x1w(&t3[0], zeroo, 2);
    set_channel_8x1w(&t3[0], zeroo, 3);
    set_channel_8x1w(&t3[1], xnum48_1i, 2); // rz | rz | xnum1 | rz
    set_channel_8x1w(&t3[1], xnum48_1i, 3); // rz | rz | xnum1 | rz
    blend_0xC0_dl(t3, t3, xx);              // x | rz | xnum1 | rz
    blend_0x33_dl(zzp1, zzp1, t3);          // .. | .. | zzp1 | rz
    blend_0x0F_dl(zzp1, zzp2, zzp1);        // .. | yd | zzp1 | rz
    blend_0xC0_dl(zzp1, zzp1, t2);          // yn | yd | zzp1 | rz
    fp2_mul_8x1(zzp1, zzp1, t3);            // 7. yn=yn*x | rx=rz*yd | mapxn1=zzp1*xnum1 | ry=rz*rz

    perm_var_dl(t2, t1, m4);    // mapyn0 | .. | xn | ..
    fp2_adlr_8x1(t2, t2, zzp1); // yn=yn+mapyn0| .. | xn=xn+mapxn1 | ..

    blend_0x33_dl(t2, t2, zzp2); // yn | .. | xn | xd
    set_channel_8x1w(&t2[0], xnum48_0and0i, 4);
    set_channel_8x1w(&t2[0], xnum48_0and0i, 5);
    set_channel_8x1w(&t2[1], xnum48_0and0i, 4); // yn | xnum0 | xn | xd
    set_channel_8x1w(&t2[1], xnum48_0and0i, 5); // yn | xnum0 | xn | xd
    blend_0x0F_dl(zzp0, zzp0, zzp1);            //.. | zzp0 | .. | ry
    blend_0x33_dl(zzp0, xx, zzp0);              // .. | zzp0 | x | ry
    blend_0xC0_dl(zzp0, zzp0, xyz);             // y | zzp0 | x | ry
    fp2_mul_8x1(zzp0, zzp0, t2);                // 8.yn=yn*y | mapxn0=zzp0*xnum0 | xn=xn*x | ry=ry*xd

    fp2_4x2x1w t11, t12;
    fp2_8x1x1_to_4x2x1(t11, t12, zzp0);    // t11 yn | mapxn0 ....t12 xn | ry
    perm_var(out->zz, t11, m5);            // mapxn0 | yn
    add_fp2_4x2x1w(out->xy, out->zz, t12); // 9.xn=mapxn0+xn | ..

    fp2_8x1x1_to_4x2x1_2(t11, zzp1);       // rx | rx
    blend_0x0F(t11, t11, out->zz);         // rx | yn
    blend_0x0F(out->xy, out->xy, t12);     // xn | ry
    mul_fp2_4x2x1w(out->xy, out->xy, t11); // 10.

    fp2_8x1x1_to_4x2x1_2(out->zz, t1);
}

void clear_cofactor_g2_pointe2_2x(pointe2_2x *out, const pointe2_2x *in)
{
    pointe2_2x t0, t1, res;

    pointe2_double_2x(&res, in);
    pointe2_psi_2x_local(&res, &res);
    pointe2_psi_2x_local(&res, &res);

    pointe2_neg_y_2x_local(&t0, in);
    pointe2_psi_2x_local(&t1, &t0);

    pointe2_dadd_2x(&res, &res, &t0);
    pointe2_dadd_2x(&res, &res, &t1);

    pointe2_times_minus_z_2x_local(&t0, in);
    pointe2_dadd_2x(&t0, &t0, in);
    pointe2_dadd_2x(&t0, &t0, &t1);

    pointe2_times_minus_z_2x_local(&t1, &t0);
    pointe2_dadd_2x(out, &res, &t1);
}
