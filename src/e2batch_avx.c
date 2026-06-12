#include "batch_avx.h"
#include "../src_blst/sqrt-addchain.h"
#include "fp2_8x1_core.h"

typedef __mmask8 mask8_t;

static void map_to_isogenous_e2_pointe2_v8x_impl(pointe2_8x *out, const vec384x u[8]);
static void map_to_isogenous_e2_pointe2_v8x_fp2_impl(pointe2_8x *out, const fp2_8x1x1w u);
static void blstp2_affine_to_vec8x_lane(pointe2_affine_8x *r, const blst_p2_affine *in, int lane);
static void blstp2_affine_to_proj_vec8x_lane(pointe2_8x *r, const blst_p2_affine *in, int lane);
static inline void fp2_8x1x1w_lane_to_vec384x_local(vec384x out, const fp2_8x1x1w in, int lane);
extern limb_t sgn0_pty_mont_384x(const vec384x a, const vec384 p, limb_t n0);

void blstp2_8x_to_vec8x(pointe2_8x *r, const blst_p2_8x *in)
{
    const blst_p2 *src = *in;
    __m512i x064[SWORDS], x164[SWORDS], y064[SWORDS], y164[SWORDS], z064[SWORDS], z164[SWORDS];
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        x064[i] = VSET(src[7].x.fp[0].l[i], src[6].x.fp[0].l[i], src[5].x.fp[0].l[i], src[4].x.fp[0].l[i],
                       src[3].x.fp[0].l[i], src[2].x.fp[0].l[i], src[1].x.fp[0].l[i], src[0].x.fp[0].l[i]);
        x164[i] = VSET(src[7].x.fp[1].l[i], src[6].x.fp[1].l[i], src[5].x.fp[1].l[i], src[4].x.fp[1].l[i],
                       src[3].x.fp[1].l[i], src[2].x.fp[1].l[i], src[1].x.fp[1].l[i], src[0].x.fp[1].l[i]);
        y064[i] = VSET(src[7].y.fp[0].l[i], src[6].y.fp[0].l[i], src[5].y.fp[0].l[i], src[4].y.fp[0].l[i],
                       src[3].y.fp[0].l[i], src[2].y.fp[0].l[i], src[1].y.fp[0].l[i], src[0].y.fp[0].l[i]);
        y164[i] = VSET(src[7].y.fp[1].l[i], src[6].y.fp[1].l[i], src[5].y.fp[1].l[i], src[4].y.fp[1].l[i],
                       src[3].y.fp[1].l[i], src[2].y.fp[1].l[i], src[1].y.fp[1].l[i], src[0].y.fp[1].l[i]);
        z064[i] = VSET(src[7].z.fp[0].l[i], src[6].z.fp[0].l[i], src[5].z.fp[0].l[i], src[4].z.fp[0].l[i],
                       src[3].z.fp[0].l[i], src[2].z.fp[0].l[i], src[1].z.fp[0].l[i], src[0].z.fp[0].l[i]);
        z164[i] = VSET(src[7].z.fp[1].l[i], src[6].z.fp[1].l[i], src[5].z.fp[1].l[i], src[4].z.fp[1].l[i],
                       src[3].z.fp[1].l[i], src[2].z.fp[1].l[i], src[1].z.fp[1].l[i], src[0].z.fp[1].l[i]);
    }

    conv_64to48_fp_8x1w(r->x[0], x064);
    conv_64to48_fp_8x1w(r->x[1], x164);
    conv_64to48_fp_8x1w(r->y[0], y064);
    conv_64to48_fp_8x1w(r->y[1], y164);
    conv_64to48_fp_8x1w(r->z[0], z064);
    conv_64to48_fp_8x1w(r->z[1], z164);
}

void vec8x_to_blstp2_8x(blst_p2_8x *out, const pointe2_8x *in)
{
    __m512i x064[SWORDS], x164[SWORDS], y064[SWORDS], y164[SWORDS], z064[SWORDS], z164[SWORDS];
    uint64_t tmp[8];
    blst_p2 *dst = *out;
    int i;

    conv_48to64_fp_8x1w(x064, in->x[0]);
    conv_48to64_fp_8x1w(x164, in->x[1]);
    conv_48to64_fp_8x1w(y064, in->y[0]);
    conv_48to64_fp_8x1w(y164, in->y[1]);
    conv_48to64_fp_8x1w(z064, in->z[0]);
    conv_48to64_fp_8x1w(z164, in->z[1]);

    for (i = 0; i < SWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, x064[i]);
        dst[0].x.fp[0].l[i] = tmp[0]; dst[1].x.fp[0].l[i] = tmp[1];
        dst[2].x.fp[0].l[i] = tmp[2]; dst[3].x.fp[0].l[i] = tmp[3];
        dst[4].x.fp[0].l[i] = tmp[4]; dst[5].x.fp[0].l[i] = tmp[5];
        dst[6].x.fp[0].l[i] = tmp[6]; dst[7].x.fp[0].l[i] = tmp[7];
        _mm512_storeu_si512((void *)tmp, x164[i]);
        dst[0].x.fp[1].l[i] = tmp[0]; dst[1].x.fp[1].l[i] = tmp[1];
        dst[2].x.fp[1].l[i] = tmp[2]; dst[3].x.fp[1].l[i] = tmp[3];
        dst[4].x.fp[1].l[i] = tmp[4]; dst[5].x.fp[1].l[i] = tmp[5];
        dst[6].x.fp[1].l[i] = tmp[6]; dst[7].x.fp[1].l[i] = tmp[7];

        _mm512_storeu_si512((void *)tmp, y064[i]);
        dst[0].y.fp[0].l[i] = tmp[0]; dst[1].y.fp[0].l[i] = tmp[1];
        dst[2].y.fp[0].l[i] = tmp[2]; dst[3].y.fp[0].l[i] = tmp[3];
        dst[4].y.fp[0].l[i] = tmp[4]; dst[5].y.fp[0].l[i] = tmp[5];
        dst[6].y.fp[0].l[i] = tmp[6]; dst[7].y.fp[0].l[i] = tmp[7];
        _mm512_storeu_si512((void *)tmp, y164[i]);
        dst[0].y.fp[1].l[i] = tmp[0]; dst[1].y.fp[1].l[i] = tmp[1];
        dst[2].y.fp[1].l[i] = tmp[2]; dst[3].y.fp[1].l[i] = tmp[3];
        dst[4].y.fp[1].l[i] = tmp[4]; dst[5].y.fp[1].l[i] = tmp[5];
        dst[6].y.fp[1].l[i] = tmp[6]; dst[7].y.fp[1].l[i] = tmp[7];

        _mm512_storeu_si512((void *)tmp, z064[i]);
        dst[0].z.fp[0].l[i] = tmp[0]; dst[1].z.fp[0].l[i] = tmp[1];
        dst[2].z.fp[0].l[i] = tmp[2]; dst[3].z.fp[0].l[i] = tmp[3];
        dst[4].z.fp[0].l[i] = tmp[4]; dst[5].z.fp[0].l[i] = tmp[5];
        dst[6].z.fp[0].l[i] = tmp[6]; dst[7].z.fp[0].l[i] = tmp[7];
        _mm512_storeu_si512((void *)tmp, z164[i]);
        dst[0].z.fp[1].l[i] = tmp[0]; dst[1].z.fp[1].l[i] = tmp[1];
        dst[2].z.fp[1].l[i] = tmp[2]; dst[3].z.fp[1].l[i] = tmp[3];
        dst[4].z.fp[1].l[i] = tmp[4]; dst[5].z.fp[1].l[i] = tmp[5];
        dst[6].z.fp[1].l[i] = tmp[6]; dst[7].z.fp[1].l[i] = tmp[7];
    }
}

void pointe2_8x_lane_to_2x2x2w(pointe2_2x2x2w *out, const pointe2_8x *in, int lane)
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(*out));
    get_channel_8x1w(active, in->x[0], lane);
    set_channel_4x2w(out->xy, active, 4);
    get_channel_8x1w(active, in->x[1], lane);
    set_channel_4x2w(out->xy, active, 6);
    get_channel_8x1w(active, in->y[0], lane);
    set_channel_4x2w(out->xy, active, 0);
    get_channel_8x1w(active, in->y[1], lane);
    set_channel_4x2w(out->xy, active, 2);
    get_channel_8x1w(active, in->z[0], lane);
    set_channel_4x2w(out->zz, active, 4);
    set_channel_4x2w(out->zz, active, 0);
    get_channel_8x1w(active, in->z[1], lane);
    set_channel_4x2w(out->zz, active, 6);
    set_channel_4x2w(out->zz, active, 2);
}

static void pointe2_8x_split_to_two_4x_local(pointe2_4x *out0, pointe2_4x *out1,
                                             const pointe2_8x *in)
{
    uint64_t re[8], im[8];

    for (int i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)re, in->x[0][i]);
        _mm512_storeu_si512((void *)im, in->x[1][i]);
        out0->x[i] = VSET(im[3], re[3], im[2], re[2],
                          im[1], re[1], im[0], re[0]);
        out1->x[i] = VSET(im[7], re[7], im[6], re[6],
                          im[5], re[5], im[4], re[4]);

        _mm512_storeu_si512((void *)re, in->y[0][i]);
        _mm512_storeu_si512((void *)im, in->y[1][i]);
        out0->y[i] = VSET(im[3], re[3], im[2], re[2],
                          im[1], re[1], im[0], re[0]);
        out1->y[i] = VSET(im[7], re[7], im[6], re[6],
                          im[5], re[5], im[4], re[4]);

        _mm512_storeu_si512((void *)re, in->z[0][i]);
        _mm512_storeu_si512((void *)im, in->z[1][i]);
        out0->z[i] = VSET(im[3], re[3], im[2], re[2],
                          im[1], re[1], im[0], re[0]);
        out1->z[i] = VSET(im[7], re[7], im[6], re[6],
                          im[5], re[5], im[4], re[4]);
    }
}

