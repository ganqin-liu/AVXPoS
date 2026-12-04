#include "batch_avx.h"
#include "../src_blst/sqrt-addchain.h"
#include "fp2_8x1_core.h"

typedef __mmask8 mask8_t;

static void fp_8x1_to_4x2(fp_4x2w r1, fp_4x2w r2, const fp_8x1w a)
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

static void fp_4x2_to_8x1(fp_8x1w r, const fp_4x2w a, const fp_4x2w b)
{
    fp_8x1w t1, t2;
    const __m512i m0 = VSET(7, 5, 3, 1, 7, 5, 3, 1);
    const __m512i m1 = VSET(6, 4, 2, 0, 6, 4, 2, 0);
    perm_var_hl(&t1[0], a, m1);
    perm_var_hl(&t1[4], a, m0);
    perm_var_hl(&t2[0], b, m1);
    perm_var_hl(&t2[4], b, m0);
    blend_0x0F(r, t1, t2);
}

void vec4x2x1_to_p2_4x(blst_p2_4x *r, const fp2_4x2x1w x, const fp2_4x2x1w y, const fp2_4x2x1w z)
{
    blst_p2 *dst = *r;
    uint64_t r48[NWORDS];

    for (int lane = 0; lane < 4; lane++)
    {
        get_channel_8x1w(r48, x, 2 * lane);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].x.fp[0].l, r48, SWORDS, NWORDS);
        get_channel_8x1w(r48, x, 2 * lane + 1);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].x.fp[1].l, r48, SWORDS, NWORDS);

        get_channel_8x1w(r48, y, 2 * lane);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].y.fp[0].l, r48, SWORDS, NWORDS);
        get_channel_8x1w(r48, y, 2 * lane + 1);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].y.fp[1].l, r48, SWORDS, NWORDS);

        get_channel_8x1w(r48, z, 2 * lane);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].z.fp[0].l, r48, SWORDS, NWORDS);
        get_channel_8x1w(r48, z, 2 * lane + 1);
        carryp_mpi48(r48);
        conv_48to64_mpi(dst[lane].z.fp[1].l, r48, SWORDS, NWORDS);
    }
}
void p2_4x_to_vec4x2x1(fp2_4x2x1w x, fp2_4x2x1w y, fp2_4x2x1w z, const blst_p2_4x *p)
{
    __m512i x64[SWORDS], y64[SWORDS], z64[SWORDS];
    const blst_p2 *src = *p;
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        x64[i] = VSET(src[3].x.fp[1].l[i], src[3].x.fp[0].l[i],
                      src[2].x.fp[1].l[i], src[2].x.fp[0].l[i],
                      src[1].x.fp[1].l[i], src[1].x.fp[0].l[i],
                      src[0].x.fp[1].l[i], src[0].x.fp[0].l[i]);
        y64[i] = VSET(src[3].y.fp[1].l[i], src[3].y.fp[0].l[i],
                      src[2].y.fp[1].l[i], src[2].y.fp[0].l[i],
                      src[1].y.fp[1].l[i], src[1].y.fp[0].l[i],
                      src[0].y.fp[1].l[i], src[0].y.fp[0].l[i]);
        z64[i] = VSET(src[3].z.fp[1].l[i], src[3].z.fp[0].l[i],
                      src[2].z.fp[1].l[i], src[2].z.fp[0].l[i],
                      src[1].z.fp[1].l[i], src[1].z.fp[0].l[i],
                      src[0].z.fp[1].l[i], src[0].z.fp[0].l[i]);
    }

    conv_64to48_fp_8x1w(x, x64);
    conv_64to48_fp_8x1w(y, y64);
    conv_64to48_fp_8x1w(z, z64);
}

static inline void select_fp_8x1w_local(fp_8x1w out, const fp_8x1w true_val,
                                        const fp_8x1w false_val, mask8_t mask)
{
    for (int i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void copy_fp_8x1w_local(fp_8x1w out, const fp_8x1w in)
{
    vec_copy(out, in, sizeof(fp_8x1w));
}

static inline void select_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w true_val,
                                           const fp2_4x2x1w false_val, mask8_t mask)
{
    for (int i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void select_pointe2_4x_local(pointe2_4x *out, const pointe2_4x *true_val,
                                           const pointe2_4x *false_val, mask8_t mask)
{
    select_fp2_4x2x1w_local(out->x, true_val->x, false_val->x, mask);
    select_fp2_4x2x1w_local(out->y, true_val->y, false_val->y, mask);
    select_fp2_4x2x1w_local(out->z, true_val->z, false_val->z, mask);
}

static inline void copy_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in)
{
    vec_copy(out, in, sizeof(fp2_4x2x1w));
}

static inline void zero_fp_8x1w_local(fp_8x1w out)
{
    vec_zero(out, sizeof(fp_8x1w));
}

static inline void set_const_fp_8x1w_local(fp_8x1w out, const uint64_t c[NWORDS])
{
    for (int i = 0; i < NWORDS; i++)
        out[i] = _mm512_set1_epi64((long long)c[i]);
}

static inline void set_const_fp2_4x2x1w_local(fp2_4x2x1w out, const uint64_t c[2][NWORDS])
{
    const mask8_t odd_mask = 0xAA;

    for (int i = 0; i < NWORDS; i++)
    {
        __m512i even = _mm512_set1_epi64((long long)c[0][i]);
        out[i] = _mm512_mask_set1_epi64(even, odd_mask, (long long)c[1][i]);
    }
}

static inline void set_const_fp2_parts_4x2x1w_local(fp2_4x2x1w out,
                                                    const uint64_t re[NWORDS],
                                                    const uint64_t im[NWORDS])
{
    const mask8_t odd_mask = 0xAA;

    for (int i = 0; i < NWORDS; i++)
    {
        __m512i even = _mm512_set1_epi64((long long)re[i]);
        out[i] = _mm512_mask_set1_epi64(even, odd_mask, (long long)im[i]);
    }
}

static inline void load_fp2_4x2x1w_from_vec384x_array_local(fp2_4x2x1w out, const vec384x in[4])
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(fp2_4x2x1w));
    for (int lane = 0; lane < 4; lane++)
    {
        conv_u64_mont48_to_active_mpi(active, in[lane][0]);
        set_channel_8x1w(out, active, 2 * lane);
        conv_u64_mont48_to_active_mpi(active, in[lane][1]);
        set_channel_8x1w(out, active, 2 * lane + 1);
    }
}

