#include "batch_avx.h"
#include "../src_blst/sqrt-addchain.h"

typedef __mmask8 mask8_t;
extern limb_t sgn0x_pty_mont_384(const vec384 a, const vec384 p, limb_t n0);
extern limb_t sgn0_pty_mod_384x(const vec384x a, const vec384 p);
static void blstp1_affine_to_vec8x_lane(pointe1_affine_8x *r, const blst_p1_affine *in, int lane);
static void blstp1_affine_to_proj_vec8x_lane(pointe1_8x *r, const blst_p1_affine *in, int lane);
static inline void set_const_fp_8x1w_local(fp_8x1w out, const uint64_t c[NWORDS]);
static inline void load_fp_8x1w_from_vec384_array(fp_8x1w out, const vec384 in[8]);
static inline void fp_8x1w_lane_to_vec384_local(vec384 out, const fp_8x1w in, int lane);
static mask8_t recip_sqrt_fp_8x1w_local(fp_8x1w out, const fp_8x1w inp);

void from_mont_384(vec384 ret, const vec384 a, const vec384 p, limb_t n0)
{
    vec768 wide;

    vec_zero(wide, sizeof(wide));
    vec_copy(wide, a, sizeof(vec384));
    redc_mont_384(ret, wide, p, n0);
}

limb_t sgn0_pty_mont_384(const vec384 a, const vec384 p, limb_t n0)
{
    return sgn0x_pty_mont_384(a, p, n0);
}

limb_t sgn0_pty_mont_384x(const vec384x a, const vec384 p, limb_t n0)
{
    vec384x tmp;

    from_mont_384(tmp[0], a[0], p, n0);
    from_mont_384(tmp[1], a[1], p, n0);
    return sgn0_pty_mod_384x(tmp, p);
}

void blstp1_8x_to_vec8x(pointe1_8x *r, const blst_p1_8x *in)
{
    const blst_p1 *src = *in;
    __m512i x64[SWORDS], y64[SWORDS], z64[SWORDS];
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        x64[i] = VSET(src[7].x.l[i], src[6].x.l[i], src[5].x.l[i], src[4].x.l[i],
                      src[3].x.l[i], src[2].x.l[i], src[1].x.l[i], src[0].x.l[i]);
        y64[i] = VSET(src[7].y.l[i], src[6].y.l[i], src[5].y.l[i], src[4].y.l[i],
                      src[3].y.l[i], src[2].y.l[i], src[1].y.l[i], src[0].y.l[i]);
        z64[i] = VSET(src[7].z.l[i], src[6].z.l[i], src[5].z.l[i], src[4].z.l[i],
                      src[3].z.l[i], src[2].z.l[i], src[1].z.l[i], src[0].z.l[i]);
    }

    conv_64to48_fp_8x1w(r->x, x64);
    conv_64to48_fp_8x1w(r->y, y64);
    conv_64to48_fp_8x1w(r->z, z64);
}

void vec8x_to_blstp1_8x(blst_p1_8x *out, const pointe1_8x *in)
{
    __m512i x64[SWORDS], y64[SWORDS], z64[SWORDS];
    uint64_t tmp[8];
    blst_p1 *dst = *out;
    int i;

    conv_48to64_fp_8x1w(x64, in->x);
    conv_48to64_fp_8x1w(y64, in->y);
    conv_48to64_fp_8x1w(z64, in->z);

    for (i = 0; i < SWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, x64[i]);
        dst[0].x.l[i] = tmp[0];
        dst[1].x.l[i] = tmp[1];
        dst[2].x.l[i] = tmp[2];
        dst[3].x.l[i] = tmp[3];
        dst[4].x.l[i] = tmp[4];
        dst[5].x.l[i] = tmp[5];
        dst[6].x.l[i] = tmp[6];
        dst[7].x.l[i] = tmp[7];

        _mm512_storeu_si512((void *)tmp, y64[i]);
        dst[0].y.l[i] = tmp[0];
        dst[1].y.l[i] = tmp[1];
        dst[2].y.l[i] = tmp[2];
        dst[3].y.l[i] = tmp[3];
        dst[4].y.l[i] = tmp[4];
        dst[5].y.l[i] = tmp[5];
        dst[6].y.l[i] = tmp[6];
        dst[7].y.l[i] = tmp[7];

        _mm512_storeu_si512((void *)tmp, z64[i]);
        dst[0].z.l[i] = tmp[0];
        dst[1].z.l[i] = tmp[1];
        dst[2].z.l[i] = tmp[2];
        dst[3].z.l[i] = tmp[3];
        dst[4].z.l[i] = tmp[4];
        dst[5].z.l[i] = tmp[5];
        dst[6].z.l[i] = tmp[6];
        dst[7].z.l[i] = tmp[7];
    }
}

void pointe1_8x_lane_to_2x2w(pointe1_2x2w *out, const pointe1_8x *in, int lane)
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(*out));
    get_channel_8x1w(active, in->x, lane);
    set_channel_2x2w(out->xy, active, 2);
    get_channel_8x1w(active, in->y, lane);
    set_channel_2x2w(out->xy, active, 0);
    get_channel_8x1w(active, in->z, lane);
    set_channel_2x2w(out->zz, active, 2);
    set_channel_2x2w(out->zz, active, 0);
}

static void pointe1_8x_split_to_two_4x_local(pointe1_4x *out0, pointe1_4x *out1,
                                             const pointe1_8x *in)
{
    uint64_t x[8], y[8], z[8];

    for (int i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)x, in->x[i]);
        _mm512_storeu_si512((void *)y, in->y[i]);
        _mm512_storeu_si512((void *)z, in->z[i]);

        out0->xy[i] = VSET(x[3], x[2], x[1], x[0],
                           y[3], y[2], y[1], y[0]);
        out1->xy[i] = VSET(x[7], x[6], x[5], x[4],
                           y[7], y[6], y[5], y[4]);
        out0->zz[i] = VSET(z[3], z[2], z[1], z[0],
                           z[3], z[2], z[1], z[0]);
        out1->zz[i] = VSET(z[7], z[6], z[5], z[4],
                           z[7], z[6], z[5], z[4]);
    }
}

static void pointe1_4x_pair_to_2x_local(pointe1_2x *out, const pointe1_4x *in, int pair)
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
    {
        const int src = 2 * pair + lane;
        const int ych = 2 * lane;
        const int xch = 4 + 2 * lane;

        get_channel_8x1w(active, in->xy, src);
        set_channel_4x2w(out->xy, active, ych);
        get_channel_8x1w(active, in->xy, 4 + src);
        set_channel_4x2w(out->xy, active, xch);
        get_channel_8x1w(active, in->zz, src);
        set_channel_4x2w(out->zz, active, ych);
        set_channel_4x2w(out->zz, active, xch);
    }
}

static void pointe1_2x_lane_to_2x2w_local(pointe1_2x2w *out, const pointe1_2x *in, int lane)
{
    uint64_t active[NWORDS];
    const int ych = 2 * lane;
    const int xch = 4 + 2 * lane;

    vec_zero(out, sizeof(*out));
    get_channel_4x2w(active, in->xy, ych);
    set_channel_2x2w(out->xy, active, 0);
    get_channel_4x2w(active, in->xy, xch);
    set_channel_2x2w(out->xy, active, 2);
    get_channel_4x2w(active, in->zz, xch);
    set_channel_2x2w(out->zz, active, 0);
    set_channel_2x2w(out->zz, active, 2);
}

void pointe1_8x_reduce_421_to_p1(blst_p1 *out, const pointe1_8x *in)
{
    pointe1_4x lo4, hi4, sum4;
    pointe1_2x lo2, hi2, sum2;
    pointe1_2x2w lo1, hi1, sum1;

    pointe1_8x_split_to_two_4x_local(&lo4, &hi4, in);
    pointe1_dadd_4x(&sum4, &lo4, &hi4);

    pointe1_4x_pair_to_2x_local(&lo2, &sum4, 0);
    pointe1_4x_pair_to_2x_local(&hi2, &sum4, 1);
    pointe1_dadd_2x(&sum2, &lo2, &hi2);

    pointe1_2x_lane_to_2x2w_local(&lo1, &sum2, 0);
    pointe1_2x_lane_to_2x2w_local(&hi1, &sum2, 1);
    pointe1_dadd_v1(&sum1, &lo1, &hi1);
    vec2x2_to_p1(out, sum1.xy, sum1.zz);
}

static void blstp1_affines_to_vec8x(pointe1_affine_8x *r, const blst_p1_affine in[8])
{
    uint64_t x_active[8][NWORDS], y_active[8][NWORDS];
    int i, j;

    for (i = 0; i < 8; i++)
    {
        conv_u64_mont48_to_active_mpi(x_active[i], in[i].x.l);
        conv_u64_mont48_to_active_mpi(y_active[i], in[i].y.l);
    }

    for (j = 0; j < NWORDS; j++)
    {
        r->x[j] = VSET(x_active[7][j], x_active[6][j], x_active[5][j], x_active[4][j],
                       x_active[3][j], x_active[2][j], x_active[1][j], x_active[0][j]);
        r->y[j] = VSET(y_active[7][j], y_active[6][j], y_active[5][j], y_active[4][j],
                       y_active[3][j], y_active[2][j], y_active[1][j], y_active[0][j]);
    }
}

void blstp1_affines_to_vec8x_n(pointe1_affine_8x *r, const blst_p1_affine *in, size_t n)
{
    size_t i;

    vec_zero(r, sizeof(*r));
    for (i = 0; i < n && i < 8; i++)
        blstp1_affine_to_vec8x_lane(r, in + i, (int)i);
}

static void blstp1_affines_to_proj_vec8x(pointe1_8x *r, const blst_p1_affine in[8])
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    uint64_t x_active[8][NWORDS], y_active[8][NWORDS], z_active[8][NWORDS];
    int i, j;

    for (i = 0; i < 8; i++)
    {
        int is_inf = vec_is_zero(&in[i].x, sizeof(in[i].x)) && vec_is_zero(&in[i].y, sizeof(in[i].y));

        conv_u64_mont48_to_active_mpi(x_active[i], in[i].x.l);
        conv_u64_mont48_to_active_mpi(y_active[i], in[i].y.l);
        if (is_inf)
            vec_zero(z_active[i], sizeof(z_active[i]));
        else
            vec_copy(z_active[i], one48, sizeof(z_active[i]));
    }

    for (j = 0; j < NWORDS; j++)
    {
        r->x[j] = VSET(x_active[7][j], x_active[6][j], x_active[5][j], x_active[4][j],
                       x_active[3][j], x_active[2][j], x_active[1][j], x_active[0][j]);
        r->y[j] = VSET(y_active[7][j], y_active[6][j], y_active[5][j], y_active[4][j],
                       y_active[3][j], y_active[2][j], y_active[1][j], y_active[0][j]);
        r->z[j] = VSET(z_active[7][j], z_active[6][j], z_active[5][j], z_active[4][j],
                       z_active[3][j], z_active[2][j], z_active[1][j], z_active[0][j]);
    }
}