static void pointe2_4x_pair_to_2x_local(pointe2_2x *out, const pointe2_4x *in, int pair)
{
    uint64_t active[NWORDS];

    vec_zero(out, sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
    {
        const int src = 2 * pair + lane;
        const int yre = 2 * lane;
        const int yim = yre + 1;
        const int xre = 4 + 2 * lane;
        const int xim = xre + 1;
        const int sre = 2 * src;
        const int sim = sre + 1;

        get_channel_8x1w(active, in->y, sre);
        set_channel_8x1w(out->xy, active, yre);
        get_channel_8x1w(active, in->y, sim);
        set_channel_8x1w(out->xy, active, yim);
        get_channel_8x1w(active, in->x, sre);
        set_channel_8x1w(out->xy, active, xre);
        get_channel_8x1w(active, in->x, sim);
        set_channel_8x1w(out->xy, active, xim);

        get_channel_8x1w(active, in->z, sre);
        set_channel_8x1w(out->zz, active, yre);
        set_channel_8x1w(out->zz, active, xre);
        get_channel_8x1w(active, in->z, sim);
        set_channel_8x1w(out->zz, active, yim);
        set_channel_8x1w(out->zz, active, xim);
    }
}

static void pointe2_2x_lane_to_2x2x2w_local(pointe2_2x2x2w *out, const pointe2_2x *in, int lane)
{
    uint64_t active[NWORDS];
    const int yre = 2 * lane;
    const int yim = yre + 1;
    const int xre = 4 + 2 * lane;
    const int xim = xre + 1;

    vec_zero(out, sizeof(*out));
    get_channel_8x1w(active, in->xy, xre);
    set_channel_4x2w(out->xy, active, 4);
    get_channel_8x1w(active, in->xy, xim);
    set_channel_4x2w(out->xy, active, 6);
    get_channel_8x1w(active, in->xy, yre);
    set_channel_4x2w(out->xy, active, 0);
    get_channel_8x1w(active, in->xy, yim);
    set_channel_4x2w(out->xy, active, 2);
    get_channel_8x1w(active, in->zz, xre);
    set_channel_4x2w(out->zz, active, 4);
    set_channel_4x2w(out->zz, active, 0);
    get_channel_8x1w(active, in->zz, xim);
    set_channel_4x2w(out->zz, active, 6);
    set_channel_4x2w(out->zz, active, 2);
}

void pointe2_8x_reduce_421_to_p2(blst_p2 *out, const pointe2_8x *in)
{
    pointe2_4x lo4, hi4, sum4;
    pointe2_2x lo2, hi2, sum2;
    pointe2_2x2x2w lo1, hi1, sum1;

    pointe2_8x_split_to_two_4x_local(&lo4, &hi4, in);
    pointe2_dadd_4x(&sum4, &lo4, &hi4);

    pointe2_4x_pair_to_2x_local(&lo2, &sum4, 0);
    pointe2_4x_pair_to_2x_local(&hi2, &sum4, 1);
    pointe2_dadd_2x(&sum2, &lo2, &hi2);

    pointe2_2x_lane_to_2x2x2w_local(&lo1, &sum2, 0);
    pointe2_2x_lane_to_2x2x2w_local(&hi1, &sum2, 1);
    pointe2_dadd_v3(&sum1, &lo1, &hi1);
    vec2x2x2_to_p2(out, sum1.xy, sum1.zz);
}

static void blstp2_affines_to_vec8x(pointe2_affine_8x *r, const blst_p2_affine in[8])
{
    uint64_t x0_active[8][NWORDS], x1_active[8][NWORDS];
    uint64_t y0_active[8][NWORDS], y1_active[8][NWORDS];
    int i, j;

    for (i = 0; i < 8; i++)
    {
        conv_u64_mont48_to_active_mpi(x0_active[i], in[i].x.fp[0].l);
        conv_u64_mont48_to_active_mpi(x1_active[i], in[i].x.fp[1].l);
        conv_u64_mont48_to_active_mpi(y0_active[i], in[i].y.fp[0].l);
        conv_u64_mont48_to_active_mpi(y1_active[i], in[i].y.fp[1].l);
    }

    for (j = 0; j < NWORDS; j++)
    {
        r->x[0][j] = VSET(x0_active[7][j], x0_active[6][j], x0_active[5][j], x0_active[4][j],
                          x0_active[3][j], x0_active[2][j], x0_active[1][j], x0_active[0][j]);
        r->x[1][j] = VSET(x1_active[7][j], x1_active[6][j], x1_active[5][j], x1_active[4][j],
                          x1_active[3][j], x1_active[2][j], x1_active[1][j], x1_active[0][j]);
        r->y[0][j] = VSET(y0_active[7][j], y0_active[6][j], y0_active[5][j], y0_active[4][j],
                          y0_active[3][j], y0_active[2][j], y0_active[1][j], y0_active[0][j]);
        r->y[1][j] = VSET(y1_active[7][j], y1_active[6][j], y1_active[5][j], y1_active[4][j],
                          y1_active[3][j], y1_active[2][j], y1_active[1][j], y1_active[0][j]);
    }
}

void blstp2_affines_to_vec8x_n(pointe2_affine_8x *r, const blst_p2_affine *in, size_t n)
{
    size_t i;

    vec_zero(r, sizeof(*r));
    for (i = 0; i < n && i < 8; i++)
        blstp2_affine_to_vec8x_lane(r, in + i, (int)i);
}

static void blstp2_affines_to_proj_vec8x(pointe2_8x *r, const blst_p2_affine in[8])
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    uint64_t x0_active[8][NWORDS], x1_active[8][NWORDS];
    uint64_t y0_active[8][NWORDS], y1_active[8][NWORDS];
    uint64_t z0_active[8][NWORDS], z1_active[8][NWORDS];
    int i, j;

    for (i = 0; i < 8; i++)
    {
        int is_inf = vec_is_zero(&in[i].x, sizeof(in[i].x)) && vec_is_zero(&in[i].y, sizeof(in[i].y));

        conv_u64_mont48_to_active_mpi(x0_active[i], in[i].x.fp[0].l);
        conv_u64_mont48_to_active_mpi(x1_active[i], in[i].x.fp[1].l);
        conv_u64_mont48_to_active_mpi(y0_active[i], in[i].y.fp[0].l);
        conv_u64_mont48_to_active_mpi(y1_active[i], in[i].y.fp[1].l);

        if (is_inf)
            vec_zero(z0_active[i], sizeof(z0_active[i]));
        else
            vec_copy(z0_active[i], one48, sizeof(z0_active[i]));
        vec_zero(z1_active[i], sizeof(z1_active[i]));
    }

    for (j = 0; j < NWORDS; j++)
    {
        r->x[0][j] = VSET(x0_active[7][j], x0_active[6][j], x0_active[5][j], x0_active[4][j],
                          x0_active[3][j], x0_active[2][j], x0_active[1][j], x0_active[0][j]);
        r->x[1][j] = VSET(x1_active[7][j], x1_active[6][j], x1_active[5][j], x1_active[4][j],
                          x1_active[3][j], x1_active[2][j], x1_active[1][j], x1_active[0][j]);
        r->y[0][j] = VSET(y0_active[7][j], y0_active[6][j], y0_active[5][j], y0_active[4][j],
                          y0_active[3][j], y0_active[2][j], y0_active[1][j], y0_active[0][j]);
        r->y[1][j] = VSET(y1_active[7][j], y1_active[6][j], y1_active[5][j], y1_active[4][j],
                          y1_active[3][j], y1_active[2][j], y1_active[1][j], y1_active[0][j]);
        r->z[0][j] = VSET(z0_active[7][j], z0_active[6][j], z0_active[5][j], z0_active[4][j],
                          z0_active[3][j], z0_active[2][j], z0_active[1][j], z0_active[0][j]);
        r->z[1][j] = VSET(z1_active[7][j], z1_active[6][j], z1_active[5][j], z1_active[4][j],
                          z1_active[3][j], z1_active[2][j], z1_active[1][j], z1_active[0][j]);
    }
}

void blstp2_affines_to_proj_vec8x_n(pointe2_8x *r, const blst_p2_affine *in, size_t n)
{
    size_t i;

    vec_zero(r, sizeof(*r));
    for (i = 0; i < n && i < 8; i++)
        blstp2_affine_to_proj_vec8x_lane(r, in + i, (int)i);
}

static void blstp2_affine_to_vec8x_lane(pointe2_affine_8x *r, const blst_p2_affine *in, int lane)
{
    uint64_t active[NWORDS];
    uint64_t tmp[8];
    int i;

    conv_u64_mont48_to_active_mpi(active, in->x.fp[0].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->x[0][i]);
        tmp[lane] = active[i];
        r->x[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->x.fp[1].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->x[1][i]);
        tmp[lane] = active[i];
        r->x[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }

    conv_u64_mont48_to_active_mpi(active, in->y.fp[0].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->y[0][i]);
        tmp[lane] = active[i];
        r->y[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->y.fp[1].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->y[1][i]);
        tmp[lane] = active[i];
        r->y[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
}

static void blstp2_affine_to_proj_vec8x_lane(pointe2_8x *r, const blst_p2_affine *in, int lane)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    uint64_t active[NWORDS];
    uint64_t tmp[8];
    int is_inf = vec_is_zero(&in->x, sizeof(in->x)) && vec_is_zero(&in->y, sizeof(in->y));
    int i;

    conv_u64_mont48_to_active_mpi(active, in->x.fp[0].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->x[0][i]);
        tmp[lane] = active[i];
        r->x[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->x.fp[1].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->x[1][i]);
        tmp[lane] = active[i];
        r->x[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }

    conv_u64_mont48_to_active_mpi(active, in->y.fp[0].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->y[0][i]);
        tmp[lane] = active[i];
        r->y[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->y.fp[1].l);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->y[1][i]);
        tmp[lane] = active[i];
        r->y[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }

    if (is_inf)
        vec_zero(active, sizeof(active));
    else
        vec_copy(active, one48, sizeof(active));
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->z[0][i]);
        tmp[lane] = active[i];
        r->z[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    vec_zero(active, sizeof(active));
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, r->z[1][i]);
        tmp[lane] = active[i];
        r->z[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
}

static inline void pointe2_8x_zero(pointe2_8x *p)
{
    vec_zero(p, sizeof(*p));
}

static inline void pointe2_affine_8x_zero(pointe2_affine_8x *p)
{
    vec_zero(p, sizeof(*p));
}

static void pointe2_8x_copy_lane(pointe2_8x *dst, int dst_lane, const pointe2_8x *src, int src_lane)
{
    uint64_t src_tmp[8], dst_tmp[8];
    int i;

    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)src_tmp, src->x[0][i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->x[0][i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->x[0][i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                            dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);

        _mm512_storeu_si512((void *)src_tmp, src->x[1][i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->x[1][i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->x[1][i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                            dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);

        _mm512_storeu_si512((void *)src_tmp, src->y[0][i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->y[0][i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->y[0][i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                            dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);

        _mm512_storeu_si512((void *)src_tmp, src->y[1][i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->y[1][i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->y[1][i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                            dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);

        _mm512_storeu_si512((void *)src_tmp, src->z[0][i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->z[0][i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->z[0][i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                            dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);

        _mm512_storeu_si512((void *)src_tmp, src->z[1][i]);
        _mm512_storeu_si512((void *)dst_tmp, dst->z[1][i]);
        dst_tmp[dst_lane] = src_tmp[src_lane];
        dst->z[1][i] = VSET(dst_tmp[7], dst_tmp[6], dst_tmp[5], dst_tmp[4],
                            dst_tmp[3], dst_tmp[2], dst_tmp[1], dst_tmp[0]);
    }
}

static void pointon_e23_to_pointe2_8x_lane(pointe2_8x *out, const POINTonE23 *in, int lane)
{
    uint64_t active[NWORDS];
    uint64_t tmp[8];
    int i;

    conv_u64_mont48_to_active_mpi(active, in->X[0]);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, out->x[0][i]);
        tmp[lane] = active[i];
        out->x[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->X[1]);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, out->x[1][i]);
        tmp[lane] = active[i];
        out->x[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }

    conv_u64_mont48_to_active_mpi(active, in->Y[0]);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, out->y[0][i]);
        tmp[lane] = active[i];
        out->y[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->Y[1]);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, out->y[1][i]);
        tmp[lane] = active[i];
        out->y[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }

    conv_u64_mont48_to_active_mpi(active, in->Z[0]);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, out->z[0][i]);
        tmp[lane] = active[i];
        out->z[0][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
    conv_u64_mont48_to_active_mpi(active, in->Z[1]);
    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, out->z[1][i]);
        tmp[lane] = active[i];
        out->z[1][i] = VSET(tmp[7], tmp[6], tmp[5], tmp[4], tmp[3], tmp[2], tmp[1], tmp[0]);
    }
}

void map_to_isogenous_e2_pointe2_v8x(pointe2_8x *out, const vec384x u[8])
{
    map_to_isogenous_e2_pointe2_v8x_impl(out, u);
}

void map_to_isogenous_e2_pair_pointe2_v8x(pointe2_8x *out0, pointe2_8x *out1,
                                          const vec384x u0[8], const vec384x u1[8])
{
    map_to_isogenous_e2_pointe2_v8x_impl(out0, u0);
    map_to_isogenous_e2_pointe2_v8x_impl(out1, u1);
}

void map_to_isogenous_e2_pointe2_v8x_fp2(pointe2_8x *out, const fp2_8x1x1w u)
{
    map_to_isogenous_e2_pointe2_v8x_fp2_impl(out, u);
}

void map_to_isogenous_e2_pair_pointe2_v8x_fp2(pointe2_8x *out0, pointe2_8x *out1,
                                              const fp2_8x1x1w u0, const fp2_8x1x1w u1)
{
    map_to_isogenous_e2_pointe2_v8x_fp2_impl(out0, u0);
    map_to_isogenous_e2_pointe2_v8x_fp2_impl(out1, u1);
}

static inline void copy_fp_8x1w(fp_8x1w r, const fp_8x1w a)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        r[i] = a[i];
}

static inline void copy_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
    copy_fp_8x1w(r[0], a[0]);
    copy_fp_8x1w(r[1], a[1]);
}

static inline void set_const_fp_8x1w(fp_8x1w r, const uint64_t c[NWORDS])
{
    int i;
    for (i = 0; i < NWORDS; i++)
        r[i] = _mm512_set1_epi64((long long)c[i]);
}

static inline void set_const_fp2_from_vec384x(fp2_8x1x1w r, const uint64_t c[2][NWORDS])
{
    set_const_fp_8x1w(r[0], c[0]);
    set_const_fp_8x1w(r[1], c[1]);
}

static inline void zero_fp_8x1w(fp_8x1w r)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        r[i] = _mm512_setzero_si512();
}

static inline void add_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    fp2_add_8x1w_core(r[0], r[1], a[0], a[1], b[0], b[1]);
}
static inline void adlr_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    fp2_adlr_8x1w_core(r[0], r[1], a[0], a[1], b[0], b[1]);
}
static inline void sub_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    fp2_sub_8x1w_core(r[0], r[1], a[0], a[1], b[0], b[1]);
}
static inline void sblr_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    fp2_sblr_8x1w_core(r[0], r[1], a[0], a[1], b[0], b[1]);
}
static inline void mul_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    fp2_mul_8x1(r, a, b);
}