static inline mask8_t mask4_to_pair_mask8_local(mask8_t mask4)
{
    mask8_t out = 0;

    for (int lane = 0; lane < 4; lane++)
        if (mask4 & (mask8_t)(1u << lane))
            out |= (mask8_t)(0x3u << (2 * lane));
    return out;
}

static inline mask8_t is_zero_fp_8x1w_each_local(const fp_8x1w a)
{
    __m512i acc = a[0];

    for (int i = 1; i < NWORDS; i++)
        acc = _mm512_or_si512(acc, a[i]);
    return (mask8_t)~_mm512_test_epi64_mask(acc, acc);
}

static inline mask8_t eq_fp_8x1w_local(const fp_8x1w a, const fp_8x1w b)
{
    fp_8x1w d;

    sub_fp_8x1w(d, a, b);
    return is_zero_fp_8x1w_each_local(d);
}

static inline void neg_fp_8x1w_local(fp_8x1w out, const fp_8x1w in)
{
    fp_8x1w zero;

    zero_fp_8x1w_local(zero);
    sub_fp_8x1w(out, zero, in);
}

static inline void neg_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in)
{
    fp2_4x2x1w zero;

    vec_zero(zero, sizeof(zero));
    sub_fp2_4x2x1w(out, zero, in);
}

static inline void neg_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w in)
{
    neg_fp_8x1w_local(out[0], in[0]);
    neg_fp_8x1w_local(out[1], in[1]);
}

static inline mask8_t is_zero_fp2_8x1x1w_local(const fp2_8x1x1w a)
{
    return is_zero_fp_8x1w_each_local(a[0]) & is_zero_fp_8x1w_each_local(a[1]);
}

static inline void select_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w true_val,
                                           const fp2_8x1x1w false_val, mask8_t mask)
{
    select_fp_8x1w_local(out[0], true_val[0], false_val[0], mask);
    select_fp_8x1w_local(out[1], true_val[1], false_val[1], mask);
}

static inline void copy_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w in)
{
    copy_fp_8x1w_local(out[0], in[0]);
    copy_fp_8x1w_local(out[1], in[1]);
}

static inline void packed_fp2_4x2x1_to_split_low4_local(fp2_8x1x1w out, const fp2_4x2x1w in)
{
    uint64_t active[NWORDS];

    zero_fp_8x1w_local(out[0]);
    zero_fp_8x1w_local(out[1]);
    for (int lane = 0; lane < 4; lane++)
    {
        get_channel_8x1w(active, in, 2 * lane);
        set_channel_8x1w(out[0], active, lane);
        get_channel_8x1w(active, in, 2 * lane + 1);
        set_channel_8x1w(out[1], active, lane);
    }
}

static inline int is_zero_vec384_local(const vec384 a)
{
    for (int i = 0; i < SWORDS; i++)
        if (a[i] != 0)
            return 0;
    return 1;
}

static inline void fp_8x1w_lane_to_vec384_local(vec384 out, const fp_8x1w in, int lane)
{
    uint64_t r48[NWORDS];

    get_channel_8x1w(r48, in, lane);
    carryp_mpi48(r48);
    conv_48to64_mpi(out, r48, SWORDS, NWORDS);
}

static inline void split_low4_to_packed_fp2_4x2x1_local(fp2_4x2x1w out, const fp2_8x1x1w in)
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(fp2_4x2x1w));
    for (int lane = 0; lane < 4; lane++)
    {
        get_channel_8x1w(active, in[0], lane);
        set_channel_8x1w(out, active, 2 * lane);
        get_channel_8x1w(active, in[1], lane);
        set_channel_8x1w(out, active, 2 * lane + 1);
    }
}

static inline void zero_fp_4x2w_local(fp_4x2w out);

static inline void fp_8x1_low4_to_4x2_local(fp_4x2w out, const fp_8x1w in)
{
    fp_4x2w hi;

    fp_8x1_to_4x2(hi, out, in);
}

static inline void fp_4x2_to_8x1_low4_local(fp_8x1w out, const fp_4x2w in)
{
    fp_4x2w hi;

    zero_fp_4x2w_local(hi);
    fp_4x2_to_8x1(out, hi, in);
}