void blstp1_affines_to_proj_vec8x_n(pointe1_8x *r, const blst_p1_affine *in, size_t n)
{
    size_t i;

    vec_zero(r, sizeof(*r));
    for (i = 0; i < n && i < 8; i++)
        blstp1_affine_to_proj_vec8x_lane(r, in + i, (int)i);
}

static void blstp1_affine_to_vec8x_lane(pointe1_affine_8x *r, const blst_p1_affine *in, int lane)
{
    uint64_t active[NWORDS];
    uint64_t tmp[8];
    int i;

    conv_u64_mont48_to_active_mpi(active, in->x.l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->x[i]);
        tmp[lane] = active[i];
        r->x[i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->y.l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->y[i]);
        tmp[lane] = active[i];
        r->y[i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
}

static void blstp1_affine_to_proj_vec8x_lane(pointe1_8x *r, const blst_p1_affine *in, int lane)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    uint64_t active[NWORDS];
    uint64_t tmp[8];
    int is_inf = vec_is_zero(&in->x, sizeof(in->x)) && vec_is_zero(&in->y, sizeof(in->y));
    int i;

    conv_u64_mont48_to_active_mpi(active, in->x.l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->x[i]);
        tmp[lane] = active[i];
        r->x[i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->y.l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->y[i]);
        tmp[lane] = active[i];
        r->y[i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    if (is_inf)
        vec_zero(active, sizeof(active));
    else
        vec_copy(active, one48, sizeof(active));
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->z[i]);
        tmp[lane] = active[i];
        r->z[i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
}

static inline void pointe1_8x_zero(pointe1_8x *p)
{
    vec_zero(p, sizeof(*p));
}

static inline void pointe1_affine_8x_zero(pointe1_affine_8x *p)
{
    vec_zero(p, sizeof(*p));
}

static void pointe1_8x_copy_lane(pointe1_8x *dst, int dst_lane, const pointe1_8x *src, int src_lane)
{
    uint64_t src_tmp[8], dst_tmp[8];
    int i;

    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)src_tmp, src->x[i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->x[i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->x[i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                         dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);

        _mm512_storeu_si512((void *)src_tmp, src->y[i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->y[i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->y[i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                         dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);

        _mm512_storeu_si512((void *)src_tmp, src->z[i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->z[i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->z[i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                         dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);
    }
}

static inline void mul_by_3_fp_8x1w(fp_8x1w r, const fp_8x1w a)
{
    fp_8x1w t;

    // t = a + a
    adlr_fp_8x1w(t, a, a);
    // r = t + a
    adlr_fp_8x1w(r, t, a);
}

static inline mask8_t is_zero_fp_8x1w(const fp_8x1w a)
{
    __m512i accumulator = a[0];

    for (int i = 1; i < 8; i++)
    {
        accumulator = _mm512_or_si512(accumulator, a[i]);
    }

    return _mm512_cmpeq_epu64_mask(accumulator, _mm512_setzero_si512());
}

// out = mask ? true_val : false_val
static inline void select_fp_8x1w(fp_8x1w out, const fp_8x1w true_val, const fp_8x1w false_val, mask8_t mask)
{
    for (int i = 0; i < 8; i++)
    {
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
    }
}

static inline void select_pointe1_8x(pointe1_8x *out, const pointe1_8x *true_val, const pointe1_8x *false_val, mask8_t mask)
{
    select_fp_8x1w(out->x, true_val->x, false_val->x, mask);
    select_fp_8x1w(out->y, true_val->y, false_val->y, mask);
    select_fp_8x1w(out->z, true_val->z, false_val->z, mask);
}

static inline void select_pointe1_affine_8x(pointe1_affine_8x *out, const pointe1_affine_8x *true_val,
                                            const pointe1_affine_8x *false_val, mask8_t mask)
{
    select_fp_8x1w(out->x, true_val->x, false_val->x, mask);
    select_fp_8x1w(out->y, true_val->y, false_val->y, mask);
}

static void pointe1_v8x_dadd_impl(pointe1_8x *out, const pointe1_8x *p1, const pointe1_8x *p2,
                                  const fp_8x1w a4, int has_a4)
{
    pointe1_8x p3;
    fp_8x1w add_H, add_R, add_sx;
    fp_8x1w dbl_H, dbl_R, dbl_sx, a4z4;
    mask8_t p1inf, p2inf, is_dbl, is_opp;

    adlr_fp_8x1w(dbl_sx, p1->x, p1->x);
    sqr_fp_8x1w(dbl_R, p1->x);
    mul_by_3_fp_8x1w(dbl_R, dbl_R);
    adlr_fp_8x1w(dbl_H, p1->y, p1->y);

    p2inf = is_zero_fp_8x1w(p2->z);
    sqr_fp_8x1w(p3.x, p2->z);
    mul_fp_8x1w(p3.z, p1->z, p2->z);

    p1inf = is_zero_fp_8x1w(p1->z);
    sqr_fp_8x1w(add_H, p1->z);
    if (has_a4)
    {
        sqr_fp_8x1w(a4z4, add_H);
        mul_fp_8x1w(a4z4, a4z4, a4);
        add_fp_8x1w(dbl_R, dbl_R, a4z4);
    }

    mul_fp_8x1w(p3.y, p1->y, p2->z);
    mul_fp_8x1w(p3.y, p3.y, p3.x);

    mul_fp_8x1w(add_R, p2->y, p1->z);
    mul_fp_8x1w(add_R, add_R, add_H);
    sub_fp_8x1w(add_R, add_R, p3.y);

    mul_fp_8x1w(p3.x, p3.x, p1->x);
    mul_fp_8x1w(add_H, add_H, p2->x);

    adlr_fp_8x1w(add_sx, add_H, p3.x);
    sub_fp_8x1w(add_H, add_H, p3.x);

    {
        mask8_t same_x = is_zero_fp_8x1w(add_H);
        mask8_t same_y = is_zero_fp_8x1w(add_R);

        is_dbl = (mask8_t)(same_x & same_y);
        is_opp = (mask8_t)(same_x & (mask8_t)(~same_y) &
                            (mask8_t)(~(p1inf | p2inf)));
    }

    select_pointe1_8x(&p3, p1, &p3, is_dbl);
    select_fp_8x1w(add_H, dbl_H, add_H, is_dbl);
    select_fp_8x1w(add_R, dbl_R, add_R, is_dbl);
    select_fp_8x1w(add_sx, dbl_sx, add_sx, is_dbl);

    mul_fp_8x1w(p3.z, p3.z, add_H);

    sqr_fp_8x1w(dbl_H, add_H);
    mul_fp_8x1w(dbl_R, dbl_H, add_H);

    mul_fp_8x1w(dbl_R, dbl_R, p3.y);
    mul_fp_8x1w(p3.y, dbl_H, p3.x);
    mul_fp_8x1w(dbl_H, dbl_H, add_sx);

    sqr_fp_8x1w(p3.x, add_R);
    sub_fp_8x1w(p3.x, p3.x, dbl_H);

    sblr_fp_8x1w(p3.y, p3.y, p3.x);
    mul_fp_8x1w(p3.y, p3.y, add_R);
    sub_fp_8x1w(p3.y, p3.y, dbl_R);

    select_pointe1_8x(&p3, p1, &p3, p2inf);
    select_pointe1_8x(out, p2, &p3, p1inf);
    for (int i = 0; i < NWORDS; i++)
        out->z[i] = _mm512_mask_mov_epi64(out->z[i], is_opp, _mm512_setzero_si512());
}

void pointe1_v8x_dadd(pointe1_8x *out, const pointe1_8x *p1, const pointe1_8x *p2)
{
    fp_8x1w dummy_a4;
    int i;

    for (i = 0; i < NWORDS; i++)
        dummy_a4[i] = _mm512_setzero_si512();
    pointe1_v8x_dadd_impl(out, p1, p2, dummy_a4, 0);
}

void pointe1_v8x_dadd_affine(pointe1_8x *out, const pointe1_8x *p1, const pointe1_affine_8x *p2)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    pointe1_8x p3;
    pointe1_affine_8x a1;
    fp_8x1w add_H, add_R, add_sx;
    fp_8x1w dbl_H, dbl_R, dbl_sx, dbl_hsq, dbl_hcube, one;
    mask8_t p1inf, p2inf, is_dbl;
    int i;

    for (i = 0; i < NWORDS; i++)
        one[i] = _mm512_set1_epi64((long long)one48[i]);

    p2inf = is_zero_fp_8x1w(p2->x) & is_zero_fp_8x1w(p2->y);
    adlr_fp_8x1w(dbl_sx, p2->x, p2->x);
    sqr_fp_8x1w(dbl_R, p2->x);
    mul_by_3_fp_8x1w(dbl_R, dbl_R);
    adlr_fp_8x1w(dbl_H, p2->y, p2->y);

    p1inf = is_zero_fp_8x1w(p1->z);
    sqr_fp_8x1w(add_H, p1->z);
    mul_fp_8x1w(add_R, add_H, p1->z);
    mul_fp_8x1w(add_R, add_R, p2->y);
    sblr_fp_8x1w(add_R, add_R, p1->y);

    mul_fp_8x1w(add_H, add_H, p2->x);
    add_fp_8x1w(add_sx, add_H, p1->x);
    sub_fp_8x1w(add_H, add_H, p1->x);
    mul_fp_8x1w(p3.z, add_H, p1->z);

    is_dbl = is_zero_fp_8x1w(add_H);
    memcpy(a1.x, p1->x, sizeof(a1.x));
    memcpy(a1.y, p1->y, sizeof(a1.y));
    select_pointe1_affine_8x(&a1, p2, &a1, is_dbl);
    select_fp_8x1w(p3.z, dbl_H, p3.z, is_dbl);
    select_fp_8x1w(add_H, dbl_H, add_H, is_dbl);
    select_fp_8x1w(add_R, dbl_R, add_R, is_dbl);
    select_fp_8x1w(add_sx, dbl_sx, add_sx, is_dbl);

    sqr_fp_8x1w(dbl_hsq, add_H);
    mul_fp_8x1w(dbl_hcube, dbl_hsq, add_H);
    mul_fp_8x1w(dbl_hcube, dbl_hcube, a1.y);
    mul_fp_8x1w(p3.y, dbl_hsq, a1.x);
    mul_fp_8x1w(dbl_hsq, dbl_hsq, add_sx);

    sqr_fp_8x1w(p3.x, add_R);
    sub_fp_8x1w(p3.x, p3.x, dbl_hsq);
    sblr_fp_8x1w(p3.y, p3.y, p3.x);
    mul_fp_8x1w(p3.y, p3.y, add_R);
    sub_fp_8x1w(p3.y, p3.y, dbl_hcube);

    select_fp_8x1w(p3.x, p2->x, p3.x, p1inf);
    select_fp_8x1w(p3.y, p2->y, p3.y, p1inf);
    select_fp_8x1w(p3.z, one, p3.z, p1inf);
    select_pointe1_8x(out, p1, &p3, p2inf);
}

void pointe1_v8x_dadd_a4(pointe1_8x *out, const pointe1_8x *p1, const pointe1_8x *p2,
                         const fp_8x1w a4)
{
    pointe1_v8x_dadd_impl(out, p1, p2, a4, 1);
}

void pointe1_v8x_add(pointe1_8x *out, const pointe1_8x *p1, const pointe1_8x *p2)
{
    // print_8x1w(p1->x, 0);

    pointe1_8x p3;

    fp_8x1w Z1Z1, Z2Z2, U1, S1, H, I, J;
    mask8_t p1inf, p2inf;

    p1inf = is_zero_fp_8x1w(p1->z);
                                    // print_8x1w(p1->z, 0);
                                    // mul_fp_8x1w(Z1Z1, p1->z, p1->z);
    sqr_fp_8x1w(Z1Z1, p1->z);       /* Z1Z1 = Z1^2 */
    // print_8x1w(Z1Z1, 0);

    mul_fp_8x1w(p3.z, Z1Z1, p1->z); /* Z1 * Z1Z1 */
    mul_fp_8x1w(p3.z, p3.z, p2->y); /* S2 = Y2 * Z1 * Z1Z1 */

    p2inf = is_zero_fp_8x1w(p2->z);

    sqr_fp_8x1w(Z2Z2, p2->z); /* Z2Z2 = Z2^2 */

    mul_fp_8x1w(S1, Z2Z2, p2->z); /* Z2 * Z2Z2 */
    mul_fp_8x1w(S1, S1, p1->y);   /* S1 = Y1 * Z2 * Z2Z2 */

    sub_fp_8x1w(p3.z, p3.z, S1);    /* S2 - S1 */
    adlr_fp_8x1w(p3.z, p3.z, p3.z); /* r = 2*(S2-S1) */

    mul_fp_8x1w(U1, p1->x, Z2Z2); /* U1 = X1 * Z2Z2 */
    mul_fp_8x1w(H, p2->x, Z1Z1);  /* U2 = X2 * Z1Z1 */
    sub_fp_8x1w(H, H, U1);        /* H = U2 - U1 */

    adlr_fp_8x1w(I, H, H); /* 2*H */
    sqr_fp_8x1w(I, I);     /* I = (2*H)^2 */

    mul_fp_8x1w(J, H, I); /* J = H * I */

    mul_fp_8x1w(S1, S1, J);   /* S1 = S1 * J */
    mul_fp_8x1w(p3.y, U1, I); /* V = U1 * I */

    sqr_fp_8x1w(p3.x, p3.z);       /* r^2 */
    sub_fp_8x1w(p3.x, p3.x, J);    /* r^2 - J */
    sub_fp_8x1w(p3.x, p3.x, p3.y); /* r^2 - J - V */
    sub_fp_8x1w(p3.x, p3.x, p3.y); /* X3 = r^2 - J - 2*V */

    sub_fp_8x1w(p3.y, p3.y, p3.x);  /* V - X3 */
    mul_fp_8x1w(p3.y, p3.y, p3.z);  /* r * (V - X3) */
    sub_fp_8x1w(p3.y, p3.y, S1);
    sub_fp_8x1w(p3.y, p3.y, S1); /* Y3 = r*(V-X3) - 2*S1 */

    adlr_fp_8x1w(p3.z, p1->z, p2->z); /* Z1 + Z2 */
    sqr_fp_8x1w(p3.z, p3.z);          /* (Z1+Z2)^2 */
    sub_fp_8x1w(p3.z, p3.z, Z1Z1);    /* - Z1Z1 */
    sub_fp_8x1w(p3.z, p3.z, Z2Z2);    /* - Z2Z2 */
    mul_fp_8x1w(p3.z, p3.z, H);       /* Z3 = ((Z1+Z2)^2 - Z1^2 - Z2^2) * H */

    select_pointe1_8x(&p3, p1, &p3, p2inf);
    select_pointe1_8x(out, p2, &p3, p1inf);
}

// r = 8 * a
static inline void mul_by_8_fp_8x1w(fp_8x1w r, const fp_8x1w a)
{
    fp_8x1w t;
    // 2 * a
    add_fp_8x1w(t, a, a);
    // 4 * a
    add_fp_8x1w(t, t, t);
    // 8 * a
    add_fp_8x1w(r, t, t);
}

void pointe1_v8x_double(pointe1_8x *p3, const pointe1_8x *p1)
{
    fp_8x1w A, B, C;

    sqr_fp_8x1w(A, p1->x); /* A = X1^2 */
    sqr_fp_8x1w(B, p1->y); /* B = Y1^2 */
    sqr_fp_8x1w(C, B);     /* C = B^2 */

    adlr_fp_8x1w(B, B, p1->x); /* X1 + B */
    sqr_fp_8x1w(B, B);         /* (X1 + B)^2 */
    sub_fp_8x1w(B, B, A);      /* (X1 + B)^2 - A */
    sub_fp_8x1w(B, B, C);      /* (X1 + B)^2 - A - C */
    add_fp_8x1w(B, B, B);      /* D = 2 * ((X1 + B)^2 - A - C) */

    mul_by_3_fp_8x1w(A, A); /* E = 3 * A */

    sqr_fp_8x1w(p3->x, A); /* F = E^2 */
    sub_fp_8x1w(p3->x, p3->x, B);
    sub_fp_8x1w(p3->x, p3->x, B); /* X3 = F - 2*D */

    adlr_fp_8x1w(p3->z, p1->z, p1->z); /* 2 * Z1 */
    mul_fp_8x1w(p3->z, p3->z, p1->y);  /* Z3 = 2 * Z1 * Y1 */

    mul_by_8_fp_8x1w(C, C); /* 8 * C */

    sblr_fp_8x1w(p3->y, B, p3->x); /* D - X3 */
    mul_fp_8x1w(p3->y, p3->y, A);  /* E * (D - X3) */
    sub_fp_8x1w(p3->y, p3->y, C);  /* Y3 = E * (D - X3) - 8 * C */
}

static inline mask8_t eq_fp_8x1w(const fp_8x1w a, const fp_8x1w b)
{
    fp_8x1w d;
    sub_fp_8x1w(d, a, b);
    return is_zero_fp_8x1w(d);
}

static void set_const_fp_from_vec384_8x1w_local(fp_8x1w r, const uint64_t c[NWORDS])
{
    int i;

    for (i = 0; i < NWORDS; i++)
        r[i] = _mm512_set1_epi64((long long)c[i]);
}

void pointe1_v8x_neg_y(pointe1_8x *out, const pointe1_8x *in)
{
    fp_8x1w zero;
    int i;

    for (i = 0; i < NWORDS; i++)
        zero[i] = _mm512_setzero_si512();

    memcpy(out->x, in->x, sizeof(out->x));
    memcpy(out->z, in->z, sizeof(out->z));
    sub_fp_8x1w(out->y, zero, in->y);
}

void pointe1_v8x_sigma(pointe1_8x *out, const pointe1_8x *in)
{
    static const uint64_t beta_g1[NWORDS] = {
        0xc9e48671f071ULL, 0x1fcda5d2cd03ULL, 0x1b955dab2246ULL, 0x587042afd385ULL, 0x0ebe01bacb9eULL, 0x83d050d28eb6ULL, 0x874103f97d6eULL, 0x18f020655463ULL};
    fp_8x1w beta48;

    set_const_fp_from_vec384_8x1w_local(beta48, beta_g1);
    memcpy(out->x, in->x, sizeof(out->x));
    memcpy(out->y, in->y, sizeof(out->y));
    mul_fp_8x1w(out->z, in->z, beta48);
}

void pointe1_v8x_times_minus_z(pointe1_8x *out, const pointe1_8x *in)
{
    size_t n;

    pointe1_v8x_double(out, in);

    pointe1_v8x_dadd(out, out, in);
    for (n = 2; n > 0; n--)
        pointe1_v8x_double(out, out);

    pointe1_v8x_dadd(out, out, in);
    for (n = 3; n > 0; n--)
        pointe1_v8x_double(out, out);

    pointe1_v8x_dadd(out, out, in);
    for (n = 9; n > 0; n--)
        pointe1_v8x_double(out, out);

    pointe1_v8x_dadd(out, out, in);
    for (n = 32; n > 0; n--)
        pointe1_v8x_double(out, out);

    pointe1_v8x_dadd(out, out, in);
    for (n = 15; n > 0; n--)
        pointe1_v8x_double(out, out);

    pointe1_v8x_double(out, out);
}

mask8_t pointe1_v8x_is_inf_mask(const pointe1_8x *p)
{
    return is_zero_fp_8x1w(p->z);
}

mask8_t pointe1_v8x_eq_proj_mask(const pointe1_8x *a, const pointe1_8x *b)
{
    fp_8x1w z1z1, z2z2, t0, t1, lx, rx, ly, ry;
    mask8_t ainf, binf, both_inf, finite_eq;

    sqr_fp_8x1w(z1z1, a->z);
    sqr_fp_8x1w(z2z2, b->z);

    mul_fp_8x1w(lx, a->x, z2z2);
    mul_fp_8x1w(rx, b->x, z1z1);

    mul_fp_8x1w(t0, z2z2, b->z);
    mul_fp_8x1w(t1, z1z1, a->z);
    mul_fp_8x1w(ly, a->y, t0);
    mul_fp_8x1w(ry, b->y, t1);

    ainf = pointe1_v8x_is_inf_mask(a);
    binf = pointe1_v8x_is_inf_mask(b);
    both_inf = ainf & binf;
    finite_eq = (mask8_t)(~(ainf | binf)) & eq_fp_8x1w(lx, rx) & eq_fp_8x1w(ly, ry);

    return both_inf | finite_eq;
}

mask8_t pointe1_v8x_oncurve_mask(const pointe1_8x *p)
{
    static const uint64_t b48[NWORDS] = {
        0x0000000cfff3ULL, 0xfc34000aaa27ULL, 0x807f53cc0032ULL, 0x478fe97a6b0aULL,
        0x7ebee6ba24d7ULL, 0xbf78ab2fb1d3ULL, 0xde7e8ec9733bULL, 0x09d645513d83ULL};
    fp_8x1w lhs, rhs, x2, x3, z2, z4, z6, bcoef, bz6;
    int i;

    sqr_fp_8x1w(lhs, p->y);
    sqr_fp_8x1w(x2, p->x);
    mul_fp_8x1w(x3, x2, p->x);

    sqr_fp_8x1w(z2, p->z);
    sqr_fp_8x1w(z4, z2);
    mul_fp_8x1w(z6, z4, z2);

    for (i = 0; i < NWORDS; i++)
        bcoef[i] = _mm512_set1_epi64((long long)b48[i]);
    mul_fp_8x1w(bz6, bcoef, z6);

    add_fp_8x1w(rhs, x3, bz6);
    return eq_fp_8x1w(lhs, rhs);
}

mask8_t subgroup_test_g1_pointe1_v8x(const pointe1_8x *in)
{
    pointe1_8x sigma, sigma2, mz, mz2, neg_mz2;

    pointe1_v8x_sigma(&sigma, in);
    pointe1_v8x_sigma(&sigma2, &sigma);
    pointe1_v8x_times_minus_z(&mz, in);
    pointe1_v8x_times_minus_z(&mz2, &mz);
    pointe1_v8x_neg_y(&neg_mz2, &mz2);

    return pointe1_v8x_eq_proj_mask(&neg_mz2, &sigma2);
}

bool_t groupcheck_g1_8x(const blst_p1 in[8], uint8_t out_mask[8])
{
    pointe1_8x vin;
    mask8_t subgroup_mask;
    // mask8_t oncurve_mask;
    mask8_t inf_mask;
    mask8_t ok_mask;
    int i;

    blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)in);
    subgroup_mask = subgroup_test_g1_pointe1_v8x(&vin);
    // oncurve_mask = pointe1_v8x_oncurve_mask(&vin);
    inf_mask = pointe1_v8x_is_inf_mask(&vin);
    // ok_mask = subgroup_mask & oncurve_mask & (mask8_t)(~inf_mask);
    ok_mask = subgroup_mask & (mask8_t)(~inf_mask);

    if (out_mask != NULL)
        for (i = 0; i < 8; i++)
            out_mask[i] = (uint8_t)((ok_mask >> i) & 1);

    return (bool_t)(ok_mask == 0xFF);
}

bool_t blst_p1s_add_affine_batch8_sum_v8x(pointe1_8x *out, const blst_p1_affine *in, size_t n)
{
    pointe1_8x cur, lhs, rhs_proj, sum;
    pointe1_affine_8x rhs_aff;
    size_t active, pairs, i;

    if (out == NULL || in == NULL || n == 0 || n > 8)
        return 0;
    if (n == 1)
    {
        pointe1_8x_zero(out);
        blstp1_affine_to_proj_vec8x_lane(out, in, 0);
        return 1;
    }

    pointe1_8x_zero(&lhs);
    pointe1_affine_8x_zero(&rhs_aff);
    pairs = n >> 1;
    for (i = 0; i < pairs; i++)
    {
        blstp1_affine_to_proj_vec8x_lane(&lhs, in + 2 * i, (int)i);
        blstp1_affine_to_vec8x_lane(&rhs_aff, in + 2 * i + 1, (int)i);
    }
    pointe1_v8x_dadd_affine(&sum, &lhs, &rhs_aff);
    if (n & 1)
        blstp1_affine_to_proj_vec8x_lane(&sum, in + (n - 1), (int)pairs);
    cur = sum;
    active = pairs + (n & 1);

    while (active > 1)
    {
        pairs = active >> 1;
        pointe1_8x_zero(&lhs);
        pointe1_8x_zero(&rhs_proj);
        for (i = 0; i < pairs; i++)
        {
            pointe1_8x_copy_lane(&lhs, (int)i, &cur, (int)(2 * i));
            pointe1_8x_copy_lane(&rhs_proj, (int)i, &cur, (int)(2 * i + 1));
        }
        pointe1_v8x_dadd(&sum, &lhs, &rhs_proj);
        if (active & 1)
            pointe1_8x_copy_lane(&sum, (int)pairs, &cur, (int)(active - 1));
        cur = sum;
        active = pairs + (active & 1);
    }

    *out = cur;
    return 1;
}

bool_t blst_p1s_add_affine_batch8_proj_v8x(blst_p1 *out, const blst_p1_affine *in, size_t n)
{
    pointe1_8x sum8;
    pointe1_2x2w sum22;

    if (out == NULL)
        return 0;
    if (!blst_p1s_add_affine_batch8_sum_v8x(&sum8, in, n))
        return 0;
    pointe1_8x_lane_to_2x2w(&sum22, &sum8, 0);
    vec2x2_to_p1(out, sum22.xy, sum22.zz);
    return 1;
}

bool_t blst_p1s_add_affine_batch8_v8x(blst_p1_affine *out, const blst_p1_affine *in, size_t n)
{
    blst_p1 sum;

    if (out == NULL)
        return 0;
    if (!blst_p1s_add_affine_batch8_proj_v8x(&sum, in, n))
        return 0;
    blst_p1_to_affine(out, &sum);
    return 1;
}

static inline void copy_bytes_local(byte *dst, const byte *src, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++)
        dst[i] = src[i];
}

static inline int bytes_are_zero_local(const byte *src, size_t n)
{
    size_t i;
    byte acc = 0;

    for (i = 0; i < n; i++)
        acc |= src[i];
    return acc == 0;
}

static inline int bytes_are_equal_local(const byte *a, const byte *b, size_t n)
{
    size_t i;
    byte acc = 0;

    for (i = 0; i < n; i++)
        acc |= (byte)(a[i] ^ b[i]);
    return acc == 0;
}

static inline uint64_t load_be64_local(const byte *src)
{
    return ((uint64_t)src[0] << 56) | ((uint64_t)src[1] << 48) |
           ((uint64_t)src[2] << 40) | ((uint64_t)src[3] << 32) |
           ((uint64_t)src[4] << 24) | ((uint64_t)src[5] << 16) |
           ((uint64_t)src[6] << 8) | (uint64_t)src[7];
}

static inline void be48_to_vec384_local(vec384 out, const byte src[48])
{
    out[5] = load_be64_local(src + 0);
    out[4] = load_be64_local(src + 8);
    out[3] = load_be64_local(src + 16);
    out[2] = load_be64_local(src + 24);
    out[1] = load_be64_local(src + 32);
    out[0] = load_be64_local(src + 40);
}

bool_t blst_p1s_uncompress_batch8_v8x(blst_p1_affine *out, const byte *in, size_t n)
{
    vec384 x_raw[8], x_mont[8], zero, tmp;
    fp_8x1w x, b, y2, invsqrt, y;
    mask8_t active = 0, sqrt_ok;
    byte sign_bits[8] = {0};
    size_t lane;

    if (out == NULL || in == NULL || n == 0 || n > 8)
        return 0;

    vec_zero(zero, sizeof(zero));
    for (lane = 0; lane < 8; lane++)
    {
        vec_zero(x_raw[lane], sizeof(vec384));
        vec_zero(x_mont[lane], sizeof(vec384));
    }

    for (lane = 0; lane < n; lane++)
    {
        const byte *enc = in + lane * 48;
        byte head = enc[0];

        if ((head & 0x80) == 0)
            return 0;

        if (head & 0x40)
        {
            if ((head & 0x3f) != 0 || !bytes_are_zero_local(enc + 1, 47))
                return 0;
            vec_zero(&out[lane], sizeof(out[lane]));
            continue;
        }

        {
            byte canon[48];
            blst_fp x_fp;

            copy_bytes_local(canon, enc, sizeof(canon));
            canon[0] &= 0x1f;
            if (bytes_are_zero_local(canon, sizeof(canon)))
                return 0;
            be48_to_vec384_local(x_raw[lane], canon);
            add_fp(tmp, x_raw[lane], zero);
            if (!vec_is_equal(tmp, x_raw[lane], sizeof(tmp)))
                return 0;
            blst_fp_from_uint64(&x_fp, x_raw[lane]);
            vec_copy(x_mont[lane], x_fp.l, sizeof(vec384));
        }

        active |= (mask8_t)(1u << lane);
        sign_bits[lane] = (byte)((head >> 5) & 1u);
    }

    if (active == 0)
        return 1;

    load_fp_8x1w_from_vec384_array(x, x_mont);
    {
        static const vec384 b_e1 = {
            0xaa270000000cfff3ULL, 0x53cc0032fc34000aULL,
            0x478fe97a6b0a807fULL, 0xb1d37ebee6ba24d7ULL,
            0x8ec9733bbf78ab2fULL, 0x09d645513d83de7eULL};
        vec384 b_arr[8];

        for (lane = 0; lane < 8; lane++)
            vec_copy(b_arr[lane], b_e1, sizeof(vec384));
        load_fp_8x1w_from_vec384_array(b, b_arr);
    }

    sqr_fp_8x1w(y2, x);
    mul_fp_8x1w(y2, y2, x);
    add_fp_8x1w(y2, y2, b);
    sqrt_ok = recip_sqrt_fp_8x1w_local(invsqrt, y2);
    mul_fp_8x1w(y, invsqrt, y2);

    for (lane = 0; lane < n; lane++)
    {
        if ((active & (mask8_t)(1u << lane)) == 0)
            continue;
        if ((sqrt_ok & (mask8_t)(1u << lane)) == 0)
            return 0;

        fp_8x1w_lane_to_vec384_local(out[lane].x.l, x, (int)lane);
        fp_8x1w_lane_to_vec384_local(out[lane].y.l, y, (int)lane);
        {
            limb_t sgn0_pty = sgn0_pty_mont_384(out[lane].y.l, BLS12_381_P, p0);
            sgn0_pty >>= 1;
            sgn0_pty ^= sign_bits[lane];
            cneg_fp(out[lane].y.l, out[lane].y.l, sgn0_pty);
        }
    }

    return 1;
}

static inline void copy_fp_8x1w_local(fp_8x1w out, const fp_8x1w in)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        out[i] = in[i];
}

static inline void zero_fp_8x1w_local(fp_8x1w out)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_setzero_si512();
}

static inline void set_const_fp_8x1w_local(fp_8x1w out, const uint64_t c[NWORDS])
{
    int i;
    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_set1_epi64((long long)c[i]);
}

static inline void load_fp_8x1w_from_vec384_array(fp_8x1w out, const vec384 in[8])
{
    uint64_t r48[NWORDS];
    int lane;
    int i;

    zero_fp_8x1w_local(out);
    for (lane = 0; lane < 8; lane++)
    {
        conv_64to48_mpi(r48, in[lane], NWORDS, SWORDS);
        for (i = 0; i < NWORDS; i++)
            out[i] = _mm512_mask_set1_epi64(out[i], (__mmask8)(1u << lane), (long long)r48[i]);
    }
}

static inline void fp_8x1w_lane_to_vec384_local(vec384 out, const fp_8x1w in, int lane)
{
    uint64_t r48[NWORDS];

    get_channel_8x1w(r48, in, lane);
    carryp_mpi48(r48);
    conv_48to64_mpi(out, r48, SWORDS, NWORDS);
}

static inline mask8_t sgn0_fp_lsb_mask_8x(const fp_8x1w a)
{
    mask8_t mask = 0;
    int lane;

    for (lane = 0; lane < 8; lane++)
    {
        vec384 t64, norm;
        vec768 wide;

        fp_8x1w_lane_to_vec384_local(t64, a, lane);
        vec_zero(wide, sizeof(wide));
        vec_copy(wide, t64, sizeof(vec384));
        redc_fp(norm, wide);
        if (norm[0] & 1)
            mask |= (mask8_t)(1u << lane);
    }

    return mask;
}

static inline void cneg_fp_8x1w_local(fp_8x1w out, const fp_8x1w in, mask8_t mask)
{
    fp_8x1w zero, neg;

    zero_fp_8x1w_local(zero);
    sub_fp_8x1w(neg, zero, in);
    select_fp_8x1w(out, neg, in, mask);
}

static inline void sqr_n_mul_fp_8x1w(fp_8x1w out, const fp_8x1w a, size_t count, const fp_8x1w b)
{
    copy_fp_8x1w_local(out, a);
    while (count--)
        sqr_fp_8x1w(out, out);
    mul_fp_8x1w(out, out, b);
}

static void recip_sqrt_fp_3mod4_8x(fp_8x1w out, const fp_8x1w inp)
{
#define sqr(ret, a) sqr_fp_8x1w((ret), (a))
#define mul(ret, a, b) mul_fp_8x1w((ret), (a), (b))
#define sqr_n_mul(ret, a, n, b) sqr_n_mul_fp_8x1w((ret), (a), (n), (b))
#define vec_copy(dst, src, size) copy_fp_8x1w_local((dst), (src))
    RECIP_SQRT_MOD_BLS12_381_P(out, inp, fp_8x1w);
#undef vec_copy
#undef sqr_n_mul
#undef mul
#undef sqr
}

static mask8_t recip_sqrt_fp_8x1w_local(fp_8x1w out, const fp_8x1w inp)
{
    fp_8x1w t0, t1;
    mask8_t ret;

    recip_sqrt_fp_3mod4_8x(t0, inp);
    mul_fp_8x1w(t1, t0, inp);
    sqr_fp_8x1w(t1, t1);
    ret = eq_fp_8x1w(t1, inp);
    copy_fp_8x1w_local(out, t0);

    return ret;
}

static inline void copy_fp_4x2w_local(fp_4x2w out, const fp_4x2w in)
{
    vec_copy(out, in, sizeof(fp_4x2w));
}

static inline void load_fp_4x2w_from_vec384_array_local(fp_4x2w out, const vec384 in[4])
{
    uint64_t r48[4][NWORDS];
    int i;

    for (i = 0; i < 4; i++)
        conv_64to48_mpi(r48[i], in[i], NWORDS, SWORDS);

    for (i = 0; i < VWORDS; i++)
        out[i] = VSET(r48[3][i + VWORDS], r48[3][i],
                      r48[2][i + VWORDS], r48[2][i],
                      r48[1][i + VWORDS], r48[1][i],
                      r48[0][i + VWORDS], r48[0][i]);
}

static inline void fp_4x2w_lane_to_vec384_local(vec384 out, const fp_4x2w in, int lane)
{
    uint64_t lanes[VWORDS][8];
    uint64_t r48[NWORDS];
    uint64_t tmp[8];
    int i;

    for (i = 0; i < VWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, in[i]);
        memcpy(lanes[i], tmp, sizeof(tmp));
        r48[i] = lanes[i][2 * lane];
        r48[i + VWORDS] = lanes[i][2 * lane + 1];
    }
    carryp_mpi48(r48);
    conv_48to64_mpi(out, r48, SWORDS, NWORDS);
}