static inline void sqr_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a)
{
    fp2_sqr_8x1(r, a);
}

static inline void neg_fp_8x1w_local(fp_8x1w r, const fp_8x1w a)
{
    fp_8x1w z;
    zero_fp_8x1w(z);
    sub_fp_8x1w(r, z, a);
}

static inline void neg_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a)
{
    neg_fp_8x1w_local(r[0], a[0]);
    neg_fp_8x1w_local(r[1], a[1]);
}

static inline void mul_by_3_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
    fp2_8x1x1w t;
    add_fp2_8x1x1w_local(t, a, a);
    add_fp2_8x1x1w_local(r, t, a);
}

static inline void mul_by_8_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
    fp2_8x1x1w t;
    add_fp2_8x1x1w_local(t, a, a);
    add_fp2_8x1x1w_local(t, t, t);
    add_fp2_8x1x1w_local(r, t, t);
}

static inline mask8_t is_zero_fp_8x1w(const fp_8x1w a)
{
    __m512i acc = a[0];
    int i;
    for (i = 1; i < NWORDS; i++)
        acc = _mm512_or_si512(acc, a[i]);
    return _mm512_cmpeq_epu64_mask(acc, _mm512_setzero_si512());
}

static inline mask8_t is_zero_fp2_8x1x1w(const fp2_8x1x1w a)
{
    return is_zero_fp_8x1w(a[0]) & is_zero_fp_8x1w(a[1]);
}

static inline mask8_t eq_fp2_8x1x1w(const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    fp2_8x1x1w d;
    sub_fp2_8x1x1w_local(d, a, b);
    return is_zero_fp2_8x1x1w(d);
}

static inline mask8_t eq_fp_8x1w(const fp_8x1w a, const fp_8x1w b)
{
    fp_8x1w d;
    sub_fp_8x1w(d, a, b);
    return is_zero_fp_8x1w(d);
}

static inline void select_fp_8x1w(fp_8x1w out, const fp_8x1w true_val,
                                  const fp_8x1w false_val, mask8_t mask)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void select_fp2_8x1x1w(fp2_8x1x1w out, const fp2_8x1x1w true_val,
                                     const fp2_8x1x1w false_val, mask8_t mask)
{
    select_fp_8x1w(out[0], true_val[0], false_val[0], mask);
    select_fp_8x1w(out[1], true_val[1], false_val[1], mask);
}

static inline void select_pointe2_8x(pointe2_8x *out, const pointe2_8x *true_val,
                                     const pointe2_8x *false_val, mask8_t mask)
{
    select_fp2_8x1x1w(out->x, true_val->x, false_val->x, mask);
    select_fp2_8x1x1w(out->y, true_val->y, false_val->y, mask);
    select_fp2_8x1x1w(out->z, true_val->z, false_val->z, mask);
}

static inline void select_pointe2_affine_8x(pointe2_affine_8x *out, const pointe2_affine_8x *true_val,
                                            const pointe2_affine_8x *false_val, mask8_t mask)
{
    select_fp2_8x1x1w(out->x, true_val->x, false_val->x, mask);
    select_fp2_8x1x1w(out->y, true_val->y, false_val->y, mask);
}

static inline int is_zero_vec384_local(const vec384 a)
{
    int i;
    for (i = 0; i < SWORDS; i++)
        if (a[i] != 0)
            return 0;
    return 1;
}

static inline void fp_8x1w_lane_to_vec384(vec384 out, const fp_8x1w in, int lane)
{
    uint64_t r48[NWORDS];

    get_channel_8x1w(r48, in, lane);
    carryp_mpi48(r48);
    conv_48to64_mpi(out, r48, SWORDS, NWORDS);
}

static inline void load_fp2_8x1x1w_from_vec384x_array(fp2_8x1x1w out, const vec384x in[8])
{
    uint64_t active[NWORDS];
    int lane;

    for (lane = 0; lane < 8; lane++)
    {
        conv_u64_mont48_to_active_mpi(active, in[lane][0]);
        set_channel_8x1w(out[0], active, lane);
        conv_u64_mont48_to_active_mpi(active, in[lane][1]);
        set_channel_8x1w(out[1], active, lane);
    }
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

static inline void div_by_2_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w in)
{
    div_by_2_fp_8x1w_local(out[0], in[0]);
    div_by_2_fp_8x1w_local(out[1], in[1]);
}

static inline void cneg_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w in, mask8_t mask)
{
    fp2_8x1x1w neg;
    neg_fp2_8x1x1w_local(neg, in);
    select_fp2_8x1x1w(out, neg, in, mask);
}