static inline void select_fp_4x2w_local(fp_4x2w out, const fp_4x2w true_val,
                                        const fp_4x2w false_val, mask8_t mask)
{
    for (int i = 0; i < VWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void copy_fp_4x2w_local(fp_4x2w out, const fp_4x2w in)
{
    vec_copy(out, in, sizeof(fp_4x2w));
}

static inline void zero_fp_4x2w_local(fp_4x2w out)
{
    vec_zero(out, sizeof(fp_4x2w));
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

static inline mask8_t is_zero_fp2_4x2w_local(const fp_4x2w a0, const fp_4x2w a1)
{
    return is_zero_fp_4x2w_each_local(a0) & is_zero_fp_4x2w_each_local(a1);
}

static inline mask8_t eq_fp_4x2w_local(const fp_4x2w a, const fp_4x2w b)
{
    fp_4x2w d;

    sub_fp_4x2w(d, a, b);
    return is_zero_fp_4x2w_each_local(d);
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

static inline void sqr_n_mul_fp_4x2w_local(fp_4x2w out, const fp_4x2w a, size_t count, const fp_4x2w b)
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

static inline void mul_by_3_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in)
{
    fp2_4x2x1w t;

    add_fp2_4x2x1w(t, in, in);
    add_fp2_4x2x1w(out, t, in);
}

static inline void mul_by_8_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in)
{
    fp2_4x2x1w t;

    add_fp2_4x2x1w(t, in, in);
    add_fp2_4x2x1w(t, t, t);
    add_fp2_4x2x1w(out, t, t);
}

static inline mask8_t is_zero_fp_8x1w_local(const fp_8x1w a)
{
    __m512i acc = a[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;

    for (int i = 1; i < NWORDS; i++)
        acc = _mm512_or_si512(acc, a[i]);

    nz_mask = _mm512_test_epi64_mask(acc, acc);
    for (int lane = 0; lane < 4; lane++)
    {
        const mask8_t lane_mask = (mask8_t)(0x3u << (2 * lane));
        if ((nz_mask & lane_mask) == 0)
            zero_mask |= lane_mask;
    }

    return zero_mask;
}

static inline mask8_t is_zero_fp2_4x2x1w_local(const fp2_4x2x1w a)
{
    return is_zero_fp_8x1w_local(a);
}

static inline void div_by_2_fp_8x1w_local(fp_8x1w out, const fp_8x1w in)
{
    uint64_t a[NWORDS];
    const uint64_t bmask =
        BMASK;
    const unsigned bradix =
        BRADIX;
    int lane, i;

    for (lane = 0; lane < 8; lane++)
    {
        uint64_t carry, next_carry;
        get_channel_8x1w(a, in, lane);
        carryp_mpi48(a);

        if (a[0] & 1ULL)
        {
            unsigned __int128 c = 0;
            for (i = 0; i < NWORDS; i++)
            {
                unsigned __int128 t = (unsigned __int128)a[i] + (unsigned __int128)P48[i] + c;
                a[i] = (uint64_t)t & bmask;
                c = t >> bradix;
            }
        }

        carry = 0;
        for (i = NWORDS - 1; i >= 0; i--)
        {
            next_carry = a[i] & 1ULL;
            a[i] = (a[i] >> 1) | (carry << (bradix - 1));
            carry = next_carry;
        }

        set_channel_8x1w(out, a, lane);
    }
}

static inline void cneg_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w in, mask8_t mask)
{
    fp2_8x1x1w neg;

    neg_fp2_8x1x1w_local(neg, in);
    select_fp2_8x1x1w_local(out, neg, in, mask);
}

static inline void fp2_8x1x1w_lane_to_vec384x_local(vec384x out, const fp2_8x1x1w in, int lane)
{
    fp_8x1w_lane_to_vec384_local(out[0], in[0], lane);
    fp_8x1w_lane_to_vec384_local(out[1], in[1], lane);
}

static inline mask8_t sgn0_fp2_lsb_mask_8x_low4_local(const fp2_8x1x1w a)
{
    mask8_t mask = 0;

    for (int lane = 0; lane < 4; lane++)
    {
        vec384 re64, im64, re_norm, im_norm;
        vec768 wide;
        int re_zero;
        limb_t prty;

        fp_8x1w_lane_to_vec384_local(re64, a[0], lane);
        fp_8x1w_lane_to_vec384_local(im64, a[1], lane);

        vec_zero(wide, sizeof(wide));
        vec_copy(wide, re64, sizeof(vec384));
        redc_fp(re_norm, wide);
        vec_zero(wide, sizeof(wide));
        vec_copy(wide, im64, sizeof(vec384));
        redc_fp(im_norm, wide);
        re_zero = is_zero_vec384_local(re_norm);

        prty = re_zero ? (im_norm[0] & 1) : (re_norm[0] & 1);
        if (prty)
            mask |= (mask8_t)(1u << lane);
    }

    return mask;
}

static inline void sqr_n_mul_fp_8x1w_local(fp_8x1w out, const fp_8x1w a, size_t count, const fp_8x1w b)
{
    copy_fp_8x1w_local(out, a);
    while (count--)
        sqr_fp_8x1w(out, out);
    mul_fp_8x1w(out, out, b);
}

static void recip_sqrt_fp_3mod4_8x_local(fp_8x1w out, const fp_8x1w inp)
{
    typedef fp_8x1w fp8lane_t;

#define sqr(ret, a) sqr_fp_8x1w((ret), (a))
#define mul(ret, a, b) mul_fp_8x1w((ret), (a), (b))
#define sqr_n_mul(ret, a, n, b) sqr_n_mul_fp_8x1w_local((ret), (a), (n), (b))
#define vec_copy(dst, src, size) copy_fp_8x1w_local((dst), (src))
    RECIP_SQRT_MOD_BLS12_381_P(out, inp, fp8lane_t);
#undef vec_copy
#undef sqr_n_mul
#undef mul
#undef sqr
}

static mask8_t recip_sqrt_fp_8x1w_local(fp_8x1w out, const fp_8x1w inp)
{
    fp_8x1w t0, t1;
    mask8_t ret;

    recip_sqrt_fp_3mod4_8x_local(t0, inp);
    mul_fp_8x1w(t1, t0, inp);
    sqr_fp_8x1w(t1, t1);
    ret = eq_fp_8x1w_local(t1, inp);
    copy_fp_8x1w_local(out, t0);

    return ret;
}

static mask8_t sqrt_align_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w ret,
                                           const fp2_8x1x1w sqrt, const fp2_8x1x1w inp)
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
    fp2_8x1x1w coeff, t0, t1, c;
    mask8_t is_sqrt, flag;

    fp2_sqr_8x1(t0, sqrt);

    fp2_sub_8x1w_core(t1[0], t1[1], t0[0], t0[1], inp[0], inp[1]);
    is_sqrt = is_zero_fp2_8x1x1w_local(t1);

    set_const_fp_8x1w_local(coeff[0], one48);
    zero_fp_8x1w_local(coeff[1]);

    fp2_add_8x1w_core(t1[0], t1[1], t0[0], t0[1], inp[0], inp[1]);
    flag = is_zero_fp2_8x1x1w_local(t1);
    set_const_fp_8x1w_local(c[0], sqrt_minus_1[0]);
    set_const_fp_8x1w_local(c[1], sqrt_minus_1[1]);
    select_fp2_8x1x1w_local(coeff, c, coeff, flag);
    is_sqrt |= flag;

    sub_fp_8x1w(t1[0], t0[0], inp[1]);
    add_fp_8x1w(t1[1], t0[1], inp[0]);
    flag = is_zero_fp2_8x1x1w_local(t1);
    set_const_fp_8x1w_local(c[0], sqrt_sqrt_minus_1[0]);
    set_const_fp_8x1w_local(c[1], sqrt_sqrt_minus_1[1]);
    select_fp2_8x1x1w_local(coeff, c, coeff, flag);
    is_sqrt |= flag;

    add_fp_8x1w(t1[0], t0[0], inp[1]);
    sub_fp_8x1w(t1[1], t0[1], inp[0]);
    flag = is_zero_fp2_8x1x1w_local(t1);
    set_const_fp_8x1w_local(c[0], sqrt_minus_sqrt_minus_1[0]);
    set_const_fp_8x1w_local(c[1], sqrt_minus_sqrt_minus_1[1]);
    select_fp2_8x1x1w_local(coeff, c, coeff, flag);
    is_sqrt |= flag;

    fp2_mul_8x1(out, ret, coeff);
    return is_sqrt;
}