static inline void set_const_fp_4x2w_local(fp_4x2w out, const uint64_t c[NWORDS])
{
    uint64_t r48[NWORDS];
    int i;

    conv_64to48_mpi(r48, c, NWORDS, SWORDS);
    for (i = 0; i < VWORDS; i++)
        out[i] = VSET(r48[i + VWORDS], r48[i],
                      r48[i + VWORDS], r48[i],
                      r48[i + VWORDS], r48[i],
                      r48[i + VWORDS], r48[i]);
}

static inline mask8_t is_zero_fp_4x2w_each_local(const fp_4x2w a)
{
    __m512i acc = a[0];
    mask8_t nz_mask;
    mask8_t zero_mask = 0;
    int i, ch;

    for (i = 1; i < VWORDS; i++)
        acc = _mm512_or_si512(acc, a[i]);

    nz_mask = _mm512_test_epi64_mask(acc, acc);
    for (ch = 0; ch < 8; ch += 2)
    {
        mask8_t lane_mask = (mask8_t)(0x3u << ch);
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

static inline void sqr_n_mul_fp_4x2w_local(fp_4x2w out, const fp_4x2w a, size_t count, const fp_4x2w b)
{
    copy_fp_4x2w_local(out, a);
    while (count--)
        sqr_fp_4x2w_lr(out, out);
    mul_fp_4x2w_lr(out, out, b);
}

static void recip_sqrt_fp_3mod4_4x2_local(fp_4x2w out, const fp_4x2w inp)
{
    typedef fp_4x2w fp4pair_t;

#define sqr(ret, a) sqr_fp_4x2w_lr((ret), (a))
#define mul(ret, a, b) mul_fp_4x2w_lr((ret), (a), (b))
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
    mul_fp_4x2w_lr(t1, t0, inp);
    sqr_fp_4x2w(t1, t1);
    ret = eq_fp_4x2w_local(t1, inp);
    copy_fp_4x2w_local(out, t0);

    return ret;
}

bool_t blst_p1s_uncompress_batch4_v4x(blst_p1_affine *out, const byte *in, size_t n)
{
    vec384 x_raw[4], x_mont[4], zero, tmp;
    fp_4x2w x, b, y2, invsqrt, y;
    mask8_t active = 0, sqrt_ok = 0;
    byte sign_bits[4] = {0};
    size_t lane;

    if (out == NULL || in == NULL || n == 0 || n > 4)
        return 0;

    vec_zero(zero, sizeof(zero));
    for (lane = 0; lane < 4; lane++)
    {
        vec_zero(x_raw[lane], sizeof(vec384));
        vec_zero(x_mont[lane], sizeof(vec384));
    }

    for (lane = 0; lane < n; lane++)
    {
        const byte *enc = in + lane * 48;
        byte head = enc[0];

        if ((head & 0x80) == 0)
            return 0;

        if (head & 0x40)
        {
            if ((head & 0x3f) != 0 || !bytes_are_zero_local(enc + 1, 47))
                return 0;
            vec_zero(&out[lane], sizeof(out[lane]));
            continue;
        }

        {
            byte canon[48];
            blst_fp x_fp;

            copy_bytes_local(canon, enc, sizeof(canon));
            canon[0] &= 0x1f;
            if (bytes_are_zero_local(canon, sizeof(canon)))
                return 0;
            be48_to_vec384_local(x_raw[lane], canon);
            add_fp(tmp, x_raw[lane], zero);
            if (!vec_is_equal(tmp, x_raw[lane], sizeof(tmp)))
                return 0;
            blst_fp_from_uint64(&x_fp, x_raw[lane]);
            vec_copy(x_mont[lane], x_fp.l, sizeof(vec384));
        }

        active |= (mask8_t)(0x3u << (2 * lane));
        sign_bits[lane] = (byte)((head >> 5) & 1u);
    }

    if (active == 0)
        return 1;

    load_fp_4x2w_from_vec384_array_local(x, x_mont);
    {
        static const vec384 b_e1 = {
            0xaa270000000cfff3ULL, 0x53cc0032fc34000aULL,
            0x478fe97a6b0a807fULL, 0xb1d37ebee6ba24d7ULL,
            0x8ec9733bbf78ab2fULL, 0x09d645513d83de7eULL};
        set_const_fp_4x2w_local(b, b_e1);
    }

    sqr_fp_4x2w_lr(y2, x);
    mul_fp_4x2w(y2, y2, x);
    add_fp_4x2w(y2, y2, b);

    sqrt_ok = recip_sqrt_fp_4x2w_local(invsqrt, y2);
    mul_fp_4x2w(y, invsqrt, y2);

    for (lane = 0; lane < n; lane++)
    {
        mask8_t lane_mask = (mask8_t)(0x3u << (2 * lane));

        if ((active & (mask8_t)(0x3u << (2 * lane))) == 0)
            continue;
        if ((sqrt_ok & lane_mask) == 0)
            return 0;

        fp_4x2w_lane_to_vec384_local(out[lane].x.l, x, (int)lane);
        fp_4x2w_lane_to_vec384_local(out[lane].y.l, y, (int)lane);
        {
            limb_t sgn0_pty = sgn0_pty_mont_384(out[lane].y.l, BLS12_381_P, p0);
            sgn0_pty >>= 1;
            sgn0_pty ^= sign_bits[lane];
            cneg_fp(out[lane].y.l, out[lane].y.l, sgn0_pty);
        }
    }

    return 1;
}

static void map_to_isogenous_e1_pointe1_v8x_impl(pointe1_8x *out, const vec384 u[8])
{
    static const uint64_t Aprime_E1[NWORDS] = {
        0xaa0e9af5aa51ULL, 0x1e8416c32f65ULL, 0x31e286464c2dULL, 0xb85ce591b7bdULL, 0x1c91b5f24e7cULL, 0x6bfc183527e1ULL, 0x1d8528376edaULL, 0x155455c3e507ULL};
    static const uint64_t Bprime_E1[NWORDS] = {
        0x6971fe22a1e0ULL, 0x5b742d6ffb99ULL, 0xc5c49aa93eb3ULL, 0x8c476013de99ULL, 0x27c3a221e571ULL, 0x5a52d888873eULL, 0x386bca72b5e4ULL, 0x06824061418aULL};
    static const uint64_t minus_A[NWORDS] = {
        0x55f1650a005aULL, 0x92cfe93c8a99ULL, 0xc4419865b3d1ULL, 0xaed3ed0f3ef3ULL, 0x2ef33d92c442ULL, 0xd74f94a23c96ULL, 0xc91522e438dbULL, 0x04acbc265478ULL};
    static const uint64_t Z[NWORDS] = {
        0x00000023ffdcULL, 0x3090001d886cULL, 0x28c30f70008dULL, 0x77672417ed58ULL, 0x23e943dc1740ULL, 0x9c1315219dacULL, 0xb6e850553f1bULL, 0x078c712fbe0aULL};
    static const uint64_t sqrt_minus_ZZZ[NWORDS] = {
        0x71cad3215f1fULL, 0x1c702dc243b5ULL, 0x100bccb460efULL, 0x742d884f4f97ULL, 0x3e3238a3382bULL, 0x3fce8f88db2cULL, 0xa2ffe40f3fa1ULL, 0x0073a2af9892ULL};
    static const uint64_t ZxA[NWORDS] = {
        0x4ea0a8915178ULL, 0x13b8fa657f67ULL, 0x7d76b0f945fcULL, 0x4b46759a38e8ULL, 0x929641bbb6a1ULL, 0x462bf6b62e7aULL, 0x294c1668ddfaULL, 0x00960e2ed1cfULL};
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    fp_8x1w vu, uu, tv2, x2n, gx1, gxd, y2;
    fp_8x1w xn, x1n, xd, y, y1, Zuu, tv4;
    fp_8x1w cA, cB, cMinusA, cZ, cSqrtMinusZZZ, cZxA, cOne;
    mask8_t m_xd0, m_is_sqrt, m_sgn_u, m_sgn_y;

    load_fp_8x1w_from_vec384_array(vu, u);
    set_const_fp_from_vec384_8x1w_local(cA, Aprime_E1);
    set_const_fp_from_vec384_8x1w_local(cB, Bprime_E1);
    set_const_fp_from_vec384_8x1w_local(cMinusA, minus_A);
    set_const_fp_from_vec384_8x1w_local(cZ, Z);
    set_const_fp_from_vec384_8x1w_local(cSqrtMinusZZZ, sqrt_minus_ZZZ);
    set_const_fp_from_vec384_8x1w_local(cZxA, ZxA);
    set_const_fp_8x1w_local(cOne, one48);

    sqr_fp_8x1w(uu, vu);
    mul_fp_8x1w(Zuu, cZ, uu);
    sqr_fp_8x1w(tv2, Zuu);
    add_fp_8x1w(tv2, tv2, Zuu);
    add_fp_8x1w(x1n, tv2, cOne);
    mul_fp_8x1w(x1n, x1n, cB);
    mul_fp_8x1w(x2n, Zuu, x1n);

    mul_fp_8x1w(xd, cMinusA, tv2);
    m_xd0 = is_zero_fp_8x1w(xd);
    select_fp_8x1w(xd, cZxA, xd, m_xd0);

    sqr_fp_8x1w(tv2, xd);
    mul_fp_8x1w(gxd, xd, tv2);
    mul_fp_8x1w(tv2, cA, tv2);
    sqr_fp_8x1w(gx1, x1n);
    add_fp_8x1w(gx1, gx1, tv2);
    mul_fp_8x1w(gx1, gx1, x1n);
    mul_fp_8x1w(tv2, cB, gxd);
    add_fp_8x1w(gx1, gx1, tv2);
    sqr_fp_8x1w(tv4, gxd);
    mul_fp_8x1w(tv2, gx1, gxd);
    mul_fp_8x1w(tv4, tv4, tv2);

    m_is_sqrt = recip_sqrt_fp_8x1w_local(y1, tv4);
    mul_fp_8x1w(y1, y1, tv2);
    mul_fp_8x1w(y2, y1, cSqrtMinusZZZ);
    mul_fp_8x1w(y2, y2, uu);
    mul_fp_8x1w(y2, y2, vu);

    select_fp_8x1w(xn, x1n, x2n, m_is_sqrt);
    select_fp_8x1w(y, y1, y2, m_is_sqrt);

    m_sgn_u = sgn0_fp_lsb_mask_8x(vu);
    m_sgn_y = sgn0_fp_lsb_mask_8x(y);
    cneg_fp_8x1w_local(y, y, m_sgn_u ^ m_sgn_y);

    mul_fp_8x1w(out->x, xn, xd);
    mul_fp_8x1w(out->y, y, gxd);
    copy_fp_8x1w_local(out->z, xd);
}

static const uint64_t isogeny_map_x_num_e1_8x[][NWORDS] = {
    {0xb6f3af00131cULL, 0x93fee28c4d18ULL, 0x19ae19fa2197ULL, 0x3f2885f1467fULL, 0xea34f2ffb304ULL, 0xffc0005423dcULL, 0xbef4d15b58d2ULL, 0x0913be200a20ULL},
    {0x85385cdbbd8bULL, 0xc7d966aa8989ULL, 0x233a3c79e43cULL, 0x1597e193f4cdULL, 0xef1e4d6623adULL, 0xd20d827b8637ULL, 0x84ad11b22deeULL, 0x07097bc59987ULL},
    {0x583a480b664bULL, 0x26e568c6a542ULL, 0xb5a6fc7169c0ULL, 0x5ba2ef314ed8ULL, 0x91c05102f0e7ULL, 0x7d2a00795b54ULL, 0x5524df6e9970ULL, 0x0784151ed760ULL},
    {0x212870f72741ULL, 0xbda43021494eULL, 0x4c3dab9be52fULL, 0x26f5577994e3ULL, 0xfee82aefbd60ULL, 0x28505289049dULL, 0x1aeb65dadd78ULL, 0x0e93d431ea01ULL},
    {0x774bd6a74d45ULL, 0x41bfb18590eeULL, 0xf4647ada1c8aULL, 0x0f1a8953b325ULL, 0x24211be4805cULL, 0x19ea7a8f104cULL, 0x2bf6169139d3ULL, 0x09f20ead8e53ULL},
    {0x93e2f43626b7ULL, 0xa1ccd7bd6dddULL, 0xf4bda5482c9aULL, 0x143245631883ULL, 0x94ccf77ec0dbULL, 0x0e56489f2e0aULL, 0x8929b0282d48ULL, 0x18f4bfcbb436ULL},
    {0xf0c953402dfdULL, 0x58ce4fe923c5ULL, 0xdf637a43ff69ULL, 0x2c390d3d2da5ULL, 0x5c98e1f9d70fULL, 0xa572b297d0dfULL, 0xe8feffd89869ULL, 0x1277ffc72f25ULL},
    {0xf0490f06a8a6ULL, 0x8030fd8179f4ULL, 0x641085f894a8ULL, 0x12da3054b18bULL, 0x7f6505880d65ULL, 0x60e400f1e2a5ULL, 0xd028bba074f2ULL, 0x08b76279f621ULL},
    {0x45ba78d5b00bULL, 0x1f186475e672ULL, 0x3bb48456ba9aULL, 0x7888bff6e6b3ULL, 0x85b9a30f86cbULL, 0xef55feeee215ULL, 0xa5ac05a69cdcULL, 0x09e699dd9adfULL},
    {0xc357bff57107ULL, 0x6b1a10b20de5ULL, 0xcd8d0a0db4aeULL, 0xe256bb67b3b3ULL, 0x56574e9db24fULL, 0x50fd41798ad4ULL, 0x63750443915fULL, 0x098c4bf7de8bULL},
    {0x617e7dd929c7ULL, 0x42537375e6b0ULL, 0x489efe6e37d4ULL, 0x1dafdeda137aULL, 0xd1ad3f767cebULL, 0x7f0fe1cfe4efULL, 0x821c4a51d866ULL, 0x054fdf4bbf1dULL},
    {0x2a50658d767bULL, 0xa257b3d572dbULL, 0xab478abf91faULL, 0xe969d6833764ULL, 0x70142a1009ebULL, 0xdb30be2f4641ULL, 0x715db14f01aaULL, 0x18ae6a856f40ULL}};

static const uint64_t isogeny_map_x_den_e1_8x[][NWORDS] = {
    {0xa077fdb0f945ULL, 0xefda13a0b962ULL, 0xc544a6a9740fULL, 0xc14d568c3ed6ULL, 0xc37b908b133eULL, 0x29599016b43fULL, 0x115f9c0b3ac9ULL, 0x0165aa6c93adULL},
    {0x9a3ba506c1d9ULL, 0x9465176a2327ULL, 0xf0ff92cfca0aULL, 0x3b294ab13755ULL, 0xda1c5070ae93ULL, 0x4cec2045116dULL, 0xf1ceed453092ULL, 0x083383d6ed81ULL},
    {0xc2a6449fecfcULL, 0xd37733f09885ULL, 0xc1424a2b54ccULL, 0x17da9ffd8738ULL, 0xa72732b3fafdULL, 0xe54b6812a0fbULL, 0x23e2ff364f36ULL, 0x0f29c13c6605ULL},
    {0xcc118278f041ULL, 0x2f3204fbe349ULL, 0x5150d487228fULL, 0xc9d325849adeULL, 0x2bd69c15c2dfULL, 0xbc417be443a9ULL, 0x440c1c2c7844ULL, 0x12025184f407ULL},
    {0x65ae6acb057bULL, 0x5140201f587fULL, 0xda491444ef32ULL, 0xfbf995e71270ULL, 0x066072436a42ULL, 0x0f186bb2ccdaULL, 0xc0157408904fULL, 0x13b93c63edf6ULL},
    {0x8622cd141920ULL, 0x3ecaddb4fb91ULL, 0xfb264a4c6442ULL, 0x0beb232927f7ULL, 0x4df6f83a3dc2ULL, 0xd780f38830f9ULL, 0xbbebaeedd424ULL, 0x06cc402dd594ULL},
    {0x761151b23f8fULL, 0x435719b3d41fULL, 0x2cb932a92465ULL, 0x64f436e888c6ULL, 0xa9a1f757c6e4ULL, 0x5b594c81df70ULL, 0x66066933a38dULL, 0x0c6f7f7237b4ULL},
    {0x08747876c8f7ULL, 0xf9cf80f0693cULL, 0xc12422c9850bULL, 0x8e9071dab950ULL, 0x62d61c7baf23ULL, 0xdad57c2389bcULL, 0xa122bc6be2d8ULL, 0x17916987aa14ULL},
    {0xff439c1316fdULL, 0x7571dfa71be3ULL, 0xcd819965243aULL, 0xc7f7f62962f5ULL, 0xaa9af394361cULL, 0xe1c227f432c6ULL, 0xbb34bbc2ee18ULL, 0x0c102cbac531ULL},
    {0x14c97bacbf07ULL, 0xb99192c09976ULL, 0x3fc361f86372ULL, 0x5b8c95fc1435ULL, 0x066c2a87492fULL, 0xbf698711ca2bULL, 0xe0e816178f5bULL, 0x12a6dcd7f0f4ULL}};

static const uint64_t isogeny_map_y_num_e1_8x[][NWORDS] = {
    {0x7ff3e2837267ULL, 0xb958a7672b56ULL, 0x73731d4d9e57ULL, 0xce028fea04bdULL, 0xa30a0b6cd3dfULL, 0x82692693cc31ULL, 0x03107d7b18a6ULL, 0x0d300744d42aULL},
    {0x555fa542493fULL, 0x4874f87899c2ULL, 0x608afe7f53ccULL, 0x5df0608b8f97ULL, 0x3832052b49c8ULL, 0x957dd5a414e0ULL, 0x4555706326a6ULL, 0x0a8dadd9c241ULL},
    {0x42922a5cf63aULL, 0x6e261e7d13d9ULL, 0x088d357e33e3ULL, 0xcf05a27c8456ULL, 0xbd1de7ba50f0ULL, 0x2f8c1fde0000ULL, 0x290583d0c753ULL, 0x13f70bf38bbfULL},
    {0xfd95bfafbdbbULL, 0x5e5417075c57ULL, 0x0b6d28a359a6ULL, 0x3983ceb4f636ULL, 0x9ff6f97e6d53ULL, 0x50192bf7afe1ULL, 0xa257b3468f45ULL, 0x0bb6cde49d8bULL},
    {0x62c7ff8a513fULL, 0x72cacefd590bULL, 0xa800314b4ce3ULL, 0x6bef32ce94b8ULL, 0x84a095713d5fULL, 0xb09821916ddfULL, 0x888d64eace4cULL, 0x0386213c651bULL},
    {0x0a31111bbcddULL, 0xda148982a531ULL, 0xd2e9a14ac0f5ULL, 0xf9ad9cc95423ULL, 0xc095283ee4a7ULL, 0x2e1c9107aa6eULL, 0x1793cf5b1f02ULL, 0x01fddf5aed88ULL},
    {0x72b0d7a7d950ULL, 0x83473a1965a5ULL, 0x7dbde25c2d81ULL, 0xc2fcebe7cb87ULL, 0xd36c769a89b0ULL, 0xe86e9efb05b2ULL, 0xde1fba12961bULL, 0x07eb1b29c1dfULL},
    {0x9572f7c4cd24ULL, 0x7679509193e0ULL, 0x51b5364e9290ULL, 0x8569467e68afULL, 0xa89439f5340fULL, 0x82e44d64a47dULL, 0x5a79f4fa9180ULL, 0x0ad52ba3e669ULL},
    {0x29844e0d5f54ULL, 0x516bb2339114ULL, 0x6e66d03f51a3ULL, 0x3d587e564053ULL, 0xd2a3a9a73482ULL, 0xf1ed5537fa86ULL, 0x7393a90ed5adULL, 0x149c9c326a5eULL},
    {0xbeb03c12921aULL, 0x0a274a17462bULL, 0xebeddc9af5faULL, 0x9a558ebde836ULL, 0xf8f11a4fae46ULL, 0x2b3cdc62649eULL, 0xdacb8100e165ULL, 0x1862bd62c291ULL},
    {0xb8ca89f12c26ULL, 0xa9b9ac4f05c9ULL, 0xfa2c0194160fULL, 0x6a643d5a6879ULL, 0x5bdd8846e19dULL, 0xaf3ff6bf1466ULL, 0x62e5bb1d0d53ULL, 0x12c7e1c3b289ULL},
    {0xbf900b8a3e17ULL, 0x1a9201c4b55eULL, 0x4df4fedc77ecULL, 0x1f07db10ea1aULL, 0xd15dc41a594dULL, 0x334a53910dfbULL, 0x71a4389547f2ULL, 0x02419f981658ULL},
    {0xaf000745fc20ULL, 0x1ea6d0f5b416ULL, 0x06528e563e9dULL, 0x7c763e17763aULL, 0x8ef0159ebbefULL, 0x1f96bb130145ULL, 0x24d28346fe42ULL, 0x0d2d7b829ce3ULL},
    {0x6bb538d64615ULL, 0x951d823a9309ULL, 0x4fa46f2a2619ULL, 0x8f66b3ea5951ULL, 0xe63704f7092fULL, 0x4cf2d9faf563ULL, 0xbf49724b136cULL, 0x046959cfcfd0ULL},
    {0x8d4b6e405346ULL, 0x2c02d58fea74ULL, 0x9b5991e9079cULL, 0x41064965946dULL, 0x31f1d2bbe1eeULL, 0x67a33f1ba067ULL, 0x0e5f07f897e2ULL, 0x101729091921ULL},
    {0xa6c17d985097ULL, 0x1264562a872aULL, 0x5002eecc5316ULL, 0x07afe37afff5ULL, 0x9078e5be6838ULL, 0xdb8acca85475ULL, 0x13b9c4b92d15ULL, 0x106d87d1b51dULL}};

static const uint64_t isogeny_map_y_den_e1_8x[][NWORDS] = {
    {0x359d47e52b1cULL, 0x10634d60eb6cULL, 0x5b7e18ef5f8aULL, 0xddfa71a0889dULL, 0x71dcc5fc1323ULL, 0xb70d5c69723eULL, 0x91f152f45700ULL, 0x0a8b981ee476ULL},
    {0x3c4f5535b9fbULL, 0x95dbd911616aULL, 0x65da6f5f0373ULL, 0xf25f4cc5e35cULL, 0xdffea3c62658ULL, 0x235607763e50ULL, 0xfe3e6a33dca5ULL, 0x0fadeff77b6bULL},
    {0xb66df470059cULL, 0xa3d367422be9ULL, 0x2a3724a2c159ULL, 0x115dbe7ad10cULL, 0x4a652ee5884dULL, 0xb8d81af4b663ULL, 0x9c4104fe8bb2ULL, 0x01c2a7a256feULL},
    {0xf8ef3b75a386ULL, 0x76c9073ff27bULL, 0x4e5f898b3674ULL, 0x24482e6b8c2fULL, 0xbbd6fe110806ULL, 0x7631448ac8e0ULL, 0xbfbd59b0c17fULL, 0x11037cd58b3dULL},
    {0x912ea267eec6ULL, 0x5fcdb70031c7ULL, 0xfdb11dbf6f1cULL, 0xd30d4fe3ba86ULL, 0x528fbee9a2a4ULL, 0x6aa9ad9a3caeULL, 0x94fbb1cce69bULL, 0x044393bb632dULL},
    {0xf6efeeb5c7e8ULL, 0xdd72bb55c66eULL, 0x981d9824c289ULL, 0x71b1a4d2f119ULL, 0xc1aafb0919ccULL, 0xd942a628104fULL, 0x72d40e49df01ULL, 0x096c3a097732ULL},
    {0x11eb5fadeff4ULL, 0x885728f09abcULL, 0x734c32dca50aULL, 0xfb1fa3721569ULL, 0x6271ea6506b3ULL, 0x99ce728ec4b7ULL, 0xb6edd466a755ULL, 0x0c81d4645f4cULL},
    {0xf10e5b8be45bULL, 0xb1e879304199ULL, 0xe4ffda64e495ULL, 0xcb353efe9b33ULL, 0xfb24aa6424c6ULL, 0x0a2374659e9eULL, 0x7406f08d3368ULL, 0x0d3378023e4cULL},
    {0xae92ec74d3a5ULL, 0x9fac34977eb4ULL, 0x7687c341b4aaULL, 0x5be603899e90ULL, 0xd9cca75cbdebULL, 0xa96bfa9303bfULL, 0xfdb5564c2935ULL, 0x0ef3c33371e2ULL},
    {0x1fd449f6ac2eULL, 0xb9357a307ee9ULL, 0x1380e5d5bd5cULL, 0x773a8ca5196bULL, 0xa172174ed023ULL, 0xa776aeadd0fdULL, 0x7cff6cb95e0fULL, 0x0d22d5a40cecULL},
    {0xe09285fd8519ULL, 0x3017897bf727ULL, 0x94aedc9d55a8ULL, 0x7549d8bd0578ULL, 0x19613d90d8f8ULL, 0xeb5b490a1784ULL, 0xc49efce95ebdULL, 0x0467ffaef23fULL},
    {0x9e6a7c385f1bULL, 0xeac01c03c176ULL, 0xe3b579bc930dULL, 0x5461c75a23edULL, 0x829e5c230c45ULL, 0x772a53cd6e20ULL, 0x7bff828e0f1eULL, 0x116aefa74912ULL},
    {0x10bf2744c10aULL, 0x3a6a3154101cULL, 0xf602bbf18d05ULL, 0xa0ecf39ef026ULL, 0x9d4996dc5153ULL, 0xd5bd08d3fc00ULL, 0xd73cb9000209ULL, 0x189e5fe4470cULL},
    {0x546ca1575ed2ULL, 0x1d081b557ebdULL, 0xca21e47d5a98ULL, 0x57b2b625b6d4ULL, 0xba04228520ccULL, 0xc2107ff3b0a1ULL, 0x81d698738983ULL, 0x13dddbc4799dULL},
    {0x9f2e39834935ULL, 0xbdb05c210931ULL, 0x6493039e952cULL, 0x55ba77a9a2f7ULL, 0xe3dfc6086467ULL, 0x7d78742efd04ULL, 0x5e0efb95832eULL, 0x0ef9c24eccafULL}};

static void map_fp_times_Zz_8x(fp_8x1w map[], const uint64_t coeff[][NWORDS],
                               const fp_8x1w Zz_powers[], size_t n)
{
    fp_8x1w c;

    while (n--)
    {
        set_const_fp_from_vec384_8x1w_local(c, coeff[n]);
        mul_fp_8x1w(map[n], c, Zz_powers[n]);
    }
}

static void map_fp_horner_8x(fp_8x1w acc, const fp_8x1w x, const fp_8x1w map[], size_t n)
{
    while (n--)
    {
        mul_fp_8x1w(acc, acc, x);
        add_fp_8x1w(acc, acc, map[n]);
    }
}

void map_to_isogenous_e1_pointe1_v8x(pointe1_8x *out, const vec384 u[8])
{
    map_to_isogenous_e1_pointe1_v8x_impl(out, u);
}

void map_to_isogenous_e1_pair_pointe1_v8x(pointe1_8x *out0, pointe1_8x *out1,
                                          const vec384 u0[8], const vec384 u1[8])
{
    map_to_isogenous_e1_pointe1_v8x_impl(out0, u0);
    map_to_isogenous_e1_pointe1_v8x_impl(out1, u1);
}

void isogeny_map_to_e1_pointe1_v8x(pointe1_8x *out, const pointe1_8x *in)
{
    fp_8x1w Zz_powers[15], map[15], xn, xd, yn, yd, c;
    size_t i;

    sqr_fp_8x1w(Zz_powers[14], in->z);
    for (i = 14; i > 0; i--)
        mul_fp_8x1w(Zz_powers[i - 1], Zz_powers[i], Zz_powers[14]);

    map_fp_times_Zz_8x(map, isogeny_map_x_num_e1_8x, Zz_powers + 4, 11);
    set_const_fp_from_vec384_8x1w_local(c, isogeny_map_x_num_e1_8x[11]);
    mul_fp_8x1w(xn, in->x, c);
    add_fp_8x1w(xn, xn, map[10]);
    map_fp_horner_8x(xn, in->x, map, 10);

    map_fp_times_Zz_8x(map, isogeny_map_x_den_e1_8x, Zz_powers + 5, 10);
    add_fp_8x1w(xd, in->x, map[9]);
    map_fp_horner_8x(xd, in->x, map, 9);
    mul_fp_8x1w(xd, xd, Zz_powers[14]);

    map_fp_times_Zz_8x(map, isogeny_map_y_num_e1_8x, Zz_powers, 15);
    set_const_fp_from_vec384_8x1w_local(c, isogeny_map_y_num_e1_8x[15]);
    mul_fp_8x1w(yn, in->x, c);
    add_fp_8x1w(yn, yn, map[14]);
    map_fp_horner_8x(yn, in->x, map, 14);
    mul_fp_8x1w(yn, yn, in->y);

    map_fp_times_Zz_8x(map, isogeny_map_y_den_e1_8x, Zz_powers, 15);
    add_fp_8x1w(yd, in->x, map[14]);
    map_fp_horner_8x(yd, in->x, map, 14);
    mul_fp_8x1w(Zz_powers[14], Zz_powers[14], in->z);
    mul_fp_8x1w(yd, yd, Zz_powers[14]);

    mul_fp_8x1w(out->z, xd, yd);
    mul_fp_8x1w(out->x, xn, yd);
    mul_fp_8x1w(out->x, out->x, out->z);
    sqr_fp_8x1w(out->y, out->z);
    mul_fp_8x1w(out->y, out->y, xd);
    mul_fp_8x1w(out->y, out->y, yn);
}

void clear_cofactor_g1_pointe1_v8x(pointe1_8x *out, const pointe1_8x *in)
{
    pointe1_8x t;

    pointe1_v8x_times_minus_z(&t, in);
    pointe1_v8x_dadd(out, &t, in);
}

static limb_t get_wval_local(const byte *d, size_t off, size_t bits)
{
    size_t top = off + bits - 1;
    limb_t ret;

    ret = ((limb_t)d[top / 8] << 8) | d[off / 8];
    return ret >> (off % 8);
}

static limb_t booth_encode_local(limb_t wval, size_t sz)
{
    limb_t mask = 0 - (wval >> sz);
    wval = (wval + 1) >> 1;
    wval = (wval ^ mask) - mask;
    return wval;
}

#ifndef POINTE1_8X_WBITS
#define POINTE1_8X_WBITS WINDOWSIZEGLV
#endif
#define POINTE1_8X_WMASK ((1u << POINTE1_8X_WBITS) - 1u)
#define POINTE1_8X_WTABLE (1u << (POINTE1_8X_WBITS - 1))

static inline uint32_t ct_eq_u8_bit_local(uint8_t a, uint8_t b)
{
    uint32_t x = (uint32_t)(uint8_t)(a ^ b);
    return ((x - 1u) >> 31) & 1u;
}

static mask8_t mask_eq_u8_local(const uint8_t v[8], uint8_t target)
{
    mask8_t m = 0;
    int lane;
    for (lane = 0; lane < 8; lane++)
    {
        mask8_t lane_mask = (mask8_t)(1u << lane);
        m |= (mask8_t)(lane_mask & (mask8_t)(0u - ct_eq_u8_bit_local(v[lane], target)));
    }
    return m;
}

static mask8_t pointe1_v8x_gather_booth_w5(pointe1_8x *out,
                                           const pointe1_8x table[POINTE1_8X_WTABLE],
                                           const limb_t booth_idx[8])
{
    uint8_t abs_idx[8];
    pointe1_8x neg;
    mask8_t sign_mask = 0;
    int lane, i;

    for (lane = 0; lane < 8; lane++)
    {
        abs_idx[lane] = (uint8_t)(booth_idx[lane] & POINTE1_8X_WMASK);
        sign_mask |= (mask8_t)((1u << lane) & (0u - ((booth_idx[lane] >> POINTE1_8X_WBITS) & 1u)));
    }

    *out = table[0];
    for (i = 2; i <= POINTE1_8X_WTABLE; i++)
    {
        mask8_t m = mask_eq_u8_local(abs_idx, (uint8_t)i);
        select_pointe1_8x(out, &table[i - 1], out, m);
    }

    pointe1_v8x_neg_y(&neg, out);
    select_pointe1_8x(out, &neg, out, sign_mask);

    return mask_eq_u8_local(abs_idx, 0);
}

static void pointe1_v8x_precompute_w5(pointe1_8x row[POINTE1_8X_WTABLE], const pointe1_8x *point)
{
    size_t i, j;

    row[0] = *point;
    pointe1_v8x_double(&row[1], point);
    for (i = 2, j = 1; i < POINTE1_8X_WTABLE; i += 2, j++)
    {
        pointe1_v8x_add(&row[i], &row[j], &row[j - 1]);
        pointe1_v8x_double(&row[i + 1], &row[j]);
    }
}

void pointe1_v8x_mult_w5(pointe1_8x *ret, const pointe1_8x *point,
                         const byte *scalars[8], size_t bits)
{
    static const byte zero_scalar[32] = {0};
    limb_t booth[8];
    limb_t wmask;
    size_t j, window;
    pointe1_8x sum, row;
    pointe1_8x table[POINTE1_8X_WTABLE];
    mask8_t ret_is_inf, row_is_inf, sum_is_inf;
    int lane, i;

    if (bits == 0)
    {
        *ret = *point;
        for (i = 0; i < NWORDS; i++)
            ret->z[i] = _mm512_setzero_si512();
        return;
    }

    pointe1_v8x_precompute_w5(table, point);

    window = bits % POINTE1_8X_WBITS;
    wmask = ((limb_t)1 << (window + 1)) - 1;
    bits -= window;
    for (lane = 0; lane < 8; lane++)
    {
        const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
        limb_t w = bits ? get_wval_local(s, bits - 1, window + 1)
                        : ((limb_t)s[0] << 1);
        booth[lane] = booth_encode_local(w & wmask, POINTE1_8X_WBITS);
    }
    ret_is_inf = pointe1_v8x_gather_booth_w5(ret, table, booth);

    while (bits > 0)
    {
        for (j = 0; j < POINTE1_8X_WBITS; j++)
            pointe1_v8x_double(ret, ret);

        window = POINTE1_8X_WBITS;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        for (lane = 0; lane < 8; lane++)
        {
            const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
            limb_t w = bits ? get_wval_local(s, bits - 1, window + 1)
                            : ((limb_t)s[0] << 1);
            booth[lane] = booth_encode_local(w & wmask, POINTE1_8X_WBITS);
        }

        row_is_inf = pointe1_v8x_gather_booth_w5(&row, table, booth);
        pointe1_v8x_dadd(&sum, ret, &row);
        {
            mask8_t ret_was_inf = ret_is_inf;
            mask8_t row_was_inf = row_is_inf;
            mask8_t both_non_inf = (mask8_t)(~(ret_was_inf | row_was_inf));

            select_pointe1_8x(ret, &sum, ret, both_non_inf);
            sum_is_inf = pointe1_v8x_is_inf_mask(ret);
            select_pointe1_8x(ret, &row, ret, (mask8_t)(ret_was_inf & ~row_was_inf));
            ret_is_inf = (mask8_t)((ret_was_inf & row_was_inf) | (both_non_inf & sum_is_inf));
        }
    }

    for (i = 0; i < NWORDS; i++)
        ret->z[i] = _mm512_mask_mov_epi64(ret->z[i], ret_is_inf, _mm512_setzero_si512());
}