static inline mask8_t sgn0_fp2_lsb_mask_8x(const fp2_8x1x1w a)
{
    mask8_t mask = 0;
    int lane;

    for (lane = 0; lane < 8; lane++)
    {
        vec384 re64, im64, re_norm, im_norm;
        vec768 wide;
        int re_zero;
        limb_t prty;

        fp_8x1w_lane_to_vec384(re64, a[0], lane);
        fp_8x1w_lane_to_vec384(im64, a[1], lane);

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

static inline mask8_t sgn0_fp2_sign_mask_8x(const fp2_8x1x1w a)
{
    mask8_t mask = 0;
    int lane;

    for (lane = 0; lane < 8; lane++)
    {
        vec384x v;
        limb_t sgn0_pty;

        fp2_8x1x1w_lane_to_vec384x_local(v, a, lane);
        sgn0_pty = sgn0_pty_mont_384x(v, BLS12_381_P, p0);
        if (((sgn0_pty >> 1) & 1) != 0)
            mask |= (mask8_t)(1u << lane);
    }

    return mask;
}

static inline void sqr_n_mul_fp_8x1w(fp_8x1w out, const fp_8x1w a, size_t count, const fp_8x1w b)
{
    copy_fp_8x1w(out, a);
    while (count--)
        sqr_fp_8x1w(out, out);
    mul_fp_8x1w(out, out, b);
}

static void recip_sqrt_fp_3mod4_8x(fp_8x1w out, const fp_8x1w inp)
{
#define sqr(ret, a) sqr_fp_8x1w((ret), (a))
#define mul(ret, a, b) mul_fp_8x1w((ret), (a), (b))
#define sqr_n_mul(ret, a, n, b) sqr_n_mul_fp_8x1w((ret), (a), (n), (b))
#define vec_copy(dst, src, size) copy_fp_8x1w((dst), (src))
    RECIP_SQRT_MOD_BLS12_381_P(out, inp, fp_8x1w);
#undef vec_copy
#undef sqr_n_mul
#undef mul
#undef sqr
}

static mask8_t recip_sqrt_fp_8x1w(fp_8x1w out, const fp_8x1w inp)
{
    fp_8x1w t0, t1;
    mask8_t ret;

    recip_sqrt_fp_3mod4_8x(t0, inp);
    mul_fp_8x1w(t1, t0, inp);
    sqr_fp_8x1w(t1, t1);
    ret = eq_fp_8x1w(t1, inp);
    copy_fp_8x1w(out, t0);

    return ret;
}

static mask8_t sqrt_fp_8x1w_local(fp_8x1w out, const fp_8x1w inp)
{
    fp_8x1w t0, t1;
    mask8_t ret;

    recip_sqrt_fp_3mod4_8x(t0, inp);
    mul_fp_8x1w(t0, t0, inp);
    sqr_fp_8x1w(t1, t0);
    ret = eq_fp_8x1w(t1, inp);
    copy_fp_8x1w(out, t0);

    return ret;
}

uint8_t blst_fp_sqrt_8x(blst_fp ret[8], const blst_fp a[8])
{
    fp_8x1w av, rv;
    __m512i rv64[SWORDS];
    uint64_t active[NWORDS];
    uint64_t tmp[8];
    uint8_t mask;
    int lane;

    zero_fp_8x1w(av);
    for (lane = 0; lane < 8; lane++)
    {
        conv_u64_mont48_to_active_mpi(active, a[lane].l);
        set_channel_8x1w(av, active, lane);
    }
    mask = (uint8_t)sqrt_fp_8x1w_local(rv, av);
    for (lane = 0; lane < 8; lane++)
        vec_zero(ret[lane].l, sizeof(ret[lane].l));
    conv_48to64_fp_8x1w(rv64, rv);
    for (int i = 0; i < SWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, rv64[i]);
        for (lane = 0; lane < 8; lane++)
            ret[lane].l[i] = tmp[lane];
    }
    return mask;
}

static mask8_t sqrt_align_fp2_8x1x1w(fp2_8x1x1w out, const fp2_8x1x1w ret,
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

    sqr_fp2_8x1x1w_local(t0, sqrt);

    sub_fp2_8x1x1w_local(t1, t0, inp);
    is_sqrt = is_zero_fp2_8x1x1w(t1);

    set_const_fp_8x1w(coeff[0], one48);
    zero_fp_8x1w(coeff[1]);

    add_fp2_8x1x1w_local(t1, t0, inp);
    flag = is_zero_fp2_8x1x1w(t1);
    set_const_fp2_from_vec384x(c, sqrt_minus_1);
    select_fp2_8x1x1w(coeff, c, coeff, flag);
    is_sqrt |= flag;

    sub_fp_8x1w(t1[0], t0[0], inp[1]);
    add_fp_8x1w(t1[1], t0[1], inp[0]);
    flag = is_zero_fp2_8x1x1w(t1);
    set_const_fp2_from_vec384x(c, sqrt_sqrt_minus_1);
    select_fp2_8x1x1w(coeff, c, coeff, flag);
    is_sqrt |= flag;

    add_fp_8x1w(t1[0], t0[0], inp[1]);
    sub_fp_8x1w(t1[1], t0[1], inp[0]);
    flag = is_zero_fp2_8x1x1w(t1);
    set_const_fp2_from_vec384x(c, sqrt_minus_sqrt_minus_1);
    select_fp2_8x1x1w(coeff, c, coeff, flag);
    is_sqrt |= flag;

    mul_fp2_8x1x1w_local(out, ret, coeff);
    return is_sqrt;
}

static mask8_t recip_sqrt_fp2_8x1x1w(fp2_8x1x1w out, const fp2_8x1x1w inp,
                                     const fp2_8x1x1w recip_ZZZ,
                                     const fp2_8x1x1w magic_ZZZ)
{
    fp_8x1w aa, bb, cc, za, zc;
    fp2_8x1x1w inp_, t2;
    mask8_t is_sqrt;

    sqr_fp_8x1w(aa, inp[0]);
    sqr_fp_8x1w(bb, inp[1]);
    add_fp_8x1w(aa, aa, bb);

    is_sqrt = recip_sqrt_fp_8x1w(cc, aa);

    mul_fp2_8x1x1w_local(inp_, inp, recip_ZZZ);

    mul_fp_8x1w(za, aa, magic_ZZZ[0]);
    mul_fp_8x1w(zc, cc, magic_ZZZ[1]);
    select_fp_8x1w(aa, aa, za, is_sqrt);
    select_fp_8x1w(cc, cc, zc, is_sqrt);
    select_fp2_8x1x1w(inp_, inp, inp_, is_sqrt);

    mul_fp_8x1w(aa, aa, cc);

    sub_fp_8x1w(bb, inp_[0], aa);
    add_fp_8x1w(aa, inp_[0], aa);
    select_fp_8x1w(aa, bb, aa, is_zero_fp_8x1w(aa));
    div_by_2_fp_8x1w_local(aa, aa);

    (void)recip_sqrt_fp_8x1w(out[0], aa);

    div_by_2_fp_8x1w_local(out[1], inp_[1]);
    mul_fp_8x1w(out[1], out[1], out[0]);
    mul_fp_8x1w(out[0], out[0], aa);

    copy_fp2_8x1x1w(t2, out);
    (void)sqrt_align_fp2_8x1x1w(out, t2, t2, inp_);

    mul_fp_8x1w(out[0], out[0], cc);
    mul_fp_8x1w(out[1], out[1], cc);
    neg_fp_8x1w_local(out[1], out[1]);

    return is_sqrt;
}

static mask8_t sqrt_fp2_8x1x1w_local(fp2_8x1x1w out, const fp2_8x1x1w inp)
{
    fp2_8x1x1w ret;
    fp_8x1w aa, bb;
    mask8_t is_sqrt;

    sqr_fp_8x1w(aa, inp[0]);
    sqr_fp_8x1w(bb, inp[1]);
    adlr_fp_8x1w(aa, aa, bb);

    (void)sqrt_fp_8x1w_local(ret[0], aa);

    sub_fp_8x1w(bb, inp[0], ret[0]);
    add_fp_8x1w(aa, inp[0], ret[0]);
    select_fp_8x1w(aa, bb, aa, is_zero_fp_8x1w(aa));
    div_by_2_fp_8x1w_local(aa, aa);

    (void)recip_sqrt_fp_8x1w(ret[0], aa);

    div_by_2_fp_8x1w_local(ret[1], inp[1]);
    mul_fp_8x1w(ret[1], ret[1], ret[0]);
    mul_fp_8x1w(ret[0], ret[0], aa);

    is_sqrt = sqrt_align_fp2_8x1x1w(out, ret, ret, inp);
    return is_sqrt;
}

static void map_to_isogenous_e2_pointe2_v8x_fp2_impl(pointe2_8x *out, const fp2_8x1x1w u)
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
    fp2_8x1x1w vu, uu, tv2, tv4, x2n, gx1, gxd, y2;
    fp2_8x1x1w xn, x1n, xd, y, y1;
    fp2_8x1x1w cA, cB, cMinusA, cZ, cRecipZZZ, cMagicZZZ, cZxA;
    mask8_t m_xd0, m_is_sqrt, m_sgn_u, m_sgn_y;

    copy_fp2_8x1x1w(vu, u);
    set_const_fp2_from_vec384x(cA, Aprime_E2);
    set_const_fp2_from_vec384x(cB, Bprime_E2);
    set_const_fp2_from_vec384x(cMinusA, minus_A);
    set_const_fp2_from_vec384x(cZ, Z);
    set_const_fp2_from_vec384x(cRecipZZZ, recip_ZZZ);
    set_const_fp2_from_vec384x(cMagicZZZ, magic_ZZZ);
    set_const_fp2_from_vec384x(cZxA, ZxA);

    sqr_fp2_8x1x1w_local(uu, vu);
    mul_fp2_8x1x1w_local(x2n, cZ, uu);
    sqr_fp2_8x1x1w_local(tv2, x2n);
    add_fp2_8x1x1w_local(tv2, tv2, x2n);

    set_const_fp_8x1w(x1n[0], one48);
    zero_fp_8x1w(x1n[1]);
    adlr_fp2_8x1x1w_local(x1n, x1n, tv2);
    mul_fp2_8x1x1w_local(x1n, x1n, cB);
    mul_fp2_8x1x1w_local(x2n, x2n, x1n);

    mul_fp2_8x1x1w_local(xd, cMinusA, tv2);
    m_xd0 = is_zero_fp2_8x1x1w(xd);
    select_fp2_8x1x1w(xd, cZxA, xd, m_xd0);

    sqr_fp2_8x1x1w_local(tv2, xd);
    mul_fp2_8x1x1w_local(gxd, xd, tv2);
    mul_fp2_8x1x1w_local(tv2, cA, tv2);
    sqr_fp2_8x1x1w_local(gx1, x1n);
    adlr_fp2_8x1x1w_local(gx1, gx1, tv2);
    mul_fp2_8x1x1w_local(gx1, gx1, x1n);
    mul_fp2_8x1x1w_local(tv2, cB, gxd);
    adlr_fp2_8x1x1w_local(gx1, gx1, tv2);
    sqr_fp2_8x1x1w_local(tv4, gxd);
    mul_fp2_8x1x1w_local(tv2, gx1, gxd);
    mul_fp2_8x1x1w_local(tv4, tv4, tv2);

    m_is_sqrt = recip_sqrt_fp2_8x1x1w(y1, tv4, cRecipZZZ, cMagicZZZ);
    mul_fp2_8x1x1w_local(y1, y1, tv2);
    mul_fp2_8x1x1w_local(y2, y1, uu);
    mul_fp2_8x1x1w_local(y2, y2, vu);

    select_fp2_8x1x1w(xn, x1n, x2n, m_is_sqrt);
    select_fp2_8x1x1w(y, y1, y2, m_is_sqrt);

    m_sgn_u = sgn0_fp2_lsb_mask_8x(vu);
    m_sgn_y = sgn0_fp2_lsb_mask_8x(y);
    cneg_fp2_8x1x1w_local(y, y, m_sgn_u ^ m_sgn_y);

    mul_fp2_8x1x1w_local(out->x, xn, xd);
    mul_fp2_8x1x1w_local(out->y, y, gxd);
    copy_fp2_8x1x1w(out->z, xd);
}

static void map_to_isogenous_e2_pointe2_v8x_impl(pointe2_8x *out, const vec384x u[8])
{
    fp2_8x1x1w vu;

    load_fp2_8x1x1w_from_vec384x_array(vu, u);
    map_to_isogenous_e2_pointe2_v8x_fp2_impl(out, vu);
}

static void pointe2_v8x_dadd_impl(pointe2_8x *out, const pointe2_8x *p1, const pointe2_8x *p2,
                                  const fp2_8x1x1w a4, int has_a4)
{
    pointe2_8x p3;
    fp2_8x1x1w add_H, add_R, add_sx;
    fp2_8x1x1w dbl_H, dbl_R, dbl_sx;
    fp2_8x1x1w a4z4;
    mask8_t p1inf, p2inf, is_dbl, is_opp;

    adlr_fp2_8x1x1w_local(dbl_sx, p1->x, p1->x);
    sqr_fp2_8x1x1w_local(dbl_R, p1->x);
    mul_by_3_fp2_8x1x1w(dbl_R, dbl_R);
    adlr_fp2_8x1x1w_local(dbl_H, p1->y, p1->y);

    p2inf = is_zero_fp2_8x1x1w(p2->z);
    sqr_fp2_8x1x1w_local(p3.x, p2->z);
    mul_fp2_8x1x1w_local(p3.z, p1->z, p2->z);

    p1inf = is_zero_fp2_8x1x1w(p1->z);
    sqr_fp2_8x1x1w_local(add_H, p1->z);
    if (has_a4)
    {
        sqr_fp2_8x1x1w_local(a4z4, add_H);
        mul_fp2_8x1x1w_local(a4z4, a4z4, a4);
        add_fp2_8x1x1w_local(dbl_R, dbl_R, a4z4);
    }

    mul_fp2_8x1x1w_local(p3.y, p1->y, p2->z);
    mul_fp2_8x1x1w_local(p3.y, p3.y, p3.x);

    mul_fp2_8x1x1w_local(add_R, p2->y, p1->z);
    mul_fp2_8x1x1w_local(add_R, add_R, add_H);
    sub_fp2_8x1x1w_local(add_R, add_R, p3.y);

    mul_fp2_8x1x1w_local(p3.x, p3.x, p1->x);
    mul_fp2_8x1x1w_local(add_H, add_H, p2->x);

    add_fp2_8x1x1w_local(add_sx, add_H, p3.x);
    sub_fp2_8x1x1w_local(add_H, add_H, p3.x);

    {
        mask8_t same_x = is_zero_fp2_8x1x1w(add_H);
        mask8_t same_y = is_zero_fp2_8x1x1w(add_R);

        is_dbl = (mask8_t)(same_x & same_y);
        is_opp = (mask8_t)(same_x & (mask8_t)(~same_y) &
                            (mask8_t)(~(p1inf | p2inf)));
    }

    select_pointe2_8x(&p3, p1, &p3, is_dbl);
    select_fp2_8x1x1w(add_H, dbl_H, add_H, is_dbl);
    select_fp2_8x1x1w(add_R, dbl_R, add_R, is_dbl);
    select_fp2_8x1x1w(add_sx, dbl_sx, add_sx, is_dbl);

    mul_fp2_8x1x1w_local(p3.z, p3.z, add_H);

    sqr_fp2_8x1x1w_local(dbl_H, add_H);
    mul_fp2_8x1x1w_local(dbl_R, dbl_H, add_H);

    mul_fp2_8x1x1w_local(dbl_R, dbl_R, p3.y);
    mul_fp2_8x1x1w_local(p3.y, dbl_H, p3.x);

    mul_fp2_8x1x1w_local(dbl_H, dbl_H, add_sx);

    sqr_fp2_8x1x1w_local(p3.x, add_R);
    sub_fp2_8x1x1w_local(p3.x, p3.x, dbl_H);

    sblr_fp2_8x1x1w_local(p3.y, p3.y, p3.x);
    mul_fp2_8x1x1w_local(p3.y, p3.y, add_R);
    sub_fp2_8x1x1w_local(p3.y, p3.y, dbl_R);

    select_pointe2_8x(&p3, p1, &p3, p2inf);
    select_pointe2_8x(out, p2, &p3, p1inf);
    for (int i = 0; i < NWORDS; i++)
    {
        out->z[0][i] = _mm512_mask_mov_epi64(out->z[0][i], is_opp, _mm512_setzero_si512());
        out->z[1][i] = _mm512_mask_mov_epi64(out->z[1][i], is_opp, _mm512_setzero_si512());
    }
}