static mask8_t recip_sqrt_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w inp,
                                           const fp2_4x2x1w recip_ZZZ,
                                           const fp2_4x2x1w magic_ZZZ)
{
    fp2_8x1x1w inp_s, recip_s, magic_s, out_s;
    fp_4x2w in0, in1, rec0, rec1, mag0, mag1;
    fp_4x2w aa, bb, cc, za, zc;
    fp_4x2w inp0, inp1, orig0, orig1, t20, t21;
    mask8_t is_sqrt;

    packed_fp2_4x2x1_to_split_low4_local(inp_s, inp);
    packed_fp2_4x2x1_to_split_low4_local(recip_s, recip_ZZZ);
    packed_fp2_4x2x1_to_split_low4_local(magic_s, magic_ZZZ);

    fp_8x1_low4_to_4x2_local(in0, inp_s[0]);
    fp_8x1_low4_to_4x2_local(in1, inp_s[1]);
    fp_8x1_low4_to_4x2_local(rec0, recip_s[0]);
    fp_8x1_low4_to_4x2_local(rec1, recip_s[1]);
    fp_8x1_low4_to_4x2_local(mag0, magic_s[0]);
    fp_8x1_low4_to_4x2_local(mag1, magic_s[1]);

    sqr_fp_4x2w(aa, in0);
    sqr_fp_4x2w(bb, in1);
    add_fp_4x2w(aa, aa, bb);

    is_sqrt = recip_sqrt_fp_4x2w_local(cc, aa);

    fp2_mul_4x2w_local(inp0, inp1, in0, in1, rec0, rec1);

    mul_fp_4x2w(za, aa, mag0);
    mul_fp_4x2w(zc, cc, mag1);
    select_fp_4x2w_local(aa, aa, za, is_sqrt);
    select_fp_4x2w_local(cc, cc, zc, is_sqrt);
    select_fp2_4x2w_local(inp0, inp1, in0, in1, inp0, inp1, is_sqrt);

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

    fp_4x2_to_8x1_low4_local(out_s[0], t20);
    fp_4x2_to_8x1_low4_local(out_s[1], t21);
    split_low4_to_packed_fp2_4x2x1_local(out, out_s);
    return is_sqrt;
}

static inline mask8_t sgn0_fp2_lsb_mask_4x2x1w_local(const fp2_4x2x1w a)
{
    fp2_8x1x1w split;

    packed_fp2_4x2x1_to_split_low4_local(split, a);
    return mask4_to_pair_mask8_local(sgn0_fp2_lsb_mask_8x_low4_local(split));
}

static void pointe2_v4x_dadd_impl(pointe2_4x *out, const pointe2_4x *p1, const pointe2_4x *p2,
                                  const fp2_4x2x1w a4, int has_a4)
{
    pointe2_4x p3;
    fp2_4x2x1w add_H, add_R, add_sx;
    fp2_4x2x1w dbl_H, dbl_R, dbl_sx;
    fp2_4x2x1w a4z4;
    mask8_t p1inf, p2inf, is_dbl;

    adlr_fp2_4x2x1w(dbl_sx, p1->x, p1->x);
    sqr_fp2_4x2x1w(dbl_R, p1->x);
    mul_by_3_fp2_4x2x1w_local(dbl_R, dbl_R);
    adlr_fp2_4x2x1w(dbl_H, p1->y, p1->y);

    p2inf = is_zero_fp2_4x2x1w_local(p2->z);
    sqr_fp2_4x2x1w(p3.x, p2->z);
    mul_fp2_4x2x1w(p3.z, p1->z, p2->z);

    p1inf = is_zero_fp2_4x2x1w_local(p1->z);
    sqr_fp2_4x2x1w(add_H, p1->z);
    if (has_a4)
    {
        sqr_fp2_4x2x1w(a4z4, add_H);
        mul_fp2_4x2x1w(a4z4, a4z4, a4);
        add_fp2_4x2x1w(dbl_R, dbl_R, a4z4);
    }

    mul_fp2_4x2x1w(p3.y, p1->y, p2->z);
    mul_fp2_4x2x1w(p3.y, p3.y, p3.x);

    mul_fp2_4x2x1w(add_R, p2->y, p1->z);
    mul_fp2_4x2x1w(add_R, add_R, add_H);
    sub_fp2_4x2x1w(add_R, add_R, p3.y);

    mul_fp2_4x2x1w(p3.x, p3.x, p1->x);
    mul_fp2_4x2x1w(add_H, add_H, p2->x);

    add_fp2_4x2x1w(add_sx, add_H, p3.x);
    sub_fp2_4x2x1w(add_H, add_H, p3.x);

    is_dbl = is_zero_fp2_4x2x1w_local(add_H);

    select_pointe2_4x_local(&p3, p1, &p3, is_dbl);
    select_fp2_4x2x1w_local(add_H, dbl_H, add_H, is_dbl);
    select_fp2_4x2x1w_local(add_R, dbl_R, add_R, is_dbl);
    select_fp2_4x2x1w_local(add_sx, dbl_sx, add_sx, is_dbl);

    mul_fp2_4x2x1w(p3.z, p3.z, add_H);

    sqr_fp2_4x2x1w(dbl_H, add_H);
    mul_fp2_4x2x1w(dbl_R, dbl_H, add_H);

    mul_fp2_4x2x1w(dbl_R, dbl_R, p3.y);
    mul_fp2_4x2x1w(p3.y, dbl_H, p3.x);

    mul_fp2_4x2x1w(dbl_H, dbl_H, add_sx);

    sqr_fp2_4x2x1w(p3.x, add_R);
    sub_fp2_4x2x1w(p3.x, p3.x, dbl_H);

    sblr_fp2_4x2x1w(p3.y, p3.y, p3.x);
    mul_fp2_4x2x1w(p3.y, p3.y, add_R);
    sub_fp2_4x2x1w(p3.y, p3.y, dbl_R);

    select_pointe2_4x_local(&p3, p1, &p3, p2inf);
    select_pointe2_4x_local(out, p2, &p3, p1inf);
}