void pointe2_v8x_dadd(pointe2_8x *out, const pointe2_8x *p1, const pointe2_8x *p2)
{
    fp2_8x1x1w dummy_a4;
    zero_fp_8x1w(dummy_a4[0]);
    zero_fp_8x1w(dummy_a4[1]);
    pointe2_v8x_dadd_impl(out, p1, p2, dummy_a4, 0);
}

void pointe2_v8x_dadd_affine(pointe2_8x *out, const pointe2_8x *p1, const pointe2_affine_8x *p2)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    pointe2_8x p3;
    pointe2_affine_8x a1;
    fp2_8x1x1w add_H, add_R, add_sx;
    fp2_8x1x1w dbl_H, dbl_R, dbl_sx, dbl_hsq, dbl_hcube, one;
    mask8_t p1inf, p2inf, is_dbl;

    set_const_fp_8x1w(one[0], one48);
    zero_fp_8x1w(one[1]);

    p2inf = is_zero_fp2_8x1x1w(p2->x) & is_zero_fp2_8x1x1w(p2->y);
    adlr_fp2_8x1x1w_local(dbl_sx, p2->x, p2->x);
    sqr_fp2_8x1x1w_local(dbl_R, p2->x);
    mul_by_3_fp2_8x1x1w(dbl_R, dbl_R);
    adlr_fp2_8x1x1w_local(dbl_H, p2->y, p2->y);

    p1inf = is_zero_fp2_8x1x1w(p1->z);
    sqr_fp2_8x1x1w_local(add_H, p1->z);
    mul_fp2_8x1x1w_local(add_R, add_H, p1->z);
    mul_fp2_8x1x1w_local(add_R, add_R, p2->y);
    sub_fp2_8x1x1w_local(add_R, add_R, p1->y);

    mul_fp2_8x1x1w_local(add_H, add_H, p2->x);
    add_fp2_8x1x1w_local(add_sx, add_H, p1->x);
    sub_fp2_8x1x1w_local(add_H, add_H, p1->x);
    mul_fp2_8x1x1w_local(p3.z, add_H, p1->z);

    is_dbl = is_zero_fp2_8x1x1w(add_H);
    copy_fp2_8x1x1w(a1.x, p1->x);
    copy_fp2_8x1x1w(a1.y, p1->y);
    select_pointe2_affine_8x(&a1, p2, &a1, is_dbl);
    select_fp2_8x1x1w(p3.z, dbl_H, p3.z, is_dbl);
    select_fp2_8x1x1w(add_H, dbl_H, add_H, is_dbl);
    select_fp2_8x1x1w(add_R, dbl_R, add_R, is_dbl);
    select_fp2_8x1x1w(add_sx, dbl_sx, add_sx, is_dbl);

    sqr_fp2_8x1x1w_local(dbl_hsq, add_H);
    mul_fp2_8x1x1w_local(dbl_hcube, dbl_hsq, add_H);
    mul_fp2_8x1x1w_local(dbl_hcube, dbl_hcube, a1.y);
    mul_fp2_8x1x1w_local(p3.y, dbl_hsq, a1.x);
    mul_fp2_8x1x1w_local(dbl_hsq, dbl_hsq, add_sx);

    sqr_fp2_8x1x1w_local(p3.x, add_R);
    sub_fp2_8x1x1w_local(p3.x, p3.x, dbl_hsq);
    sblr_fp2_8x1x1w_local(p3.y, p3.y, p3.x);
    mul_fp2_8x1x1w_local(p3.y, p3.y, add_R);
    sub_fp2_8x1x1w_local(p3.y, p3.y, dbl_hcube);

    select_fp2_8x1x1w(p3.x, p2->x, p3.x, p1inf);
    select_fp2_8x1x1w(p3.y, p2->y, p3.y, p1inf);
    select_fp2_8x1x1w(p3.z, one, p3.z, p1inf);
    select_pointe2_8x(out, p1, &p3, p2inf);
}

void pointe2_v8x_dadd_a4(pointe2_8x *out, const pointe2_8x *p1, const pointe2_8x *p2,
                         const fp2_8x1x1w a4)
{
    pointe2_v8x_dadd_impl(out, p1, p2, a4, 1);
}

void pointe2_v8x_add(pointe2_8x *out, const pointe2_8x *p1, const pointe2_8x *p2)
{
    pointe2_8x p3;
    fp2_8x1x1w Z1Z1, Z2Z2, U1, S1, H, I, J;
    mask8_t p1inf, p2inf;

    p1inf = is_zero_fp2_8x1x1w(p1->z);
    // mul_fp2_8x1x1w_local(Z1Z1, p1->z, p1->z);
    sqr_fp2_8x1x1w_local(Z1Z1, p1->z);
    mul_fp2_8x1x1w_local(p3.z, Z1Z1, p1->z);
    mul_fp2_8x1x1w_local(p3.z, p3.z, p2->y);

    p2inf = is_zero_fp2_8x1x1w(p2->z);
    sqr_fp2_8x1x1w_local(Z2Z2, p2->z);

    mul_fp2_8x1x1w_local(S1, Z2Z2, p2->z);
    mul_fp2_8x1x1w_local(S1, S1, p1->y);

    sub_fp2_8x1x1w_local(p3.z, p3.z, S1);
    add_fp2_8x1x1w_local(p3.z, p3.z, p3.z);

    mul_fp2_8x1x1w_local(U1, p1->x, Z2Z2);
    mul_fp2_8x1x1w_local(H, p2->x, Z1Z1);
    sub_fp2_8x1x1w_local(H, H, U1);

    add_fp2_8x1x1w_local(I, H, H);
    sqr_fp2_8x1x1w_local(I, I);

    mul_fp2_8x1x1w_local(J, H, I);

    mul_fp2_8x1x1w_local(S1, S1, J);
    mul_fp2_8x1x1w_local(p3.y, U1, I);

    sqr_fp2_8x1x1w_local(p3.x, p3.z);
    sub_fp2_8x1x1w_local(p3.x, p3.x, J);
    sub_fp2_8x1x1w_local(p3.x, p3.x, p3.y);
    sub_fp2_8x1x1w_local(p3.x, p3.x, p3.y);

    sblr_fp2_8x1x1w_local(p3.y, p3.y, p3.x);
    mul_fp2_8x1x1w_local(p3.y, p3.y, p3.z);
    sub_fp2_8x1x1w_local(p3.y, p3.y, S1);
    sub_fp2_8x1x1w_local(p3.y, p3.y, S1);

    add_fp2_8x1x1w_local(p3.z, p1->z, p2->z);
    sqr_fp2_8x1x1w_local(p3.z, p3.z);
    sub_fp2_8x1x1w_local(p3.z, p3.z, Z1Z1);
    sblr_fp2_8x1x1w_local(p3.z, p3.z, Z2Z2);
    mul_fp2_8x1x1w_local(p3.z, p3.z, H);

    select_pointe2_8x(&p3, p1, &p3, p2inf);
    select_pointe2_8x(out, p2, &p3, p1inf);
}

void pointe2_v8x_double(pointe2_8x *p3, const pointe2_8x *p1)
{
    fp2_8x1x1w A, B, C;

    sqr_fp2_8x1x1w_local(A, p1->x);
    sqr_fp2_8x1x1w_local(B, p1->y);
    sqr_fp2_8x1x1w_local(C, B);

    add_fp2_8x1x1w_local(B, B, p1->x);
    sqr_fp2_8x1x1w_local(B, B);
    sub_fp2_8x1x1w_local(B, B, A);
    sub_fp2_8x1x1w_local(B, B, C);
    add_fp2_8x1x1w_local(B, B, B);

    mul_by_3_fp2_8x1x1w(A, A);

    sqr_fp2_8x1x1w_local(p3->x, A);
    sub_fp2_8x1x1w_local(p3->x, p3->x, B);
    sub_fp2_8x1x1w_local(p3->x, p3->x, B);

    adlr_fp2_8x1x1w_local(p3->z, p1->z, p1->z);
    mul_fp2_8x1x1w_local(p3->z, p3->z, p1->y);

    mul_by_8_fp2_8x1x1w(C, C);

    sblr_fp2_8x1x1w_local(p3->y, B, p3->x);
    mul_fp2_8x1x1w_local(p3->y, p3->y, A);
    sub_fp2_8x1x1w_local(p3->y, p3->y, C);
}

static void pointe2_v8x_add_n_dbl(pointe2_8x *out, const pointe2_8x *in, size_t n)
{
    pointe2_v8x_dadd(out, out, in);
    while (n--)
        pointe2_v8x_double(out, out);
}

void pointe2_v8x_times_minus_z(pointe2_8x *out, const pointe2_8x *in)
{
    pointe2_v8x_double(out, in);
    pointe2_v8x_add_n_dbl(out, in, 2);
    pointe2_v8x_add_n_dbl(out, in, 3);
    pointe2_v8x_add_n_dbl(out, in, 9);
    pointe2_v8x_add_n_dbl(out, in, 32);
    pointe2_v8x_add_n_dbl(out, in, 16);
}

void pointe2_v8x_psi(pointe2_8x *out, const pointe2_8x *in)
{
    fp2_8x1x1w cx, cy, tx, ty, tz;

    zero_fp_8x1w(cx[0]);
    set_const_fp_8x1w(cx[1], frobenius_x48i);
    set_const_fp_8x1w(cy[0], frobenius_y48);
    set_const_fp_8x1w(cy[1], frobenius_y48i);

    copy_fp2_8x1x1w(tx, in->x);
    copy_fp2_8x1x1w(ty, in->y);
    copy_fp2_8x1x1w(tz, in->z);

    neg_fp_8x1w_local(tx[1], tx[1]);
    neg_fp_8x1w_local(ty[1], ty[1]);
    neg_fp_8x1w_local(tz[1], tz[1]);

    mul_fp2_8x1x1w_local(out->x, tx, cx);
    mul_fp2_8x1x1w_local(out->y, ty, cy);
    copy_fp2_8x1x1w(out->z, tz);
}

void pointe2_v8x_neg_y(pointe2_8x *out, const pointe2_8x *in)
{
    *out = *in;
    neg_fp2_8x1x1w_local(out->y, out->y);
}

void isogeny_map_to_e2_pointe2_v8x(pointe2_8x *out, const pointe2_8x *in)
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
    fp2_8x1x1w z2, z4, z6, z3;
    fp2_8x1x1w map0, map1, map2, c;
    fp2_8x1x1w xn, xd, yn, yd;

    sqr_fp2_8x1x1w_local(z2, in->z);
    sqr_fp2_8x1x1w_local(z4, z2);
    mul_fp2_8x1x1w_local(z6, z4, z2);

    set_const_fp2_from_vec384x(c, isogeny_map_x_num[0]);
    mul_fp2_8x1x1w_local(map0, c, z6);
    set_const_fp2_from_vec384x(c, isogeny_map_x_num[1]);
    mul_fp2_8x1x1w_local(map1, c, z4);
    set_const_fp2_from_vec384x(c, isogeny_map_x_num[2]);
    mul_fp2_8x1x1w_local(map2, c, z2);
    set_const_fp2_from_vec384x(c, isogeny_map_x_num[3]);
    mul_fp2_8x1x1w_local(xn, in->x, c);
    adlr_fp2_8x1x1w_local(xn, xn, map2);
    mul_fp2_8x1x1w_local(xn, xn, in->x);
    adlr_fp2_8x1x1w_local(xn, xn, map1);
    mul_fp2_8x1x1w_local(xn, xn, in->x);
    adlr_fp2_8x1x1w_local(xn, xn, map0);

    set_const_fp2_from_vec384x(c, isogeny_map_x_den[0]);
    mul_fp2_8x1x1w_local(map0, c, z4);
    set_const_fp2_from_vec384x(c, isogeny_map_x_den[1]);
    mul_fp2_8x1x1w_local(map1, c, z2);
    adlr_fp2_8x1x1w_local(xd, in->x, map1);
    mul_fp2_8x1x1w_local(xd, xd, in->x);
    adlr_fp2_8x1x1w_local(xd, xd, map0);
    mul_fp2_8x1x1w_local(xd, xd, z2);

    set_const_fp2_from_vec384x(c, isogeny_map_y_num[0]);
    mul_fp2_8x1x1w_local(map0, c, z6);
    set_const_fp2_from_vec384x(c, isogeny_map_y_num[1]);
    mul_fp2_8x1x1w_local(map1, c, z4);
    set_const_fp2_from_vec384x(c, isogeny_map_y_num[2]);
    mul_fp2_8x1x1w_local(map2, c, z2);
    set_const_fp2_from_vec384x(c, isogeny_map_y_num[3]);
    mul_fp2_8x1x1w_local(yn, in->x, c);
    adlr_fp2_8x1x1w_local(yn, yn, map2);
    mul_fp2_8x1x1w_local(yn, yn, in->x);
    adlr_fp2_8x1x1w_local(yn, yn, map1);
    mul_fp2_8x1x1w_local(yn, yn, in->x);
    adlr_fp2_8x1x1w_local(yn, yn, map0);
    mul_fp2_8x1x1w_local(yn, yn, in->y);

    set_const_fp2_from_vec384x(c, isogeny_map_y_den[0]);
    mul_fp2_8x1x1w_local(map0, c, z6);
    set_const_fp2_from_vec384x(c, isogeny_map_y_den[1]);
    mul_fp2_8x1x1w_local(map1, c, z4);
    set_const_fp2_from_vec384x(c, isogeny_map_y_den[2]);
    mul_fp2_8x1x1w_local(map2, c, z2);
    adlr_fp2_8x1x1w_local(yd, in->x, map2);
    mul_fp2_8x1x1w_local(yd, yd, in->x);
    adlr_fp2_8x1x1w_local(yd, yd, map1);
    mul_fp2_8x1x1w_local(yd, yd, in->x);
    adlr_fp2_8x1x1w_local(yd, yd, map0);
    mul_fp2_8x1x1w_local(z3, z2, in->z);
    mul_fp2_8x1x1w_local(yd, yd, z3);

    mul_fp2_8x1x1w_local(out->z, xd, yd);
    mul_fp2_8x1x1w_local(out->x, xn, yd);
    mul_fp2_8x1x1w_local(out->x, out->x, out->z);

    sqr_fp2_8x1x1w_local(out->y, out->z);
    mul_fp2_8x1x1w_local(out->y, out->y, xd);
    mul_fp2_8x1x1w_local(out->y, out->y, yn);
}

mask8_t pointe2_v8x_is_inf_mask(const pointe2_8x *p)
{
    return is_zero_fp2_8x1x1w(p->z);
}

mask8_t pointe2_v8x_eq_proj_mask(const pointe2_8x *a, const pointe2_8x *b)
{
    fp2_8x1x1w z1z1, z2z2, t0, t1, lx, rx, ly, ry;
    mask8_t ainf, binf, both_inf, finite_eq;

    sqr_fp2_8x1x1w_local(z1z1, a->z);
    sqr_fp2_8x1x1w_local(z2z2, b->z);

    mul_fp2_8x1x1w_local(lx, a->x, z2z2);
    mul_fp2_8x1x1w_local(rx, b->x, z1z1);

    mul_fp2_8x1x1w_local(t0, z2z2, b->z);
    mul_fp2_8x1x1w_local(t1, z1z1, a->z);
    mul_fp2_8x1x1w_local(ly, a->y, t0);
    mul_fp2_8x1x1w_local(ry, b->y, t1);

    ainf = is_zero_fp2_8x1x1w(a->z);
    binf = is_zero_fp2_8x1x1w(b->z);
    both_inf = ainf & binf;
    finite_eq = (~(ainf | binf)) & eq_fp2_8x1x1w(lx, rx) & eq_fp2_8x1x1w(ly, ry);

    return both_inf | finite_eq;
}

mask8_t pointe2_v8x_oncurve_mask(const pointe2_8x *p)
{
    static const uint64_t b48[NWORDS] = {
        0x0000000cfff3ULL, 0xfc34000aaa27ULL, 0x807f53cc0032ULL, 0x478fe97a6b0aULL,
        0x7ebee6ba24d7ULL, 0xbf78ab2fb1d3ULL, 0xde7e8ec9733bULL, 0x09d645513d83ULL};
    fp2_8x1x1w lhs, rhs, x2, x3, z2, z4, z6, bcoef, bz6;

    sqr_fp2_8x1x1w_local(lhs, p->y);
    sqr_fp2_8x1x1w_local(x2, p->x);
    mul_fp2_8x1x1w_local(x3, x2, p->x);

    sqr_fp2_8x1x1w_local(z2, p->z);
    sqr_fp2_8x1x1w_local(z4, z2);
    mul_fp2_8x1x1w_local(z6, z4, z2);

    set_const_fp_8x1w(bcoef[0], b48);
    set_const_fp_8x1w(bcoef[1], b48);
    mul_fp2_8x1x1w_local(bz6, bcoef, z6);

    add_fp2_8x1x1w_local(rhs, x3, bz6);
    return eq_fp2_8x1x1w(lhs, rhs);
}

mask8_t subgroup_test_g2_pointe2_v8x(const pointe2_8x *in)
{
    pointe2_8x psi, mz, neg_mz;

    pointe2_v8x_psi(&psi, in);
    pointe2_v8x_times_minus_z(&mz, in);
    pointe2_v8x_neg_y(&neg_mz, &mz);

    return pointe2_v8x_eq_proj_mask(&neg_mz, &psi);
}

void clear_cofactor_g2_pointe2_v8x(pointe2_8x *out, const pointe2_8x *in)
{
    pointe2_8x t0, t1, res;

    pointe2_v8x_double(&res, in);
    pointe2_v8x_psi(&res, &res);
    pointe2_v8x_psi(&res, &res);

    pointe2_v8x_neg_y(&t0, in);
    pointe2_v8x_psi(&t1, &t0);

    pointe2_v8x_dadd(&res, &res, &t0);
    pointe2_v8x_dadd(&res, &res, &t1);

    pointe2_v8x_times_minus_z(&t0, in);
    pointe2_v8x_dadd(&t0, &t0, in);
    pointe2_v8x_dadd(&t0, &t0, &t1);

    pointe2_v8x_times_minus_z(&t1, &t0);
    pointe2_v8x_dadd(out, &res, &t1);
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

#ifndef POINTE2_8X_WBITS
#define POINTE2_8X_WBITS WINDOWSIZEGLV
#endif
#define POINTE2_8X_WMASK ((1u << POINTE2_8X_WBITS) - 1u)
#define POINTE2_8X_WTABLE (1u << (POINTE2_8X_WBITS - 1))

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

static mask8_t pointe2_v8x_gather_booth_w5(pointe2_8x *out,
                                           const pointe2_8x table[POINTE2_8X_WTABLE],
                                           const limb_t booth_idx[8])
{
    uint8_t abs_idx[8];
    pointe2_8x neg;
    mask8_t sign_mask = 0;
    int lane, i;

    for (lane = 0; lane < 8; lane++)
    {
        abs_idx[lane] = (uint8_t)(booth_idx[lane] & POINTE2_8X_WMASK);
        sign_mask |= (mask8_t)((1u << lane) & (0u - ((booth_idx[lane] >> POINTE2_8X_WBITS) & 1u)));
    }

    *out = table[0];
    for (i = 2; i <= POINTE2_8X_WTABLE; i++)
    {
        mask8_t m = mask_eq_u8_local(abs_idx, (uint8_t)i);
        select_pointe2_8x(out, &table[i - 1], out, m);
    }

    pointe2_v8x_neg_y(&neg, out);
    select_pointe2_8x(out, &neg, out, sign_mask);

    return mask_eq_u8_local(abs_idx, 0);
}

static void pointe2_v8x_precompute_w5(pointe2_8x row[POINTE2_8X_WTABLE], const pointe2_8x *point)
{
    size_t i, j;

    row[0] = *point;
    pointe2_v8x_double(&row[1], point);
    for (i = 2, j = 1; i < POINTE2_8X_WTABLE; i += 2, j++)
    {
        pointe2_v8x_add(&row[i], &row[j], &row[j - 1]);
        pointe2_v8x_double(&row[i + 1], &row[j]);
    }
}

void pointe2_v8x_mult_w5(pointe2_8x *ret, const pointe2_8x *point,
                         const byte *scalars[8], size_t bits)
{
    static const byte zero_scalar[32] = {0};
    limb_t booth[8];
    limb_t wmask;
    size_t j, window;
    pointe2_8x sum, row;
    pointe2_8x table[POINTE2_8X_WTABLE];
    mask8_t ret_is_inf, row_is_inf, sum_is_inf;
    int lane, i;

    if (bits == 0)
    {
        *ret = *point;
        for (i = 0; i < NWORDS; i++)
        {
            ret->z[0][i] = _mm512_setzero_si512();
            ret->z[1][i] = _mm512_setzero_si512();
        }
        return;
    }

    pointe2_v8x_precompute_w5(table, point);

    window = bits % POINTE2_8X_WBITS;
    wmask = ((limb_t)1 << (window + 1)) - 1;
    bits -= window;
    for (lane = 0; lane < 8; lane++)
    {
        const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
        limb_t w = bits ? get_wval_local(s, bits - 1, window + 1)
                        : ((limb_t)s[0] << 1);
        booth[lane] = booth_encode_local(w & wmask, POINTE2_8X_WBITS);
    }
    ret_is_inf = pointe2_v8x_gather_booth_w5(ret, table, booth);

    while (bits > 0)
    {
        for (j = 0; j < POINTE2_8X_WBITS; j++)
            pointe2_v8x_double(ret, ret);

        window = POINTE2_8X_WBITS;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        for (lane = 0; lane < 8; lane++)
        {
            const byte *s = (scalars != NULL && scalars[lane] != NULL) ? scalars[lane] : zero_scalar;
            limb_t w = bits ? get_wval_local(s, bits - 1, window + 1)
                            : ((limb_t)s[0] << 1);
            booth[lane] = booth_encode_local(w & wmask, POINTE2_8X_WBITS);
        }

        row_is_inf = pointe2_v8x_gather_booth_w5(&row, table, booth);
        pointe2_v8x_dadd(&sum, ret, &row);
        {
            mask8_t ret_was_inf = ret_is_inf;
            mask8_t row_was_inf = row_is_inf;
            mask8_t both_non_inf = (mask8_t)(~(ret_was_inf | row_was_inf));

            select_pointe2_8x(ret, &sum, ret, both_non_inf);
            sum_is_inf = pointe2_v8x_is_inf_mask(ret);
            select_pointe2_8x(ret, &row, ret, (mask8_t)(ret_was_inf & ~row_was_inf));
            ret_is_inf = (mask8_t)((ret_was_inf & row_was_inf) | (both_non_inf & sum_is_inf));
        }
    }

    for (i = 0; i < NWORDS; i++)
    {
        ret->z[0][i] = _mm512_mask_mov_epi64(ret->z[0][i], ret_is_inf, _mm512_setzero_si512());
        ret->z[1][i] = _mm512_mask_mov_epi64(ret->z[1][i], ret_is_inf, _mm512_setzero_si512());
    }
}

bool_t blst_p2s_add_affine_batch8_sum_v8x(pointe2_8x *out, const blst_p2_affine *in, size_t n)
{
    pointe2_8x cur, lhs, rhs_proj, sum;
    pointe2_affine_8x rhs_aff;
    size_t active, pairs, i;

    if (out == NULL || in == NULL || n == 0 || n > 8)
        return 0;
    if (n == 1)
    {
        pointe2_8x_zero(out);
        blstp2_affine_to_proj_vec8x_lane(out, in, 0);
        return 1;
    }

    pointe2_8x_zero(&lhs);
    pointe2_affine_8x_zero(&rhs_aff);
    pairs = n >> 1;
    for (i = 0; i < pairs; i++)
    {
        blstp2_affine_to_proj_vec8x_lane(&lhs, in + 2 * i, (int)i);
        blstp2_affine_to_vec8x_lane(&rhs_aff, in + 2 * i + 1, (int)i);
    }
    pointe2_v8x_dadd_affine(&sum, &lhs, &rhs_aff);
    if (n & 1)
        blstp2_affine_to_proj_vec8x_lane(&sum, in + (n - 1), (int)pairs);
    cur = sum;
    active = pairs + (n & 1);

    while (active > 1)
    {
        pairs = active >> 1;
        pointe2_8x_zero(&lhs);
        pointe2_8x_zero(&rhs_proj);
        for (i = 0; i < pairs; i++)
        {
            pointe2_8x_copy_lane(&lhs, (int)i, &cur, (int)(2 * i));
            pointe2_8x_copy_lane(&rhs_proj, (int)i, &cur, (int)(2 * i + 1));
        }
        pointe2_v8x_dadd(&sum, &lhs, &rhs_proj);
        if (active & 1)
            pointe2_8x_copy_lane(&sum, (int)pairs, &cur, (int)(active - 1));
        cur = sum;
        active = pairs + (active & 1);
    }

    *out = cur;
    return 1;
}

bool_t blst_p2s_add_affine_batch8_proj_v8x(blst_p2 *out, const blst_p2_affine *in, size_t n)
{
    pointe2_8x sum8;
    pointe2_2x2x2w sum22;

    if (out == NULL)
        return 0;
    if (!blst_p2s_add_affine_batch8_sum_v8x(&sum8, in, n))
        return 0;
    pointe2_8x_lane_to_2x2x2w(&sum22, &sum8, 0);
    vec2x2x2_to_p2(out, sum22.xy, sum22.zz);
    return 1;
}

bool_t blst_p2s_add_affine_batch8_v8x(blst_p2_affine *out, const blst_p2_affine *in, size_t n)
{
    blst_p2 sum;

    if (out == NULL)
        return 0;
    if (!blst_p2s_add_affine_batch8_proj_v8x(&sum, in, n))
        return 0;
    blst_p2_to_affine(out, &sum);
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

static inline void load_fp2_8x1x1w_from_vec384x_array_local(fp2_8x1x1w out, const vec384x in[8])
{
    uint64_t r48[NWORDS];
    int lane, i;

    zero_fp_8x1w(out[0]);
    zero_fp_8x1w(out[1]);
    for (lane = 0; lane < 8; lane++)
    {
        conv_64to48_mpi(r48, in[lane][0], NWORDS, SWORDS);
        for (i = 0; i < NWORDS; i++)
            out[0][i] = _mm512_mask_set1_epi64(out[0][i], (__mmask8)(1u << lane), (long long)r48[i]);
        conv_64to48_mpi(r48, in[lane][1], NWORDS, SWORDS);
        for (i = 0; i < NWORDS; i++)
            out[1][i] = _mm512_mask_set1_epi64(out[1][i], (__mmask8)(1u << lane), (long long)r48[i]);
    }
}

static inline void fp2_8x1x1w_lane_to_vec384x_local(vec384x out, const fp2_8x1x1w in, int lane)
{
    fp_8x1w_lane_to_vec384(out[0], in[0], lane);
    fp_8x1w_lane_to_vec384(out[1], in[1], lane);
}

static inline void load_fp2_4x2x1w_from_vec384x_array_local(fp2_4x2x1w out, const vec384x in[4])
{
    uint64_t re[4][NWORDS], im[4][NWORDS];
    int i, j;

    for (i = 0; i < 4; i++)
    {
        conv_u64_mont48_to_active_mpi(re[i], in[i][0]);
        conv_u64_mont48_to_active_mpi(im[i], in[i][1]);
    }

    for (j = 0; j < NWORDS; j++)
        out[j] = VSET(im[3][j], re[3][j], im[2][j], re[2][j],
                      im[1][j], re[1][j], im[0][j], re[0][j]);
}

static inline void fp2_4x2x1w_lane_to_vec384x_local(vec384x out, const fp2_4x2x1w in, int lane)
{
    uint64_t lanes[8][NWORDS];
    uint64_t r48_re[NWORDS], r48_im[NWORDS];
    uint64_t tmp[8];
    int i;

    for (i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)tmp, in[i]);
        memcpy(lanes[i], tmp, sizeof(tmp));
        r48_re[i] = lanes[i][2 * lane];
        r48_im[i] = lanes[i][2 * lane + 1];
    }

    carryp_mpi48(r48_re);
    carryp_mpi48(r48_im);
    conv_48to64_mpi(out[0], r48_re, SWORDS, NWORDS);
    conv_48to64_mpi(out[1], r48_im, SWORDS, NWORDS);
}