void pointe2_dadd_4x(pointe2_4x *out, const pointe2_4x *p1, const pointe2_4x *p2)
{
    fp2_4x2x1w dummy_a4;

    vec_zero(dummy_a4, sizeof(dummy_a4));
    pointe2_v4x_dadd_impl(out, p1, p2, dummy_a4, 0);
}

void pointe2_dadd_a4_4x(pointe2_4x *out, const pointe2_4x *p1, const pointe2_4x *p2,
                        const fp2_4x2x1w a4)
{
    pointe2_v4x_dadd_impl(out, p1, p2, a4, 1);
}

void pointe2_add_4x(pointe2_4x *out, const pointe2_4x *p1, const pointe2_4x *p2)
{
    pointe2_4x p3;
    fp2_4x2x1w Z1Z1, Z2Z2, U1, S1, H, I, J;
    mask8_t p1inf, p2inf;

    p1inf = is_zero_fp2_4x2x1w_local(p1->z);
    sqr_fp2_4x2x1w(Z1Z1, p1->z);
    mul_fp2_4x2x1w(p3.z, Z1Z1, p1->z);
    mul_fp2_4x2x1w(p3.z, p3.z, p2->y);

    p2inf = is_zero_fp2_4x2x1w_local(p2->z);
    sqr_fp2_4x2x1w(Z2Z2, p2->z);

    mul_fp2_4x2x1w(S1, Z2Z2, p2->z);
    mul_fp2_4x2x1w(S1, S1, p1->y);

    sub_fp2_4x2x1w(p3.z, p3.z, S1);
    add_fp2_4x2x1w(p3.z, p3.z, p3.z);

    mul_fp2_4x2x1w(U1, p1->x, Z2Z2);
    mul_fp2_4x2x1w(H, p2->x, Z1Z1);
    sub_fp2_4x2x1w(H, H, U1);

    add_fp2_4x2x1w(I, H, H);
    sqr_fp2_4x2x1w(I, I);

    mul_fp2_4x2x1w(J, H, I);

    mul_fp2_4x2x1w(S1, S1, J);
    mul_fp2_4x2x1w(p3.y, U1, I);

    sqr_fp2_4x2x1w(p3.x, p3.z);
    sub_fp2_4x2x1w(p3.x, p3.x, J);
    sub_fp2_4x2x1w(p3.x, p3.x, p3.y);
    sub_fp2_4x2x1w(p3.x, p3.x, p3.y);

    sblr_fp2_4x2x1w(p3.y, p3.y, p3.x);
    mul_fp2_4x2x1w(p3.y, p3.y, p3.z);
    sub_fp2_4x2x1w(p3.y, p3.y, S1);
    sub_fp2_4x2x1w(p3.y, p3.y, S1);

    add_fp2_4x2x1w(p3.z, p1->z, p2->z);
    sqr_fp2_4x2x1w(p3.z, p3.z);
    sub_fp2_4x2x1w(p3.z, p3.z, Z1Z1);
    sblr_fp2_4x2x1w(p3.z, p3.z, Z2Z2);
    mul_fp2_4x2x1w(p3.z, p3.z, H);

    select_pointe2_4x_local(&p3, p1, &p3, p2inf);
    select_pointe2_4x_local(out, p2, &p3, p1inf);
}

void pointe2_double_4x(pointe2_4x *p3, const pointe2_4x *p1)
{
    fp2_4x2x1w A, B, C;

    sqr_fp2_4x2x1w(A, p1->x);
    sqr_fp2_4x2x1w(B, p1->y);
    sqr_fp2_4x2x1w(C, B);

    add_fp2_4x2x1w(B, B, p1->x);
    sqr_fp2_4x2x1w(B, B);
    sub_fp2_4x2x1w(B, B, A);
    sub_fp2_4x2x1w(B, B, C);
    add_fp2_4x2x1w(B, B, B);

    mul_by_3_fp2_4x2x1w_local(A, A);

    sqr_fp2_4x2x1w(p3->x, A);
    sub_fp2_4x2x1w(p3->x, p3->x, B);
    sub_fp2_4x2x1w(p3->x, p3->x, B);

    adlr_fp2_4x2x1w(p3->z, p1->z, p1->z);
    mul_fp2_4x2x1w(p3->z, p3->z, p1->y);

    mul_by_8_fp2_4x2x1w_local(C, C);

    sblr_fp2_4x2x1w(p3->y, B, p3->x);
    mul_fp2_4x2x1w(p3->y, p3->y, A);
    sub_fp2_4x2x1w(p3->y, p3->y, C);
}

static void blstp2_quad_to_pointe2_4x_local(pointe2_4x *out, const blst_p2 in[4])
{
    blst_p2_4x tmp;

    memcpy(tmp, in, sizeof(tmp));
    vec_zero(out, sizeof(*out));
    p2_4x_to_vec4x2x1(out->x, out->y, out->z, &tmp);
}

static void psi_blstp2_local(blst_p2 *out, const blst_p2 *in);