static inline void packed_fp2_4x2x1_to_split_low4_local(fp2_8x1x1w out, const fp2_4x2x1w in)
{
    uint64_t active_lane[NWORDS];
    int lane;

    zero_fp_8x1w(out[0]);
    zero_fp_8x1w(out[1]);
    for (lane = 0; lane < 4; lane++)
    {
        get_channel_8x1w(active_lane, in, 2 * lane);
        set_channel_8x1w(out[0], active_lane, lane);
        get_channel_8x1w(active_lane, in, 2 * lane + 1);
        set_channel_8x1w(out[1], active_lane, lane);
    }
}

static inline void split_low4_to_packed_fp2_4x2x1_local(fp2_4x2x1w out, const fp2_8x1x1w in)
{
    uint64_t active_lane[NWORDS];
    int lane;

    vec_zero(out, sizeof(fp2_4x2x1w));
    for (lane = 0; lane < 4; lane++)
    {
        get_channel_8x1w(active_lane, in[0], lane);
        set_channel_8x1w(out, active_lane, 2 * lane);
        get_channel_8x1w(active_lane, in[1], lane);
        set_channel_8x1w(out, active_lane, 2 * lane + 1);
    }
}

static inline mask8_t mask4_to_pair_mask8_local(mask8_t mask4)
{
    mask8_t out = 0;
    int lane;

    for (lane = 0; lane < 4; lane++)
        if (mask4 & (mask8_t)(1u << lane))
            out |= (mask8_t)(0x3u << (2 * lane));
    return out;
}

static inline void fp_8x1_to_4x2_local(fp_4x2w r1, fp_4x2w r2, const fp_8x1w a)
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

static inline void fp_8x1_low4_to_4x2_local(fp_4x2w out, const fp_8x1w in)
{
    fp_4x2w hi;

    fp_8x1_to_4x2_local(hi, out, in);
}

static inline void fp_4x2_to_8x1_local(fp_8x1w r, const fp_4x2w a, const fp_4x2w b)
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

static inline void fp_4x2_to_8x1_low4_local(fp_8x1w out, const fp_4x2w in)
{
    fp_4x2w hi;

    vec_zero(hi, sizeof(hi));
    fp_4x2_to_8x1_local(out, hi, in);
}

static inline void copy_fp_4x2w_local(fp_4x2w out, const fp_4x2w in)
{
    vec_copy(out, in, sizeof(fp_4x2w));
}

static inline void zero_fp_4x2w_local(fp_4x2w out)
{
    vec_zero(out, sizeof(fp_4x2w));
}

static inline void select_fp_4x2w_local(fp_4x2w out, const fp_4x2w true_val,
                                        const fp_4x2w false_val, mask8_t mask)
{
    int i;

    for (i = 0; i < VWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void set_const_fp_4x2w_local(fp_4x2w out, const uint64_t c[NWORDS])
{
    int ch;
    for (ch = 0; ch < 8; ch += 2)
        set_channel_4x2w(out, c, ch);
}

static inline void set_const_fp2_parts_4x2x1w_local(fp2_4x2x1w out,
                                                    const uint64_t re[NWORDS],
                                                    const uint64_t im[NWORDS])
{
    const mask8_t odd_mask = 0xAA;
    int i;

    for (i = 0; i < NWORDS; i++)
    {
        __m512i even = _mm512_set1_epi64((long long)re[i]);
        out[i] = _mm512_mask_set1_epi64(even, odd_mask, (long long)im[i]);
    }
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
    int ch;

    for (ch = 0; ch < 8; ch += 2)
    {
        uint64_t carry, next_carry;
        int i;

        get_channel_4x2w(a, in, ch);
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

static mask8_t sqrt_fp_4x2w_local(fp_4x2w out, const fp_4x2w inp)
{
    fp_4x2w t0, t1;
    mask8_t ret;

    recip_sqrt_fp_3mod4_4x2_local(t0, inp);
    mul_fp_4x2w_lr(t0, t0, inp);
    sqr_fp_4x2w(t1, t0);
    ret = eq_fp_4x2w_local(t1, inp);
    copy_fp_4x2w_local(out, t0);
    return ret;
}

uint8_t blst_fp_sqrt_4x(blst_fp ret[4], const blst_fp a[4])
{
    fp_4x2w av, rv;
    __m512i rv64[3];
    uint64_t active[NWORDS];
    uint64_t tmp[8];
    uint8_t mask;
    int lane;

    zero_fp_4x2w_local(av);
    for (lane = 0; lane < 4; lane++)
    {
        conv_u64_mont48_to_active_mpi(active, a[lane].l);
        set_channel_4x2w(av, active, 2 * lane);
    }
    mask = (uint8_t)sqrt_fp_4x2w_local(rv, av);
    for (lane = 0; lane < 4; lane++)
        vec_zero(ret[lane].l, sizeof(ret[lane].l));
    conv_48to64_fp_4x2w(rv64, rv);
    for (int i = 0; i < 3; i++)
    {
        _mm512_storeu_si512((void *)tmp, rv64[i]);
        for (lane = 0; lane < 4; lane++)
            ret[lane].l[i] = tmp[2 * lane];
    }
    return mask;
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

static mask8_t sqrt_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w inp)
{
    fp2_8x1x1w inp_s, out_s;
    fp_4x2w in0, in1, aa, bb, ret0, ret1, ret0_copy, ret1_copy;
    mask8_t is_sqrt;

    packed_fp2_4x2x1_to_split_low4_local(inp_s, inp);
    fp_8x1_low4_to_4x2_local(in0, inp_s[0]);
    fp_8x1_low4_to_4x2_local(in1, inp_s[1]);

    sqr_fp_4x2w(aa, in0);
    sqr_fp_4x2w(bb, in1);
    add_fp_4x2w(aa, aa, bb);

    (void)sqrt_fp_4x2w_local(ret0, aa);

    sub_fp_4x2w(bb, in0, ret0);
    add_fp_4x2w(aa, in0, ret0);
    select_fp_4x2w_local(aa, bb, aa, is_zero_fp_4x2w_each_local(aa));
    div_by_2_fp_4x2w_local(aa, aa);

    (void)recip_sqrt_fp_4x2w_local(ret0, aa);

    div_by_2_fp_4x2w_local(ret1, in1);
    mul_fp_4x2w(ret1, ret1, ret0);
    mul_fp_4x2w(ret0, ret0, aa);

    copy_fp_4x2w_local(ret0_copy, ret0);
    copy_fp_4x2w_local(ret1_copy, ret1);
    is_sqrt = sqrt_align_fp2_4x2w_local(ret0, ret1,
                                        ret0_copy, ret1_copy,
                                        ret0_copy, ret1_copy,
                                        in0, in1);

    fp_4x2_to_8x1_low4_local(out_s[0], ret0);
    fp_4x2_to_8x1_low4_local(out_s[1], ret1);
    split_low4_to_packed_fp2_4x2x1_local(out, out_s);
    return is_sqrt;
}

static inline mask8_t sgn0_fp2_sign_mask_4x2x1w_local(const fp2_4x2x1w a)
{
    mask8_t mask = 0;
    int lane;

    for (lane = 0; lane < 4; lane++)
    {
        vec384x v;
        limb_t sgn0_pty;

        fp2_4x2x1w_lane_to_vec384x_local(v, a, lane);
        sgn0_pty = sgn0_pty_mont_384x(v, BLS12_381_P, p0);
        if (((sgn0_pty >> 1) & 1) != 0)
            mask |= (mask8_t)(1u << lane);
    }
    return mask;
}

static inline void neg_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in)
{
    fp2_4x2x1w zero;

    vec_zero(zero, sizeof(zero));
    sub_fp2_4x2x1w(out, zero, in);
}

static inline void select_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w true_val,
                                           const fp2_4x2x1w false_val, mask8_t mask)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_blend_epi64(mask, false_val[i], true_val[i]);
}

static inline void cneg_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in, mask8_t mask)
{
    fp2_4x2x1w neg;

    neg_fp2_4x2x1w_local(neg, in);
    select_fp2_4x2x1w_local(out, neg, in, mask);
}