void map_to_isogenous_e2_pointe2_4x(pointe2_4x *out, const vec384x u[4])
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
    fp2_4x2x1w vu, uu, tv2, tv4, x2n, gx1, gxd, y2;
    fp2_4x2x1w xn, x1n, xd, y, y1;
    fp2_4x2x1w cA, cB, cMinusA, cZ, cRecipZZZ, cMagicZZZ, cZxA;
    mask8_t m_xd0, m_is_sqrt, m_sgn_u, m_sgn_y;

    load_fp2_4x2x1w_from_vec384x_array_local(vu, u);
    set_const_fp2_4x2x1w_local(cA, Aprime_E2);
    set_const_fp2_4x2x1w_local(cB, Bprime_E2);
    set_const_fp2_4x2x1w_local(cMinusA, minus_A);
    set_const_fp2_4x2x1w_local(cZ, Z);
    set_const_fp2_4x2x1w_local(cRecipZZZ, recip_ZZZ);
    set_const_fp2_4x2x1w_local(cMagicZZZ, magic_ZZZ);
    set_const_fp2_4x2x1w_local(cZxA, ZxA);

    sqr_fp2_4x2x1w(uu, vu);
    mul_fp2_4x2x1w(x2n, cZ, uu);
    sqr_fp2_4x2x1w(tv2, x2n);
    add_fp2_4x2x1w(tv2, tv2, x2n);

    zero_fp_8x1w_local(x1n);
    for (int i = 0; i < NWORDS; i++)
        x1n[i] = _mm512_mask_set1_epi64(x1n[i], 0x55, (long long)one48[i]);
    adlr_fp2_4x2x1w(x1n, x1n, tv2);
    mul_fp2_4x2x1w(x1n, x1n, cB);
    mul_fp2_4x2x1w(x2n, x2n, x1n);

    mul_fp2_4x2x1w(xd, cMinusA, tv2);
    m_xd0 = is_zero_fp2_4x2x1w_local(xd);
    select_fp2_4x2x1w_local(xd, cZxA, xd, m_xd0);

    sqr_fp2_4x2x1w(tv2, xd);
    mul_fp2_4x2x1w(gxd, xd, tv2);
    mul_fp2_4x2x1w(tv2, cA, tv2);
    sqr_fp2_4x2x1w(gx1, x1n);
    adlr_fp2_4x2x1w(gx1, gx1, tv2);
    mul_fp2_4x2x1w(gx1, gx1, x1n);
    mul_fp2_4x2x1w(tv2, cB, gxd);
    adlr_fp2_4x2x1w(gx1, gx1, tv2);
    sqr_fp2_4x2x1w(tv4, gxd);
    mul_fp2_4x2x1w(tv2, gx1, gxd);
    mul_fp2_4x2x1w(tv4, tv4, tv2);

    m_is_sqrt = recip_sqrt_fp2_4x2x1w_local(y1, tv4, cRecipZZZ, cMagicZZZ);
    mul_fp2_4x2x1w(y1, y1, tv2);
    mul_fp2_4x2x1w(y2, y1, uu);
    mul_fp2_4x2x1w(y2, y2, vu);

    select_fp2_4x2x1w_local(xn, x1n, x2n, m_is_sqrt);
    select_fp2_4x2x1w_local(y, y1, y2, m_is_sqrt);

    m_sgn_u = sgn0_fp2_lsb_mask_4x2x1w_local(vu);
    m_sgn_y = sgn0_fp2_lsb_mask_4x2x1w_local(y);
    neg_fp2_4x2x1w_local(y1, y);
    select_fp2_4x2x1w_local(y, y1, y, m_sgn_u ^ m_sgn_y);

    mul_fp2_4x2x1w(out->x, xn, xd);
    mul_fp2_4x2x1w(out->y, y, gxd);
    copy_fp2_4x2x1w_local(out->z, xd);
}

void map_to_isogenous_e2_pair_pointe2_4x(pointe2_4x *out0, pointe2_4x *out1,
                                         const vec384x u0[4], const vec384x u1[4])
{
    map_to_isogenous_e2_pointe2_4x(out0, u0);
    map_to_isogenous_e2_pointe2_4x(out1, u1);
}

static void pointe2_4x_to_blstp2_quad_local(blst_p2 out[4], const pointe2_4x *in)
{
    blst_p2_4x tmp;

    vec4x2x1_to_p2_4x(&tmp, in->x, in->y, in->z);
    memcpy(out, tmp, sizeof(tmp));
}

static void pointe2_neg_y_4x_local(pointe2_4x *out, const pointe2_4x *in)
{
    vec_copy(out->x, in->x, sizeof(out->x));
    neg_fp2_4x2x1w_local(out->y, in->y);
    vec_copy(out->z, in->z, sizeof(out->z));
}

static void pointe2_psi_4x_local(pointe2_4x *out, const pointe2_4x *in)
{
    fp2_4x2x1w cx, cy, tx, ty, tz;
    fp2_4x2x1w neg;
    const mask8_t odd_mask = 0xAA;
    static const uint64_t zero48[NWORDS] = {0};

    set_const_fp2_parts_4x2x1w_local(cx, zero48, frobenius_x48i);
    set_const_fp2_parts_4x2x1w_local(cy, frobenius_y48, frobenius_y48i);

    copy_fp2_4x2x1w_local(tx, in->x);
    copy_fp2_4x2x1w_local(ty, in->y);
    copy_fp2_4x2x1w_local(tz, in->z);

    neg_fp2_4x2x1w_local(neg, tx);
    select_fp2_4x2x1w_local(tx, neg, tx, odd_mask);
    neg_fp2_4x2x1w_local(neg, ty);
    select_fp2_4x2x1w_local(ty, neg, ty, odd_mask);
    neg_fp2_4x2x1w_local(neg, tz);
    select_fp2_4x2x1w_local(tz, neg, tz, odd_mask);

    mul_fp2_4x2x1w(out->x, tx, cx);
    mul_fp2_4x2x1w(out->y, ty, cy);
    copy_fp2_4x2x1w_local(out->z, tz);
}

static void pointe2_4x_add_n_dbl_local(pointe2_4x *out, const pointe2_4x *in, size_t n)
{
    pointe2_dadd_4x(out, out, in);
    while (n--)
        pointe2_double_4x(out, out);
}

static void pointe2_times_minus_z_4x_local(pointe2_4x *out, const pointe2_4x *in)
{
    pointe2_double_4x(out, in);
    pointe2_4x_add_n_dbl_local(out, in, 2);
    pointe2_4x_add_n_dbl_local(out, in, 3);
    pointe2_4x_add_n_dbl_local(out, in, 9);
    pointe2_4x_add_n_dbl_local(out, in, 32);
    pointe2_4x_add_n_dbl_local(out, in, 16);
}

static void psi_blstp2_local(blst_p2 *out, const blst_p2 *in)
{
    pointe2_2x2x2w vin, vout;

    p2_to_vec2x2x2(vin.xy, vin.zz, in);
    psi_vec(&vout, &vin);
    vec2x2x2_to_p2(out, vout.xy, vout.zz);
}

void isogeny_map_to_e2_pointe2_4x(pointe2_4x *out, const pointe2_4x *in)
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
    fp2_4x2x1w z2, z4, z6, z3;
    fp2_4x2x1w map0, map1, map2, c;
    fp2_4x2x1w xn, xd, yn, yd;

    sqr_fp2_4x2x1w(z2, in->z);
    sqr_fp2_4x2x1w(z4, z2);
    mul_fp2_4x2x1w(z6, z4, z2);

    set_const_fp2_4x2x1w_local(c, isogeny_map_x_num[0]);
    mul_fp2_4x2x1w(map0, c, z6);
    set_const_fp2_4x2x1w_local(c, isogeny_map_x_num[1]);
    mul_fp2_4x2x1w(map1, c, z4);
    set_const_fp2_4x2x1w_local(c, isogeny_map_x_num[2]);
    mul_fp2_4x2x1w(map2, c, z2);
    set_const_fp2_4x2x1w_local(c, isogeny_map_x_num[3]);
    mul_fp2_4x2x1w(xn, in->x, c);
    adlr_fp2_4x2x1w(xn, xn, map2);
    mul_fp2_4x2x1w(xn, xn, in->x);
    adlr_fp2_4x2x1w(xn, xn, map1);
    mul_fp2_4x2x1w(xn, xn, in->x);
    adlr_fp2_4x2x1w(xn, xn, map0);

    set_const_fp2_4x2x1w_local(c, isogeny_map_x_den[0]);
    mul_fp2_4x2x1w(map0, c, z4);
    set_const_fp2_4x2x1w_local(c, isogeny_map_x_den[1]);
    mul_fp2_4x2x1w(map1, c, z2);
    adlr_fp2_4x2x1w(xd, in->x, map1);
    mul_fp2_4x2x1w(xd, xd, in->x);
    adlr_fp2_4x2x1w(xd, xd, map0);
    mul_fp2_4x2x1w(xd, xd, z2);

    set_const_fp2_4x2x1w_local(c, isogeny_map_y_num[0]);
    mul_fp2_4x2x1w(map0, c, z6);
    set_const_fp2_4x2x1w_local(c, isogeny_map_y_num[1]);
    mul_fp2_4x2x1w(map1, c, z4);
    set_const_fp2_4x2x1w_local(c, isogeny_map_y_num[2]);
    mul_fp2_4x2x1w(map2, c, z2);
    set_const_fp2_4x2x1w_local(c, isogeny_map_y_num[3]);
    mul_fp2_4x2x1w(yn, in->x, c);
    adlr_fp2_4x2x1w(yn, yn, map2);
    mul_fp2_4x2x1w(yn, yn, in->x);
    adlr_fp2_4x2x1w(yn, yn, map1);
    mul_fp2_4x2x1w(yn, yn, in->x);
    adlr_fp2_4x2x1w(yn, yn, map0);
    mul_fp2_4x2x1w(yn, yn, in->y);

    set_const_fp2_4x2x1w_local(c, isogeny_map_y_den[0]);
    mul_fp2_4x2x1w(map0, c, z6);
    set_const_fp2_4x2x1w_local(c, isogeny_map_y_den[1]);
    mul_fp2_4x2x1w(map1, c, z4);
    set_const_fp2_4x2x1w_local(c, isogeny_map_y_den[2]);
    mul_fp2_4x2x1w(map2, c, z2);
    adlr_fp2_4x2x1w(yd, in->x, map2);
    mul_fp2_4x2x1w(yd, yd, in->x);
    adlr_fp2_4x2x1w(yd, yd, map1);
    mul_fp2_4x2x1w(yd, yd, in->x);
    adlr_fp2_4x2x1w(yd, yd, map0);
    mul_fp2_4x2x1w(z3, z2, in->z);
    mul_fp2_4x2x1w(yd, yd, z3);

    mul_fp2_4x2x1w(out->z, xd, yd);
    mul_fp2_4x2x1w(out->x, xn, yd);
    mul_fp2_4x2x1w(out->x, out->x, out->z);

    sqr_fp2_4x2x1w(out->y, out->z);
    mul_fp2_4x2x1w(out->y, out->y, xd);
    mul_fp2_4x2x1w(out->y, out->y, yn);
}

static mask8_t pointe2_is_inf_mask_4x_local(const pointe2_4x *p)
{
    return is_zero_fp2_4x2x1w_local(p->z);
}

static mask8_t subgroup_test_g2_pointe2_4x_local(const pointe2_4x *in)
{
    pointe2_4x mz, lhs;
    blst_p2 pin_quad[4], lhs_quad[4], rhs_quad[4];
    mask8_t mask = 0;

    pointe2_4x_to_blstp2_quad_local(pin_quad, in);
    pointe2_times_minus_z_4x_local(&mz, in);
    pointe2_neg_y_4x_local(&lhs, &mz);
    pointe2_4x_to_blstp2_quad_local(lhs_quad, &lhs);

    for (int lane = 0; lane < 4; lane++)
    {
        psi_blstp2_local(&rhs_quad[lane], &pin_quad[lane]);
        blst_p2_from_jacobian(&lhs_quad[lane], &lhs_quad[lane]);
        blst_p2_from_jacobian(&rhs_quad[lane], &rhs_quad[lane]);
        if (blst_p2_is_equal(&lhs_quad[lane], &rhs_quad[lane]))
            mask |= (mask8_t)(0x3u << (2 * lane));
    }

    return mask;
}

void clear_cofactor_g2_pointe2_4x(pointe2_4x *out, const pointe2_4x *in)
{
    pointe2_4x t0, t1, res;

    pointe2_double_4x(&res, in);
    pointe2_psi_4x_local(&res, &res);
    pointe2_psi_4x_local(&res, &res);

    pointe2_neg_y_4x_local(&t0, in);
    pointe2_psi_4x_local(&t1, &t0);

    pointe2_dadd_4x(&res, &res, &t0);
    pointe2_dadd_4x(&res, &res, &t1);

    pointe2_times_minus_z_4x_local(&t0, in);
    pointe2_dadd_4x(&t0, &t0, in);
    pointe2_dadd_4x(&t0, &t0, &t1);

    pointe2_times_minus_z_4x_local(&t1, &t0);
    pointe2_dadd_4x(out, &res, &t1);
}