static inline void normalize_fp_mont_local(blst_fp *a)
{
    uint64_t t[6];

    blst_uint64_from_fp(t, a);
    blst_fp_from_uint64(a, t);
}

bool_t blst_p2s_uncompress_batch4_v4x(blst_p2_affine *out, const byte *in, size_t n)
{
    vec384x x_raw[4], x_mont[4];
    fp2_4x2x1w x, y2, y, b;
    mask8_t active = 0;
    byte sign_bits[4] = {0};
    size_t lane;

    if (out == NULL || in == NULL || n == 0 || n > 4)
        return 0;

    for (lane = 0; lane < 4; lane++)
    {
        vec_zero(x_raw[lane][0], sizeof(vec384));
        vec_zero(x_raw[lane][1], sizeof(vec384));
        vec_zero(x_mont[lane][0], sizeof(vec384));
        vec_zero(x_mont[lane][1], sizeof(vec384));
    }

    for (lane = 0; lane < n; lane++)
    {
        const byte *enc = in + lane * 96;
        byte head = enc[0];

        if ((head & 0x80) == 0)
            return 0;

        if (head & 0x40)
        {
            if ((head & 0x3f) != 0 || !bytes_are_zero_local(enc + 1, 95))
                return 0;
            vec_zero(&out[lane], sizeof(out[lane]));
            continue;
        }

        {
            byte canon1[48], canon0[48];
            blst_fp x1_fp, x0_fp;
            vec384 tmp, zero;

            copy_bytes_local(canon1, enc, sizeof(canon1));
            copy_bytes_local(canon0, enc + 48, sizeof(canon0));
            canon1[0] &= 0x1f;
            vec_zero(zero, sizeof(zero));

            be48_to_vec384_local(x_raw[lane][1], canon1);
            be48_to_vec384_local(x_raw[lane][0], canon0);
            add_fp(tmp, x_raw[lane][1], zero);
            if (!vec_is_equal(tmp, x_raw[lane][1], sizeof(tmp)))
                return 0;
            add_fp(tmp, x_raw[lane][0], zero);
            if (!vec_is_equal(tmp, x_raw[lane][0], sizeof(tmp)))
                return 0;
            blst_fp_from_uint64(&x1_fp, x_raw[lane][1]);
            blst_fp_from_uint64(&x0_fp, x_raw[lane][0]);
            vec_copy(x_mont[lane][1], x1_fp.l, sizeof(vec384));
            vec_copy(x_mont[lane][0], x0_fp.l, sizeof(vec384));
        }

        active |= (mask8_t)(0x3u << (2 * lane));
        sign_bits[lane] = (byte)((head >> 5) & 1u);
    }

    if (active == 0)
        return 1;

    {
        static const uint64_t b48[NWORDS] = {
            0x0000000cfff3ULL, 0xfc34000aaa27ULL, 0x807f53cc0032ULL, 0x478fe97a6b0aULL,
            0x7ebee6ba24d7ULL, 0xbf78ab2fb1d3ULL, 0xde7e8ec9733bULL, 0x09d645513d83ULL};
        load_fp2_4x2x1w_from_vec384x_array_local(x, x_mont);
        set_const_fp2_parts_4x2x1w_local(b, b48, b48);

        sqr_fp2_4x2x1w(y2, x);
        mul_fp2_4x2x1w(y2, y2, x);
        add_fp2_4x2x1w(y2, y2, b);
    }

    {
        mask8_t sqrt_ok, y_sign_mask, want_sign_mask = 0, flip_mask;

        sqrt_ok = sqrt_fp2_4x2x1w_local(y, y2);
        if ((sqrt_ok & active) != active)
            return 0;

        y_sign_mask = sgn0_fp2_sign_mask_4x2x1w_local(y);
        for (lane = 0; lane < n; lane++)
        {
            if ((active & (mask8_t)(0x3u << (2 * lane))) == 0)
                continue;
            if (sign_bits[lane] != 0)
                want_sign_mask |= (mask8_t)(1u << lane);
        }
        flip_mask = mask4_to_pair_mask8_local((mask8_t)(y_sign_mask ^ want_sign_mask));
        flip_mask &= active;
        cneg_fp2_4x2x1w_local(y, y, flip_mask);
    }

    for (lane = 0; lane < n; lane++)
    {
        vec384x v;
        if ((active & (mask8_t)(0x3u << (2 * lane))) == 0)
            continue;

        fp2_4x2x1w_lane_to_vec384x_local(v, x, (int)lane);
        vec_copy(out[lane].x.fp[0].l, v[0], sizeof(vec384));
        vec_copy(out[lane].x.fp[1].l, v[1], sizeof(vec384));
        normalize_fp_mont_local(&out[lane].x.fp[0]);
        normalize_fp_mont_local(&out[lane].x.fp[1]);

        fp2_4x2x1w_lane_to_vec384x_local(v, y, (int)lane);
        vec_copy(out[lane].y.fp[0].l, v[0], sizeof(vec384));
        vec_copy(out[lane].y.fp[1].l, v[1], sizeof(vec384));
        normalize_fp_mont_local(&out[lane].y.fp[0]);
        normalize_fp_mont_local(&out[lane].y.fp[1]);
    }

    return 1;
}

bool_t blst_p2s_uncompress_batch8_v8x(blst_p2_affine *out, const byte *in, size_t n)
{
    vec384x x_raw[8], x_mont[8];
    fp2_8x1x1w x, y2, y, b;
    mask8_t active = 0;
    byte sign_bits[8] = {0};
    size_t lane;

    if (out == NULL || in == NULL || n == 0 || n > 8)
        return 0;

    for (lane = 0; lane < 8; lane++)
    {
        vec_zero(x_raw[lane][0], sizeof(vec384));
        vec_zero(x_raw[lane][1], sizeof(vec384));
        vec_zero(x_mont[lane][0], sizeof(vec384));
        vec_zero(x_mont[lane][1], sizeof(vec384));
    }

    for (lane = 0; lane < n; lane++)
    {
        const byte *enc = in + lane * 96;
        byte head = enc[0];

        if ((head & 0x80) == 0)
            return 0;

        if (head & 0x40)
        {
            if ((head & 0x3f) != 0 || !bytes_are_zero_local(enc + 1, 95))
                return 0;
            vec_zero(&out[lane], sizeof(out[lane]));
            continue;
        }

        {
            byte canon1[48], canon0[48];
            blst_fp x1_fp, x0_fp;
            vec384 tmp, zero;

            copy_bytes_local(canon1, enc, sizeof(canon1));
            copy_bytes_local(canon0, enc + 48, sizeof(canon0));
            canon1[0] &= 0x1f;
            vec_zero(zero, sizeof(zero));

            be48_to_vec384_local(x_raw[lane][1], canon1);
            be48_to_vec384_local(x_raw[lane][0], canon0);
            add_fp(tmp, x_raw[lane][1], zero);
            if (!vec_is_equal(tmp, x_raw[lane][1], sizeof(tmp)))
                return 0;
            add_fp(tmp, x_raw[lane][0], zero);
            if (!vec_is_equal(tmp, x_raw[lane][0], sizeof(tmp)))
                return 0;
            blst_fp_from_uint64(&x1_fp, x_raw[lane][1]);
            blst_fp_from_uint64(&x0_fp, x_raw[lane][0]);
            vec_copy(x_mont[lane][1], x1_fp.l, sizeof(vec384));
            vec_copy(x_mont[lane][0], x0_fp.l, sizeof(vec384));
        }

        active |= (mask8_t)(1u << lane);
        sign_bits[lane] = (byte)((head >> 5) & 1u);
    }

    if (active == 0)
        return 1;

    {
        static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
        static const uint64_t b48[NWORDS] = {
            0x0000000cfff3ULL, 0xfc34000aaa27ULL, 0x807f53cc0032ULL, 0x478fe97a6b0aULL,
            0x7ebee6ba24d7ULL, 0xbf78ab2fb1d3ULL, 0xde7e8ec9733bULL, 0x09d645513d83ULL};
        load_fp2_8x1x1w_from_vec384x_array_local(x, x_mont);
        (void)one48;
        set_const_fp_8x1w(b[0], b48);
        set_const_fp_8x1w(b[1], b48);

        sqr_fp2_8x1x1w_local(y2, x);
        mul_fp2_8x1x1w_local(y2, y2, x);
        add_fp2_8x1x1w_local(y2, y2, b);
    }

    {
        mask8_t sqrt_ok, y_sign_mask, want_sign_mask = 0, flip_mask;

        sqrt_ok = sqrt_fp2_8x1x1w_local(y, y2);
        if ((sqrt_ok & active) != active)
            return 0;

        y_sign_mask = sgn0_fp2_sign_mask_8x(y);
        for (lane = 0; lane < n; lane++)
        {
            if ((active & (mask8_t)(1u << lane)) == 0)
                continue;
            if (sign_bits[lane] != 0)
                want_sign_mask |= (mask8_t)(1u << lane);
        }
        flip_mask = (mask8_t)((y_sign_mask ^ want_sign_mask) & active);
        cneg_fp2_8x1x1w_local(y, y, flip_mask);
    }

    for (lane = 0; lane < n; lane++)
    {
        if ((active & (mask8_t)(1u << lane)) == 0)
            continue;

        fp_8x1w_lane_to_vec384(out[lane].x.fp[0].l, x[0], (int)lane);
        fp_8x1w_lane_to_vec384(out[lane].x.fp[1].l, x[1], (int)lane);
        normalize_fp_mont_local(&out[lane].x.fp[0]);
        normalize_fp_mont_local(&out[lane].x.fp[1]);

        fp_8x1w_lane_to_vec384(out[lane].y.fp[0].l, y[0], (int)lane);
        fp_8x1w_lane_to_vec384(out[lane].y.fp[1].l, y[1], (int)lane);
        normalize_fp_mont_local(&out[lane].y.fp[0]);
        normalize_fp_mont_local(&out[lane].y.fp[1]);
    }

    return 1;
}