bool_t groupcheck_g2_4x(const blst_p2 in[4], uint8_t out_mask[4])
{
    pointe2_4x vin;
    mask8_t subgroup_mask;
    mask8_t inf_mask;
    mask8_t ok_mask;

    blstp2_quad_to_pointe2_4x_local(&vin, in);
    subgroup_mask = subgroup_test_g2_pointe2_4x_local(&vin);
    inf_mask = pointe2_is_inf_mask_4x_local(&vin);
    ok_mask = subgroup_mask & (mask8_t)(~inf_mask);

    if (out_mask != NULL)
    {
        for (int lane = 0; lane < 4; lane++)
        {
            const mask8_t lane_mask = (mask8_t)(0x3u << (2 * lane));
            out_mask[lane] = (uint8_t)(((ok_mask & lane_mask) == lane_mask) ? 1 : 0);
        }
    }

    return (bool_t)(ok_mask == 0xFF);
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

#ifndef POINTE2_4X_WBITS
#define POINTE2_4X_WBITS WINDOWSIZEGLV
#endif
#define POINTE2_4X_WMASK ((1u << POINTE2_4X_WBITS) - 1u)
#define POINTE2_4X_WTABLE (1u << (POINTE2_4X_WBITS - 1))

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
        mask8_t lane_mask = (mask8_t)(0x3u << (2 * lane));
        m |= (mask8_t)(lane_mask & (mask8_t)(0u - ct_eq_u8_bit_4x_local(v[lane], target)));
    }
    return m;
}

static mask8_t pointe2_4x_gather_booth_w5_local(pointe2_4x *out,
                                                const pointe2_4x table[POINTE2_4X_WTABLE],
                                                const limb_t booth_idx[4])
{
    uint8_t abs_idx[4];
    mask8_t sign_mask = 0;
    pointe2_4x neg;

    for (int lane = 0; lane < 4; lane++)
    {
        mask8_t lane_mask = (mask8_t)(0x3u << (2 * lane));
        abs_idx[lane] = (uint8_t)(booth_idx[lane] & POINTE2_4X_WMASK);
        sign_mask |= (mask8_t)(lane_mask & (mask8_t)(0u - ((booth_idx[lane] >> POINTE2_4X_WBITS) & 1u)));
    }

    *out = table[0];
    for (int i = 2; i <= POINTE2_4X_WTABLE; i++)
    {
        mask8_t m = mask_eq_u8_4x_local(abs_idx, (uint8_t)i);
        select_pointe2_4x_local(out, &table[i - 1], out, m);
    }

    pointe2_neg_y_4x_local(&neg, out);
    select_pointe2_4x_local(out, &neg, out, sign_mask);
    return mask_eq_u8_4x_local(abs_idx, 0);
}

static void pointe2_4x_precompute_w5_local(pointe2_4x row[POINTE2_4X_WTABLE], const pointe2_4x *point)
{
    size_t i, j;

    row[0] = *point;
    pointe2_double_4x(&row[1], point);
    for (i = 2, j = 1; i < POINTE2_4X_WTABLE; i += 2, j++)
    {
        pointe2_add_4x(&row[i], &row[j], &row[j - 1]);
        pointe2_double_4x(&row[i + 1], &row[j]);
    }
}

void pointe2_4x_mult_w5(pointe2_4x *out, const pointe2_4x *in,
                        const byte *scalars[4], size_t bits)
{
    static const byte zero_scalar[32] = {0};
    limb_t booth[4];
    limb_t wmask;
    size_t j, window;
    pointe2_4x sum, row;
    pointe2_4x table[POINTE2_4X_WTABLE];
    mask8_t ret_is_inf, row_is_inf, sum_is_inf;

    if (bits == 0)
    {
        *out = *in;
        for (int i = 0; i < NWORDS; i++)
            out->z[i] = _mm512_setzero_si512();
        return;
    }

    pointe2_4x_precompute_w5_local(table, in);

    window = bits % POINTE2_4X_WBITS;
    wmask = ((limb_t)1 << (window + 1)) - 1;
    bits -= window;
    for (int lane = 0; lane < 4; lane++)
    {
        const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
        limb_t w = bits ? get_wval_4x_local(s, bits - 1, window + 1)
                        : ((limb_t)s[0] << 1);
        booth[lane] = booth_encode_4x_local(w & wmask, POINTE2_4X_WBITS);
    }
    ret_is_inf = pointe2_4x_gather_booth_w5_local(out, table, booth);

    while (bits > 0)
    {
        for (j = 0; j < POINTE2_4X_WBITS; j++)
            pointe2_double_4x(out, out);

        window = POINTE2_4X_WBITS;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        for (int lane = 0; lane < 4; lane++)
        {
            const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
            limb_t w = bits ? get_wval_4x_local(s, bits - 1, window + 1)
                            : ((limb_t)s[0] << 1);
            booth[lane] = booth_encode_4x_local(w & wmask, POINTE2_4X_WBITS);
        }

        row_is_inf = pointe2_4x_gather_booth_w5_local(&row, table, booth);
        pointe2_dadd_4x(&sum, out, &row);
        {
            mask8_t ret_was_inf = ret_is_inf;
            mask8_t row_was_inf = row_is_inf;
            mask8_t both_non_inf = (mask8_t)(~(ret_was_inf | row_was_inf));

            select_pointe2_4x_local(out, &sum, out, both_non_inf);
            sum_is_inf = pointe2_is_inf_mask_4x_local(out);
            select_pointe2_4x_local(out, &row, out, (mask8_t)(ret_was_inf & ~row_was_inf));
            ret_is_inf = (mask8_t)((ret_was_inf & row_was_inf) | (both_non_inf & sum_is_inf));
        }
    }

    for (int i = 0; i < NWORDS; i++)
        out->z[i] = _mm512_mask_mov_epi64(out->z[i], ret_is_inf, _mm512_setzero_si512());
}
